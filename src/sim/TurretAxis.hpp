#pragma once

#include "Counterweight.hpp"
#include "TargetHold.hpp"

#include "Drivetrain.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

namespace titan {

struct AxisSetup {
    double massKg;
    double inertia;
    double ratedPower;
    double outputTorque;
    double bearingRadius;
    double reduction;
    double requestedRpm;
    double lowDegrees;
    double highDegrees;
    double fullMassKg = 0.0; // the most it was built to carry, when it carries less now
};

struct ComponentTemperature {
    double celsius;
    double ambient;
    double warm;
    double hot;
    double critical;
};

class TurretAxis {
public:
    static constexpr double kEfficiency = 0.9;

    // The machine a mass study asks for, as the 2D version's drivetrain describes it. One gear.
    static weapons_lab::DrivetrainConfig Configure(const AxisSetup& setup) {
        weapons_lab::DrivetrainConfig config;
        // The mass study supplies the entire moving load. An equivalent disc
        // gives the Lab drivetrain the same inertia without counting it twice.
        config.assembly.structureMass = setup.massKg;
        config.assembly.structureRadius = std::sqrt(2.0 * setup.inertia / setup.massKg);
        config.assembly.moduleMass = 0.0;
        config.assembly.ammoMass = 0.0;
        config.assembly.baseMass = 0.0;

        config.motor.ratedPower = setup.ratedPower;
        config.motor.stallTorque = 1.6 * setup.outputTorque / (setup.reduction * kEfficiency);
        config.motor.maxRpm = 800.0;
        config.motor.idleLoss = 0.03 * setup.ratedPower;
        config.motor.heatCapacity = 5.0 * std::max(setup.massKg, setup.fullMassKg);
        config.gearbox.thermal.heatCapacity = config.motor.heatCapacity;
        config.transmission.outputTorqueLimit = 1.25 * setup.outputTorque;
        config.transmission.outputRpmLimit = 1.5;
        config.gearbox.gears = {{1, setup.reduction, kEfficiency, config.transmission.outputTorqueLimit, 1.5}};
        config.brake.torque = 1.5 * setup.outputTorque;
        config.brake.bearingFriction = 0.002;
        config.brake.bearingRadius = setup.bearingRadius;
        return config;
    }

    static ComponentTemperature MotorLimits(const weapons_lab::DrivetrainConfig& config, double celsius) {
        const auto& limits = config.motor;
        return {celsius, limits.ambient, limits.warmTemp, limits.hotTemp, limits.criticalTemp};
    }

    static ComponentTemperature GearboxLimits(const weapons_lab::DrivetrainConfig& config, double celsius) {
        const auto& limits = config.gearbox.thermal;
        return {celsius, limits.ambient, limits.hot, limits.hot, limits.critical};
    }

    explicit TurretAxis(const AxisSetup& setup)
        : requestedRpm_(setup.requestedRpm),
          low_(setup.lowDegrees * std::numbers::pi / 180.0),
          high_(setup.highDegrees * std::numbers::pi / 180.0) {
        drive_.config = Configure(setup);
        brakeTorque_ = drive_.config.brake.torque;
        motor_.powerCommand = 1.0;
        motor_.powerAvailable = 1.0;
    }

    // Another weight on the same machine.
    void Carry(const AxisSetup& setup) { drive_.config.assembly = Configure(setup).assembly; }

    // What the motor would draw over the next step with all the power it wants. Changes nothing.
    // `counter`, from 0 to 1, pushes against the movement for fine aim, until it holds. `target` is an angle to stop at.
    double DemandWatts(int direction, double seconds, double counter = 0.0, std::optional<double> target = {}) const {
        // At rest it only turns over, and that needs no trial.
        if (direction == 0 && !target && rotation_.angularVelocity == 0.0 && transmission_.active >= 0 && transmission_.pending < 0)
            return drive_.RunningLoss(motor_.powerAvailable);
        auto trial = *this;
        trial.Tick(direction, seconds, weapons_lab::Drivetrain::kNoSupplyCap, counter, target);
        return trial.Telemetry().motorDraw;
    }

    void Tick(int direction, double seconds, double supplyWatts = weapons_lab::Drivetrain::kNoSupplyCap,
              double counter = 0.0, std::optional<double> target = {}) {
        drive_.config.brake.torque = brakeTorque_ * Counterweight::Force(counter);
        weapons_lab::DriveCommand command;
        if (direction != 0 || !target) hold_.Forget();
        else target = hold_.Toward(Angle(), std::clamp(*target, low_, high_));
        if ((direction != 0 || target) && counter < 1.0) {
            command.kind = weapons_lab::DriveCommand::Kind::Track;
            command.targetAngle = direction > 0 ? high_ : direction < 0 ? low_ : *target;
        }
        drive_.Step(command, weapons_lab::Regulation::PowerBalance, requestedRpm_ * Counterweight::Left(counter), motor_, transmission_,
                    rotation_, supplyWatts, seconds);

        const double angle = Angle();
        if (angle < low_ || angle > high_) {
            rotation_.angle = weapons_lab::WrapAngle(std::clamp(angle, low_, high_));
            rotation_.angularVelocity = 0.0;
        }
    }

    double Low() const { return low_; }
    double High() const { return high_; }
    double Angle() const { return std::remainder(rotation_.angle, weapons_lab::kTwoPi); }
    double Rpm() const { return weapons_lab::RadiansToRpm(rotation_.angularVelocity); }
    const weapons_lab::DriveTelemetry& Telemetry() const { return drive_.Telemetry(); }

    ComponentTemperature MotorTemperature() const { return MotorLimits(drive_.config, motor_.temperature); }
    ComponentTemperature TransmissionTemperature() const { return GearboxLimits(drive_.config, transmission_.temperature); }

private:
    weapons_lab::Drivetrain drive_;
    weapons_lab::MotorState motor_;
    weapons_lab::TransmissionState transmission_;
    weapons_lab::RotationState rotation_;
    double requestedRpm_;
    TargetHold hold_;
    double brakeTorque_ = 0.0; // without the counterweight's own push
    double low_;
    double high_;
};

} // namespace titan
