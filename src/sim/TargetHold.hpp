#pragma once

#include <cmath>
#include <numbers>
#include <optional>

namespace titan {

// Where to send an axis that has to stay on a target.
//
// The 2D version's drive stops 0.2 degrees short and calls it done. Following a target that drifts, it would kick the
// motor many times a second just to stay at that edge. Here it goes on to the target, rests, and moves again only when
// the target has left the same tolerance.
class TargetHold {
public:
    // The angle to track, in radians, or nothing to rest.
    std::optional<double> Toward(double angle, double target) {
        const double error = std::remainder(target - angle, 2.0 * std::numbers::pi);
        if (moving_ ? std::abs(error) < kNear || (error > 0.0) != (side_ > 0.0) : std::abs(error) < kTolerance) {
            moving_ = false;
            return std::nullopt;
        }
        moving_ = true;
        side_ = error > 0.0 ? 1.0 : -1.0;
        return target + side_ * (kTolerance - 0.5 * kNear);
    }
    void Forget() { moving_ = false; }

private:
    static constexpr double kTolerance = 0.2 * std::numbers::pi / 180.0; // the drive's own
    static constexpr double kNear = 0.04 * std::numbers::pi / 180.0;

    bool moving_ = false;
    double side_ = 1.0;
};

} // namespace titan
