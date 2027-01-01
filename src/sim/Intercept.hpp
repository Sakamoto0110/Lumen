#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>

namespace titan {

// Where a round leaving now at `speed` km/s meets a contact that keeps its course, or nothing if it never does.
inline std::optional<std::array<double, 3>> Intercept(const std::array<double, 3>& contact, const std::array<double, 3>& velocity,
                                                      double speed) {
    const auto dot = [](const std::array<double, 3>& a, const std::array<double, 3>& b) {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    };
    const double rangeSquared = dot(contact, contact);
    if (rangeSquared <= 1e-18) return std::nullopt;
    const double quadratic = dot(velocity, velocity) - speed * speed;
    const double radial = dot(contact, velocity);
    const double discriminant = radial * radial - quadratic * rangeSquared;
    if (discriminant < 0.0) return std::nullopt;

    double seconds = std::numeric_limits<double>::infinity();
    if (std::abs(quadratic) < 1e-9) {
        if (radial < 0.0) seconds = -rangeSquared / (2.0 * radial);
    } else {
        const double root = -radial - std::copysign(std::sqrt(discriminant), radial);
        if (root != 0.0) {
            for (const double candidate : {root / quadratic, rangeSquared / root}) {
                if (candidate > 0.0) seconds = std::min(seconds, candidate);
            }
        }
    }
    if (!std::isfinite(seconds)) return std::nullopt;
    std::array<double, 3> meeting{};
    for (std::size_t axis = 0; axis < meeting.size(); ++axis) meeting[axis] = contact[axis] + velocity[axis] * seconds;
    return meeting;
}

} // namespace titan
