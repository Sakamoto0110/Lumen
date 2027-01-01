#pragma once

#include "Counterweight.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace titan {

struct BigGunSetup {
    double traverseLowDegrees;
    double traverseHighDegrees;
    double elevationLowDegrees;
    double elevationHighDegrees;
    double restElevationDegrees;
    double closedElevationDegrees;
    int magazineRounds = 20;
};

// The top gun and the rear gun: installed in a slot, extended from the hull, then aimed by hand.
//
// They are hydraulic, so they gather speed and drift to a stop instead of answering at once, and they slow down
// as the pressure falls. One shot takes the whole capacitor bank, which is why a gun with a full bank can still
// fire with the ship shut down.
class BigGun {
public:
    enum class Phase { Unavailable, Empty, Stowed, Extending, Extended, Aligning, Retracting };

    static constexpr double kExtensionPerSecond = 0.5;
    static constexpr double kAimDegreesPerSecond = 4.0;
    static constexpr double kGatherSeconds = 2.0;      // from still to full speed, and back
    static constexpr double kReloadSeconds = 60.0;
    static constexpr double kProjectileSpeed = 1.5;    // times a main gun's
    static constexpr int kReadyRounds = 2;

    BigGun() = default;
    explicit BigGun(const BigGunSetup& setup)
        : setup_(setup), elevation_(setup.closedElevationDegrees), magazine_(setup.magazineRounds) {}

    bool Available() const { return setup_.has_value(); }
    bool Installed() const { return installed_; }
    bool Extended() const { return installed_ && extension_ == 1.0; }
    bool ExtensionOrdered() const { return extend_; }
    double Extension() const { return extension_; }
    double TraverseDegrees() const { return traverse_; }
    double ElevationDegrees() const { return elevation_; }
    double RaisedDegrees() const { return setup_ ? elevation_ - setup_->restElevationDegrees : 0.0; } // from its rest
    // How fast it moves, as a share of its full speed: what it takes from the hydraulics.
    double Moving() const { return std::clamp(std::max(sliding_, std::hypot(traverseRate_, elevationRate_) / kAimDegreesPerSecond), 0.0, 1.0); }

    bool Armed() const { return armed_; }
    bool Loaded() const { return reload_ <= 0.0 && ready_ > 0; }
    double ReloadSeconds() const { return reload_; }
    int Ready() const { return ready_; }
    int Magazine() const { return magazine_; }
    void Arm(bool armed) { armed_ = armed; }

    Phase CurrentPhase() const {
        if (!Available()) return Phase::Unavailable;
        if (!installed_) return Phase::Empty;
        if (extend_) return extension_ == 1.0 ? Phase::Extended : Phase::Extending;
        if (extension_ == 1.0) return Phase::Aligning;
        return extension_ == 0.0 ? Phase::Stowed : Phase::Retracting;
    }

    // Both report whether the order was accepted.
    bool ToggleInstallation() {
        if (!Available() || extension_ != 0.0 || extend_) return false;
        installed_ = !installed_;
        armed_ = false;
        return true;
    }

    bool OrderExtension(bool extended) {
        if (!installed_) return false;
        extend_ = extended;
        return true;
    }

    // `pressure`, from 0 to 1, is what drives it. `counter` is the left stick, against each axis.
    void Step(int traverseDirection, int elevationDirection, double seconds, double pressure = 1.0, Counterweight counter = {}) {
        if (!installed_ || !std::isfinite(seconds) || seconds <= 0.0) return;
        const double drive = std::clamp(1.25 * pressure, 0.0, 1.0);
        const double fastest = kAimDegreesPerSecond * drive;
        const double change = kAimDegreesPerSecond / kGatherSeconds * seconds;
        if (extend_ && extension_ == 1.0) {
            sliding_ = 0.0;
            traverseRate_ = Approach(traverseRate_, traverseDirection * fastest * Counterweight::Left(counter.traverse),
                                     change * Counterweight::Force(counter.traverse));
            elevationRate_ = Approach(elevationRate_, elevationDirection * fastest * Counterweight::Left(counter.elevation),
                                      change * Counterweight::Force(counter.elevation));
            traverse_ = Turn(traverse_, traverseRate_, seconds, setup_->traverseLowDegrees, setup_->traverseHighDegrees);
            elevation_ = Turn(elevation_, elevationRate_, seconds, setup_->elevationLowDegrees, setup_->elevationHighDegrees);
        } else {
            traverseRate_ = elevationRate_ = 0.0;
            sliding_ = extend_ || extension_ > 0.0 ? drive : 0.0;
            if (!extend_ && extension_ == 1.0) {
                traverse_ = Approach(traverse_, 0.0, fastest * seconds);
                elevation_ = Approach(elevation_, setup_->restElevationDegrees, fastest * seconds);
            }
            if (extend_ || (traverse_ == 0.0 && elevation_ == setup_->restElevationDegrees) || extension_ < 1.0) {
                extension_ = Approach(extension_, extend_ ? 1.0 : 0.0, seconds * kExtensionPerSecond * drive);
                elevation_ = std::lerp(setup_->closedElevationDegrees, setup_->restElevationDegrees, extension_);
            }
        }
    }

    // `powered`: the hoists need the ship's power, so with none the gun has only the rounds it holds.
    void StepLoader(double seconds, bool powered) {
        if (!installed_) return;
        reload_ = std::max(0.0, reload_ - (powered ? seconds : 0.0));
        if (powered && ready_ < kReadyRounds && magazine_ > 0) {
            hoisting_ += seconds;
            if (hoisting_ >= kReloadSeconds) {
                hoisting_ = 0.0;
                ++ready_;
                --magazine_;
            }
        }
    }

    void Fire() {
        --ready_;
        reload_ = kReloadSeconds;
    }

private:
    static double Approach(double from, double to, double step) {
        return from < to ? std::min(from + step, to) : std::max(from - step, to);
    }
    static double Turn(double angle, double& rate, double seconds, double low, double high) {
        const double next = std::clamp(angle + rate * seconds, low, high);
        if (next == low || next == high) rate = 0.0;
        return next;
    }

    std::optional<BigGunSetup> setup_;
    bool installed_ = false;
    bool extend_ = false;
    bool armed_ = false;
    double extension_ = 0.0;
    double traverse_ = 0.0;
    double elevation_ = 0.0;
    double traverseRate_ = 0.0;
    double elevationRate_ = 0.0;
    double sliding_ = 0.0; // in or out of the hull, or back to its rest: 0 to 1
    double reload_ = 0.0;
    double hoisting_ = 0.0;
    int ready_ = kReadyRounds;
    int magazine_ = 0;
};

} // namespace titan
