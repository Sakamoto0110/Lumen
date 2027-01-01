#pragma once

// Limited energy: the fixed base's reserve, its recharge, and how one step's supply is shared. Plain
// game code (no engine types), stepped by the TurretController. Every coefficient is a configurable
// gameplay approximation.
//
// One accounting path, per step:
// 1. The recharge input arrives (capacity / rechargeTime, while there is room for it).
// 2. Continuous consumers (motor, radar, powered cooling, magnetic suspension) state their demand.
//    When the reserve plus this step's input cannot cover all of it, every one of them receives the
//    same fraction of its demand, and its powered effect is reduced by that fraction (prototype
//    default: proportional reduction).
// 3. Discrete firing events then spend from what remains in the reserve, all or nothing.
// Heat is a consequence of the energy a consumer actually received; it is never charged again.

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>

namespace weapons_lab {

struct EnergyConfig {
    double capacity = 3.0e6;        // J
    double initialStored = 3.0e6;   // J at Play start (clamped to the capacity)
    double rechargeTime = 100.0;    // s from empty to full with no consumers (prototype default): 30 kW

    double RechargePower() const {
        return capacity > 0.0 && rechargeTime > 0.0 ? capacity / rechargeTime : 0.0;
    }
};

// What the continuous consumers ask for this step, in watts.
struct EnergyDemand {
    double motor = 0.0;       // electrical draw: shaft power + copper loss + running loss
    double radar = 0.0;
    double cooling = 0.0;     // closed-circuit pump and branch equipment
    double recovery = 0.0;    // powered cannon cycling
    double suspension = 0.0;  // magnetic suspension of every cannon's body
    double Total() const { return motor + radar + cooling + recovery + suspension; }
};

struct EnergyTelemetry {
    double stored = 0.0, capacity = 0.0;    // J
    double rechargeInput = 0.0;             // W actually taken in this step
    double consumption = 0.0;               // W actually supplied (continuous + shots)
    double net = 0.0;                       // W into the reserve (+ charging, - discharging)
    double supplyFraction = 1.0;            // share of continuous demand supplied this step
    bool supplyLimited = false;             // continuous demand was cut this step
    double shotEnergy = 0.0;                // J spent on shots this step
};

// Shared ammunition calibration for the fictional 2D game. Squared diameter is the
// size proxy used by the shot heat rule as well.
inline double ProjectileSizeProxy(double radius) {
    const double diameter = 2.0 * std::max(0.0, radius);
    return diameter * diameter;
}

struct ShotEnergyModel {
    double referenceEnergy = 30000.0;  // J per shot at reference speed and radius
    double referenceSpeed = 700.0;     // world units per second
    double speedExponent = 2.0;
    double referenceRadius = 5.0;      // world units
    double recoilSpeedExponent = 1.0;

    double Scale(double speed, double radius, double exponent) const {
        const double speedRatio = std::abs(speed) / std::max(1e-6, referenceSpeed);
        const double sizeRatio = ProjectileSizeProxy(radius) / ProjectileSizeProxy(std::max(1e-6, referenceRadius));
        return sizeRatio * std::pow(speedRatio, std::max(0.0, exponent));
    }

    double Cost(double speed, double radius = 5.0) const {
        return std::max(0.0, referenceEnergy) * Scale(speed, radius, speedExponent);
    }

    double RecoilScale(double speed, double radius) const {
        return Scale(speed, radius, recoilSpeedExponent);
    }
};

class EnergyReserve {
public:
    EnergyConfig config;

    void Reset() {
        stored_ = std::clamp(config.initialStored, 0.0, std::max(0.0, config.capacity));
        telemetry_ = {};
        telemetry_.stored = stored_;
        telemetry_.capacity = config.capacity;
    }
    double Stored() const { return stored_; }
    const EnergyTelemetry& Telemetry() const { return telemetry_; }

    // The fraction of `demand` (W) that this step can supply: everything stored plus this step's
    // recharge input, shared proportionally when short.
    double SupplyFraction(double demand, double dt) const {
        if (demand <= 0.0 || dt <= 0.0) return 1.0;
        const double available = stored_ + config.RechargePower() * dt;
        return std::clamp(available / (demand * dt), 0.0, 1.0);
    }

    // Ends the continuous part of a step: the recharge arrives and `drawn` (W, already within what
    // SupplyFraction allowed) leaves. Starts a new telemetry record for the step.
    void Draw(double drawn, double supplyFraction, double dt) {
        if (dt <= 0.0) return;
        const double capacity = std::max(0.0, config.capacity);
        const double input = config.RechargePower();
        const double before = stored_;
        stored_ = before + (input - std::max(0.0, drawn)) * dt;
        // Never below empty (rounding), never above full: a full reserve takes in only what is used.
        stored_ = std::clamp(stored_, 0.0, capacity);
        const double taken = (stored_ - before) / dt + std::max(0.0, drawn);
        telemetry_ = {};
        telemetry_.capacity = capacity;
        telemetry_.stored = stored_;
        telemetry_.rechargeInput = std::max(0.0, taken);
        telemetry_.consumption = std::max(0.0, drawn);
        telemetry_.net = (stored_ - before) / dt;
        telemetry_.supplyFraction = std::clamp(supplyFraction, 0.0, 1.0);
        telemetry_.supplyLimited = supplyFraction < 1.0 - 1e-9;
        dt_ = dt;
    }

    // A discrete event (a firing event): all of `joules` or nothing, from what the reserve holds.
    bool CanSpend(double joules) const { return joules <= stored_ + 1e-9; }
    bool Spend(double joules) {
        if (!CanSpend(joules)) return false;
        stored_ = std::max(0.0, stored_ - std::max(0.0, joules));
        telemetry_.stored = stored_;
        telemetry_.shotEnergy += std::max(0.0, joules);
        if (dt_ > 0.0) {
            telemetry_.consumption += std::max(0.0, joules) / dt_;
            telemetry_.net -= std::max(0.0, joules) / dt_;
        }
        return true;
    }

private:
    double stored_ = 0.0;
    double dt_ = 0.0;
    EnergyTelemetry telemetry_;
};

// POWER FLOW for the panel: the reserve's input and output (continuous consumers and shots), W,
// averaged over the last second, so a shot reads as the power it costs over time rather than as one
// frame's spike.
class PowerFlowMeter {
public:
    static constexpr double kWindow = 1.0; // s

    void Reset() { samples_.clear(); in_ = out_ = time_ = 0.0; }
    // One step's telemetry: `input` W taken in, `output` W supplied, over `dt` s.
    void Step(double input, double output, double dt) {
        if (dt <= 0.0) return;
        samples_.push_back({dt, std::max(0.0, input), std::max(0.0, output)});
        in_ += samples_.back().in * dt;
        out_ += samples_.back().out * dt;
        time_ += dt;
        while (samples_.size() > 1 && time_ - samples_.front().dt >= kWindow - 1e-9) {
            in_ -= samples_.front().in * samples_.front().dt;
            out_ -= samples_.front().out * samples_.front().dt;
            time_ -= samples_.front().dt;
            samples_.pop_front();
        }
    }
    double In() const { return time_ > 0.0 ? std::max(0.0, in_ / time_) : 0.0; }
    double Out() const { return time_ > 0.0 ? std::max(0.0, out_ / time_) : 0.0; }
    double Net() const { return In() - Out(); }
    double Covered() const { return time_; } // s of the window filled so far

private:
    struct Sample { double dt, in, out; };
    std::deque<Sample> samples_;
    double in_ = 0.0, out_ = 0.0, time_ = 0.0;
};

} // namespace weapons_lab
