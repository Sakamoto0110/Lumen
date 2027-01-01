#pragma once

#include "ContactTrack.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace titan {

struct RadarMapping {
    static constexpr double kRangeKm = 2'000'000.0;
    static constexpr double kNearScaleKm = 1'000.0;

    static double Radius(double rangeKm) {
        return std::log1p(std::clamp(rangeKm, 0.0, kRangeKm) / kNearScaleKm) /
               std::log1p(kRangeKm / kNearScaleKm);
    }

    static std::array<double, 2> Position(double bearingDegrees, double radius) {
        const double bearing = bearingDegrees * std::numbers::pi / 180.0;
        return {std::sin(bearing) * radius, -std::cos(bearing) * radius};
    }

    static std::array<double, 2> Position(const ContactTrack& track) {
        return Position(track.BearingDegrees(), Radius(track.RangeKm()));
    }
};

struct RadarEcho {
    std::size_t id;
    ContactTrack measurement;
    double sampledAt;
    double receivedAt;
    bool identified = false;
    std::optional<std::array<double, 3>> measuredVelocity;
};

class RadarSimulation {
public:
    enum class Arc { Full, Port, Starboard };
    static constexpr double kNominalSweepSeconds = 4.0;
    static constexpr double kMinSweepSeconds = 1.0, kMaxSweepSeconds = 8.0;
    static constexpr double kInterrogateSeconds = 5.0;
    static constexpr double kSignalSpeedKmPerSecond = 299'792.458;

    void Reset(std::span<const ContactTrack> contacts) {
        *this = {};
        for (const auto& contact : contacts) Add(contact);
    }

    // Ships come and go. A number is never used again.
    std::size_t Add(const ContactTrack& contact) {
        contacts_.push_back({nextId_, contact});
        return nextId_++;
    }
    // Its last echo stays on the scope until it fades.
    void Remove(std::size_t id) {
        std::erase_if(contacts_, [id](const Tracked& contact) { return contact.id == id; });
    }
    std::vector<std::size_t> Contacts() const {
        std::vector<std::size_t> ids;
        for (const auto& contact : contacts_) ids.push_back(contact.id);
        return ids;
    }

    // Without power the beam stops and no new signal leaves. What was already on its way still arrives.
    void Step(double seconds, bool powered = true) {
        if (!(seconds > 0.0) || !std::isfinite(seconds)) return;
        const double history = EchoSeconds() + sweepSeconds_ + 2.0 * RadarMapping::kRangeKm / kSignalSpeedKmPerSecond;
        if (seconds > history) {
            const double skipped = seconds - history;
            for (auto& contact : contacts_) contact.track.Step(skipped);
            time_ += skipped;
            if (powered) beam_ = Wrap(beam_ + std::fmod(skipped, sweepSeconds_) * 360.0 / sweepSeconds_);
            echoes_.clear();
            pending_.clear();
            ClearSelection();
            seconds = history;
        }
        // The beam crosses its arc at the same speed whatever the arc, so half of it comes round twice as often.
        while (seconds > 1e-12) {
            const double step = powered ? std::min(seconds, (ArcEnd() - beam_) * sweepSeconds_ / 360.0) : seconds;
            Advance(std::max(step, 1e-9), powered);
            if (powered && beam_ >= ArcEnd() - 1e-7) beam_ = ArcStart();
            seconds -= std::max(step, 1e-9);
        }
    }

    // The operator's.
    void SetArc(Arc arc) {
        arc_ = arc;
        if (beam_ < ArcStart() || beam_ >= ArcEnd()) beam_ = ArcStart();
    }
    void SetSweepSeconds(double seconds) { sweepSeconds_ = std::clamp(seconds, kMinSweepSeconds, kMaxSweepSeconds); }
    // The share of its rated power the transmitter gets decides how far it sees.
    void SetPowerShare(double share) { powerShare_ = std::clamp(share, 0.0, 1.0); }
    double ReachKm() const { return RadarMapping::kRangeKm * powerShare_; }
    double SweepSeconds() const { return sweepSeconds_; }
    double EchoSeconds() const { return 1.3 * sweepSeconds_; }
    Arc CurrentArc() const { return arc_; }

    // Where a contact really is. For the simulation only: no console may show it.
    const ContactTrack* Truth(std::size_t id) const {
        const auto found = std::ranges::find(contacts_, id, &Tracked::id);
        return found == contacts_.end() ? nullptr : &found->track;
    }
    void Maneuver(std::size_t id, const std::array<double, 3>& changeKmPerSecond) {
        const auto found = std::ranges::find(contacts_, id, &Tracked::id);
        if (found == contacts_.end()) return;
        for (std::size_t axis = 0; axis < 3; ++axis) found->track.velocityKmPerSecond[axis] += changeKmPerSecond[axis];
    }

    double BeamDegrees() const { return beam_; }
    double Age(const RadarEcho& echo) const { return time_ - echo.receivedAt; }
    double MeasurementAge(const RadarEcho& echo) const { return time_ - echo.sampledAt; }
    double InterrogateRemaining() const { return interrogateUntil_ ? *interrogateUntil_ - time_ : 0.0; }
    const std::vector<RadarEcho>& Echoes() const { return echoes_; }

    const RadarEcho* Selected() const {
        if (!selected_) return nullptr;
        const auto found = std::ranges::find(echoes_, *selected_, &RadarEcho::id);
        return found == echoes_.end() ? nullptr : &*found;
    }

    void ClearSelection() { SetSelection(std::nullopt); }

    void SelectAt(double x, double y, double tolerance) {
        std::optional<std::size_t> nearby;
        for (const auto& echo : echoes_) {
            const auto point = RadarMapping::Position(echo.measurement);
            const double distance = std::hypot(x - point[0], y - point[1]);
            if (distance > tolerance) continue;
            tolerance = distance;
            nearby = echo.id;
        }
        SetSelection(nearby);
    }

    void SelectNext() {
        if (echoes_.empty()) return;
        const auto current = selected_ ? std::ranges::find(echoes_, *selected_, &RadarEcho::id) : echoes_.end();
        const auto next = current != echoes_.end() ? std::next(current) : echoes_.begin();
        SetSelection((next == echoes_.end() ? echoes_.front() : *next).id);
    }

    void Interrogate() {
        if (!selected_) SelectNext();
        if (const auto* echo = Selected(); echo && !echo->identified && !interrogateUntil_) {
            interrogateUntil_ = time_ + kInterrogateSeconds + 2.0 * echo->measurement.RangeKm() / kSignalSpeedKmPerSecond;
        }
    }

private:
    struct Tracked {
        std::size_t id;
        ContactTrack track;
    };

    static double LightTime(const ContactTrack& atTransmission) {
        const auto& position = atTransmission.positionKm;
        const auto& velocity = atTransmission.velocityKmPerSecond;
        const double speed = std::hypot(velocity[0], velocity[1], velocity[2]);
        const double relative = (kSignalSpeedKmPerSecond - speed) * (kSignalSpeedKmPerSecond + speed);
        if (relative <= 0.0) return std::numeric_limits<double>::infinity();
        const double dot = position[0] * velocity[0] + position[1] * velocity[1] + position[2] * velocity[2];
        const double range = atTransmission.RangeKm();
        return (dot + std::hypot(dot, std::sqrt(relative) * range)) / relative;
    }

    void Advance(double seconds, bool powered) {
        const double beamAdvance = powered ? seconds * 360.0 / sweepSeconds_ : 0.0;
        if (!powered && interrogateUntil_) *interrogateUntil_ += seconds;
        for (auto& [id, contact] : contacts_) {
            const ContactTrack before = contact;
            contact.Step(seconds);
            if (!powered) continue;
            const double startBearing = before.BearingDegrees();
            const double motion = std::remainder(contact.BearingDegrees() - startBearing, 360.0);
            const double relative = beamAdvance - motion;
            const double distance = relative >= 0.0 ? Wrap(startBearing - beam_) : Wrap(beam_ - startBearing);
            const double travel = std::abs(relative);
            if (travel == 0.0 || distance > travel) continue;

            const double lastCrossing = distance + 360.0 * std::floor((travel - distance) / 360.0);
            const double sweptAt = seconds * (lastCrossing / travel);
            ContactTrack measurement = before;
            measurement.Step(sweptAt);
            const double lightTime = LightTime(measurement);
            if (!std::isfinite(lightTime) || lightTime * kSignalSpeedKmPerSecond > ReachKm()) continue;
            measurement.Step(lightTime);
            if (measurement.RangeKm() > ReachKm()) continue;
            const double sampledAt = time_ + sweptAt + lightTime;
            pending_.push_back({id, measurement, sampledAt, sampledAt + lightTime});
        }
        time_ += seconds;
        beam_ += beamAdvance;
        std::erase_if(pending_, [this](const RadarEcho& echo) {
            if (echo.receivedAt > time_) return false;
            const auto current = std::ranges::find(echoes_, echo.id, &RadarEcho::id);
            if (current == echoes_.end()) echoes_.push_back(echo);
            else if (current->sampledAt < echo.sampledAt) {
                const bool identified = current->identified;
                const double interval = echo.sampledAt - current->sampledAt;
                std::array<double, 3> velocity{};
                for (std::size_t axis = 0; axis < velocity.size(); ++axis) {
                    velocity[axis] = (echo.measurement.positionKm[axis] - current->measurement.positionKm[axis]) / interval;
                }
                *current = echo;
                current->identified = identified;
                current->measuredVelocity = velocity;
            }
            return true;
        });
        std::erase_if(echoes_, [this](const RadarEcho& echo) { return Age(echo) >= EchoSeconds(); });
        if (selected_ && !Selected()) ClearSelection();
        if (interrogateUntil_ && time_ >= *interrogateUntil_) {
            if (auto found = std::ranges::find(echoes_, *selected_, &RadarEcho::id); found != echoes_.end()) {
                found->identified = true;
            }
            interrogateUntil_.reset();
        }
    }

    double ArcStart() const { return arc_ == Arc::Port ? 180.0 : 0.0; }
    double ArcEnd() const { return arc_ == Arc::Starboard ? 180.0 : 360.0; }

    static double Wrap(double angle) {
        angle = std::fmod(angle, 360.0);
        return angle < 0.0 ? angle + 360.0 : angle;
    }

    void SetSelection(std::optional<std::size_t> id) {
        if (selected_ == id) return;
        selected_ = id;
        interrogateUntil_.reset();
    }

    std::vector<Tracked> contacts_;
    std::size_t nextId_ = 1;
    std::vector<RadarEcho> echoes_;
    std::vector<RadarEcho> pending_;
    std::optional<std::size_t> selected_;
    std::optional<double> interrogateUntil_;
    double time_ = 0.0;
    double beam_ = 0.0;
    double sweepSeconds_ = kNominalSweepSeconds;
    double powerShare_ = 1.0;
    Arc arc_ = Arc::Full;
};

} // namespace titan
