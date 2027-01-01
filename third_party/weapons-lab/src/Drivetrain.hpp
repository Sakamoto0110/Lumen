#pragma once

// The turret's drivetrain: motor -> automatic transmission -> rotating assembly, with a brake. Plain
// game code, not components: the TurretController owns one Drivetrain and steps it once per tick.
// Every number here is an arbitrary gameplay coefficient; the controller copies the parts' Inspector
// fields over the defaults before each step.
//
// Units are SI: metres, kilograms, newton-metres, watts, radians per second. One metre is 40 world
// units on screen. Every RPM shown to the operator is the rotating assembly's, after the reduction.
//
// Energy: the motor's electrical draw (shaft power + copper loss + running loss) is limited by the
// lever's power budget and, separately, by the supply cap the energy reserve grants this step. A
// starved motor delivers less (or no) torque; angle and angular velocity are never reset, and the
// brake and the assembly's inertia keep working.

#include "Transmission.hpp"
#include "WeaponsLabGame.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace weapons_lab {

inline constexpr double kGravity = 9.81;
inline constexpr double kWorldUnitsPerMetre = 40.0;
inline constexpr double kBaseReferenceExtent = 30.0;      // world units, saved scene baseline
inline constexpr double kTurntableReferenceExtent = 20.0; // world units, saved scene baseline
inline double RpmToRadians(double rpm) { return rpm * kTwoPi / 60.0; }
inline double RadiansToRpm(double radiansPerSecond) { return radiansPerSecond * 60.0 / kTwoPi; }

// ---- Rotating assembly ------------------------------------------------------------------------

// One rotating part: its mass, how far its centre of mass is from the axis, and its inertia about
// its own centre. Parallel-axis theorem: what it adds to the assembly is own + m * r^2.
struct MassElement {
    const char* name = "";
    double mass = 0.0;        // kg
    double radius = 0.0;      // m, axis to centre of mass
    double ownInertia = 0.0;  // kg·m², about its own centre
    double Inertia() const { return ownInertia + mass * radius * radius; }
};

// The game's mass model uses the part's length, visible half-width and mass coefficient. Its base sits
// at its mount on the turntable: `mountForward` ahead of the axis and `mountSide` to the right
// (negative: left), in metres.
struct CannonGeometry {
    double length = 1.6;        // m
    double thickness = 0.10;    // m, visible half-width
    double density = 7800.0;    // kg/m³, the material's arbitrary mass coefficient
    double mountForward = 0.2;  // m
    double mountSide = 0.0;     // m
    double Mass() const { return std::max(0.0, density * length * thickness * thickness); }
};

struct AssemblyConfig {
    double structureMass = 350.0;  // kg: the upper turntable, as a disc
    double structureRadius = kTurntableReferenceExtent / kWorldUnitsPerMetre; // m
    std::vector<CannonGeometry> cannons; // each installed cannon's own geometry, any number
    double moduleMass = 40.0;      // kg: installed modules (sensors, loaders...) at one mounting point
    double moduleRadius = 0.5;     // m from the axis
    double ammoMass = 30.0;        // kg of ammunition carried in the rotating section
    double ammoRadius = 0.3;       // m
    // The shared recoil stabilizer: one bar across the cannon row, counted once (not per cannon).
    double stabilizerMass = 0.0;   // kg
    double stabilizerCentre = 0.0; // m along the barrels from the axis: the housing's centre
    double stabilizerWidth = 0.0, stabilizerDepth = 0.0; // m: across the row, and the housing's length
    double baseMass = 900.0;       // kg: fixed base (power supply, motor, transmission, ammo buffers)
};

// The rotating load. The fixed base is listed for installation mass only: it does not turn.
struct RotatingAssembly {
    std::vector<MassElement> elements; // structure, modules, ammo, the stabilizer (once), then each cannon
    double mass = 0.0;     // kg, rotating
    double inertia = 0.0;  // kg·m² about the axis
    double baseMass = 0.0; // kg, fixed

    static RotatingAssembly From(const AssemblyConfig& c) {
        RotatingAssembly a;
        const double sr = std::max(0.0, c.structureRadius);
        a.elements.reserve(3 + c.cannons.size());
        a.elements.push_back({"structure", std::max(0.0, c.structureMass), 0.0, 0.5 * std::max(0.0, c.structureMass) * sr * sr});
        a.elements.push_back({"modules", std::max(0.0, c.moduleMass), std::max(0.0, c.moduleRadius), 0.0});
        a.elements.push_back({"ammo", std::max(0.0, c.ammoMass), std::max(0.0, c.ammoRadius), 0.0});
        if (c.stabilizerMass > 0.0) {
            const double m = c.stabilizerMass, w = std::max(0.0, c.stabilizerWidth), d = std::max(0.0, c.stabilizerDepth);
            a.elements.push_back({"stabilizer", m, std::abs(c.stabilizerCentre), m * (w * w + d * d) / 12.0});
        }
        // Each installed cannon: a rod of its own geometry whose centre sits half its length ahead
        // of its mount.
        for (const auto& g : c.cannons) {
            const double cm = g.Mass(), L = std::max(0.0, g.length), t = std::max(0.0, g.thickness);
            const double rodOwn = cm * (L * L + t * t) / 12.0;
            const double centre = std::hypot(g.mountForward + L * 0.5, g.mountSide);
            a.elements.push_back({"cannon", cm, centre, rodOwn});
        }
        for (const auto& e : a.elements) {
            a.mass += e.mass;
            a.inertia += e.Inertia();
        }
        a.inertia = std::max(1e-3, a.inertia);
        a.baseMass = std::max(0.0, c.baseMass);
        return a;
    }
};

// ---- Motor, transmission, brake ---------------------------------------------------------------

struct MotorConfig {
    double ratedPower = 4000.0;      // W available at a 100% lever
    double stallTorque = 60.0;       // N·m at the shaft: the current limit
    double maxRpm = 3000.0;          // shaft no-load speed: torque falls to zero there (back-EMF)
    double copperLoss = 1.0;         // heat at stall torque, as a fraction of rated power (~ I²R)
    double idleLoss = 150.0;         // W of heat while running, scaled by available power
    double minPower = 0.30;          // the lever's floor: the motor stays running
    double maxPower = 1.00;
    double rampTime = 2.0;           // s for available power to follow a 30% -> 100% change
    double overloadPowerFactor = 1.5; // Overload may draw this multiple of available power
    double overloadHeatFactor = 3.0;  // extra heat per watt drawn above available power
    double heatCapacity = 400.0;     // J/K
    double cooling = 0.04;           // 1/s, toward ambient
    double ambient = 25.0;           // °C
    double warmTemp = 80.0, hotTemp = 110.0, criticalTemp = 140.0; // °C
};

// Limits of the whole transmission, over every gear (each gear also has its own, see GearSpec).
struct TransmissionConfig {
    double outputTorqueLimit = 1500.0; // N·m the output may deliver
    double outputRpmLimit = 60.0;    // assembly RPM the output may turn at
    double dragTorque = 20.0;        // N·m constant loss at the output
    double viscous = 30.0;           // N·m per rad/s of output speed
};

struct BrakeConfig {
    double torque = 1200.0;          // N·m: braking capacity at the assembly
    double bearingFriction = 0.01;   // rolling coefficient: friction grows with rotating mass
    double bearingRadius = 0.5;      // m
    double breakaway = 1.3;          // static friction, as a multiple of running friction
};

struct DrivetrainConfig {
    AssemblyConfig assembly;
    MotorConfig motor;
    TransmissionConfig transmission;
    TransmissionSettings gearbox;
    BrakeConfig brake;
};

enum class Regulation { Off, PowerBalance, Overload };
enum class Motion { Holding, Accelerating, Maintaining, Braking, Unable, Coasting };
enum class DriveLimit { None, Power, Current, Speed, Torque, Supply, NoDrive };
enum class ThermalLevel { Normal, Warm, Hot, Critical };

// What the operator asks the drive for this tick.
struct DriveCommand {
    enum class Kind { Hold, Turn, Track };
    Kind kind = Kind::Hold;
    int direction = 0;          // Turn: -1 or +1
    double targetAngle = 0.0;   // Track: radians
};

struct DriveTelemetry {
    double requestedRpm = 0.0, actualRpm = 0.0, attainableRpm = 0.0, travelRpm = 0.0;
    double powerCommand = 0.3, powerAvailable = 0.3;  // lever fractions
    double availablePower = 0.0, usedPower = 0.0;     // W
    double effort = 0.0;    // used / available power
    double load = 0.0;      // output torque / transmission torque limit
    double outputTorque = 0.0, brakeTorque = 0.0;     // N·m at the assembly
    double motorHeat = 0.0; // W
    double temperature = 25.0;
    ThermalLevel thermal = ThermalLevel::Normal;
    Motion motion = Motion::Holding;
    DriveLimit limit = DriveLimit::None;
    bool overloading = false;  // drawing above available power
    bool onTarget = false;     // Track: holding the target angle
    double inertia = 0.0, rotatingMass = 0.0, baseMass = 0.0;
    double maxAcceleration = 0.0, maxDeceleration = 0.0; // rad/s², from standstill
    // Energy and transmission.
    double motorDraw = 0.0;        // W electrical: shaft power + copper loss + running loss
    double supplyCap = 0.0;        // W the reserve allowed the motor this step (infinite: no cut)
    bool supplyLimited = false;    // the supply cap, not the lever, bounded the motor this step
    int gear = -1;                 // gear carrying torque this step (list index), -1 none
    double gearRatio = 0.0;
    Coupling coupling = Coupling::NoUsableGear;
    double transmissionTemperature = 25.0;
    double transmissionLoss = 0.0; // W lost (as heat) in the gear
};

inline const char* MotionName(Motion m) {
    switch (m) {
    case Motion::Holding: return "HOLDING POSITION";
    case Motion::Accelerating: return "ACCELERATING";
    case Motion::Maintaining: return "MAINTAINING SPEED";
    case Motion::Braking: return "BRAKING";
    case Motion::Unable: return "UNABLE TO SATISFY";
    case Motion::Coasting: return "COASTING";
    }
    return "";
}

inline const char* LimitName(DriveLimit l) {
    switch (l) {
    case DriveLimit::None: return "";
    case DriveLimit::Power: return "LIMITED BY AVAILABLE POWER";
    case DriveLimit::Current: return "LIMITED BY MOTOR CURRENT";
    case DriveLimit::Speed: return "LIMITED BY DRIVE SPEED";
    case DriveLimit::Torque: return "LIMITED BY GEAR TORQUE"; // the transmission's output torque limit
    case DriveLimit::Supply: return "LIMITED BY ENERGY SUPPLY";
    case DriveLimit::NoDrive: return "NO DRIVE TORQUE";
    }
    return "";
}

// The rotating assembly's motion. TurntableProperties owns it; the drivetrain integrates it.
// It is carried unchanged across mode switches.
struct RotationState {
    double angle = 0.0;            // radians, [0, 2pi)
    double angularVelocity = 0.0;  // rad/s
};

// The motor's own state. DriveAssembly's motor owns it; the drivetrain steps it.
struct MotorState {
    double powerCommand = 0.30;    // lever fraction
    double powerAvailable = 0.30;  // fraction actually available after the ramp
    double temperature = 25.0;     // °C
};

// The drive that links the parts: motor -> automatic transmission -> rotating assembly, with the
// brake. It holds no part's state: each step it advances the motor's state, the transmission's
// state and the Turntable's rotation it is given, and keeps the last telemetry for the operator.
class Drivetrain {
public:
    DrivetrainConfig config;
    static constexpr double kNoSupplyCap = std::numeric_limits<double>::infinity();

    void SetPowerLever(MotorState& motor, double fraction) const {
        motor.powerCommand = std::clamp(fraction, config.motor.minPower, config.motor.maxPower);
    }
    const DriveTelemetry& Telemetry() const { return telemetry_; }

    // The speed ceiling through one engagement, rad/s: the motor's no-load speed through the gear's
    // ratio, the gear's own limit and the whole transmission's.
    double SpeedCap(const Engagement& e) const {
        if (!e.transmits) return 0.0;
        const double fromMotor = RpmToRadians(config.motor.maxRpm) / std::max(1.0, e.ratio);
        return std::max(0.0, std::min({fromMotor, RpmToRadians(config.transmission.outputRpmLimit), RpmToRadians(e.rpmLimit)}));
    }
    // The highest assembly speed any authored-enabled gear allows: the requested-RPM encoder's range.
    double SpeedCap() const {
        double best = 0.0;
        for (const auto& g : config.gearbox.gears) {
            if (!g.enabled) continue;
            best = std::max(best, SpeedCap(Spec(g)));
        }
        return best > 0.0 ? best : RpmToRadians(config.transmission.outputRpmLimit);
    }

    // The shaft power plus copper loss the motor may use when `supply` W reach it after the running
    // loss. Under Overload the power drawn above what the lever makes available also costs its
    // overload loss (overloadHeatFactor per watt), so: used + k * max(0, used - available) <= supply.
    double UsedAllowance(double supply, double availablePower, bool overload) const {
        if (std::isinf(supply)) return supply;
        const double k = overload ? std::max(0.0, config.motor.overloadHeatFactor) : 0.0;
        if (supply <= availablePower || k <= 0.0) return std::max(0.0, supply);
        return (supply + k * availablePower) / (1.0 + k);
    }

    // Torque the drive can deliver at the assembly at speed `omega` through `e`, and what limits it.
    // `allowance` (W) bounds shaft power + copper loss on top of the lever's own budget: it is what
    // the energy reserve can supply this step.
    struct Availability { double torque = 0.0; DriveLimit limit = DriveLimit::None; };
    Availability Available(double omega, double powerFactor, double powerAvailable, const Engagement& e,
                           double allowance = kNoSupplyCap) const {
        if (!e.transmits || e.torqueScale <= 0.0) return {0.0, DriveLimit::NoDrive};
        const auto& m = config.motor;
        const auto& tr = config.transmission;
        const double shaftSpeed = std::abs(omega) * e.ratio;
        // x is the motor torque as a fraction of stall torque.
        double x = 1.0;
        DriveLimit limit = DriveLimit::Current;
        const double emf = std::max(0.0, 1.0 - shaftSpeed / std::max(1e-6, RpmToRadians(m.maxRpm)));
        if (emf < x) { x = emf; limit = DriveLimit::Speed; }
        // Power drawn = shaft power + copper loss: stall*speed*x + copper*rated*x^2 <= budget.
        double budget = powerFactor * powerAvailable * m.ratedPower;
        bool bySupply = false;
        if (allowance < budget) { budget = std::max(0.0, allowance); bySupply = true; }
        const double a = m.copperLoss * m.ratedPower, b = m.stallTorque * shaftSpeed;
        const double xPower = a > 1e-9 ? (-b + std::sqrt(b * b + 4.0 * a * budget)) / (2.0 * a)
                                       : budget / std::max(1e-9, b);
        if (xPower < x) { x = xPower; limit = bySupply ? DriveLimit::Supply : DriveLimit::Power; }
        double torque = e.ratio * e.efficiency * m.stallTorque * std::max(0.0, x);
        const double torqueLimit = std::min(e.torqueLimit, tr.outputTorqueLimit);
        if (torque > torqueLimit) { torque = std::max(0.0, torqueLimit); limit = DriveLimit::Torque; }
        // The output speed limit is a soft governor over its last 3%.
        const double cap = SpeedCap(e);
        const double headroom = std::clamp((cap - std::abs(omega)) / std::max(1e-6, 0.03 * cap), 0.0, 1.0);
        if (headroom < 1.0) { torque *= headroom; limit = DriveLimit::Speed; }
        return {torque * std::min(1.0, e.torqueScale), limit};
    }

    double RunningFriction() const {  // N·m: transmission drag + bearing load
        return config.transmission.dragTorque +
               config.brake.bearingFriction * kGravity * config.brake.bearingRadius * assembly_.mass;
    }
    double Loss(double omega) const { return RunningFriction() + config.transmission.viscous * std::abs(omega); }
    // The motor's running loss, W: drawn (and turned into heat) whenever the motor runs, also while
    // the transmission is disconnected or Regulation is Off.
    double RunningLoss(double powerAvailable) const { return config.motor.idleLoss * powerAvailable; }

    // The steady speed where available torque through `e` meets the losses, rad/s.
    double Attainable(double powerFactor, double powerAvailable, const Engagement& e,
                      double allowance = kNoSupplyCap) const {
        const double cap = SpeedCap(e);
        if (Available(0.0, powerFactor, powerAvailable, e, allowance).torque <= RunningFriction() * config.brake.breakaway) return 0.0;
        const auto surplus = [&](double w) { return Available(w, powerFactor, powerAvailable, e, allowance).torque - Loss(w); };
        if (surplus(cap) >= 0.0) return cap;
        double lo = 0.0, hi = cap;
        for (int i = 0; i < 40; ++i) {
            const double mid = 0.5 * (lo + hi);
            (surplus(mid) >= 0.0 ? lo : hi) = mid;
        }
        return lo;
    }

    // `supplyCap`: watts the energy reserve lets the motor draw this step (running loss and overload
    // loss included); kNoSupplyCap when the reserve covers the whole demand.
    void Step(const DriveCommand& command, Regulation regulation, double requestedRpm, MotorState& motor,
              TransmissionState& transmission, RotationState& rotation, double supplyCap, double dt);

private:
    // A gear as a full-torque engagement (for evaluation and the encoder range).
    Engagement Spec(const GearSpec& g, double efficiency = -1.0) const {
        Engagement e;
        e.transmits = true;
        e.ratio = std::max(1.0, g.ratio);
        e.efficiency = efficiency >= 0.0 ? efficiency : std::clamp(g.efficiency, 0.01, 1.0);
        e.torqueLimit = std::max(0.0, g.torqueLimit);
        e.rpmLimit = std::max(0.1, g.rpmLimit);
        e.torqueScale = 1.0;
        return e;
    }

    // How each candidate gear would serve the request from the current speed.
    std::vector<GearEvaluation> EvaluateGears(const TransmissionState& tx, Regulation regulation, double omega, double request,
                                              double powerFactor, double powerAvailable, double allowance,
                                              double inertia) const {
        std::vector<GearEvaluation> out;
        const auto& gb = config.gearbox;
        const double noLoad = RpmToRadians(config.motor.maxRpm);
        for (const int i : CandidateGears(tx, gb)) {
            const auto& spec = gb.gears[static_cast<std::size_t>(i)];
            GearEvaluation ev;
            ev.index = i;
            ev.health = tx.gears[static_cast<std::size_t>(i)].health;
            ev.bypass = PolicyBypasses(tx, gb, i);
            Engagement e = Spec(spec, EffectiveEfficiency(spec, ev.health, gb.wear));
            e.gear = i;
            ev.efficiency = e.efficiency;
            const double cap = SpeedCap(e);
            const double attainable = Attainable(powerFactor, powerAvailable, e, allowance);
            ev.shaftFraction = std::abs(omega) * e.ratio / std::max(1e-6, noLoad);
            ev.moving = std::abs(omega) > 0.05;
            ev.feasible = ev.shaftFraction <= 0.97 && std::abs(omega) <= cap * 1.02 + 1e-6;
            const double reachable = regulation == Regulation::Off ? cap : std::min(cap, attainable);
            ev.reach = request <= 1e-9 ? 1.0 : std::clamp(reachable / request, 0.0, 1.0);
            const double torque = Available(omega, powerFactor, powerAvailable, e, allowance).torque;
            ev.accel = std::max(0.0, torque - Loss(omega)) / std::max(1e-6, inertia);
            // Effort to hold the speed it would settle at: near 1 when the gear is saturated there.
            const double hold = std::clamp(std::max(std::abs(omega), std::min(request, attainable)), 0.0, cap);
            const double holdTorque = Available(hold, powerFactor, powerAvailable, e, allowance).torque;
            ev.effort = holdTorque > 1e-6 ? Loss(hold) / holdTorque : 10.0;
            out.push_back(ev);
        }
        return out;
    }

    RotatingAssembly assembly_;
    double unmetTime_ = 0.0;
    DriveTelemetry telemetry_;
};

inline void Drivetrain::Step(const DriveCommand& command, Regulation regulation, double requestedRpm, MotorState& motor,
                             TransmissionState& tx, RotationState& rotation, double supplyCap, double dt) {
    if (dt <= 0.0) return;
    const auto& m = config.motor;
    const auto& tr = config.transmission;
    const auto& gb = config.gearbox;
    assembly_ = RotatingAssembly::From(config.assembly);
    const double inertia = assembly_.inertia;
    SyncGears(tx, gb);
    const bool limitedSupply = !std::isinf(supplyCap);

    // 1. Available power follows the lever at a fixed rate: the full 30% -> 100% change takes rampTime.
    // The lever is a command floor, not delivered power: the energy supply can still starve the motor.
    motor.powerCommand = std::clamp(motor.powerCommand, m.minPower, m.maxPower);
    const double rampRate = (m.maxPower - m.minPower) / std::max(1e-3, m.rampTime);
    motor.powerAvailable += std::clamp(motor.powerCommand - motor.powerAvailable, -rampRate * dt, rampRate * dt);
    const bool overloadMode = regulation == Regulation::Overload;
    const double powerFactor = overloadMode ? m.overloadPowerFactor : 1.0;
    const double availablePower = motor.powerAvailable * m.ratedPower;
    // The running loss is served first; what is left of the supply bounds shaft power + copper loss.
    const double running = RunningLoss(motor.powerAvailable);
    const double runningDrawn = limitedSupply ? std::clamp(supplyCap, 0.0, running) : running;
    const double allowance = limitedSupply ? UsedAllowance(std::max(0.0, supplyCap - runningDrawn), availablePower, overloadMode)
                                           : kNoSupplyCap;

    // 2. The automatic transmission: finish, cancel or start a shift from each candidate's prospects.
    // Selection weighs response (reach, acceleration), energy (supply share, efficiency), load
    // (effort), temperature (motor and transmission) and condition (health).
    const double omega = rotation.angularVelocity;
    const double request = std::clamp(RpmToRadians(requestedRpm), 0.0, SpeedCap());
    const double leverBudget = powerFactor * availablePower + running;
    const double supplyShare = limitedSupply ? std::clamp(supplyCap / std::max(1.0, leverBudget), 0.0, 1.0) : 1.0;
    const double motorHeat = std::clamp((motor.temperature - m.warmTemp) / std::max(1.0, m.criticalTemp - m.warmTemp), 0.0, 1.0);
    const double gearHeat = std::clamp((tx.temperature - gb.thermal.hot) / std::max(1.0, gb.thermal.critical - gb.thermal.hot), 0.0, 1.0);
    const int shiftsBefore = tx.shifts;
    SuperviseTransmission(tx, gb, EvaluateGears(tx, regulation, omega, request, powerFactor, motor.powerAvailable, allowance, inertia),
                          supplyShare, std::max(motorHeat, gearHeat), dt);
    const Engagement engaged = EngagementOf(tx, gb);
    const bool shiftCompleted = tx.shifts > shiftsBefore;

    // 3. Travel speed. Off ignores the requested RPM: commanded motion gets everything the drive has.
    // Power Balance asks only for what is attainable; Overload keeps asking for the request. With no
    // gear transmitting, the command keeps its direction and speed, and simply gets no torque.
    // The effort relief of a shift limits torque, not the target: the speed to aim for is the one the
    // incoming gear attains fully engaged, so a shift never brakes the assembly.
    Engagement full = engaged;
    if (full.transmits) full.torqueScale = 1.0;
    const double cap = engaged.transmits ? SpeedCap(engaged) : SpeedCap();
    const double attainable = Attainable(powerFactor, motor.powerAvailable, full, allowance);
    const double requested = std::min(request, cap);
    // When nothing is attainable (the drive cannot even break away), Power Balance still tries.
    const double travel = regulation == Regulation::Off ? cap
                        : regulation == Regulation::PowerBalance && attainable > 0.0 ? std::min(requested, attainable)
                                                                                    : requested;

    // 4. Target velocity. Track brakes ahead of the target: the fastest speed from which the brake
    // (plus friction) can still stop at it, with a margin.
    const double brakeCapacity = tx.disconnected ? 0.0 : std::max(0.0, config.brake.torque);
    const double stopDecel = (brakeCapacity + RunningFriction()) / inertia;
    double target = 0.0;
    bool demand = false, onTarget = false;
    if (!tx.disconnected && command.kind == DriveCommand::Kind::Turn && command.direction != 0) {
        target = (command.direction > 0 ? 1.0 : -1.0) * travel;
        demand = travel > 0.0;
    } else if (!tx.disconnected && command.kind == DriveCommand::Kind::Track) {
        const double error = ShortestTurn(rotation.angle, command.targetAngle);
        constexpr double kTolerance = 0.2 * kTwoPi / 360.0;
        if (std::abs(error) < kTolerance && std::abs(omega) < 0.02) {
            onTarget = true;
        } else {
            const double speed = std::min({travel, std::sqrt(2.0 * 0.85 * stopDecel * std::abs(error)), std::abs(error) / dt});
            target = std::copysign(speed, error);
            demand = speed > 0.0;
        }
    }

    // 5. Torques at the assembly. `need` is what the drive must supply to reach the target this tick.
    // Disconnect releases the brake and isolates the drive. Only passive losses slow the assembly.
    const double loss = Loss(omega);
    const double moving = std::abs(omega) > 1e-9 ? (omega > 0.0 ? 1.0 : -1.0) : 0.0;
    const double need = inertia * (target - omega) / dt + moving * loss;
    const auto available = Available(omega, powerFactor, motor.powerAvailable, engaged, allowance);
    double drive = 0.0, brake = 0.0, next = omega;
    bool braking = false, saturated = false, stuck = false;
    if (tx.disconnected) {
        next = moving * std::max(0.0, std::abs(omega) - loss / inertia * dt);
    } else if (moving != 0.0 && need * moving < 0.0) {
        // Slowing faster than friction alone: the brake, never the motor.
        braking = true;
        brake = std::min(std::abs(need), brakeCapacity);
        next = omega - moving * (brake + loss) / inertia * dt;
        if (next * omega < 0.0) next = 0.0;
    } else {
        drive = std::clamp(need, -available.torque, available.torque);
        saturated = std::abs(need) > available.torque + 1e-6;
        if (moving == 0.0) {
            // Static friction must be overcome before the assembly moves at all.
            if (std::abs(drive) > RunningFriction() * config.brake.breakaway) {
                next = (drive - std::copysign(loss, drive)) / inertia * dt;
            } else {
                next = 0.0;
                stuck = demand;
                if (!demand) drive = 0.0;
            }
        } else {
            next = omega + (drive - moving * loss) / inertia * dt;
            if (next * omega < 0.0) next = 0.0;
        }
    }
    rotation.angularVelocity = next;
    rotation.angle = WrapAngle(rotation.angle + next * dt);

    // 6. Motor electrical, one path: draw = shaft power + copper loss + running loss + overload loss.
    // Heat is the lost part of that same draw (copper, running, overload), never charged again.
    const double reduction = engaged.transmits ? engaged.ratio * engaged.efficiency : 1.0;
    const double shaftTorque = engaged.transmits ? std::abs(drive) / std::max(1e-6, reduction) : 0.0;
    const double x = shaftTorque / std::max(1e-6, m.stallTorque);
    // At the speed the availability was computed for, so drawn power never exceeds the budget.
    const double shaftSpeed = engaged.transmits ? std::abs(omega) * engaged.ratio : 0.0;
    const double shaftPower = shaftTorque * shaftSpeed;
    const double copper = m.copperLoss * m.ratedPower * x * x;
    const double used = shaftPower + copper;
    const double excess = std::max(0.0, used - availablePower);
    const bool overloading = overloadMode && excess > 1.0;
    const double overloadLoss = overloading ? m.overloadHeatFactor * excess : 0.0;
    const double heat = copper + runningDrawn + overloadLoss;
    motor.temperature += (heat / std::max(1.0, m.heatCapacity) - m.cooling * (motor.temperature - m.ambient)) * dt;

    // 7. The transmission: its own losses (part of the shaft power) heat it; sustained effort above
    // the permitted level and demanding shifts wear the engaged gear.
    const double gearLoss = std::max(0.0, shaftPower - std::abs(drive) * std::abs(omega));
    const double effort = used / std::max(1.0, availablePower);
    const double torqueLimit = std::min(engaged.torqueLimit, tr.outputTorqueLimit);
    const double load = engaged.transmits ? std::abs(drive) / std::max(1e-6, torqueLimit) : 0.0;
    // A shift is as demanding as the load it engages under, plus any effort above the permitted level.
    if (shiftCompleted) tx.lastShiftLoad = load + std::max(0.0, effort - gb.autoShift.permittedEffort);
    AccountTransmission(tx, gb, engaged.gear, effort, load, gearLoss, dt);

    // 8. Operating state. Unable: an active command the drive is not making progress on, either
    // stuck against static friction, saturated short of a requested speed it cannot reach, or with
    // no gear transmitting. Speed changes slower than 0.05 rad/s² count as steady.
    const double change = (std::abs(next) - std::abs(omega)) / dt;
    constexpr double kSteady = 0.05;
    const bool shortOfTarget = std::abs(target) - std::abs(next) > 0.03 * std::abs(target);
    const bool noDrive = !engaged.transmits && demand;
    const bool unmet = stuck || noDrive || (regulation != Regulation::Off && saturated && demand && change <= kSteady && shortOfTarget);
    unmetTime_ = unmet ? unmetTime_ + dt : 0.0;
    Motion motion = Motion::Maintaining;
    if (tx.disconnected && std::abs(next) >= 1e-6) motion = Motion::Coasting;
    else if (unmetTime_ > 0.4) motion = Motion::Unable;
    else if (braking || change < -kSteady) motion = Motion::Braking;
    else if (std::abs(next) < 1e-6 && !demand) motion = Motion::Holding;
    else if (change > kSteady) motion = Motion::Accelerating;

    auto& t = telemetry_;
    t.requestedRpm = requestedRpm;
    t.actualRpm = RadiansToRpm(std::abs(next));
    t.attainableRpm = RadiansToRpm(attainable);
    t.travelRpm = RadiansToRpm(travel);
    t.powerCommand = motor.powerCommand;
    t.powerAvailable = motor.powerAvailable;
    t.availablePower = availablePower;
    t.usedPower = used;
    t.effort = effort;
    t.load = load;
    t.outputTorque = drive;
    t.brakeTorque = brake;
    t.motorHeat = heat;
    t.temperature = motor.temperature;
    t.thermal = motor.temperature >= m.criticalTemp ? ThermalLevel::Critical
              : motor.temperature >= m.hotTemp      ? ThermalLevel::Hot
              : motor.temperature >= m.warmTemp     ? ThermalLevel::Warm
                                               : ThermalLevel::Normal;
    t.motion = motion;
    t.limit = noDrive ? DriveLimit::NoDrive : saturated || stuck ? available.limit : DriveLimit::None;
    t.overloading = overloading;
    t.onTarget = onTarget;
    t.inertia = inertia;
    t.rotatingMass = assembly_.mass;
    t.baseMass = assembly_.baseMass;
    t.maxAcceleration = std::max(0.0, Available(0.0, powerFactor, motor.powerAvailable, engaged, allowance).torque - RunningFriction()) / inertia;
    t.maxDeceleration = stopDecel;
    t.motorDraw = used + runningDrawn + overloadLoss;
    t.supplyCap = supplyCap;
    // The reserve, not the lever, bounded the motor: it drew everything it was allowed.
    t.supplyLimited = limitedSupply && t.motorDraw >= supplyCap - std::max(1.0, 1e-3 * supplyCap);
    t.gear = engaged.gear;
    t.gearRatio = engaged.transmits ? engaged.ratio : 0.0;
    t.coupling = CouplingOf(tx);
    t.transmissionTemperature = tx.temperature;
    t.transmissionLoss = gearLoss;
}

} // namespace weapons_lab
