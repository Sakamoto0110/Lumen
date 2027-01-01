#pragma once

// What turns a mount: the 2D version's motor, automatic gearbox and brake, with the ship's own rules on top.
//
// - Injection starts at 0 and pushes more current through the motor, up to twice as much: more torque and
//   more speed, and four times the power.
// - The gearbox is locked by default. It holds the torque at its limit, and wears when the motor asks for more.
//   Overload removes the lock: all of the torque goes through, and the wear stays.
// - A gearbox without overload lets go by itself past a fixed strain.
// - The brake is held off by hydraulic pressure. Without it, or with the gearbox disconnected or jammed, the
//   brake drops at full force and the mount stays where it stops. In the 2D version disconnecting released it.
//
// The changes are made through the 2D version's settings, so its code stays as it was.

#include "TargetHold.hpp"
#include "TurretAxis.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace titan {

inline constexpr std::size_t kGearCount = 4;

struct GearboxPart {
    // Each gear's reduction, as a share of the mount's: the 2D version's four gears.
    std::vector<double> gears{1.0, 0.70, 0.50, 0.35};
    bool overloadCapable = true;
    double letsGoAt = 1.5; // strain, for a gearbox without overload
    double repairSeconds = 40.0;
};

struct DriveControls {
    double power = 1.0;         // 0.3 to 1
    double requestedRpm = 0.8;
    bool balanced = true;       // Off gives the motor everything it can take, whatever the requested speed
    double injection = 0.0;     // 0 to 1
    bool overload = false;
    weapons_lab::ShiftPolicy policy = weapons_lab::ShiftPolicy::Responsiveness;
};

// What the electricity becomes on its way to the turntable, for the screen that shows it. Watts, then both sides of
// the gearbox. What goes in is what comes out: `electric` is all the heat, the friction and what speeds the mount up.
struct DriveFlow {
    double electric = 0.0;
    double motorHeat = 0.0;
    double gearHeat = 0.0;
    double friction = 0.0;
    double speedingUp = 0.0;
    double braking = 0.0;      // taken out of the mount by the brake, and not part of `electric`
    double motorTorque = 0.0;  // N·m
    double motorRpm = 0.0;
    double turretTorque = 0.0;
    double turretRpm = 0.0;
    double ratio = 0.0;        // 0 with no gear in
    int gear = -1;
};

// Where to turn: a direction, or an angle to stop at.
struct TurnOrder {
    int direction = 0;
    std::optional<double> targetRadians;
    double counter = 0.0; // the left stick's push against it: from none to held, for fine aim
};

class TraverseDrive {
public:
    static constexpr double kMinPower = 0.3;
    static constexpr double kMaxRpm = 3.0;

    explicit TraverseDrive(const AxisSetup& setup, GearboxPart gearbox = {}) : part_(std::move(gearbox)) {
        base_ = TurretAxis::Configure(setup);
        base_.transmission.outputRpmLimit = kMaxRpm;
        base_.gearbox.gears.clear();
        for (std::size_t index = 0; index < part_.gears.size(); ++index) {
            base_.gearbox.gears.push_back({static_cast<int>(index) + 1, setup.reduction * part_.gears[index],
                                           TurretAxis::kEfficiency, base_.transmission.outputTorqueLimit, kMaxRpm});
        }
        base_.gearbox.wear.repairTime = part_.repairSeconds;
        weapons_lab::ResetTransmission(gears_, base_.gearbox);
        controls_.requestedRpm = setup.requestedRpm;
        motor_.powerCommand = motor_.powerAvailable = 1.0;
        drive_.config = Config(0.0);
    }

    // Another weight on the same machine.
    void Carry(const AxisSetup& setup) { base_.assembly = TurretAxis::Configure(setup).assembly; }

    // The operator's. Values are held to what the machine accepts.
    void SetPower(double fraction) { controls_.power = std::clamp(fraction, kMinPower, 1.0); }
    void SetRequestedRpm(double rpm) { controls_.requestedRpm = std::clamp(rpm, 0.0, kMaxRpm); }
    void SetBalanced(bool balanced) { controls_.balanced = balanced; }
    void SetInjection(double fraction) { controls_.injection = std::clamp(fraction, 0.0, 1.0); }
    void SetPolicy(weapons_lab::ShiftPolicy policy) { controls_.policy = policy; }
    bool SetOverload(bool unlocked) {
        if (unlocked && !part_.overloadCapable) return false;
        controls_.overload = unlocked;
        return true;
    }
    bool EnableGear(std::size_t gear, bool enabled) {
        if (gear >= gears_.gears.size()) return false;
        gears_.gears[gear].enabled = enabled;
        return true;
    }
    bool Couple(bool connected) {
        return connected ? weapons_lab::ReconnectTransmission(gears_) : weapons_lab::DisconnectTransmission(gears_);
    }
    // Needs the gearbox disconnected and the mount still.
    bool StartRepair() { return weapons_lab::StartRepair(gears_, base_.gearbox.wear, rotation_.angularVelocity); }
    void WearGear(std::size_t gear, double health) { weapons_lab::InjectGearHealth(gears_, static_cast<int>(gear), health); }

    // What the motor would draw over the next step with all the power it wants. Changes nothing.
    double DemandWatts(const TurnOrder& order, double seconds, bool injected = true, bool pressure = true) const {
        // At rest it only turns over, and that needs no trial.
        if (order.direction == 0 && !order.targetRadians && rotation_.angularVelocity == 0.0 && gears_.pending < 0 &&
            (gears_.active >= 0 || gears_.disconnected || gears_.jammed)) return drive_.RunningLoss(motor_.powerAvailable);
        auto trial = *this;
        trial.Step(order, seconds, weapons_lab::Drivetrain::kNoSupplyCap, injected, pressure);
        return trial.Telemetry().motorDraw;
    }

    void Step(const TurnOrder& order, double seconds, double supplyWatts = weapons_lab::Drivetrain::kNoSupplyCap,
              bool injected = true, bool pressure = true) {
        const double injection = injected ? controls_.injection : 0.0;
        drive_.config = Config(injection);
        drive_.config.brake.torque *= Counterweight::Force(order.counter);
        brakeDropped_ = gears_.disconnected || gears_.jammed || !pressure;

        weapons_lab::DriveCommand command;
        const auto target = order.targetRadians ? hold_.Toward(Angle(), *order.targetRadians) : std::nullopt;
        if (!order.targetRadians) hold_.Forget();
        if (brakeDropped_ || order.counter >= 1.0) {
            // Held: no order moves it.
        } else if (target) {
            command.kind = weapons_lab::DriveCommand::Kind::Track;
            command.targetAngle = weapons_lab::WrapAngle(*target);
        } else if (order.direction != 0 && !order.targetRadians) {
            command.kind = weapons_lab::DriveCommand::Kind::Turn;
            command.direction = order.direction;
        }
        motor_.powerCommand = controls_.power;
        const double speed = rotation_.angularVelocity;
        const bool balanced = controls_.balanced || order.counter > 0.0;
        drive_.Step(command, balanced ? weapons_lab::Regulation::PowerBalance : weapons_lab::Regulation::Off,
                    controls_.requestedRpm * Counterweight::Left(order.counter), motor_, gears_, rotation_, supplyWatts, seconds);
        if (gears_.disconnected) Brake(seconds);
        AccountStrain(speed, seconds);
        weapons_lab::StepRepair(gears_, drive_.config.gearbox, rotation_.angularVelocity, seconds);
    }

    double Angle() const { return std::remainder(rotation_.angle, weapons_lab::kTwoPi); }
    double Rpm() const { return weapons_lab::RadiansToRpm(rotation_.angularVelocity); }
    const weapons_lab::DriveTelemetry& Telemetry() const { return drive_.Telemetry(); }
    const DriveControls& Controls() const { return controls_; }
    const weapons_lab::TransmissionState& Gears() const { return gears_; }
    weapons_lab::Coupling Coupling() const { return weapons_lab::CouplingOf(gears_); }
    // The torque the motor asks of the gearbox, over what the gearbox is built for. Above 1 it wears.
    double Strain() const { return strain_; }
    bool BrakeDropped() const { return brakeDropped_; }
    bool OverloadCapable() const { return part_.overloadCapable; }
    double RatedWatts() const { return base_.motor.ratedPower; } // without injection
    double RatedTorque() const { return base_.transmission.outputTorqueLimit; } // at the turntable, what the gearbox is built for

    DriveFlow Flow() const {
        const auto& t = drive_.Telemetry();
        DriveFlow flow;
        flow.electric = t.motorDraw;
        flow.turretTorque = std::abs(t.outputTorque);
        flow.turretRpm = std::abs(Rpm());
        flow.braking = std::abs(t.brakeTorque * rotation_.angularVelocity);
        flow.motorHeat = std::min(t.motorHeat, t.motorDraw);
        const double shaft = flow.electric - flow.motorHeat;
        flow.gearHeat = std::min(t.transmissionLoss, shaft);
        const double output = shaft - flow.gearHeat;
        flow.friction = std::min(output, drive_.Loss(rotation_.angularVelocity) * std::abs(rotation_.angularVelocity));
        flow.speedingUp = output - flow.friction;
        if (t.gear < 0 || t.gearRatio <= 0.0) return flow;
        flow.gear = t.gear;
        flow.ratio = t.gearRatio;
        flow.motorRpm = flow.turretRpm * flow.ratio;
        const double efficiency = weapons_lab::EngagementOf(gears_, drive_.config.gearbox).efficiency;
        if (efficiency > 0.0) flow.motorTorque = flow.turretTorque / (flow.ratio * efficiency);
        return flow;
    }
    // The same for a whole range of speeds, from a standstill to the fastest the mount turns, with an injection that
    // may not be the one in use.
    std::vector<double> TorqueCurve(std::size_t gear, double injection, std::size_t points) const {
        auto drive = drive_;
        drive.config = Config(std::clamp(injection, 0.0, 1.0));
        auto gears = gears_;
        gears.active = static_cast<int>(gear);
        gears.pending = -1;
        const auto engaged = weapons_lab::EngagementOf(gears, drive.config.gearbox);
        std::vector<double> curve;
        for (std::size_t point = 0; point < points; ++point) {
            const double rpm = kMaxRpm * static_cast<double>(point) / static_cast<double>(std::max<std::size_t>(points, 2) - 1);
            curve.push_back(drive.Available(weapons_lab::RpmToRadians(rpm), 1.0, motor_.powerAvailable, engaged).torque);
        }
        return curve;
    }
    // The most torque a gear can put on the turntable at a speed, as the drive is set now. 0 for a gear that is out.
    double TorqueAt(std::size_t gear, double rpm) const {
        auto gears = gears_;
        gears.active = static_cast<int>(gear);
        gears.pending = -1;
        return drive_.Available(weapons_lab::RpmToRadians(rpm), 1.0, motor_.powerAvailable,
                                weapons_lab::EngagementOf(gears, drive_.config.gearbox)).torque;
    }

    ComponentTemperature MotorTemperature() const { return TurretAxis::MotorLimits(base_, motor_.temperature); }
    ComponentTemperature TransmissionTemperature() const { return TurretAxis::GearboxLimits(base_, gears_.temperature); }

private:
    static constexpr double kUnlocked = 1e6;

    weapons_lab::DrivetrainConfig Config(double injection) const {
        auto config = base_;
        const double current = 1.0 + injection;
        config.motor.stallTorque *= current;
        config.motor.maxRpm *= current;
        config.motor.ratedPower *= current * current;
        config.gearbox.autoShift.policy = controls_.policy;
        if (controls_.overload) {
            config.transmission.outputTorqueLimit *= kUnlocked;
            for (auto& gear : config.gearbox.gears) gear.torqueLimit *= kUnlocked;
        }
        return config;
    }

    void Brake(double seconds) {
        const double slowing = base_.brake.torque / std::max(1.0, Telemetry().inertia) * seconds;
        const double speed = rotation_.angularVelocity;
        const double kept = std::max(0.0, std::abs(speed) - slowing);
        rotation_.angle = weapons_lab::WrapAngle(rotation_.angle - (speed - std::copysign(kept, speed)) * seconds);
        rotation_.angularVelocity = std::copysign(kept, speed);
    }

    // `speed` is what the step started from, as the drive judged its torque there.
    void AccountStrain(double speed, double seconds) {
        const auto& telemetry = drive_.Telemetry();
        const auto& wear = base_.gearbox.wear;
        strain_ = 0.0;
        if (telemetry.gear < 0 || gears_.disconnected || gears_.jammed) return;
        const double limit = base_.transmission.outputTorqueLimit;
        double asked = std::abs(telemetry.outputTorque);
        if (telemetry.limit == weapons_lab::DriveLimit::Torque) {
            auto open = drive_;
            open.config.transmission.outputTorqueLimit *= kUnlocked;
            auto engaged = weapons_lab::EngagementOf(gears_, open.config.gearbox);
            engaged.torqueLimit *= kUnlocked;
            asked = std::max(asked, open.Available(speed, 1.0, motor_.powerAvailable, engaged).torque);
        }
        strain_ = asked / limit;
        if (strain_ <= 1.0 + 1e-9) return;

        if (!part_.overloadCapable && strain_ > part_.letsGoAt) {
            weapons_lab::DisconnectTransmission(gears_);
            return;
        }
        const auto& thermal = base_.gearbox.thermal;
        const double heat = 1.0 + std::clamp((gears_.temperature - thermal.hot) / (thermal.critical - thermal.hot), 0.0, 2.0);
        auto& gear = gears_.gears[static_cast<std::size_t>(telemetry.gear)];
        gear.health = std::max(0.0, gear.health - wear.stressWear * (strain_ - 1.0) * heat * seconds);
        if (weapons_lab::ConditionOf(wear, gear.health) == weapons_lab::GearCondition::Inoperative) {
            weapons_lab::InjectJam(gears_, telemetry.gear);
        }
    }

    GearboxPart part_;
    DriveControls controls_;
    weapons_lab::DrivetrainConfig base_;
    weapons_lab::Drivetrain drive_;
    weapons_lab::MotorState motor_;
    weapons_lab::TransmissionState gears_;
    weapons_lab::RotationState rotation_;
    TargetHold hold_;
    double strain_ = 0.0;
    bool brakeDropped_ = false;
};

} // namespace titan
