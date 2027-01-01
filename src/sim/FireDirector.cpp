#include "FireDirector.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace titan {

namespace {

constexpr double kToDegrees = 180.0 / std::numbers::pi;

} // namespace

const char* SolutionStateName(SolutionState state) {
    switch (state) {
        case SolutionState::None: return "NONE";
        case SolutionState::Valid: return "VALID";
        case SolutionState::Sure: return "SURE";
        case SolutionState::Unsure: return "UNSURE";
        case SolutionState::Expired: return "EXPIRED";
    }
    return "";
}

const char* ImpactName(Impact::Result result) {
    switch (result) {
        case Impact::Result::Hit: return "HIT";
        case Impact::Result::Wide: return "MISS: FIRED WIDE";
        case Impact::Result::Outdated: return "MISS: OLD SOLUTION";
        case Impact::Result::Evaded: return "MISS: TARGET EVADED";
        case Impact::Result::Scattered: return "MISS: SPREAD";
    }
    return "";
}

void FireDirector::Reset(std::uint64_t seed) {
    *this = {};
    dice_ = Dice{seed};
}

void FireDirector::Aim(std::optional<std::size_t> contact) {
    if (target_ == contact) return;
    target_ = contact;
    tracking_ = staring_ = false;
    onTarget_ = stared_ = 0.0;
}

bool FireDirector::Track(bool on) {
    if (on && !target_) return false;
    if (on != tracking_) onTarget_ = 0.0;
    tracking_ = on;
    return true;
}

bool FireDirector::Stare(bool on) {
    if (on && !target_) return false;
    if (on != staring_) stared_ = 0.0;
    staring_ = on;
    return true;
}

void FireDirector::Alert(std::size_t contact) {
    auto& known = known_[contact];
    if (known.alerted) return;
    known.alerted = true;
    alerts_.push_back(contact);
}

bool FireDirector::Alerted(std::size_t contact) const {
    const auto found = known_.find(contact);
    return found != known_.end() && found->second.alerted;
}

double FireDirector::TrackedSeconds(std::size_t contact) const {
    const auto found = known_.find(contact);
    return found == known_.end() ? 0.0 : found->second.tracked;
}

const ContactReading* FireDirector::Reading() const {
    if (!target_) return nullptr;
    const auto found = known_.find(*target_);
    return found == known_.end() || !found->second.reading.Known() ? nullptr : &found->second.reading;
}

double FireDirector::Age() const {
    const auto* reading = Reading();
    return reading ? time_ - reading->refreshedAt : 0.0;
}

SolutionState FireDirector::State() const {
    if (!Reading()) return SolutionState::None;
    const double age = Age();
    if (age <= 1e-9) return SolutionState::Valid;
    return age <= kSureSeconds ? SolutionState::Sure : age <= kExpiredSeconds ? SolutionState::Unsure : SolutionState::Expired;
}

void FireDirector::Read(std::size_t contact, const RadarSimulation& radar) {
    const auto* truth = radar.Truth(contact);
    if (!truth) return;
    // What the ship sees is where the target was when the light left it.
    const double delay = truth->RangeKm() / RadarSimulation::kSignalSpeedKmPerSecond;
    auto& reading = known_[contact].reading;
    reading.velocityKmPerSecond = FromRadar(truth->velocityKmPerSecond);
    reading.positionKm = Along(FromRadar(truth->positionKm), reading.velocityKmPerSecond, -delay);
    reading.readAt = time_ - delay;
    reading.refreshedAt = time_;
}

void FireDirector::StepSensors(const RadarSimulation& radar, bool radarPowered, double seconds) {
    time_ += seconds;
    if (!target_) return;
    const auto* truth = radar.Truth(*target_);
    if (!truth) return;
    if (tracking_ && radarPowered && truth->RangeKm() <= radar.ReachKm()) {
        onTarget_ += seconds;
        auto& known = known_[*target_];
        known.tracked += seconds;
        if (known.tracked >= kNoticeTrackSeconds) Alert(*target_);
        if (onTarget_ >= kTrackSeconds) Read(*target_, radar);
    } else if (tracking_) {
        onTarget_ = 0.0;
    }
    if (staring_) {
        const double range = truth->RangeKm();
        if (range > kStareRangeKm) {
            stared_ = 0.0;
        } else {
            // The closer it is, the faster it crosses, and the longer it takes.
            const double needed = kStareSeconds * std::max(1.0, kStareBestKm / std::max(1.0, range));
            stared_ = std::min(1.0, stared_ + seconds / needed);
            if (stared_ >= 1.0) Read(*target_, radar);
        }
    }
}

double FireDirector::FlightSeconds(double distanceKm, double speed) {
    const double pace = kProjectileKmPerSecond * std::max(0.01, speed);
    return distanceKm <= kLinearRangeKm ? distanceKm / pace : kLinearRangeKm / pace * (1.0 + std::log(distanceKm / kLinearRangeKm));
}

double FireDirector::NoticedBefore(double flightSeconds, int rounds, double draw) {
    // chance = 1 - e^(-k N (T / t - 1)), solved for the time left t.
    const double exposure = -std::log1p(-std::clamp(draw, 0.0, 1.0 - 1e-12));
    return flightSeconds / (1.0 + exposure / (kNoticing * std::max(1, rounds)));
}

std::optional<AimSolution> FireDirector::Solve(const Vector3& pivotKm, double speed) const {
    const auto* reading = Reading();
    if (!reading) return std::nullopt;
    const auto now = Along(reading->positionKm, reading->velocityKmPerSecond, time_ - reading->readAt);
    const auto relative = Along(now, pivotKm, -1.0);
    const auto meeting = Intercept(relative, reading->velocityKmPerSecond, kProjectileKmPerSecond * std::max(0.01, speed));
    if (!meeting) return std::nullopt;
    const double distance = Length(*meeting);
    return AimSolution{Unit(*meeting), Unit(relative), distance, FlightSeconds(distance, speed)};
}

void FireDirector::Launch(std::size_t station, const Shot& shot, const Vector3& barrel, const Vector3& pivotKm, double speed,
                          const RadarSimulation& radar) {
    const auto solution = Solve(pivotKm, speed);
    RoundInFlight round{.station = station, .contact = std::nullopt, .firedAt = time_, .flightSeconds = FlightSeconds(1e6, speed),
                        .direction = barrel, .distanceKm = 1e6, .chance = 0.0, .salvo = 0};
    if (solution && target_) {
        round.contact = target_;
        round.flightSeconds = solution->flightSeconds;
        round.distanceKm = solution->distanceKm;
        round.chance = kAccuracy / shot.spread;
        round.wide = AngleBetween(barrel, solution->direction) * kToDegrees > kAlignedDegrees;
        const auto* truth = radar.Truth(*target_);
        const auto* reading = Reading();
        round.outdated = !truth || Length(Along(FromRadar(truth->velocityKmPerSecond), reading->velocityKmPerSecond, -1.0)) > 1e-6;

        // Rounds that follow each other closely are one salvo, whichever weapon they came from.
        auto salvo = std::ranges::find_if(salvos_, [&](const Salvo& s) {
            return s.contact == *target_ && time_ - s.lastShot <= kSalvoGapSeconds;
        });
        if (salvo == salvos_.end()) salvo = salvos_.insert(salvos_.end(), {nextSalvo_++, *target_, 0, time_, dice_.Draw(), false});
        ++salvo->rounds;
        salvo->lastShot = time_;
        round.salvo = salvo->id;
        // Already noticed: this one is seen coming from the start, with all the time to get away.
        round.evaded = salvo->noticed;
    }
    rounds_.push_back(round);
}

void FireDirector::Notice(Salvo& salvo, RadarSimulation& radar) {
    salvo.noticed = true;
    Alert(salvo.contact);
    bool moves = false;
    for (auto& round : rounds_) {
        if (round.salvo != salvo.id) continue;
        const double left = Remaining(round);
        if (left < kEscapeSeconds) continue;
        // The earlier it notices, the easier it gets away: from an even chance at its limit to certain at launch.
        const double early = (left - kEscapeSeconds) / std::max(1e-6, round.flightSeconds - kEscapeSeconds);
        round.evaded = dice_.Draw() < 0.5 + 0.5 * std::clamp(early, 0.0, 1.0);
        moves = true;
    }
    // Getting away is a change of course, and every solution read before it is now wrong.
    if (moves) {
        const double turn = 2.0 * std::numbers::pi * dice_.Draw(), climb = dice_.Draw() - 0.5, pace = 1.0 + 2.0 * dice_.Draw();
        radar.Maneuver(salvo.contact, {pace * std::cos(turn), pace * climb, pace * std::sin(turn)});
    }
}

void FireDirector::StepRounds(RadarSimulation& radar, double) {
    impacts_.clear();
    for (auto& salvo : salvos_) {
        if (salvo.noticed) continue;
        const bool noticed = std::ranges::any_of(rounds_, [&](const RoundInFlight& round) {
            return round.salvo == salvo.id && !round.wide && Remaining(round) <= NoticedBefore(round.flightSeconds, salvo.rounds, salvo.draw);
        });
        if (noticed) Notice(salvo, radar);
    }
    std::erase_if(rounds_, [this](const RoundInFlight& round) {
        if (Remaining(round) > 0.0) return false;
        if (!round.contact) return true;
        using Result = Impact::Result;
        const auto result = round.wide ? Result::Wide : round.outdated ? Result::Outdated : round.evaded ? Result::Evaded :
                            dice_.Draw() < round.chance ? Result::Hit : Result::Scattered;
        impacts_.push_back({round.station, *round.contact, result});
        last_ = impacts_.back();
        return true;
    });
    std::erase_if(salvos_, [this](const Salvo& salvo) {
        return time_ - salvo.lastShot > kSalvoGapSeconds &&
               std::ranges::none_of(rounds_, [&](const RoundInFlight& round) { return round.salvo == salvo.id; });
    });
}

} // namespace titan
