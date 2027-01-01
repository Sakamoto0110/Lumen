#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace titan {

enum class ContactClass { Unknown, Escort, Cargo };

struct ContactTrack {
    // Titan-relative coordinates in kilometers, with +X starboard and +Z forward.
    std::array<double, 3> positionKm{};
    std::array<double, 3> velocityKmPerSecond{};
    double headingDegrees = 0.0;
    double pitchDegrees = 0.0;
    ContactClass classification = ContactClass::Unknown;

    void Step(double seconds) {
        if (!std::isfinite(seconds) || seconds <= 0.0) return;
        for (std::size_t axis = 0; axis < positionKm.size(); ++axis) {
            positionKm[axis] += velocityKmPerSecond[axis] * seconds;
        }
    }

    double RangeKm() const {
        return std::hypot(positionKm[0], positionKm[1], positionKm[2]);
    }

    double BearingDegrees() const {
        const double bearing = std::atan2(positionKm[0], positionKm[2]) * 180.0 / std::numbers::pi;
        return bearing < 0.0 ? bearing + 360.0 : bearing;
    }
};

} // namespace titan
