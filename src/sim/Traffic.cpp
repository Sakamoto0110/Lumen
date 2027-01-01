#include "Traffic.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace titan {

using weapons_lab::ShipTruth;

ShipTruth Traffic::Someone(double role, const weapons_lab::TrafficMix& mix) {
    // The 2D version's list of names has our own ship in it, so another one is drawn when it comes up.
    for (;;) {
        // One draw to a line: the order in which arguments are evaluated is the compiler's choice.
        const double name = dice_.Draw();
        const double faction = dice_.Draw();
        const double detail = dice_.Draw();
        auto truth = weapons_lab::CorridorShip(role, name, faction, detail, Table(), mix);
        if (truth.name.find("LUMEN") == std::string::npos) return truth;
    }
}

void Traffic::Reset(const RadarSimulation& radar, std::optional<TrafficSetup> setup, std::uint64_t seed) {
    *this = {};
    setup_ = std::move(setup);
    dice_ = Dice{seed};
    if (setup_) nextArrival_ = setup_->secondsBetweenShips;
    // The first contacts are what their class says: freight, a patrol, or someone who lies about it.
    const weapons_lab::TrafficMix mix{.falseTransponders = 1.0};
    for (const auto id : radar.Contacts()) {
        const auto type = radar.Truth(id)->classification;
        const double role = type == ContactClass::Cargo ? 0.0 : type == ContactClass::Escort ? mix.corporate + mix.independent + 0.01 : 0.999;
        files_[id].truth = Someone(role, mix);
    }
}

const ShipFile* Traffic::File(std::size_t contact) const {
    const auto found = files_.find(contact);
    return found == files_.end() ? nullptr : &found->second;
}

void Traffic::Arrive(RadarSimulation& radar) {
    // As many near as far, by the logarithm of the range: the radar's own scale.
    const double range = setup_->nearestKm * std::pow(setup_->farthestKm / setup_->nearestKm, dice_.Draw());
    const double bearing = 2.0 * std::numbers::pi * dice_.Draw();
    const double rise = 0.1 * (dice_.Draw() - 0.5);
    const double course = 2.0 * std::numbers::pi * dice_.Draw();
    const double pace = 1.0 + 19.0 * dice_.Draw();
    const double role = dice_.Draw();
    auto truth = Someone(role, setup_->mix);
    ContactTrack track{.positionKm = {range * std::sin(bearing), range * rise, range * std::cos(bearing)},
                       .velocityKmPerSecond = {pace * std::sin(course), 0.02 * pace, pace * std::cos(course)}};
    track.classification = truth.authority > 0 ? ContactClass::Escort : truth.answers ? ContactClass::Cargo : ContactClass::Unknown;
    const auto id = radar.Add(track);
    auto& file = files_[id];
    file.truth = std::move(truth);
    file.leavesAt = time_ + setup_->secondsInSight * (0.5 + dice_.Draw());
}

void Traffic::TransponderRead(std::size_t contact) {
    const auto found = files_.find(contact);
    if (found == files_.end()) return;
    auto& file = found->second;
    const bool conflict = file.Known().how == weapons_lab::Known::Conflict;
    file.claim = weapons_lab::ReadTransponder(file.truth);
    file.read = true;
    file.readAt = time_;
    events_.push_back({TrafficEvent::Kind::Read, contact});
    if (!conflict && file.Known().how == weapons_lab::Known::Conflict) events_.push_back({TrafficEvent::Kind::Conflict, contact});
}

bool Traffic::Hail(std::size_t contact, weapons_lab::HailMessage message, const RadarSimulation& radar) {
    const auto found = files_.find(contact);
    const auto* track = radar.Truth(contact);
    if (message == weapons_lab::HailMessage::None || found == files_.end() || !track || track->RangeKm() > kHailKm) return false;
    auto& file = found->second;
    file.hail = message;
    file.hailedAt = time_;
    // The question goes, someone thinks about it, and the answer comes back.
    file.answersAt = time_ + kAnswerSeconds + 2.0 * track->RangeKm() / RadarSimulation::kSignalSpeedKmPerSecond;
    file.answered = file.unanswered = false;
    file.reply.clear();
    return true;
}

bool Traffic::Decide(std::size_t contact, weapons_lab::Decision decision) {
    const auto found = files_.find(contact);
    if (found == files_.end() || found->second.Known().how != weapons_lab::Known::Conflict) return false;
    found->second.decision = decision;
    return true;
}

void Traffic::Step(RadarSimulation& radar, std::optional<std::size_t> target, std::span<const std::size_t> engaged, double seconds) {
    time_ += seconds;
    if (setup_ && time_ >= nextArrival_) {
        nextArrival_ = time_ + setup_->secondsBetweenShips * (0.5 + dice_.Draw());
        if (radar.Contacts().size() < setup_->most) Arrive(radar);
    }

    if (target != lastTarget_) {
        lastTarget_ = target;
        watched_ = 0.0;
    }
    const auto* watched = target ? radar.Truth(*target) : nullptr;
    cameraSees_ = cameraOn_ && watched && watched->RangeKm() <= kCameraKm;
    watched_ = cameraSees_ ? watched_ + seconds : 0.0;

    for (auto entry = files_.begin(); entry != files_.end();) {
        const auto id = entry->first;
        auto& file = entry->second;
        const auto* track = radar.Truth(id);
        // A target does not vanish under the crosshair, nor with rounds on their way to it.
        const bool held = target == id || std::ranges::find(engaged, id) != engaged.end();
        const bool leaves = track && ((file.leavesAt && time_ >= *file.leavesAt) || track->RangeKm() > RadarMapping::kRangeKm);
        if (!track || (leaves && !held)) {
            radar.Remove(id);
            entry = files_.erase(entry);
            continue;
        }
        if (target == id && watched_ >= kCameraSeconds && !file.seen) {
            file.seen = true;
            file.seenAt = time_;
            file.sighting = weapons_lab::SightOf(file.truth);
            events_.push_back({TrafficEvent::Kind::Seen, id});
            if (file.Known().how == weapons_lab::Known::Conflict) events_.push_back({TrafficEvent::Kind::Conflict, id});
        }
        if (file.hail != weapons_lab::HailMessage::None && !file.answered && !file.unanswered) {
            if (file.truth.answers && time_ >= file.answersAt) {
                file.answered = true;
                file.reply = weapons_lab::HailReply(file.truth, file.hail, Table());
                events_.push_back({TrafficEvent::Kind::Answered, id});
            } else if (!file.truth.answers && time_ >= file.hailedAt + kSilenceSeconds) {
                file.unanswered = true;
                events_.push_back({TrafficEvent::Kind::Unanswered, id});
            }
        }
        if (file.truth.authority > 0 && !file.readUs && track->RangeKm() <= kPatrolReadKm) {
            file.readUs = true;
            events_.push_back({TrafficEvent::Kind::OurTransponderRead, id});
        }
        ++entry;
    }
}

} // namespace titan
