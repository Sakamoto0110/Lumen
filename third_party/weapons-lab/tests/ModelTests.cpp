// Focused model tests for Weapons-Lab's plain game code: energy reserve, firing transactions,
// automatic transmission, wear and maintenance, and the motor-regulation semantics they must keep.
// Configure with cmake -S tests -B <build> -DPIXIE_SDK_ROOT=<absolute SDK path>, then build and run CTest.

#include "../src/Cadence.hpp"
#include "../src/Coolant.hpp"
#include "../src/Drivetrain.hpp"
#include "../src/Energy.hpp"
#include "../src/EventLog.hpp"
#include "../src/Firing.hpp"
#include "../src/HudRegions.hpp"
#include "../src/Identity.hpp"
#include "../src/RadarModel.hpp"
#include "../src/Spawning.hpp"
#include "../src/Stabilizer.hpp"
#include "../src/Thermal.hpp"
#include "../src/Transmission.hpp"
#include "../src/TargetSelection.hpp"
#include "../src/TurretLayout.hpp"
#include "../src/WorkshopDraft.hpp"
#include <limits>

#include <cmath>
#include <cstdio>
#include <functional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace weapons_lab;

namespace {

int g_checks = 0, g_failures = 0, g_testFailures = 0;
std::string g_test;

// Prints the first three failures of a test; counts all of them.
#define CHECK(cond)                                                                                  \
    do {                                                                                             \
        ++g_checks;                                                                                  \
        if (!(cond)) {                                                                               \
            ++g_failures;                                                                            \
            if (++g_testFailures <= 3) std::printf("  FAIL line %d: %s\n", __LINE__, #cond);         \
        }                                                                                            \
    } while (0)

void Run(const char* name, const std::function<void()>& test) {
    g_test = name;
    g_testFailures = 0;
    test();
    if (g_testFailures > 3) std::printf("  ... %d failed checks in all\n", g_testFailures);
    std::printf("%s %s\n", g_testFailures == 0 ? "PASS" : "FAIL", name);
}


constexpr double kDt = 1.0 / 60.0;

// The most the assembly's speed may change in one step: the drive's or the brake's capability
// (the brake's with the viscous loss at the current speed, 30 N·m per rad/s by default).
double StepBound(const DriveTelemetry& t) {
    const double viscous = 30.0 * RpmToRadians(t.actualRpm) / std::max(1e-6, t.inertia);
    return std::max(t.maxAcceleration, t.maxDeceleration + viscous) * 1.05 * kDt + 1e-9;
}

// The reference turret: default drivetrain with the default two-cannon layout.
DrivetrainConfig ReferenceConfig() {
    DrivetrainConfig c;
    CannonGeometry left, right;
    left.mountSide = -0.22;
    right.mountSide = 0.22;
    c.assembly.cannons = {left, right};
    return c;
}

struct Rig {
    Drivetrain drive;
    MotorState motor;
    TransmissionState tx;
    RotationState rotation;
    Regulation regulation = Regulation::PowerBalance;
    double requestRpm = 60.0;

    explicit Rig(const DrivetrainConfig& c = ReferenceConfig()) {
        drive.config = c;
        motor.temperature = c.motor.ambient;
        ResetTransmission(tx, c.gearbox);
    }
    const DriveTelemetry& Step(const DriveCommand& cmd, double supplyCap = Drivetrain::kNoSupplyCap) {
        drive.Step(cmd, regulation, requestRpm, motor, tx, rotation, supplyCap, kDt);
        return drive.Telemetry();
    }
    const DriveTelemetry& Turn(int dir, double supplyCap = Drivetrain::kNoSupplyCap) {
        DriveCommand c;
        c.kind = DriveCommand::Kind::Turn;
        c.direction = dir;
        return Step(c, supplyCap);
    }
    const DriveTelemetry& Hold() { return Step(DriveCommand{}); }
    void Lever(double v) { drive.SetPowerLever(motor, v); }
    void Run(double seconds, int dir) { for (int i = 0; i < static_cast<int>(seconds / kDt); ++i) Turn(dir); }
};

// ---- Energy -------------------------------------------------------------------------------------

void EnergyDepletionRechargeRecovery() {
    EnergyReserve r;
    r.config.capacity = 100e3;
    r.config.initialStored = 100e3;
    r.config.rechargeTime = 50.0; // 2 kW
    r.Reset();
    CHECK(std::abs(r.config.RechargePower() - 2000.0) < 1e-9);
    // 5 kW of continuous demand: depletes in 100 kJ / 3 kW = 33.3 s, then gets 2/5 of its demand.
    double previous = r.Stored();
    bool reachedEmpty = false;
    double ledgerIn = 0.0, ledgerOut = 0.0;
    for (int i = 0; i < static_cast<int>(60.0 / kDt); ++i) {
        const double f = r.SupplyFraction(5000.0, kDt);
        r.Draw(f * 5000.0, f, kDt);
        ledgerIn += r.Telemetry().rechargeInput * kDt;
        ledgerOut += r.Telemetry().consumption * kDt;
        CHECK(r.Stored() >= 0.0);
        CHECK(r.Stored() <= previous + 1e-6); // monotonic depletion
        previous = r.Stored();
        if (r.Stored() <= 1e-6) reachedEmpty = true;
    }
    CHECK(reachedEmpty);
    CHECK(r.Telemetry().supplyLimited);
    CHECK(std::abs(r.Telemetry().supplyFraction - 0.4) < 1e-6);
    CHECK(std::abs(r.Telemetry().consumption - 2000.0) < 1e-3); // exactly the recharge input when empty
    CHECK(std::abs(100e3 + ledgerIn - ledgerOut - r.Stored()) < 1e-3); // no free or lost energy
    // Recovery: 1 kW demand, +1 kW net, smoothly.
    double last = r.Stored();
    for (int i = 0; i < static_cast<int>(10.0 / kDt); ++i) {
        const double f = r.SupplyFraction(1000.0, kDt);
        CHECK(f == 1.0);
        r.Draw(1000.0, f, kDt);
        CHECK(std::abs((r.Stored() - last) - 1000.0 * kDt) < 1e-6);
        last = r.Stored();
    }
    CHECK(std::abs(r.Telemetry().net - 1000.0) < 1e-6);
    CHECK(!r.Telemetry().supplyLimited);
    // Full: takes in only what is consumed, never above capacity.
    r.Reset();
    r.Draw(500.0, 1.0, kDt);
    CHECK(r.Stored() <= r.config.capacity + 1e-9);
    CHECK(std::abs(r.Telemetry().rechargeInput - 500.0) < 1e-6);
    CHECK(std::abs(r.Telemetry().net) < 1e-9);
}

void EnergySimultaneousDemandLedger() {
    // Motor (through a real drivetrain), radar, cooling, suspension and shots at once, from a small
    // reserve: the reserve never goes negative, every continuous consumer gets the same share, and
    // the ledger balances (no free operation).
    Rig rig;
    rig.Lever(1.0);
    rig.regulation = Regulation::Overload;
    EnergyReserve r;
    r.config.capacity = 200e3;
    r.config.initialStored = 200e3;
    r.config.rechargeTime = 100.0; // 2 kW
    r.Reset();
    const double radar = 400.0, cooling = 500.0, suspension = 600.0;
    double in = 0.0, out = 0.0, shots = 0.0;
    bool limited = false;
    int fired = 0, waited = 0;
    for (int i = 0; i < static_cast<int>(90.0 / kDt); ++i) {
        const int dir = (i / 240) % 2 ? -1 : 1;
        Rig probe = rig;
        const double motorDemand = probe.Turn(dir).motorDraw;
        const double demand = motorDemand + radar + cooling + suspension;
        const double f = r.SupplyFraction(demand, kDt);
        const auto& t = rig.Turn(dir, f < 1.0 ? f * motorDemand : Drivetrain::kNoSupplyCap);
        CHECK(t.motorDraw <= f * motorDemand + 1e-6);
        const double drawn = t.motorDraw + f * (radar + cooling + suspension);
        r.Draw(drawn, f, kDt);
        in += r.Telemetry().rechargeInput * kDt;
        out += drawn * kDt;
        if (f < 1.0) limited = true;
        // A 30 kJ shot every half second, all or nothing.
        if (i % 30 == 0) {
            if (r.Spend(30e3)) { shots += 30e3; ++fired; } else ++waited;
        }
        CHECK(r.Stored() >= -1e-9);
    }
    CHECK(limited);
    CHECK(fired > 0 && waited > 0);
    CHECK(std::abs(200e3 + in - out - shots - r.Stored()) < 1.0);
}

void DriveSupplyLossKeepsMotion() {
    Rig rig;
    rig.Lever(1.0);
    rig.Run(6.0, 1);
    const double angle = rig.rotation.angle, omega = rig.rotation.angularVelocity;
    CHECK(omega > 1.0);
    // Supply drops to nothing: no reset of angle or velocity; only friction slows it.
    const auto& t = rig.Turn(1, 0.0);
    CHECK(std::abs(rig.rotation.angularVelocity - omega) < 0.05);
    CHECK(std::abs(ShortestTurn(angle, rig.rotation.angle)) < omega * kDt * 1.5);
    CHECK(t.outputTorque < 1e-6);
    CHECK(t.supplyLimited);
    double v = rig.rotation.angularVelocity;
    for (int i = 0; i < 120; ++i) {
        const auto& s = rig.Turn(1, 0.0);
        CHECK(rig.rotation.angularVelocity <= v + 1e-9);
        CHECK(s.motorDraw <= 1e-9);
        v = rig.rotation.angularVelocity;
    }
    // Partial supply: limited by energy supply, torque reduced, not zero.
    const auto& p = rig.Turn(1, 1500.0);
    CHECK(p.limit == DriveLimit::Supply || p.supplyLimited);
    CHECK(p.motorDraw <= 1500.0 + 1e-6);
    // Smooth recovery: the velocity changes at most one step of maximum acceleration per step.
    double before = rig.rotation.angularVelocity;
    for (int i = 0; i < 240; ++i) {
        const auto& s = rig.Turn(1);
        CHECK(std::abs(rig.rotation.angularVelocity - before) <= StepBound(s));
        before = rig.rotation.angularVelocity;
    }
}

void HeatIsPartOfDraw() {
    Rig rig;
    rig.Lever(1.0);
    rig.regulation = Regulation::Overload;
    for (int i = 0; i < 600; ++i) {
        const auto& t = rig.Turn((i / 120) % 2 ? -1 : 1);
        CHECK(t.motorHeat <= t.motorDraw + 1e-6);
        CHECK(t.transmissionLoss <= t.usedPower + 1e-6);
    }
}

void ShotCostGrowsWithSpeed() {
    ShotEnergyModel m;
    CHECK(std::abs(m.Cost(700.0) - 30000.0) < 1e-6);
    CHECK(std::abs(m.Cost(1400.0) - 120000.0) < 1e-6);
    CHECK(m.Cost(900.0) > m.Cost(700.0));
    m.speedExponent = 1.0;
    CHECK(std::abs(m.Cost(1400.0) - 60000.0) < 1e-6);
}

// ---- Firing transactions ------------------------------------------------------------------------

void AmmunitionUsesOneSizeProxy() {
    ShotEnergyModel model;
    CHECK(model.Cost(700.0, 5.0) == model.referenceEnergy);
    CHECK(model.RecoilScale(700.0, 5.0) == 1.0);
    CHECK(model.Cost(1400.0, 10.0) == 16.0 * model.referenceEnergy);
    CHECK(model.RecoilScale(1400.0, 10.0) == 8.0);
    CHECK(ShotHeat(0.4, 1400.0, 10.0) == 8.0 * ShotHeat(0.4, 700.0, 5.0));
    model.referenceRadius = 10.0;
    model.recoilSpeedExponent = 0.5;
    CHECK(model.Cost(700.0, 10.0) == model.referenceEnergy);
    CHECK(model.RecoilScale(2800.0, 10.0) == 2.0);
    CHECK(model.referenceSpeed == 700.0);
}

void PoweredCadenceAndJam() {
    CannonConfig config;
    config.shotHeat = config.suspensionPower = 0.0;
    CHECK(config.reloadTime == 0.6 && config.recoilRecovery == 0.9 && config.recoilEnergy == kDefaultRecoilEnergy);
    CHECK(std::abs(config.NominalCycleTime() - (0.6 + 0.35 / 0.9)) < 1e-12);

    // The cycle is sequential: RETURNING, then IN POSITION / RELOADING, then LOADED. Reload never
    // progresses while the barrel is still returning.
    CannonState state;
    state.Fire(config);
    CHECK(state.Phase(config) == BarrelPhase::Returning && !state.Ready());
    double t = 0.0, returnedAt = -1.0, loadedAt = -1.0;
    while (state.Cycling() && t < 5.0) {
        const double reloadBefore = state.reload;
        const bool returning = state.Phase(config) == BarrelPhase::Returning;
        state.Step(config, kDt, 1.0, state.PlanCycle(config, kDt, 1.0, 1.0));
        t += kDt;
        if (returning && state.recoil > 1e-6) CHECK(state.reload == reloadBefore);
        if (returnedAt < 0.0 && state.recoil <= 1e-6) returnedAt = t;
        if (loadedAt < 0.0 && !state.Cycling()) loadedAt = t;
    }
    CHECK(state.Phase(config) == BarrelPhase::Loaded && state.Ready());
    CHECK(std::abs(returnedAt - config.NominalReturnTime()) < kDt + 1e-9);
    CHECK(std::abs(loadedAt - config.NominalCycleTime()) < kDt + 1e-9);
    // Back in position but without supply: IN POSITION, the reload waits.
    CannonState waiting;
    waiting.Fire(config);
    waiting.recoil = 0.0;
    CHECK(waiting.Phase(config) == BarrelPhase::InPosition);
    waiting.Step(config, 0.1, 0.0, waiting.PlanCycle(config, 0.1, 1.0, 1.0));
    CHECK(waiting.Phase(config) == BarrelPhase::InPosition);
    waiting.Step(config, 0.1, 1.0, waiting.PlanCycle(config, 0.1, 1.0, 1.0));
    CHECK(waiting.Phase(config) == BarrelPhase::Reloading);

    // Energy per action grows as f^k: faster costs more, slower costs less; k = 2 by default.
    const auto cycleEnergy = [&](double reloadSpeed, double returnSpeed) {
        CannonState s;
        s.Fire(config);
        double energy = 0.0;
        int steps = 0;
        while (s.Cycling() && ++steps < 5000) {
            const auto planned = s.PlanCycle(config, kDt, reloadSpeed, returnSpeed);
            energy += planned.power * kDt;
            s.Step(config, kDt, 1.0, planned);
        }
        CHECK(!s.Cycling());
        return energy;
    };
    const double nominal = cycleEnergy(1.0, 1.0);
    CHECK(std::abs(nominal - config.CycleEnergy(config.recoilDistance, 1.0, 1.0)) < 1e-6 * nominal);
    CHECK(std::abs(nominal - 0.5 * config.recoveryPower * config.NominalCycleTime()) < 1e-6 * nominal);
    CHECK(std::abs(cycleEnergy(2.0, 2.0) - 4.0 * nominal) < 1e-6 * nominal);
    CHECK(std::abs(cycleEnergy(0.5, 0.5) - 0.25 * nominal) < 1e-6 * nominal);
    CHECK(cycleEnergy(2.0, 1.0) > nominal && cycleEnergy(2.0, 1.0) < cycleEnergy(2.0, 2.0)); // each actuator on its own
    auto cubic = config;
    cubic.cycleEnergyExponent = 3.0;
    CHECK(std::abs(cubic.CycleEnergy(cubic.recoilDistance, 2.0, 2.0) - 8.0 * nominal) < 1e-6 * nominal);

    // The governor: nominal cycle / the interval one barrel has, clamped; Alt shares the interval.
    CadenceController cadence;
    const double cycle = config.NominalCycleTime();
    cadence.SetRequest(60.0 / cycle);                       // All: one event per nominal cycle
    CHECK(std::abs(cadence.Governed(config, 1) - 1.0) < 1e-9);
    cadence.SetRequest(120.0 / cycle);                      // twice as often: twice as fast
    CHECK(std::abs(cadence.Governed(config, 1) - 2.0) < 1e-9);
    CHECK(std::abs(cadence.Governed(config, 2) - 1.0) < 1e-9); // Alt with two barrels: each fires half as often
    cadence.SetRequest(600.0);
    CHECK(cadence.Governed(config, 1) == kMaxCycleSpeed);
    cadence.SetRequest(5.0);
    CHECK(cadence.Governed(config, 1) == kMinCycleSpeed);
    cadence.SetRequest(0.0);
    CHECK(cadence.Governed(config, 1) == 1.0);
    // RELOAD / RECOVERY: AUTO follows the governor; the wheel sets CUSTOM from the value in use;
    // the other dial stays AUTO; a click returns it to AUTO. The request never changes.
    cadence.SetRequest(120.0 / cycle);
    CHECK(cadence.ReloadSpeed(config, 1) == cadence.Governed(config, 1));
    cadence.reload.Adjust(cadence.Governed(config, 1), -4.0);
    CHECK(!cadence.reload.automatic && std::abs(cadence.ReloadSpeed(config, 1) - 1.8) < 1e-9);
    CHECK(cadence.recovery.automatic && std::abs(cadence.RecoverySpeed(config, 1) - 2.0) < 1e-9);
    CHECK(std::abs(cadence.requested - 120.0 / cycle) < 1e-9);
    cadence.reload.automatic = true;
    CHECK(std::abs(cadence.ReloadSpeed(config, 1) - 2.0) < 1e-9);
    CHECK(CadenceController::SalvoInterval(1.2, 2.0) == 0.6 && CadenceController::SalvoInterval(1.2, 0.5) == 1.2);

    // Wear: +w per shot, decaying at 1.2 x w x the nominal per-barrel rate. At the nominal rate a
    // barrel's wear stays bounded; at twice that rate it climbs; idle, it returns to zero.
    const auto wearAt = [&](double shotsPerSecond, double seconds) {
        CannonState s;
        const double interval = 1.0 / shotsPerSecond;
        double next = 0.0;
        for (double time = 0.0; time < seconds; time += kDt) {
            if (time >= next) { s.Fire(config); next += interval; }
            s.Step(config, kDt);
            s.recoil = s.reload = 0.0; // the cycle is not under test here
        }
        return s.wear;
    };
    const double sustained = wearAt(config.NominalBarrelRate(), 60.0);
    CHECK(sustained <= config.wearPerShot + 1e-9);
    CHECK(wearAt(2.0 * config.NominalBarrelRate(), 60.0) > 0.3);
    CHECK(std::abs(config.SustainableBarrelRate() - 1.2 * config.NominalBarrelRate()) < 1e-12);
    CannonState idle;
    idle.Fire(config);
    idle.Step(config, 10.0);
    CHECK(idle.wear == 0.0);
    CHECK(WearJamChance(1.0) == 0.0); // the hook: no wear jams in this version

    // An injected jam stays with its barrel; the others keep firing.
    for (int count : {2, 3}) {
        std::vector<CannonState> states(static_cast<std::size_t>(count));
        auto& failing = states[0];
        failing.jammed = true; // as TurretController::InjectJam does
        CHECK(!failing.Ready());
        failing.Step(config, 10.0);
        CHECK(failing.jammed);
        std::vector<bool> ready;
        for (const auto& s : states) ready.push_back(s.Ready());
        SalvoSelector salvo;
        const auto all = salvo.Plan(SalvoMode::All, config, ready);
        CHECK(all.fire.size() == static_cast<std::size_t>(count - 1) && all.fire.front() == 1);
        CHECK(salvo.Plan(SalvoMode::Alt, config, ready).fire == std::vector<int>{1});
        failing.Reset(config);
        CHECK(failing.Ready() && failing.wear == 0.0);
    }

    // Sustain lamps: each one lights only past its own limit.
    SustainInputs in;
    in.cannon = CannonConfig{};
    in.barrels = 3;
    in.all = false;
    in.shotEnergy = 30000.0;
    in.cycleEnergy = in.cannon.CycleEnergy(0.25, 1.0, 1.0);
    in.rechargePower = 30000.0;
    in.continuousPower = 2000.0;
    in.baseHeatPerShot = 28000.0 * 0.55;
    in.bodyHeatPerShot = 28000.0 * 0.30;
    in.absorberHeatPerShot = 28000.0 * 0.15;
    in.branchFlowShare = 1.0;
    in.rejectionConductance = 2200.0;
    in.eventsPerMinute = 30.0;
    auto lamps = EvaluateSustain(in);
    CHECK(!lamps.energy && !lamps.wear && !lamps.heat && !lamps.cooling);
    in.eventsPerMinute = 600.0;
    lamps = EvaluateSustain(in);
    CHECK(lamps.energy && lamps.wear && lamps.heat && lamps.cooling && lamps.Any());
    // The caution line's numbers: each lamp is exactly "needed > available".
    CHECK(lamps.powerNeeded > lamps.powerInput && lamps.powerInput == in.rechargePower);
    CHECK(lamps.heatIn > lamps.heatShed && lamps.loopLoad > lamps.loopCapacity);
    CHECK(lamps.barrelRate > lamps.sustainableRate && lamps.sustainableRate == in.cannon.SustainableBarrelRate());
    in.eventsPerMinute = 60.0 * 3.0 * 1.1 * in.cannon.NominalBarrelRate(); // Alt: 1.1x nominal per barrel
    CHECK(!EvaluateSustain(in).wear);
    in.eventsPerMinute = 60.0 * 3.0 * 1.3 * in.cannon.NominalBarrelRate(); // 1.3x: above 1.2x
    CHECK(EvaluateSustain(in).wear);
    in.eventsPerMinute = 30.0;
    in.rechargePower = 1000.0;
    CHECK(EvaluateSustain(in).energy);
    in.rechargePower = 30000.0;
    in.rejectionConductance = 1.0;
    lamps = EvaluateSustain(in);
    CHECK(lamps.cooling && !lamps.energy);

    CHECK(cadence.RequestReady());
    cadence.RecordEvent();
    CHECK(cadence.achieved == 12.0 && !cadence.RequestReady());
    cadence.SetRequest(60.0);
    cadence.Step(1.0, 210.0, 120.0, 200.0);
    CHECK(cadence.RequestReady() && cadence.absorberLocked);
    cadence.Step(1.0, 140.0, 120.0, 200.0);
    CHECK(cadence.absorberLocked);
    cadence.Step(3.0, 119.0, 120.0, 200.0);
    CHECK(cadence.achieved == 0.0 && !cadence.absorberLocked);
    cadence.SetRequest(0.0);
    CHECK(!cadence.RequestReady());
}

void DampingUsesOneShotHeatBudget() {
    StabilizerState state;
    StabilizerConfig config;
    const auto nominal = ShotHeatShares{}.Normalised();
    constexpr double heat = 28000.0;
    const auto eventHeat = [&](double load, bool contact) {
        AbsorbRecoil(state, config, load);
        auto shares = nominal.WithDamping(state.lastDampingWork / (nominal.absorber * heat));
        if (contact) shares = shares.AtRecoilLine(config.lineHeatRedirect);
        CHECK(std::abs(heat * (shares.base + shares.body + shares.absorber) - heat) < 1e-8);
        return heat * shares.absorber;
    };
    CHECK(std::abs(eventHeat(2100.0, false) - 2100.0) < 1e-8);
    CHECK(std::abs(eventHeat(4200.0, true) - 3150.0) < 1e-8);
    CHECK(std::abs(eventHeat(100000.0, false) - 4200.0) < 1e-8);
    CHECK(eventHeat(100000.0, false) == 0.0);
}

void ClosedCircuitSharesFlowAndConservesHeat() {
    CoolantConfig config;
    CoolantCircuit circuit;
    circuit.Reset(config, 25.0);
    std::array temperatures{100.0, 150.0, 75.0};
    const std::array branches{
        CoolantBranch{&temperatures[0], 1000.0, 400.0, 20.0, 100.0, 100.0, false},
        CoolantBranch{&temperatures[1], 2000.0, 400.0, 20.0, 200.0, 100.0, true},
        CoolantBranch{&temperatures[2], 3000.0, 400.0, 20.0, 300.0, 100.0, false}
    };
    const auto automatic = circuit.Plan(config, branches, 25.0);
    const auto manual = circuit.Plan(config, branches, 25.0, 2);
    CHECK(automatic.totalFlow == config.maxFlow && automatic.flow[1] > automatic.flow[0]);
    CHECK(manual.flow[2] == branches[2].maxFlow && manual.flow[1] < automatic.flow[1]);
    CHECK(circuit.Plan(config, branches, 25.0).flow == automatic.flow);
    const auto heat = [&] {
        double sum = (circuit.temperature - 25.0) * circuit.inventory * config.specificCapacity;
        for (std::size_t i = 0; i < branches.size(); ++i) sum += (temperatures[i] - 25.0) * branches[i].capacity;
        return sum;
    };
    const double before = heat();
    circuit.Step(config, branches, manual, 25.0, 0.0, 1.0);
    CHECK(heat() == before && circuit.pumpDraw == 0.0 && circuit.totalFlow == 0.0);
    circuit.Step(config, branches, manual, 25.0, 0.5, 1.0);
    CHECK(circuit.inventory == config.inventory && circuit.totalFlow == 0.5 * config.maxFlow);
    CHECK(circuit.pumpDraw == 0.5 * manual.pumpDemand && circuit.equipmentDraw == 0.5 * manual.equipmentDemand);
    CHECK(circuit.temperature > 25.0 && circuit.heatPickedUp > circuit.heatRejected && circuit.heatRejected > 0.0);
    CHECK(std::abs(heat() + circuit.heatRejected - before) < 1e-8);
    temperatures = {25.0, 25.0, 25.0};
    const double hotReturn = circuit.temperature;
    const auto radiatorOnly = circuit.Plan(config, branches, 25.0);
    circuit.Step(config, branches, radiatorOnly, 25.0, 1.0, 1.0);
    CHECK(circuit.heatPickedUp == 0.0 && circuit.temperature < hotReturn && circuit.temperature > 25.0);
    CHECK(circuit.inventory == config.inventory);
}

void ThermalMaterialAndGeometryAreIndependent() {
    const ThermalMaterial reference;
    const ThermalMaterial higherCapacity{1.5};
    CHECK(reference.Capacity(8000.0, 1.0) == 8000.0);
    CHECK(reference.Capacity(8000.0, 2.0) == 16000.0);
    CHECK(higherCapacity.Capacity(8000.0, 1.0) == 12000.0);
    CHECK(higherCapacity.Capacity(8000.0, 2.0) == 24000.0);
    CHECK(higherCapacity.Capacity(8000.0, 0.0) == 1.0);
}

void RadarReachUsesDeliveredPower() {
    constexpr double baseline = 1750.0;
    CHECK(RadarDetectionRange(baseline, 400.0, 400.0, true) == RadarDisplayRange(baseline, 8));
    CHECK(RadarDetectionRange(baseline, 200.0, 400.0, true) == 4500.0 * baseline);
    CHECK(RadarDetectionRange(baseline, 800.0, 400.0, true) == 9000.0 * baseline);
    CHECK(RadarDetectionRange(baseline, 400.0, 400.0, false) == 0.0);
    CHECK(RadarDetectionRange(baseline, 0.0, 400.0, true) == 0.0);
    CHECK(RadarDisplayRange(baseline, 0) == baseline);
}

void RejectedShotAtomicity() {
    CannonConfig cfg;
    std::vector<CannonState> cannons(2);
    for (auto& c : cannons) c.Reset(cfg);
    const std::vector<bool> ready{true, true};
    const std::array recoilCosts{1000.0, 2000.0};
    EnergyReserve r;
    r.config.capacity = 100e3;
    r.config.initialStored = 62e3; // enough for two propulsion costs, short of the full salvo
    r.config.rechargeTime = 1e6;
    r.Reset();
    SalvoSelector salvo;
    auto d = DecideFiring(salvo, SalvoMode::All, cfg, ready, 30e3, r, 0, 400, recoilCosts);
    CHECK(d.outcome == FireOutcome::WaitingEnergy && d.cost == 63e3);
    CHECK(d.plan.fire.size() == 2);
    CHECK(!CommitFiring(d, salvo, r));
    CHECK(r.Stored() == 62e3);
    CHECK(salvo.Cooldown() == 0.0 && salvo.NextAlt() == 0);
    for (const auto& c : cannons)
        CHECK(c.shots == 0 && c.recoil == 0.0 && c.reload == 0.0 && c.baseTemp == cfg.ambient && c.recoilEnergySpent == 0.0);
    // Alt: only the next cannon's cost counts, so it fires.
    d = DecideFiring(salvo, SalvoMode::Alt, cfg, ready, 30e3, r, 0, 400, recoilCosts);
    CHECK(d.outcome == FireOutcome::Fired && d.plan.fire.size() == 1 && d.plan.fire[0] == 0);
    CHECK(CommitFiring(d, salvo, r));
    cfg.recoilEnergy = recoilCosts[0];
    cannons[0].Fire(cfg);
    CHECK(r.Stored() == 31e3 && cannons[0].recoilEnergySpent == recoilCosts[0]);
    CHECK(salvo.NextAlt() == 1 && salvo.Cooldown() > 0.0);
    // Alt again after the cadence, now unaffordable: the selector does not advance.
    salvo.Step(10.0);
    const std::vector<bool> ready2{false, true};
    d = DecideFiring(salvo, SalvoMode::Alt, cfg, ready2, 30e3, r, 0, 400, recoilCosts);
    CHECK(d.outcome == FireOutcome::WaitingEnergy && d.cost == 32e3);
    CHECK(!CommitFiring(d, salvo, r));
    CHECK(salvo.NextAlt() == 1 && salvo.Cooldown() == 0.0 && r.Stored() == 31e3);
    CHECK(cannons[1].shots == 0 && cannons[1].recoilEnergySpent == 0.0);
    // Projectile slots: every slot of the event reserved first, in both modes.
    r.config.initialStored = 100e3;
    r.Reset();
    d = DecideFiring(salvo, SalvoMode::All, cfg, ready, 30e3, r, 399, 400, recoilCosts);
    CHECK(d.outcome == FireOutcome::WaitingSlots);
    CHECK(!CommitFiring(d, salvo, r) && r.Stored() == 100e3 && salvo.Cooldown() == 0.0);
    d = DecideFiring(salvo, SalvoMode::Alt, cfg, ready, 30e3, r, 400, 400, recoilCosts);
    CHECK(d.outcome == FireOutcome::WaitingSlots);
    CHECK(!CommitFiring(d, salvo, r) && r.Stored() == 100e3 && salvo.NextAlt() == 1);
    d = DecideFiring(salvo, SalvoMode::All, cfg, ready, 30e3, r, 398, 400, recoilCosts);
    CHECK(d.outcome == FireOutcome::Fired);
    // Cadence and readiness still decide first: nothing planned, nothing waits.
    CHECK(CommitFiring(d, salvo, r));
    d = DecideFiring(salvo, SalvoMode::All, cfg, ready, 30e3, r, 0, 400, recoilCosts);
    CHECK(d.outcome == FireOutcome::Nothing && d.plan.fire.empty());
}

// ---- Automatic transmission ---------------------------------------------------------------------

void AutomaticShiftingWithoutHunting() {
    Rig rig;
    rig.Lever(1.0);
    std::vector<std::pair<double, int>> engagements; // time, gear
    int lastActive = rig.tx.active;
    double t = 0.0;
    const auto step = [&](int dir) {
        rig.Turn(dir);
        t += kDt;
        if (rig.tx.active != lastActive && rig.tx.active >= 0) engagements.push_back({t, rig.tx.active});
        lastActive = rig.tx.active;
    };
    const double requests[] = {15.0, 60.0, 35.0, 60.0, 25.0};
    for (const double rq : requests) {
        rig.requestRpm = rq;
        for (int i = 0; i < static_cast<int>(8.0 / kDt); ++i) step(1);
    }
    for (int i = 0; i < static_cast<int>(4.0 / kDt); ++i) {
        rig.Hold();
        t += kDt;
        if (rig.tx.active != lastActive && rig.tx.active >= 0) engagements.push_back({t, rig.tx.active});
        lastActive = rig.tx.active;
    }
    for (int i = 0; i < static_cast<int>(8.0 / kDt); ++i) step(-1);
    CHECK(!engagements.empty());
    // Voluntary shifts respect the dwell: no two engagements closer than minDwell + shiftDelay.
    const auto& a = rig.drive.config.gearbox.autoShift;
    for (std::size_t i = 1; i < engagements.size(); ++i) {
        const double gap = engagements[i].first - engagements[i - 1].first;
        if (gap < a.minDwell) std::printf("  engagement G%d at %.2f s, %.2f s after G%d\n", engagements[i].second + 1,
                                          engagements[i].first, gap, engagements[i - 1].second + 1);
        CHECK(gap >= a.minDwell);
    }
    // No hunting: no A -> B -> A within 3 s.
    for (std::size_t i = 2; i < engagements.size(); ++i) {
        const bool back = engagements[i].second == engagements[i - 2].second;
        CHECK(!(back && engagements[i].first - engagements[i - 2].first < 3.0));
    }
    // A handful of shifts for five request changes and a reversal, not dozens.
    CHECK(engagements.size() <= 14);
    std::printf("  shifts: %zu engagements\n", engagements.size());
}

void ShiftPreservesMotion() {
    Rig rig;
    rig.Lever(1.0);
    rig.requestRpm = 15.0;
    rig.Run(8.0, 1);
    rig.requestRpm = 60.0;
    bool sawShift = false;
    double previous = rig.rotation.angularVelocity;
    for (int i = 0; i < static_cast<int>(10.0 / kDt); ++i) {
        const double angleBefore = rig.rotation.angle, omegaBefore = rig.rotation.angularVelocity;
        const auto& s = rig.Turn(1);
        if (rig.tx.pending >= 0) {
            sawShift = true;
            // Shifting: velocity continuous, the angle advances by the step's motion only.
            CHECK(std::abs(rig.rotation.angularVelocity - omegaBefore) <= StepBound(s));
            CHECK(std::abs(ShortestTurn(angleBefore, rig.rotation.angle)) <= std::abs(rig.rotation.angularVelocity) * kDt + 1e-9);
            CHECK(rig.drive.Telemetry().coupling == Coupling::Shifting);
        }
        previous = rig.rotation.angularVelocity;
    }
    (void)previous;
    CHECK(sawShift);
}

void DegradedDisabledInoperativeGears() {
    // Preservation bypasses a Degraded gear while an alternative exists.
    for (int target = 0; target < 4; ++target) {
        Rig rig;
        rig.Lever(1.0);
        InjectGearHealth(rig.tx, target, 0.5); // Degraded
        std::set<int> used;
        for (int i = 0; i < static_cast<int>(20.0 / kDt); ++i) {
            rig.requestRpm = i < 600 ? 20.0 : 60.0;
            rig.Turn(1);
            if (rig.tx.active >= 0) used.insert(rig.tx.active);
            if (rig.tx.pending >= 0) used.insert(rig.tx.pending);
        }
        CHECK(used.count(target) == 0);
    }
    // Economy uses a lightly Degraded gear but bypasses one below the avoidance threshold.
    {
        auto c = ReferenceConfig();
        c.gearbox.autoShift.policy = ShiftPolicy::Economy;
        Rig rig(c);
        rig.Lever(1.0);
        InjectGearHealth(rig.tx, 3, 0.3); // below degradationAvoidance 0.45
        std::set<int> used;
        for (int i = 0; i < static_cast<int>(20.0 / kDt); ++i) {
            rig.Turn(1);
            if (rig.tx.active >= 0) used.insert(rig.tx.active);
        }
        CHECK(used.count(3) == 0);
    }
    // Disabled and Inoperative gears are never engaged.
    {
        Rig rig;
        rig.Lever(1.0);
        SetGearEnabled(rig.tx, 1, false);
        InjectGearHealth(rig.tx, 2, 0.1); // Inoperative
        std::set<int> used;
        for (int i = 0; i < static_cast<int>(25.0 / kDt); ++i) {
            rig.requestRpm = i < 700 ? 20.0 : 60.0;
            rig.Turn(1);
            if (rig.tx.active >= 0) used.insert(rig.tx.active);
            if (rig.tx.pending >= 0) used.insert(rig.tx.pending);
        }
        CHECK(used.count(1) == 0 && used.count(2) == 0);
        CHECK(!used.empty());
        // A Degraded gear has lower efficiency than its baseline.
        const auto& gb = rig.drive.config.gearbox;
        CHECK(EffectiveEfficiency(gb.gears[0], 0.3, gb.wear) < gb.gears[0].efficiency);
        CHECK(ConditionOf(gb.wear, 0.3) == GearCondition::Degraded);
        CHECK(ConditionOf(gb.wear, 0.1) == GearCondition::Inoperative);
    }
}

void DegradedGearKeptOnlyWithoutAlternative() {
    // At 60 RPM with G3 disabled, only G4 keeps the motor in range. Degrading G4 under Preservation
    // keeps it (stating why) instead of overspeeding the motor in G1 or G2; once the assembly slows
    // into another gear's range, the controller leaves the degraded gear.
    Rig rig;
    rig.Lever(1.0);
    rig.Run(6.0, 1);
    SetGearEnabled(rig.tx, 2, false);
    rig.Run(4.0, 1);
    CHECK(rig.tx.active == 3);
    InjectGearHealth(rig.tx, 3, 0.4);
    rig.Run(3.0, 1);
    CHECK(rig.tx.active == 3 && rig.tx.pending < 0);
    CHECK(std::string(rig.tx.waiting) == "DEGRADED GEAR KEPT: NO ALTERNATIVE IN RANGE");
    rig.requestRpm = 30.0;
    bool left = false;
    for (int i = 0; i < static_cast<int>(10.0 / kDt) && !left; ++i) {
        rig.Turn(1);
        left = rig.tx.active >= 0 && rig.tx.active != 3;
    }
    CHECK(left);
    rig.Run(10.0, 1);
    CHECK(rig.tx.active != 3 && rig.tx.pending != 3);
}

void DisableActiveOrPendingDuringShift() {
    Rig rig;
    rig.Lever(1.0);
    rig.Run(3.0, 1);
    // Disabling the active gear forces a shift at once (no dwell).
    const int active = rig.tx.active;
    CHECK(active >= 0);
    rig.tx.dwell = 0.0;
    SetGearEnabled(rig.tx, active, false);
    const double omega = rig.rotation.angularVelocity, angle = rig.rotation.angle;
    const auto& forced = rig.Turn(1);
    CHECK(rig.tx.pending >= 0 && rig.tx.pending != active);
    CHECK(std::abs(rig.rotation.angularVelocity - omega) <= StepBound(forced));
    CHECK(std::abs(ShortestTurn(angle, rig.rotation.angle)) <= std::abs(rig.rotation.angularVelocity) * kDt + 1e-9);
    // Disabling the pending gear mid-shift cancels it and chooses again among the rest.
    const int pending = rig.tx.pending;
    SetGearEnabled(rig.tx, pending, false);
    rig.Turn(1);
    CHECK(rig.tx.pending != pending);
    CHECK(rig.tx.active != pending);
    for (int i = 0; i < 120; ++i) {
        rig.Turn(1);
        CHECK(rig.tx.active != active && rig.tx.active != pending);
        CHECK(rig.tx.pending != active && rig.tx.pending != pending);
    }
    CHECK(rig.tx.active >= 0);
    // Failing (Inoperative) the pending gear mid-shift cancels it the same way.
    Rig other;
    other.Lever(1.0);
    other.Run(3.0, 1);
    other.tx.dwell = 0.0;
    SetGearEnabled(other.tx, other.tx.active, false);
    other.Turn(1);
    const int failing = other.tx.pending;
    CHECK(failing >= 0);
    InjectGearHealth(other.tx, failing, 0.05);
    other.Turn(1);
    CHECK(other.tx.pending != failing && other.tx.active != failing);
}

void NoUsableGear() {
    Rig rig;
    rig.Lever(1.0);
    rig.Run(5.0, 1);
    const double omega = rig.rotation.angularVelocity;
    for (int i = 0; i < 4; ++i) SetGearEnabled(rig.tx, i, false);
    DriveTelemetry t;
    for (int i = 0; i < 60; ++i) t = rig.Turn(1);
    CHECK(t.coupling == Coupling::NoUsableGear);
    CHECK(std::string(rig.tx.waiting) == "NO USABLE GEAR");
    CHECK(t.outputTorque == 0.0);
    CHECK(t.limit == DriveLimit::NoDrive);
    CHECK(t.motion == Motion::Unable);
    // No torque: the assembly only coasts down (friction), keeping its direction.
    CHECK(rig.rotation.angularVelocity > 0.0 && rig.rotation.angularVelocity < omega);
    // The motor keeps running.
    CHECK(t.motorDraw > 0.0 && t.powerAvailable > 0.9);
    // Re-enabling recovers through the normal engagement.
    for (int i = 0; i < 4; ++i) SetGearEnabled(rig.tx, i, true);
    rig.Turn(1);
    CHECK(rig.tx.pending >= 0);
    rig.Run(2.0, 1);
    CHECK(rig.drive.Telemetry().coupling == Coupling::Coupled);
}

// ---- Wear, jam and maintenance ------------------------------------------------------------------

void WearHasPrecursorsAndNoRandomFailure() {
    // Brief normal operation (Power Balance): no stress, no meaningful wear.
    {
        Rig rig;
        rig.Lever(1.0);
        for (int i = 0; i < static_cast<int>(60.0 / kDt); ++i) {
            rig.requestRpm = (i / 600) % 2 ? 60.0 : 25.0;
            rig.Turn((i / 900) % 2 ? -1 : 1);
            CHECK(rig.tx.stress == 0.0);
        }
        for (const auto& g : rig.tx.gears) CHECK(g.health > 0.9);
        CHECK(!rig.tx.jammed);
    }
    // Sustained Overload reversals: stress shows first, health falls steadily, Degraded comes
    // before Inoperative; identical runs give identical results (deterministic).
    const auto run = [](std::vector<double>& minHealth, bool& sawStress, bool& degradedFirst, bool& jammed) {
        auto c = ReferenceConfig();
        c.gearbox.autoShift.policy = ShiftPolicy::Responsiveness;
        Rig rig(c);
        rig.Lever(1.0);
        rig.regulation = Regulation::Overload;
        sawStress = false;
        degradedFirst = true;
        bool sawDegraded = false;
        for (int i = 0; i < static_cast<int>(400.0 / kDt) && !rig.tx.jammed; ++i) {
            rig.Turn((i / 180) % 2 ? -1 : 1);
            if (rig.tx.stress > 0.0) sawStress = true;
            for (const auto& g : rig.tx.gears) {
                const auto cond = ConditionOf(c.gearbox.wear, g.health);
                if (cond == GearCondition::Degraded) sawDegraded = true;
                if (cond == GearCondition::Inoperative && !sawDegraded) degradedFirst = false;
            }
        }
        jammed = rig.tx.jammed;
        minHealth.clear();
        for (const auto& g : rig.tx.gears) minHealth.push_back(g.health);
    };
    std::vector<double> a, b;
    bool stressA, degA, jamA, stressB, degB, jamB;
    run(a, stressA, degA, jamA);
    run(b, stressB, degB, jamB);
    CHECK(stressA);
    CHECK(degA);
    CHECK(a == b && jamA == jamB);
    double lowest = 1.0;
    for (double h : a) lowest = std::min(lowest, h);
    CHECK(lowest < 0.6); // sustained abuse does wear the transmission
    std::printf("  sustained overload: lowest health %.3f, jammed %d\n", lowest, jamA ? 1 : 0);
}

void JamMaintenanceAndReconnect() {
    Rig rig;
    rig.Lever(1.0);
    rig.Run(5.0, 1);
    InjectGearHealth(rig.tx, 0, 0.5); // another gear keeps its wear through the repair
    const int jammedGear = rig.tx.active;
    InjectJam(rig.tx, jammedGear);
    const auto& gb = rig.drive.config.gearbox;
    // 1. The jam shows; the whole transmission is blocked; no gear selection bypasses it.
    auto t = rig.Turn(1);
    CHECK(t.coupling == Coupling::Jammed);
    CHECK(t.outputTorque == 0.0);
    SetGearEnabled(rig.tx, jammedGear, false);
    t = rig.Turn(1);
    CHECK(t.coupling == Coupling::Jammed && t.outputTorque == 0.0);
    SetGearEnabled(rig.tx, jammedGear, true);
    CHECK(RepairTarget(rig.tx, gb.wear) == jammedGear);
    CHECK(std::string(RepairBlocker(rig.tx, gb.wear, rig.rotation.angularVelocity)) == "DISCONNECT FIRST");
    CHECK(!StartRepair(rig.tx, gb.wear, rig.rotation.angularVelocity));
    // 2. Disconnect: the motor keeps running.
    CHECK(DisconnectTransmission(rig.tx));
    const double beforeCoasting = rig.rotation.angularVelocity;
    t = rig.Turn(-1);
    CHECK(t.coupling == Coupling::Disconnected && t.motion == Motion::Coasting);
    CHECK(t.powerAvailable > 0.9 && t.motorDraw > 0.0);
    CHECK(t.outputTorque == 0.0 && t.brakeTorque == 0.0);
    CHECK(rig.rotation.angularVelocity > 0.0 && rig.rotation.angularVelocity < beforeCoasting);
    // 3. Repair waits for the assembly to coast down, with the brake released.
    CHECK(std::string(RepairBlocker(rig.tx, gb.wear, rig.rotation.angularVelocity)) == "WAITING: ASSEMBLY MOVING");
    double peakBrake = 0.0;
    for (int i = 0; i < 3600 && std::abs(rig.rotation.angularVelocity) > gb.wear.securedSpeed; ++i)
        peakBrake = std::max(peakBrake, rig.Hold().brakeTorque);
    CHECK(peakBrake == 0.0);
    CHECK(std::abs(rig.rotation.angularVelocity) <= gb.wear.securedSpeed);
    // 4. Timed repair; reconnection is unavailable meanwhile; it pauses when a prerequisite fails.
    CHECK(StartRepair(rig.tx, gb.wear, rig.rotation.angularVelocity));
    CHECK(std::string(ReconnectBlocker(rig.tx)) == "REPAIR IN PROGRESS");
    CHECK(!ReconnectTransmission(rig.tx));
    for (int i = 0; i < 60; ++i) { rig.Hold(); StepRepair(rig.tx, gb, rig.rotation.angularVelocity, kDt); }
    const double progress = rig.tx.repairProgress;
    CHECK(progress > 0.1 && progress < 0.2);
    StepRepair(rig.tx, gb, 0.5, kDt); // the assembly moving: paused
    CHECK(rig.tx.repairProgress == progress);
    CHECK(std::string(rig.tx.waiting) == "REPAIR PAUSED");
    bool done = false;
    double elapsed = 0.0;
    while (!done && elapsed < 20.0) {
        rig.Hold();
        done = StepRepair(rig.tx, gb, rig.rotation.angularVelocity, kDt);
        elapsed += kDt;
    }
    CHECK(done);
    CHECK(std::abs(elapsed + 61 * kDt - gb.wear.repairTime) < 2.0 * kDt);
    CHECK(!rig.tx.jammed && rig.tx.gears[static_cast<std::size_t>(jammedGear)].health == 1.0);
    CHECK(std::abs(rig.tx.gears[0].health - 0.5) < 1e-12); // other gears keep their wear
    // Still disconnected until the operator reconnects.
    t = rig.Turn(1);
    CHECK(t.coupling == Coupling::Disconnected && t.outputTorque == 0.0);
    // 5. Reconnect explicitly, through the normal engagement ramp (effort relief first).
    CHECK(*ReconnectBlocker(rig.tx) == '\0');
    CHECK(ReconnectTransmission(rig.tx));
    t = rig.Turn(1);
    CHECK(t.coupling == Coupling::Shifting);
    const double relieved = std::abs(t.outputTorque);
    rig.Run(1.0, 1);
    t = rig.drive.Telemetry();
    CHECK(t.coupling == Coupling::Coupled);
    CHECK(std::abs(t.outputTorque) > relieved);
}

void NaturalJamNeedsLoad() {
    // An engaged gear failing under load jams; failing lightly loaded only removes it.
    TransmissionSettings gb;
    TransmissionState s;
    ResetTransmission(s, gb);
    s.active = 2;
    InjectGearHealth(s, 2, gb.wear.inoperativeBelow + 0.001);
    AccountTransmission(s, gb, 2, 1.5, 0.1, 0.0, 1.0); // heavy effort, light load
    CHECK(ConditionOf(gb.wear, s.gears[2].health) == GearCondition::Inoperative);
    CHECK(!s.jammed);
    ResetTransmission(s, gb);
    s.active = 2;
    InjectGearHealth(s, 2, gb.wear.inoperativeBelow + 0.001);
    AccountTransmission(s, gb, 2, 1.5, 0.9, 0.0, 1.0); // heavy effort, heavy load
    CHECK(s.jammed && s.jammedGear == 2);
}

// ---- Motor regulation semantics -----------------------------------------------------------------

void RegulationSemanticsIntact() {
    // The lever floor.
    {
        Rig rig;
        rig.Lever(0.05);
        CHECK(std::abs(rig.motor.powerCommand - 0.30) < 1e-12);
        rig.Lever(2.0);
        CHECK(std::abs(rig.motor.powerCommand - 1.00) < 1e-12);
    }
    // Power Balance settles at the request when it is attainable, effort within available power.
    {
        Rig rig;
        rig.Lever(1.0);
        rig.requestRpm = 30.0;
        rig.Run(12.0, 1);
        const auto& t = rig.drive.Telemetry();
        CHECK(std::abs(t.actualRpm - 30.0) < 0.5);
        CHECK(t.effort <= 1.0 + 1e-9);
        CHECK(!t.overloading);
    }
    // Off ignores the request (commanded motion gets everything) but the motor still runs.
    {
        Rig rig;
        rig.Lever(1.0);
        rig.regulation = Regulation::Off;
        rig.requestRpm = 10.0;
        rig.Run(12.0, 1);
        const auto& t = rig.drive.Telemetry();
        CHECK(t.actualRpm > 25.0);
        Rig idle;
        idle.regulation = Regulation::Off;
        const auto& h = idle.Hold();
        CHECK(h.motorDraw > 0.0); // running loss: Off is not a shutdown
    }
    // Overload draws above available power, heats more, and keeps the request.
    {
        Rig pb, ov;
        pb.Lever(0.3);
        ov.Lever(0.3);
        ov.regulation = Regulation::Overload;
        bool overloading = false;
        double pbHeat = 0.0, ovHeat = 0.0;
        for (int i = 0; i < 300; ++i) {
            pbHeat += pb.Turn(1).motorHeat;
            const auto& t = ov.Turn(1);
            ovHeat += t.motorHeat;
            overloading |= t.overloading;
            CHECK(t.effort <= ov.drive.config.motor.overloadPowerFactor + 1e-6);
        }
        CHECK(overloading);
        CHECK(ovHeat > pbHeat);
    }
    // Braking: the brake, never the motor, slows the assembly on Hold; telemetry keeps inertia.
    {
        Rig rig;
        rig.Lever(1.0);
        rig.Run(6.0, 1);
        const auto& t = rig.Hold();
        CHECK(t.brakeTorque > 0.0 && t.outputTorque == 0.0);
        CHECK(t.motion == Motion::Braking);
        CHECK(t.inertia > 100.0 && t.maxDeceleration > 0.0);
        CHECK(std::abs(rig.drive.SpeedCap() - RpmToRadians(60.0)) < 1e-9); // the encoder range is unchanged
    }
}

// ---- Radar display, spawning, turntable heat (Checkpoint 3) -------------------------------------

void RadarLogMapping() {
    const double r0 = 1750.0;
    for (int position = 0; position < kRadarRangePositions; ++position) {
        const auto m = RadarMapping::For(r0, position);
        CHECK(std::abs(m.displayRange - r0 * kRadarRangeMultipliers[static_cast<std::size_t>(position)]) < 1e-9);
        CHECK(m.Fraction(0.0) == 0.0);                       // centre: finite, no singularity
        CHECK(std::isfinite(m.Fraction(1e-12)));
        CHECK(std::abs(m.Fraction(m.displayRange) - 1.0) < 1e-12); // the rim is the display range
        double previous = -1.0;
        for (int i = 0; i <= 400; ++i) {                     // strictly increasing
            const double f = m.Fraction(m.displayRange * 1.2 * i / 400.0);
            CHECK(f > previous);
            previous = f;
        }
        // Bearing preserved, and the same mapping at any scope size (compact and expanded).
        const pxPoint offset{-1234.0, -567.0};
        const pxPoint small = m.Map(offset, {0.0, 0.0}, 80.0), large = m.Map(offset, {0.0, 0.0}, 300.0);
        CHECK(std::abs(std::atan2(small.y, small.x) - std::atan2(offset.y, offset.x)) < 1e-12);
        CHECK(std::abs(large.x / small.x - 300.0 / 80.0) < 1e-9 && std::abs(large.y / small.y - 300.0 / 80.0) < 1e-9);
        const pxPoint centre = m.Map({0.0, 0.0}, {10.0, 20.0}, 100.0);
        CHECK(centre.x == 10.0 && centre.y == 20.0);
        CHECK(m.Inside(m.displayRange) && !m.Inside(m.displayRange * 1.01));
    }
    // R0 does not move with anything but its own setting; the scan reaches 9000 R0 (15.75 million wu).
    CHECK(RadarScanRange(r0) == 15750000.0);
    CHECK(kRadarRangePositions == 9 && RadarDisplayRange(r0, 5) == 150.0 * r0 && RadarDisplayRange(r0, 6) == 500.0 * r0 &&
          RadarDisplayRange(r0, 7) == 4500.0 * r0);
    CHECK(RadarDisplayRange(r0, 12) == RadarDisplayRange(r0, 8) && RadarDisplayRange(r0, -3) == r0);
    // Rings with labels in world distances; R1 shows the R0 fractions, R5 everything up to 30 R0.
    const auto r1 = RadarRings(r0, r0), r5 = RadarRings(r0, 30.0 * r0);
    CHECK(r1.size() == 3 && r1.back() == r0);
    CHECK(r5.size() == 8 && r5.back() == 30.0 * r0);
    CHECK(DistanceLabel(437.5) == "438" && DistanceLabel(1750.0) == "1.75k" && DistanceLabel(52500.0) == "52.5k" &&
          DistanceLabel(35000.0) == "35k" && DistanceLabel(8750.0) == "8.75k");
    CHECK(DistanceLabel(455000.0) == "455k" && DistanceLabel(875000.0) == "875k" && DistanceLabel(7875000.0) == "7.88M" &&
          DistanceLabel(15750000.0) == "15.75M" && DistanceLabel(9000000.0) == "9M");
    // Beyond the local bands, one ring per band edge.
    const auto r9 = RadarRings(r0, 9000.0 * r0), r6 = RadarRings(r0, 150.0 * r0);
    CHECK(r9.size() == 7 && r9.front() == 5.0 * r0 && r9[2] == 30.0 * r0 && r9.back() == 9000.0 * r0);
    CHECK(r6.size() == 4 && r6.back() == 150.0 * r0);
    // Stale after two sweep intervals.
    CHECK(!ObservationStale(0.99, 0.5) && ObservationStale(1.01, 0.5) && ObservationStale(4.01, 2.0) && !ObservationStale(3.9, 2.0));
}

void SpawnBandsFrequencyCapAndBacklog() {
    const auto bands = DefaultSpawnBands();
    // Frequent near, progressively sparser far: births over 300 s with nothing in the way.
    {
        auto timers = InitialSpawnTimers(bands);
        std::vector<int> births(bands.size(), 0);
        for (int i = 0; i < static_cast<int>(300.0 / kDt); ++i) {
            const auto d = StepSpawnBands(timers, bands, std::vector<int>(bands.size(), 0), 0, 1000, kDt);
            for (const int b : d.births) ++births[static_cast<std::size_t>(b)];
        }
        CHECK(births[0] > births[1] && births[1] > births[2] && births[2] > births[3] && births[3] > 0);
        CHECK(std::abs(births[0] - 200) <= 2 && std::abs(births[1] - 50) <= 1 && std::abs(births[2] - 20) <= 1 && std::abs(births[3] - 10) <= 1);
        std::printf("  births in 300 s: near %d, mid %d, far %d, deep %d\n", births[0], births[1], births[2], births[3]);
    }
    // Global cap reached for 120 s, then released: no burst of overdue births (at most one per band).
    {
        auto timers = InitialSpawnTimers(bands);
        int skipped = 0;
        for (int i = 0; i < static_cast<int>(120.0 / kDt); ++i) {
            const auto d = StepSpawnBands(timers, bands, std::vector<int>(bands.size(), 0), 40, 40, kDt);
            CHECK(d.births.empty());
            skipped += d.skippedByCap;
        }
        CHECK(skipped > 0);
        for (const double t : timers) CHECK(t > 0.0); // clocks restarted, not run up
        const auto after = StepSpawnBands(timers, bands, std::vector<int>(bands.size(), 0), 0, 40, kDt);
        CHECK(after.births.size() <= 1);
        int total = 0;
        for (int i = 0; i < static_cast<int>(1.0 / kDt); ++i)
            total += static_cast<int>(StepSpawnBands(timers, bands, std::vector<int>(bands.size(), 0), 0, 40, kDt).births.size());
        CHECK(total <= 2);
    }
    // Birth-only thresholds: a crowded band gives no births (crossing targets are never removed: the
    // scheduler only decides births), while the other bands keep their births.
    {
        auto timers = InitialSpawnTimers(bands);
        std::vector<int> occupancy{0, 30, 0, 0}; // mid band far above its threshold (8), e.g. by crossings
        std::vector<int> births(bands.size(), 0);
        int skippedBand = 0;
        for (int i = 0; i < static_cast<int>(60.0 / kDt); ++i) {
            const auto d = StepSpawnBands(timers, bands, occupancy, 30, 1000, kDt);
            for (const int b : d.births) ++births[static_cast<std::size_t>(b)];
            skippedBand += d.skippedByBand;
        }
        CHECK(births[1] == 0 && skippedBand > 0);
        CHECK(births[0] > 30 && births[2] > 0);
    }
    // A global population at the cap is never pushed above it by simultaneous due births.
    {
        std::vector<double> timers(bands.size(), 0.0);
        const auto d = StepSpawnBands(timers, bands, std::vector<int>(bands.size(), 0), 38, 40, kDt);
        CHECK(d.births.size() == 2 && d.skippedByCap == 2);
    }
    CHECK(BandOf(0.85, bands) == 0 && BandOf(1.0, bands) == 1 && BandOf(29.9, bands) == 3 && BandOf(30.0, bands) == -1 && BandOf(0.5, bands) == -1);
}

void TurntableHeatTimestepStable() {
    const TurntableThermalConfig th;
    const double heat = 100.0; // the default radar's share: 0.25 x 400 W
    const auto run = [&](double dt, double seconds) {
        double t = 25.0;
        for (int i = 0; i < static_cast<int>(std::lround(seconds / dt)); ++i) t = LumpedThermalStep(t, 25.0, heat, th.heatCapacity, th.cooling, dt);
        return t;
    };
    const double a = run(1.0 / 30.0, 300.0), b = run(1.0 / 60.0, 300.0), c = run(1.0 / 240.0, 300.0), d = run(1.0, 300.0);
    CHECK(std::abs(a - b) < 1e-9 && std::abs(b - c) < 1e-9 && std::abs(c - d) < 1e-9);
    // Slight net warming at ordinary temperatures: about +2.2 K after 5 minutes, +3.1 K at equilibrium.
    CHECK(b > 25.0 + 1.5 && b < 25.0 + 3.2);
    CHECK(std::abs(run(1.0 / 60.0, 20000.0) - (25.0 + heat / (th.heatCapacity * th.cooling))) < 1e-6);
    // Heating and cooling are separate terms: no heat cools toward ambient; no cooling heats linearly.
    double hot = 80.0;
    for (int i = 0; i < 600; ++i) hot = LumpedThermalStep(hot, 25.0, 0.0, th.heatCapacity, th.cooling, kDt);
    CHECK(hot < 80.0 && hot > 25.0);
    CHECK(std::abs(LumpedThermalStep(25.0, 25.0, 800.0, 8000.0, 0.0, 10.0) - 26.0) < 1e-12);
    // Higher delivered power heats more; a large step cannot overshoot the equilibrium.
    CHECK(LumpedThermalStep(25.0, 25.0, 200.0, 8000.0, 0.004, 60.0) > LumpedThermalStep(25.0, 25.0, 100.0, 8000.0, 0.004, 60.0));
    CHECK(LumpedThermalStep(25.0, 25.0, 100.0, 8000.0, 0.004, 1e6) <= 25.0 + 100.0 / 32.0 + 1e-9);
}

// ---- Shared stabilizer and shot heat (Checkpoint 4) ------------------------------------------------

void ShotHeatFormulaAndShares() {
    // shotHeat = coefficient x |speed| x diameter^2, the diameter being twice the radius.
    CHECK(std::abs(ShotHeat(0.4, 700.0, 5.0) - 0.4 * 700.0 * 10.0 * 10.0) < 1e-9);
    CHECK(std::abs(ShotHeat(0.4, 1400.0, 5.0) / ShotHeat(0.4, 700.0, 5.0) - 2.0) < 1e-12);   // proportional to speed
    CHECK(std::abs(ShotHeat(0.4, 700.0, 10.0) / ShotHeat(0.4, 700.0, 5.0) - 4.0) < 1e-12);   // to diameter squared
    CHECK(ShotHeat(0.4, -700.0, 5.0) == ShotHeat(0.4, 700.0, 5.0));                          // |speed|
    // Shares normalised: whatever is authored, they sum to one (the heat is accounted once).
    for (const auto shares : {ShotHeatShares{0.55, 0.30, 0.15}, ShotHeatShares{2.0, 1.0, 1.0}, ShotHeatShares{0.0, 0.0, 0.0},
                              ShotHeatShares{-1.0, 0.5, 0.5}}) {
        const auto n = shares.Normalised();
        CHECK(std::abs(n.base + n.body + n.absorber - 1.0) < 1e-12);
        CHECK(n.base >= 0.0 && n.body >= 0.0 && n.absorber >= 0.0);
    }
    // One shot's heat split once: the cannon's regions plus the absorber add up to the shot heat, and
    // nothing else is added per shot (no fixed shot heat stacked on top).
    CannonConfig cfg;
    const auto n = ShotHeatShares{}.Normalised();
    cfg.shotHeat = ShotHeat(0.4, 700.0, 5.0);
    cfg.baseHeatShare = n.base;
    cfg.bodyHeatShare = n.body;
    CannonState c;
    c.Reset(cfg);
    const double base0 = c.baseTemp, body0 = c.bodyTemp;
    c.Fire(cfg);
    const double intoCannon = (c.baseTemp - base0) * cfg.baseHeatCapacity + (c.bodyTemp - body0) * cfg.bodyHeatCapacity;
    const double intoAbsorber = cfg.shotHeat * n.absorber;
    CHECK(std::abs(intoCannon + intoAbsorber - cfg.shotHeat) < 1e-6);
    // Cooling stays a separate term: with no shot, the regions only cool (base: passive + active).
    CannonState hot;
    hot.Reset(cfg);
    hot.baseTemp = 100.0;
    hot.bodyTemp = 60.0;
    cfg.suspensionPower = 0.0;
    hot.Step(cfg, 1.0, 0.0); // no supply: passive cooling only
    CHECK(hot.baseTemp < 100.0 && hot.baseTemp > 95.0 && hot.bodyTemp < 60.0);
}

void StabilizerLoadingAndRecovery() {
    StabilizerConfig cfg;
    const double perShot = kDefaultRecoilLoad;
    // All: three shots load it at once; Alt: one at a time, recovering in between, so it peaks lower.
    StabilizerState all, alt;
    const double wantedAll = AbsorbRecoil(all, cfg, 3.0 * perShot);
    CHECK(std::abs(wantedAll - 3.0 * perShot / cfg.stiffness) < 1e-12);
    CHECK(std::abs(all.compression - std::min(YokeStop(cfg), 3.0 * perShot / cfg.stiffness)) < 1e-12);
    double altPeak = 0.0;
    for (int shot = 0; shot < 3; ++shot) {
        AbsorbRecoil(alt, cfg, perShot);
        altPeak = std::max(altPeak, alt.compression);
        for (int i = 0; i < 24; ++i) RecoverStabilizer(alt, cfg, kDt); // 0.4 s between Alt shots
    }
    CHECK(altPeak < all.compression && altPeak > perShot / cfg.stiffness * 0.99);
    CHECK(all.events == 1 && alt.events == 3 && std::abs(all.absorbed - alt.absorbed) < 1e-9); // same total energy
    // A hard stop: the recoil line when it is nearer than the yoke's own stop, otherwise the yoke's.
    StabilizerState full;
    for (int i = 0; i < 20; ++i) AbsorbRecoil(full, cfg, 1e6);
    CHECK(YokeStop(cfg) == std::min(cfg.maxCompression, cfg.recoilLine - cfg.restGap));
    CHECK(full.compression == YokeStop(cfg));
    StabilizerConfig far = cfg;
    far.recoilLine = 2.0;
    StabilizerState farFull;
    for (int i = 0; i < 20; ++i) AbsorbRecoil(farFull, far, 1e6);
    CHECK(farFull.compression == far.maxCompression);
    // Exact recovery: the same after 1 s whatever the steps.
    StabilizerState a = all, b = all;
    for (int i = 0; i < 60; ++i) RecoverStabilizer(a, cfg, kDt);
    RecoverStabilizer(b, cfg, 1.0);
    CHECK(std::abs(a.compression - b.compression) < 1e-12);
    CHECK(std::abs(a.compression - all.compression * std::exp(-cfg.recovery)) < 1e-12);
}

void StabilizerNonPenetration() {
    // Random firing, recovery, large timesteps and layout changes: after every constrained update no
    // cannon's recoil exceeds the gap to the stabilizer's face (restGap + compression).
    StabilizerConfig cfg;
    std::vector<CannonState> cannons(3);
    CannonConfig cc;
    cc.recoilDistance = 0.35;
    for (auto& c : cannons) c.Reset(cc);
    StabilizerState st;
    std::uint32_t seed = 12345;
    const auto next = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; };
    double worst = 1e9;
    for (int step = 0; step < 20000; ++step) {
        const double dt = step % 997 == 0 ? 0.5 : (step % 3 == 0 ? 1.0 / 30.0 : 1.0 / 60.0);
        if (step == 3000) cfg.recoilLine = 0.12;       // layout and line changes
        if (step == 5000) cfg.restGap = 0.15;
        if (step == 7000) cfg.recoilLine = 1.0;
        if (step == 9000) { cfg.restGap = 0.6; cfg.maxCompression = 0.02; }
        if (step == 14000) { cfg.restGap = 0.0; cfg.maxCompression = 0.3; cc.recoilDistance = 0.9; }
        if (step == 16000) cfg.recoilLine = 0.05;
        if (step == 18000) cfg.recoilLine = 0.25;
        for (auto& c : cannons) c.Step(cc, dt);
        RecoverStabilizer(st, cfg, dt);
        double limit = RecoilTravelLimit(cfg, st);
        for (auto& c : cannons) c.ConstrainRecoil(limit);
        if (next() < 0.2) {                            // an event: All (all three) or Alt (one)
            const bool allMode = next() < 0.5;
            int fired = 0;
            for (std::size_t i = 0; i < cannons.size(); ++i) {
                if (!allMode && fired) break;
                cannons[i].Fire(cc);
                ++fired;
            }
            AbsorbRecoil(st, cfg, fired * 4200.0);
            limit = RecoilTravelLimit(cfg, st);
            for (auto& c : cannons) c.ConstrainRecoil(limit);
        }
        for (const auto& c : cannons) {
            worst = std::min(worst, limit - c.recoil);
            CHECK(c.recoil <= cfg.recoilLine + 1e-12); // no breech passes the recoil line
        }
        CHECK(st.compression <= YokeStop(cfg) + 1e-12 && st.compression <= cfg.maxCompression + 1e-12);
    }
    CHECK(worst >= -1e-12);
    // The rest geometry: the yoke's face is at the breeches (resting on it by default), it spans the
    // whole row, and the anchor stays behind the yoke at full travel.
    for (int count = 1; count <= 5; ++count) {
        const StabilizerConfig c;
        const auto g = StabilizerPlacement(c, 0.2, 0.44, count, 0.1);
        CHECK(g.front <= 0.2 + 1e-12);
        CHECK(g.width * 0.5 >= (count - 1) * 0.44 * 0.5 + 0.1);
        CHECK(g.anchorCentre + g.anchorDepth * 0.5 <= g.front - g.depth - g.yokeStop - c.anchorClearance + 1e-12);
        // The recoil line sits recoilLine behind the breeches' rest position.
        CHECK(std::abs(g.line - (0.2 - c.recoilLine)) < 1e-12);
        // Moving the row forward keeps the anchor behind the axis.
        const auto forward = StabilizerPlacement(c, 0.8, 0.44, count, 0.1);
        CHECK(forward.anchorCentre + forward.anchorDepth * 0.5 <= -c.anchorClearance + 1e-12);
    }
}

void RecoilLineContactHeat() {
    StabilizerConfig cfg;
    CannonConfig cc;
    cc.shotHeat = ShotHeat(0.4, 700.0, 5.0);
    const auto nominal = ShotHeatShares{}.Normalised();
    const auto contactShares = nominal.AtRecoilLine(cfg.lineHeatRedirect);
    CHECK(contactShares.base > nominal.base && contactShares.body < nominal.body && contactShares.absorber < nominal.absorber);
    CHECK(std::abs(contactShares.base + contactShares.body + contactShares.absorber - 1.0) < 1e-12);
    CHECK(nominal.AtRecoilLine(-1.0).base == nominal.base);
    CHECK(std::abs(nominal.AtRecoilLine(2.0).base - 1.0) < 1e-12);

    std::vector<CannonState> cannons(3);
    for (auto& c : cannons) c.Reset(cc);
    StabilizerState st;
    const double wanted = AbsorbRecoil(st, cfg, 3.0 * kDefaultRecoilLoad);
    for (std::size_t i = 0; i < cannons.size(); ++i) {
        auto& c = cannons[i];
        auto individual = cc;
        individual.baseHeatCapacity *= static_cast<double>(i + 1);
        individual.bodyHeatCapacity *= static_cast<double>(i + 1);
        individual.baseHeatShare = contactShares.base;
        individual.bodyHeatShare = contactShares.body;
        const bool contact = ReachesRecoilLine(cfg, c.RecoilAfterShot(individual), wanted);
        c.Fire(individual, contact);
        const double rear = (c.baseTemp - cc.ambient) * individual.baseHeatCapacity;
        const double body = (c.bodyTemp - cc.ambient) * individual.bodyHeatCapacity;
        CHECK(std::abs(rear - contactShares.base * cc.shotHeat) < 1e-6);
        CHECK(std::abs(rear + body + contactShares.absorber * cc.shotHeat - cc.shotHeat) < 1e-6);
        CHECK(c.lineContacts == 1 && c.lineContactAge == 0.0);
    }
    CHECK(cannons[0].baseTemp > cannons[1].baseTemp && cannons[0].bodyTemp > cannons[1].bodyTemp);
    for (auto& c : cannons) c.ConstrainRecoil(RecoilTravelLimit(cfg, st));
    for (const auto& c : cannons) CHECK(std::abs(c.recoil - cfg.recoilLine) < 1e-12); // stopped at the line
    // Alt: one shot does not reach it.
    StabilizerState alt;
    CannonState one;
    one.Reset(cc);
    one.Fire(cc);
    CHECK(!ReachesRecoilLine(cfg, one.recoil, AbsorbRecoil(alt, cfg, kDefaultRecoilLoad)));
    // A line beyond the yoke's own stop is never reached: the yoke stops first.
    StabilizerConfig far = cfg;
    far.recoilLine = 0.5;
    StabilizerState farState;
    CHECK(!ReachesRecoilLine(far, 0.7, AbsorbRecoil(farState, far, 1e6)));
    // A barrel's own recoil shorter than the line never reaches it, however far the yoke goes.
    CHECK(!ReachesRecoilLine(cfg, 0.2, 1.0));
}

void AbsorberNetworkExactAndOrdered() {
    const StabilizerConfig sc;
    const TurntableThermalConfig tc;
    const AnchorThermalConfig ac;
    const auto step = [&](double& a, double& t, double& n, double heat, double dt) {
        return AbsorberThermalStep(a, t, n, sc.heatCapacity, sc.cooling, sc.conductance, sc.turntableShare, tc, ac, heat, 25.0, dt);
    };
    // Exact: the same after 60 s whatever the steps (inputs held over the step).
    {
        double a1 = 180.0, t1 = 40.0, n1 = 30.0, a2 = a1, t2 = t1, n2 = n1, a3 = a1, t3 = t1, n3 = n1;
        for (int i = 0; i < 3600; ++i) step(a1, t1, n1, 100.0, 1.0 / 60.0);
        step(a2, t2, n2, 100.0, 60.0);
        for (int i = 0; i < 2; ++i) step(a3, t3, n3, 100.0, 30.0);
        CHECK(std::abs(a1 - a2) < 1e-8 && std::abs(t1 - t2) < 1e-8 && std::abs(n1 - n2) < 1e-8);
        CHECK(std::abs(a1 - a3) < 1e-8 && std::abs(t1 - t3) < 1e-8 && std::abs(n1 - n3) < 1e-8);
    }
    // Heat is conserved by conduction: with no cooling, the total heat only grows by the input.
    {
        ThermalNetwork3 n;
        n.capacity = {1500.0, 8000.0, 40000.0};
        n.input = {0.0, 100.0, 0.0};
        n.link[0][1] = n.link[1][0] = 6.0;
        n.link[0][2] = n.link[2][0] = 24.0;
        n.link[1][2] = n.link[2][1] = 10.0;
        std::array<double, 3> x{200.0, 25.0, 25.0};
        const auto total = [&] { return n.capacity[0] * (x[0] - 25.0) + n.capacity[1] * (x[1] - 25.0) + n.capacity[2] * (x[2] - 25.0); };
        const double before = total();
        for (int i = 0; i < 600; ++i) ThermalNetworkStep(x, n, 25.0, 0.5);
        CHECK(std::abs(total() - before - 100.0 * 300.0) < 1e-6 * before);
        // A large step cannot overshoot: with no input, everything settles toward one temperature.
        n.input = {};
        ThermalNetworkStep(x, n, 25.0, 1e7);
        CHECK(std::abs(x[0] - x[1]) < 1e-3 && std::abs(x[1] - x[2]) < 1e-3);
    }
    // The absorber's conduction splits turntableShare : (1 - turntableShare) at the first instant.
    {
        double a = 125.0, t = 25.0, n = 25.0;
        const auto flow = step(a, t, n, 0.0, 1e-4);
        const double intoTable = (t - 25.0) * tc.heatCapacity, intoAnchor = (n - 25.0) * ac.heatCapacity;
        CHECK(std::abs(intoTable / (intoTable + intoAnchor) - sc.turntableShare) < 1e-3);
        CHECK(n > 25.0 && flow.fromAbsorber > 0.0);
        CHECK(std::abs(flow.fromAbsorber - sc.conductance * (1.0 - sc.turntableShare) * (a - n)) < 1e-9);
        CHECK(std::abs(flow.fromTurntable - ac.conductance * (t - n)) < 1e-9);
        a = 25.0; t = 35.0; n = 50.0;
        const auto reverse = step(a, t, n, 0.0, 1e-4);
        CHECK(reverse.fromAbsorber < 0.0 && reverse.fromTurntable < 0.0 && n < 50.0);
    }
    // Sustained fire (one shot a second into the absorber), then a pause: the absorber is the hottest
    // and the Turntable cooler; the anchor heats the slowest but holds its heat and ends the hottest.
    {
        const double perShot = ShotHeat(0.4, 700.0, 5.0) * ShotHeatShares{}.Normalised().absorber;
        double a = 25.0, t = 25.0, n = 25.0;
        for (int i = 0; i < 60 * 60; ++i) {
            if (i % 60 == 0) a += perShot / sc.heatCapacity;
            step(a, t, n, 100.0, 1.0 / 60.0);
        }
        CHECK(a > 100.0 && t < a && n < t && n - 25.0 < (t - 25.0)); // after 60 s: anchor slowest
        for (int i = 60 * 60; i < 180 * 60; ++i) {
            if (i % 60 == 0) a += perShot / sc.heatCapacity;
            step(a, t, n, 100.0, 1.0 / 60.0);
        }
        CHECK(a > sc.hot && a > t + 50.0 && t < tc.hot); // very hot absorber, cooler Turntable
        for (int i = 0; i < 240 * 60; ++i) step(a, t, n, 100.0, 1.0 / 60.0);
        CHECK(n > a && n > t); // after the pause the anchor is the hottest
        CHECK(ac.critical > sc.critical && ac.critical > tc.critical); // and it can get the hottest
    }
}

void StabilizerMassCountedOnce() {
    for (int count : {2, 3}) {
        auto with = ReferenceConfig();
        with.assembly.cannons.clear();
        for (int i = 0; i < count; ++i) {
            CannonGeometry g;
            g.mountSide = (i - (count - 1) * 0.5) * 0.44;
            with.assembly.cannons.push_back(g);
        }
        auto without = with;
        const auto g = StabilizerPlacement(StabilizerConfig{}, 0.2, 0.44, count, 0.1);
        with.assembly.stabilizerMass = 60.0;
        with.assembly.stabilizerCentre = g.massCentre;
        with.assembly.stabilizerWidth = g.width;
        with.assembly.stabilizerDepth = g.massLength;
        const auto a = RotatingAssembly::From(with.assembly), b = RotatingAssembly::From(without.assembly);
        int stabilizers = 0;
        for (const auto& e : a.elements) stabilizers += std::string(e.name) == "stabilizer" ? 1 : 0;
        CHECK(stabilizers == 1);
        CHECK(std::abs(a.mass - b.mass - 60.0) < 1e-9);
        const double own = 60.0 * (g.width * g.width + g.massLength * g.massLength) / 12.0;
        CHECK(std::abs(a.inertia - b.inertia - (own + 60.0 * g.massCentre * g.massCentre)) < 1e-9);
    }
}

// COOLING FORCE caps the loop's flow at a share of the pump's flow limit; the pump's power and the
// radiator's rejection follow the flow, so a weaker force rejects less heat.
void CoolingForceLimitsFlow() {
    CoolantConfig config;
    const auto run = [&](double force, double seconds) {
        CoolantCircuit circuit;
        circuit.Reset(config, 25.0);
        std::vector<double> temps(4, 110.0);
        std::vector<CoolantBranch> branches;
        for (auto& t : temps) branches.push_back({&t, 1500.0, 450.0, 14.0, 250.0, 120.0, true});
        CoolantPlan plan;
        double rejected = 0.0;
        for (double time = 0.0; time < seconds; time += kDt) {
            plan = circuit.Plan(config, branches, 25.0, -1, force);
            circuit.Step(config, branches, plan, 25.0, 1.0, kDt);
            rejected += circuit.heatRejected;
        }
        return std::tuple{plan, circuit, rejected, temps[0]};
    };
    const auto [full, fullCircuit, fullRejected, fullTemp] = run(1.0, 0.5);
    const auto [half, halfCircuit, halfRejected, halfTemp] = run(0.5, 0.5);
    const auto [none, noneCircuit, noneRejected, noneTemp] = run(0.0, 0.5);
    CHECK(full.totalFlow <= config.maxFlow + 1e-9 && full.totalFlow > 0.5 * config.maxFlow + 1e-9);
    CHECK(half.totalFlow <= 0.5 * config.maxFlow + 1e-9 && half.totalFlow > 0.0);
    CHECK(none.totalFlow == 0.0 && none.pumpDemand == 0.0 && noneRejected == 0.0);
    CHECK(std::abs(half.pumpDemand / full.pumpDemand - half.totalFlow / full.totalFlow) < 1e-9); // power follows flow
    CHECK(halfRejected < fullRejected && noneRejected < halfRejected);
    CHECK(fullTemp < halfTemp && halfTemp < noneTemp + 1e-9);
}

// Faster projectiles: more energy per shot, a stronger recoil and more shot heat, and so more heat
// into the recoil absorber and more work for the shared absorber's damper.
void ProjectileSpeedCostsEnergyRecoilAndHeat() {
    ShotEnergyModel ammo;
    StabilizerConfig stabilizer;
    double lastCost = 0.0, lastRecoil = 0.0, lastHeat = 0.0, lastAbsorberHeat = 0.0, lastDamping = 0.0;
    for (const double speed : {350.0, 700.0, 1400.0, 2800.0}) {
        const double cost = ammo.Cost(speed, 5.0), recoil = ammo.RecoilScale(speed, 5.0);
        const double heat = ShotHeat(0.40, speed, 5.0);
        const double absorberHeat = heat * ShotHeatShares{}.Normalised().absorber;
        StabilizerState state;
        AbsorbRecoil(state, stabilizer, kDefaultRecoilLoad * recoil);
        CHECK(cost > lastCost && recoil > lastRecoil && heat > lastHeat && absorberHeat > lastAbsorberHeat);
        CHECK(state.lastDampingWork >= lastDamping);
        lastCost = cost; lastRecoil = recoil; lastHeat = heat; lastAbsorberHeat = absorberHeat; lastDamping = state.lastDampingWork;
    }
    CHECK(std::abs(ammo.Cost(1400.0, 5.0) / ammo.Cost(700.0, 5.0) - 4.0) < 1e-9); // energy ~ speed^2
    CHECK(std::abs(ammo.RecoilScale(1400.0, 5.0) / ammo.RecoilScale(700.0, 5.0) - 2.0) < 1e-9); // recoil ~ speed
    CHECK(std::abs(ShotHeat(0.40, 1400.0, 5.0) / ShotHeat(0.40, 700.0, 5.0) - 2.0) < 1e-9); // heat ~ speed x d^2
    CHECK(std::abs(ShotHeat(0.40, 700.0, 10.0) / ShotHeat(0.40, 700.0, 5.0) - 4.0) < 1e-9);
}

// The six layouts, the fit rule on a fixed 26 wu Turntable, the auto-spacing helper, and mass and
// inertia that follow the barrels.
void LayoutsFitAndMass() {
    // Offsets in pitches, left to right; AB CD leaves a fifth slot empty in the centre.
    CHECK(BarrelOffset(0, 1, false) == 0.0);
    CHECK(BarrelOffset(0, 2, false) == -0.5 && BarrelOffset(1, 2, false) == 0.5);
    CHECK(BarrelOffset(0, 4, false) == -1.5 && BarrelOffset(3, 4, false) == 1.5);
    CHECK(BarrelOffset(0, 4, true) == -2.0 && BarrelOffset(1, 4, true) == -1.0 && BarrelOffset(2, 4, true) == 1.0 && BarrelOffset(3, 4, true) == 2.0);
    CHECK(BarrelOffset(4, 5, false) == 2.0);
    for (int l = 0; l < kBarrelLayoutCount; ++l) {
        const auto layout = static_cast<BarrelLayout>(l);
        CHECK(LayoutOf(BarrelCount(layout), HasCentreGap(layout)) == layout);
    }
    // The owner's table: the largest pitch at 26 wu, mount forward 0.2 m, yoke margin 0.05 m.
    const double fw = 0.2, margin = 0.05;
    const auto pitch = [&](BarrelLayout layout, double half) { return MaxPitch(fw, BarrelCount(layout), HasCentreGap(layout), half, margin); };
    CHECK(pitch(BarrelLayout::AB, 0.10) == 0.88 && pitch(BarrelLayout::ABC, 0.10) == 0.44 && pitch(BarrelLayout::ABCD, 0.10) == 0.29);
    CHECK(pitch(BarrelLayout::AB_CD, 0.10) == 0.22 && pitch(BarrelLayout::ABCDE, 0.10) == 0.22);
    CHECK(pitch(BarrelLayout::AB, 0.05) == 0.98 && pitch(BarrelLayout::ABC, 0.05) == 0.49);
    CHECK(pitch(BarrelLayout::ABCD, 0.05) == 0.32 && pitch(BarrelLayout::AB_CD, 0.05) == 0.24 && pitch(BarrelLayout::ABCDE, 0.05) == 0.24);
    // The fit rule: every layout fits at its largest pitch and not 0.01 m beyond; overlap is refused.
    for (const double half : {0.10, 0.05}) {
        for (int l = 1; l < kBarrelLayoutCount; ++l) {
            const auto layout = static_cast<BarrelLayout>(l);
            const int n = BarrelCount(layout);
            const std::vector<double> halves(static_cast<std::size_t>(n), half);
            const double p = pitch(layout, half);
            if (p >= 2.0 * half + kBarrelClearance) CHECK(LayoutFitError(fw, p, HasCentreGap(layout), halves, margin).empty());
            CHECK(!LayoutFitError(fw, p + 0.01, HasCentreGap(layout), halves, margin).empty());
        }
    }
    CHECK(LayoutFitError(fw, 0.44, false, {0.10, 0.10, 0.10}, margin).empty()); // today's scene fits
    CHECK(!LayoutFitError(fw, 0.21, false, {0.10, 0.10}, margin).empty());     // 0.21 < 0.10 + 0.10 + 0.02: overlap
    CHECK(!LayoutFitError(1.3, 0.44, false, {0.10, 0.10, 0.10}, margin).empty()); // too far forward
    CHECK(LayoutFitError(fw, 0.0, false, {0.10}, margin).empty());
    // Auto spacing: keeps the half-width when a pitch fits, else the largest half-width that does.
    AutoSpacing a;
    CHECK(AutoSpace(fw, 3, false, 0.12, margin, a) && !a.changedHalfWidth && a.spacing == 0.42);
    CHECK(LayoutFitError(fw, a.spacing, false, {0.12, 0.12, 0.12}, margin).empty());
    CHECK(AutoSpace(fw, 5, false, 0.12, margin, a) && a.changedHalfWidth && a.halfWidth == 0.10 && a.spacing == 0.22);
    CHECK(LayoutFitError(fw, a.spacing, false, std::vector<double>(5, a.halfWidth), margin).empty());
    CHECK(!AutoSpace(0.7, 3, false, 0.10, margin, a));

    // The draft: SetLayout adds copies on the right and removes from the right; there and back again
    // leaves the draft unchanged (the round trip), and the fit check follows the layout.
    WorkshopDraft original;
    original.barrels.resize(3);
    original.barrels[2].length = 1.9;
    auto draft = original;
    draft.SetLayout(BarrelLayout::ABCDE);
    CHECK(draft.barrels.size() == 5 && draft.barrels[3].length == 1.9 && draft.barrels[4].length == 1.9);
    CHECK(!draft.FitError().empty() && !draft.Errors().empty());        // 0.44 m does not fit five
    CHECK(draft.AutoSpace() && draft.FitError().empty() && draft.spacing == 0.22);
    draft.SetLayout(BarrelLayout::AB_CD);
    CHECK(draft.barrels.size() == 4 && draft.centreGap && draft.Layout() == BarrelLayout::AB_CD);
    draft.SetLayout(BarrelLayout::ABC);
    draft.spacing = original.spacing;
    CHECK(draft.Changes(original).empty() && draft.Errors().empty());
    draft.SetLayout(BarrelLayout::A);
    CHECK(draft.barrels.size() == 1 && !draft.Changes(original).empty());

    // Mass and inertia follow the barrels: more barrels, longer or thicker ones add both; wider
    // spacing adds inertia only; no two barrels overlap at the spacing the helper picks.
    const auto assembly = [](int n, bool gap, double spacing, double length, double half) {
        AssemblyConfig config;
        for (int i = 0; i < n; ++i) config.cannons.push_back({length, half, 7800.0, 0.2, BarrelOffset(i, n, gap) * spacing});
        return RotatingAssembly::From(config);
    };
    double lastMass = 0.0, lastInertia = 0.0;
    for (int n = 1; n <= 5; ++n) {
        const auto r = assembly(n, false, 0.22, 1.6, 0.10);
        CHECK(r.mass > lastMass && r.inertia > lastInertia);
        lastMass = r.mass; lastInertia = r.inertia;
    }
    CHECK(assembly(3, false, 0.44, 2.2, 0.10).mass > assembly(3, false, 0.44, 1.6, 0.10).mass);
    CHECK(assembly(3, false, 0.44, 1.6, 0.12).mass > assembly(3, false, 0.44, 1.6, 0.10).mass);
    CHECK(assembly(3, false, 0.44, 1.6, 0.10).inertia > assembly(3, false, 0.22, 1.6, 0.10).inertia);
    CHECK(std::abs(assembly(3, false, 0.44, 1.6, 0.10).mass - assembly(3, false, 0.22, 1.6, 0.10).mass) < 1e-9);
    CHECK(assembly(4, true, 0.22, 1.6, 0.10).inertia > assembly(4, false, 0.22, 1.6, 0.10).inertia); // the centre gap moves barrels out
    // The yoke spans the real offsets: AB CD's is as wide as ABCDE's at the same pitch.
    StabilizerConfig yoke;
    CHECK(std::abs(StabilizerPlacement(yoke, 0.2, 4 * 0.22, 0.10).width - StabilizerPlacement(yoke, 0.2, 0.22, 5, 0.10).width) < 1e-12);
    CHECK(StabilizerPlacement(yoke, 0.2, 4 * 0.22, 0.10).width > StabilizerPlacement(yoke, 0.2, 0.22, 4, 0.10).width);
}

// The bar's blocks, as TurretPanel::Arrange places them: in order, side by side, inside the view,
// filling exactly 1440 px at the reference, Target taking what a wider view adds; a block that is
// not available drops out and the others close up.
void HudRegionPlacement() {
    const auto place = [](double width, double height, const HudRegion& region) {
        const double scale = std::clamp(std::min(height / 720.0, width / 1440.0), 0.5, 3.0);
        const double pad = 10.0 * scale, panel = std::min(230.0 * scale, height * 0.5);
        HudPlacement placement;
        PlaceRegion(region, HudContext{}, {pad, height - panel + pad, width - 2.0 * pad, panel - 2.0 * pad}, pad, scale, placement);
        return std::pair{placement, scale};
    };
    const auto& bar = BarRegion();
    CHECK(bar.items.size() == 6 && UpperRegion().items.size() == 6);
    for (const auto& [w, h] : std::vector<std::pair<double, double>>{{1440, 720}, {1920, 1080}, {1856, 852}, {1024, 640}, {2560, 1080}}) {
        const auto [placement, scale] = place(w, h, bar);
        double right = 0.0;
        for (const auto& item : bar.items) {
            const auto& box = placement.boxes[static_cast<std::size_t>(item.block)];
            CHECK(placement.shown[static_cast<std::size_t>(item.block)]);
            CHECK(box.x >= right - 1e-9);                                  // in order, no overlap
            CHECK(std::abs(box.x - right - 10.0 * scale) < 1e-9);          // one gap apart
            CHECK(box.width >= item.measure(HudContext{}) * scale - 1e-9); // never narrower than its measure
            right = box.Right();
        }
        CHECK(right <= w - 10.0 * scale + 1e-9);                           // inside the view
        if (w >= 1440.0 * scale) CHECK(std::abs(right - (w - 10.0 * scale)) < 1e-9); // the filling block reaches the edge
        if (std::abs(w - 1440.0 * scale) < 1e-6) {
            const auto& target = placement.boxes[static_cast<std::size_t>(HudBlock::Target)];
            CHECK(std::abs(target.width - 220.0 * scale) < 1e-6);          // the reference sums exactly
        }
    }
    // The lower console's order: drive, transmission, firing, power and cooling, radar, target.
    {
        const std::vector<HudBlock> order{HudBlock::Drive, HudBlock::Transmission, HudBlock::Firing, HudBlock::PowerCooling,
                                          HudBlock::Radar, HudBlock::Target};
        CHECK(bar.items.size() == order.size());
        for (std::size_t i = 0; i < order.size() && i < bar.items.size(); ++i) CHECK(bar.items[i].block == order[i]);
    }
    // Without the POWER COOLING block (its homes moving to an upper panel), Radar moves left by its
    // width and its gap, and the blocks before it stay.
    HudRegion reduced = bar;
    for (auto& item : reduced.items) {
        if (item.block == HudBlock::PowerCooling) item.available = [](const HudContext&) { return false; };
    }
    const auto [full, s1] = place(1440, 720, bar);
    const auto [less, s2] = place(1440, 720, reduced);
    CHECK(!less.shown[static_cast<std::size_t>(HudBlock::PowerCooling)]);
    CHECK(std::abs(full.boxes[static_cast<std::size_t>(HudBlock::Radar)].x - less.boxes[static_cast<std::size_t>(HudBlock::Radar)].x - 200.0) < 1e-9);
    CHECK(std::abs(less.boxes[static_cast<std::size_t>(HudBlock::Target)].Right() - 1430.0) < 1e-9);
    CHECK(std::abs(full.boxes[static_cast<std::size_t>(HudBlock::Firing)].x - less.boxes[static_cast<std::size_t>(HudBlock::Firing)].x) < 1e-9);

    // The upper panel: only from 1680 x 900 up. With it, POWER COOLING leaves the bar, the hands'
    // blocks widen, and the upper region's six blocks fill the width, the event log taking the rest.
    CHECK(UpperPanelFits(1920, 1080) && UpperPanelFits(1680, 900));
    CHECK(!UpperPanelFits(1600, 900) && !UpperPanelFits(1440, 720) && !UpperPanelFits(1920, 850) && !UpperPanelFits(1600, 1200));
    {
        HudContext context;
        context.upper = true;
        const double scale = 1920.0 / 1440.0, pad = 10.0 * scale;
        HudPlacement lower, upper;
        PlaceRegion(bar, context, {pad, 800.0, 1920.0 - 2.0 * pad, 280.0}, pad, scale, lower);
        PlaceRegion(UpperRegion(), context, {pad, 10.0, 1920.0 - 2.0 * pad, 180.0}, pad, scale, upper);
        CHECK(!lower.shown[static_cast<std::size_t>(HudBlock::PowerCooling)]);
        CHECK(std::abs(lower.boxes[static_cast<std::size_t>(HudBlock::Firing)].width - 390.0 * scale) < 1e-9);
        CHECK(std::abs(lower.boxes[static_cast<std::size_t>(HudBlock::Target)].Right() - (1920.0 - pad)) < 1e-9);
        double right = 0.0;
        for (const auto& item : UpperRegion().items) {
            const auto& box = upper.boxes[static_cast<std::size_t>(item.block)];
            CHECK(upper.shown[static_cast<std::size_t>(item.block)]);
            CHECK(box.x >= right - 1e-9 && box.width >= item.measure(context) * scale - 1e-9);
            right = box.Right();
        }
        CHECK(std::abs(right - (1920.0 - pad)) < 1e-9);
        CHECK(std::abs(upper.boxes[static_cast<std::size_t>(HudBlock::EventLog)].width - 300.0 * scale) < 1e-6);
        // Without it, none of the upper blocks is placed.
        HudPlacement none;
        PlaceRegion(UpperRegion(), HudContext{}, {pad, 10.0, 1920.0 - 2.0 * pad, 180.0}, pad, scale, none);
        for (const auto& item : UpperRegion().items) CHECK(!none.shown[static_cast<std::size_t>(item.block)]);
    }
}

// The firing panel's readings: the LIMIT line holds the last limit that held the rate back for the
// achieved rate's 5 s and clears when firing stops; ACHIEVED's window fill; POWER FLOW over 1 s.
void FiringPanelReadings() {
    LimitLatch latch;
    CHECK(latch.shown == CadenceLimit::Idle);
    latch.Step(CadenceLimit::BarrelThermal, true, 0.1);
    CHECK(latch.shown == CadenceLimit::BarrelThermal);
    // Between salvos the controller reads the request's own spacing: the line keeps the lock.
    for (int i = 0; i < 40; ++i) latch.Step(CadenceLimit::RequestedRate, true, 0.1);
    CHECK(latch.shown == CadenceLimit::BarrelThermal);
    latch.Step(CadenceLimit::SalvoInterval, true, 0.1);
    CHECK(latch.shown == CadenceLimit::SalvoInterval);
    for (int i = 0; i < 51; ++i) latch.Step(CadenceLimit::Idle, true, 0.1);
    CHECK(latch.shown == CadenceLimit::Idle);  // more than 5 s without a limit
    latch.Step(CadenceLimit::ShotEnergy, true, 0.1);
    latch.Step(CadenceLimit::ShotEnergy, false, 0.1);
    CHECK(latch.shown == CadenceLimit::Idle);  // firing stopped
    CHECK(!LimitsRate(CadenceLimit::Idle) && !LimitsRate(CadenceLimit::RequestedRate) && LimitsRate(CadenceLimit::BarrelThermal));

    CHECK(std::abs(CadenceWindowFill(1.0) - 0.2) < 1e-12);
    CHECK(CadenceWindowFill(7.0) == 1.0 && CadenceWindowFill(-1.0) == 0.0);

    PowerFlowMeter meter;
    CHECK(meter.In() == 0.0 && meter.Out() == 0.0 && meter.Covered() == 0.0);
    // 30 kW in; 2 kW out continuously, plus a 66 kJ salvo once every 0.4 s (one step of 1/60 s each).
    const double dt = 1.0 / 60.0;
    for (int i = 0; i < 600; ++i) meter.Step(30000.0, 2000.0 + (i % 24 == 0 ? 66000.0 / dt : 0.0), dt);
    CHECK(std::abs(meter.Covered() - 1.0) < dt + 1e-9);
    CHECK(std::abs(meter.In() - 30000.0) < 1e-6);
    // Two or three salvos in the last second (2.5 a second): 134 to 200 kW, not one step's 3.96 MW spike.
    CHECK(meter.Out() > 130000.0 && meter.Out() < 205000.0);
    CHECK(std::abs(meter.Net() - (meter.In() - meter.Out())) < 1e-9);
    meter.Reset();
    CHECK(meter.Covered() == 0.0 && meter.Net() == 0.0);
}


// The console's event log: the transmission's and firing's events from snapshot to snapshot, the
// condition bands with hysteresis, a LIMIT logged only once it settles, the bounded history.
void ConsoleEventLog() {
    const auto texts = [](const EventLog& log) {
        std::vector<std::string> out;
        for (const auto& e : log.Entries()) out.push_back(e.text);
        return out;
    };
    const auto has = [&](const EventLog& log, const std::string& text) {
        const auto all = texts(log);
        return std::find(all.begin(), all.end(), text) != all.end();
    };
    CHECK(EventLog::Clock(75.3) == "01:15.3");
    CHECK(EventLog::Clock(0.0) == "00:00.0");
    CHECK(EventLog::Clock(3599.9) == "59:59.9" && EventLog::Clock(3600.0) == "1:00:00.0" && EventLog::Clock(7384.5) == "2:03:04.5");

    ConsoleSnapshot s;
    s.gearIds = {1, 2, 3, 4};
    s.gearCondition = {1, 1, 1, 1};
    s.barrelNames = {"L", "C", "R"};
    s.locked = s.jammedBarrels = {false, false, false};
    s.barrelCondition = {1, 1, 1};
    s.baseTemperature = {25, 25, 25};
    EventLog log;
    double t = 0.0;
    const double dt = 0.1;
    const auto step = [&](const ConsoleSnapshot& snap) { t += dt; log.Observe(t, dt, snap); };
    step(s);                                    // a turret at rest: nothing yet
    CHECK(log.Entries().empty());
    {
        // A Play that starts engaging: the first step already logs it.
        EventLog first;
        ConsoleSnapshot engaging = s;
        engaging.pendingGear = 2;
        first.Observe(0.02, 0.02, engaging);
        CHECK(first.Entries().size() == 1 && first.Entries().front().text == "ENGAGING G2");
    }
    s.pendingGear = 2; step(s);
    CHECK(has(log, "ENGAGING G2"));
    s.activeGear = 2; s.pendingGear = 0; step(s);
    CHECK(has(log, "G2 ENGAGED"));
    s.pendingGear = 1; step(s);
    CHECK(has(log, "SHIFT G2 > G1"));
    s.activeGear = 1; s.pendingGear = 0; step(s);
    CHECK(has(log, "G1 ENGAGED"));
    s.disconnected = true; s.turretRpm = 9.62; s.activeGear = 0; step(s);
    CHECK(has(log, "DISCONNECT  TURRET 9.6 RPM"));
    s.disconnected = false; step(s);
    CHECK(has(log, "RECONNECT"));
    s.gearCondition[1] = 0.55; step(s);
    CHECK(has(log, "G2 DEGRADED") && log.Entries().back().warn);

    // Firing at 150/min: the cautions' onset, a lock and its release; the clearing when firing stops
    // is not logged (firing stopped, not the cause).
    const std::size_t before = log.Entries().size();
    s.firing = true; s.requested = 150; s.all = true; step(s);
    CHECK(has(log, "FIRING  REQ 150/MIN  ALL"));
    s.cautions = {true, true, true, true}; step(s);
    CHECK(has(log, "CAUTION POWER HEAT WEAR COOLANT"));
    s.locked = {true, true, true}; s.baseTemperature = {152, 152, 152}; step(s);
    CHECK(has(log, "LOCK L C R  BASE 152 \xC2\xB0" "C") && log.Entries().back().warn);
    s.locked = {false, false, false}; step(s);
    CHECK(has(log, "UNLOCK L C R"));
    s.cautions[1] = false; step(s);
    CHECK(has(log, "CLEAR HEAT"));
    s.firing = false; s.achieved = 84; s.cautions = {}; step(s);
    CHECK(has(log, "CEASE FIRE  ACH 84/MIN"));
    CHECK(!has(log, "CLEAR POWER WEAR COOLANT"));
    CHECK(log.Entries().size() == before + 6);

    // A barrel's condition crossing 60 %: logged once, not again while it saws around the threshold,
    // and back only once it recovers past the hysteresis.
    s.barrelCondition[1] = 0.61; step(s);
    s.barrelCondition[1] = 0.59; step(s);
    CHECK(has(log, "BARREL C CONDITION < 60 %"));
    const std::size_t crossed = log.Entries().size();
    for (int i = 0; i < 10; ++i) { s.barrelCondition[1] = i % 2 ? 0.59 : 0.615; step(s); }
    CHECK(log.Entries().size() == crossed);
    s.barrelCondition[1] = 0.64; step(s);
    CHECK(has(log, "BARREL C CONDITION >= 60 %"));
    CHECK(EventLog::Band(0.5, 0, 0.6, 0.15) == 1 && EventLog::Band(0.1, 1, 0.6, 0.15) == 2 && EventLog::Band(0.62, 1, 0.6, 0.15) == 1 &&
          EventLog::Band(0.7, 2, 0.6, 0.15) == 0);

    // LIMIT: a limit that holds less than half a second is not logged; one that settles is, once.
    s.firing = true; step(s);
    s.limit = "Salvo interval"; for (int i = 0; i < 3; ++i) step(s);
    s.limit = "Barrel reload or return"; for (int i = 0; i < 12; ++i) step(s);
    CHECK(!has(log, "LIMIT  SALVO INTERVAL"));
    CHECK(has(log, "LIMIT  BARREL RELOAD OR RETURN"));
    const auto all = texts(log);
    CHECK(std::count(all.begin(), all.end(), std::string("LIMIT  BARREL RELOAD OR RETURN")) == 1);

    // The history keeps the newest kCapacity entries; Text gives the last ones, oldest first.
    for (int i = 0; i < 100; ++i) log.Add(100.0 + i, "E" + std::to_string(i));
    CHECK(log.Entries().size() == EventLog::kCapacity && log.Entries().back().text == "E99");
    CHECK(log.Text(2) == "03:18.0  E98\n03:19.0  E99");
    log.Reset();
    CHECK(log.Entries().empty());
}


// Barrel wear's consequences, in the gears' bands: DEGRADED below 60 % condition (more base heat per
// shot, a slower muzzle, both scaled within the band) and WORN below 15 % (out of the salvo until the
// condition is back above 18 %).
void BarrelWearConsequences() {
    CannonConfig c;
    CHECK(DegradedDepth(c, 0.0) == 0.0 && DegradedDepth(c, 0.4) == 0.0);
    CHECK(std::abs(DegradedDepth(c, 0.7) - 0.5) < 1e-12);           // condition 0.3: half way into the band
    CHECK(std::abs(DegradedDepth(c, 1.0) - 1.0) < 1e-12);
    CHECK(std::abs(WearHeatFactor(c, 0.7) - 1.25) < 1e-12);
    CHECK(std::abs(WearSpeedFactor(c, 0.7) - 0.925) < 1e-12);
    CHECK(WearHeatFactor(c, 0.3) == 1.0 && WearSpeedFactor(c, 0.3) == 1.0);

    // A degraded barrel's base takes more of the same shot's heat.
    CannonState fresh, worn;
    fresh.Reset(c);
    worn.Reset(c);
    worn.wear = 0.7;
    fresh.Fire(c);
    worn.Fire(c);
    const double freshRise = fresh.baseTemp - c.ambient, wornRise = worn.baseTemp - c.ambient;
    CHECK(std::abs(wornRise / freshRise - 1.25) < 1e-9);
    CHECK(std::abs(worn.bodyTemp - fresh.bodyTemp) < 1e-12);        // the body's share is unchanged

    // WORN below 15 %: not ready; back once the condition passes 18 %, as wear decays.
    CannonState s;
    s.Reset(c);
    s.wear = 0.84;
    s.Fire(c);                                                      // wear 0.86: condition 0.14
    CHECK(s.worn && !s.Ready());
    // Let the cycle finish; wear decays meanwhile.
    double t = 0.0;
    bool sawWornWhileLoaded = false;
    while (s.worn && t < 30.0) {
        s.Step(c, 1.0 / 60.0);
        t += 1.0 / 60.0;
        if (!s.Cycling() && s.worn) sawWornWhileLoaded = !s.Ready();
    }
    CHECK(sawWornWhileLoaded);                                      // loaded and still out of the salvo
    CHECK(!s.worn && 1.0 - s.wear >= c.wearWornBelow + c.wearWornRecovery - 1e-9);
    CHECK(1.0 - s.wear < c.wearWornBelow + c.wearWornRecovery + 0.01);
    s.Step(c, 2.0);
    CHECK(s.Ready());
    // Between 15 % and 18 % a barrel that was not worn stays in the salvo (no flapping).
    CannonState edge;
    edge.Reset(c);
    edge.wear = 0.835;
    edge.UpdateWorn(c);
    CHECK(!edge.worn);
    CHECK(LimitsRate(CadenceLimit::BarrelWorn) && std::string(CadenceLimitName(CadenceLimit::BarrelWorn)) == "Barrel worn");

    // The event log: WORN and BACK IN SALVO.
    ConsoleSnapshot snap;
    snap.barrelNames = {"L", "C", "R"};
    snap.locked = snap.jammedBarrels = snap.worn = {false, false, false};
    snap.barrelCondition = {1, 1, 1};
    EventLog log;
    log.Observe(0.1, 0.1, snap);
    snap.worn[1] = true; snap.barrelCondition[1] = 0.14;
    log.Observe(0.2, 0.1, snap);
    snap.worn[1] = false; snap.barrelCondition[1] = 0.19;
    log.Observe(0.3, 0.1, snap);
    std::vector<std::string> texts;
    for (const auto& e : log.Entries()) texts.push_back(e.text);
    CHECK(std::find(texts.begin(), texts.end(), "WORN C  OUT OF SALVO") != texts.end());
    CHECK(std::find(texts.begin(), texts.end(), "BACK IN SALVO C") != texts.end());
    CHECK(std::find(texts.begin(), texts.end(), "BARREL C CONDITION < 60 %") != texts.end());
}

// ---- The CDC sensors, step 1: named bands, ARC, resolution and blobs, the corridor -----------------

struct TestReturn {
    std::uint64_t id = 0, group = 0;
    int member = 0;
    pxPoint position;
    double observedAt = 0.0;
    bool local = false, resolved = true, lockResolved = false;
};

void RadarBandsArcAndBlobs() {
    const double r0 = 1750.0;
    // The named bands.
    CHECK(std::string(RadarBandName(0.7)) == "B1" && std::string(RadarBandName(5.0)) == "B1" && std::string(RadarBandName(5.1)) == "B2");
    CHECK(std::string(RadarBandName(29.0)) == "B3" && std::string(RadarBandName(100.0)) == "IN REACH" && std::string(RadarBandName(400.0)) == "MEDIUM");
    CHECK(std::string(RadarBandName(1800.0)) == "LONG" && std::string(RadarBandName(6000.0)) == "DEEP" && std::string(RadarBandName(9500.0)) == "BEYOND");
    // Bearings from the bow (the ship horizontal, bow to the left, +Y down): ahead 0, starboard (up) 90,
    // astern 180, port (down) 270.
    const double deg = kTwoPi / 360.0;
    CHECK(std::abs(BowBearing(-1.0, 0.0)) < 1e-12 && std::abs(BowBearing(0.0, -1.0) - 90.0 * deg) < 1e-12);
    CHECK(std::abs(BowBearing(1.0, 0.0) - 180.0 * deg) < 1e-12 && std::abs(BowBearing(0.0, 1.0) - 270.0 * deg) < 1e-12);
    // ARC: one revolution per sweep interval over the arc; FULL sees every bearing once a revolution,
    // STBD only the starboard side, twice as often.
    const auto passes = [&](RadarArc arc, double screenBearing, double seconds) {
        double phase = 0.0;
        int count = 0;
        for (double t = 0.0; t < seconds - 1e-9; t += 0.01) count += AdvanceBeam(phase, arc, 0.5, 0.01).Passed(arc, screenBearing) ? 1 : 0;
        return count;
    };
    const double starboard = -kTwoPi * 0.25 + 0.3, port = kTwoPi * 0.25 + 0.3, ahead = -kTwoPi * 0.5 + 0.1; // screen angles: up, down, just above the bow
    CHECK(passes(RadarArc::Full, starboard, 2.0) == 4 && passes(RadarArc::Full, port, 2.0) == 4);
    CHECK(passes(RadarArc::Starboard, starboard, 2.0) == 8 && passes(RadarArc::Starboard, port, 2.0) == 0);
    CHECK(passes(RadarArc::Port, port, 2.0) == 8 && passes(RadarArc::Port, starboard, 2.0) == 0);
    CHECK(passes(RadarArc::Starboard, ahead, 2.0) == 8); // just starboard of the bow
    // Resolution: 1 % of the range, never under 0.02 R0.
    CHECK(RadarResolution(0.0, r0) == 35.0 && std::abs(RadarResolution(150.0 * r0, r0) - 1.5 * r0) < 1e-9);
    // A group of three 0.4 R0 apart: one blob at 1800 R0, three resolved tracks at 20 R0.
    const pxPoint pivot{0.0, 0.0};
    const auto group = [&](double distance) {
        std::vector<TestReturn> r;
        for (int m = 1; m <= 3; ++m) r.push_back({41 + static_cast<std::uint64_t>(m), 42, m, {distance * r0, -0.4 * r0 * m}, 1.0 + m, false, true});
        r.push_back({7, 0, 0, {-distance * r0, 0.0}, 0.5, false, true}); // a single ship on the other side
        return r;
    };
    auto far = group(1800.0);
    const auto farTracks = ResolveTracks(far, pivot, r0);
    CHECK(farTracks.size() == 2);
    const auto blob = std::find_if(farTracks.begin(), farTracks.end(), [](const RadarTrack& t) { return t.Blob(); });
    CHECK(blob != farTracks.end() && blob->number == 42 && blob->count == 3 && blob->member == 0 && blob->id == 0 && blob->observedAt == 4.0);
    CHECK(!far[0].resolved && !far[1].resolved && !far[2].resolved && far[3].resolved);
    auto near = group(20.0);
    const auto nearTracks = ResolveTracks(near, pivot, r0);
    CHECK(nearTracks.size() == 4);
    int members = 0;
    for (const auto& t : nearTracks) if (!t.Blob() && t.number == 42) { ++members; CHECK(t.member >= 1 && t.member <= 3 && t.id == 41 + static_cast<std::uint64_t>(t.member)); }
    CHECK(members == 3 && near[0].resolved && near[1].resolved && near[2].resolved);
    for (const auto& t : nearTracks) if (t.number == 7) CHECK(t.member == 0 && t.id == 7);
    // A sensor lock told the far group apart: its ships never merge again, even at 1800 R0.
    for (int i = 0; i < 3; ++i) far[static_cast<std::size_t>(i)].lockResolved = true;
    const auto lockedTracks = ResolveTracks(far, pivot, r0);
    CHECK(lockedTracks.size() == 4 && far[0].resolved && far[1].resolved && far[2].resolved);
    // The dwell grows with range: 2 s near, 8 s at 1800 R0, 32 s at the deep band's edge.
    CHECK(std::abs(LockDwell(0.0) - 2.0) < 1e-12 && std::abs(LockDwell(1800.0) - 8.0) < 1e-12 && std::abs(LockDwell(9000.0) - 32.0) < 1e-12);
}

void IdentityClaimsAndStanding() {
    // A transponder read gives the truth, a false identity, or nothing.
    ShipTruth honest;
    honest.name = "HV CALDERA"; honest.faction = 0; honest.org = 0; honest.transponder = Transponder::On;
    const Claim a = ReadTransponder(honest);
    CHECK(a.present && a.name == "HV CALDERA" && a.org == 0 && a.faction == 0);
    ShipTruth off = honest;
    off.transponder = Transponder::Off;
    CHECK(!ReadTransponder(off).present && !ReadTransponder(ShipTruth{}).present);
    ShipTruth liar;
    liar.name = "RT LUMEN"; liar.org = kOrgRedTallow; liar.faction = 0; liar.transponder = Transponder::False;
    liar.falseName = "MV LUMEN"; liar.falseOrg = 1; liar.falseFaction = 0;
    const Claim lie = ReadTransponder(liar);
    CHECK(lie.present && lie.name == "MV LUMEN" && lie.org == 1 && lie.authority == 0);
    // Standing, layer by layer: the corporation or group, then the captain, then the faction.
    const auto standing = [](std::string name, int faction, int org) {
        Claim c; c.present = true; c.name = std::move(name); c.faction = faction; c.org = org;
        return ResolveStanding(c);
    };
    // VARRO MINING (friendly) under DOMINION (hostile): the corporation decides.
    auto r = standing("MV LUMEN", 0, 1);
    CHECK(r.standing == Standing::Friendly && std::string(r.layer) == "CORP");
    // No corporation, faction LIGA (neutral), the captain's old debt: the captain decides.
    r = standing("TV MERIDIAN", 1, -1);
    CHECK(r.standing == Standing::Hostile && std::string(r.layer) == "PERSONAL");
    // ORRIN FREIGHT (neutral), the skipper a friend of the captain: the corporation still decides.
    r = standing("HV CALDERA", 0, 0);
    CHECK(r.standing == Standing::Neutral && std::string(r.layer) == "CORP");
    // An illegal group is a group; nothing known: unknown.
    r = standing("RT ORSOLA", 1, kOrgRedTallow);
    CHECK(r.standing == Standing::Hostile && std::string(r.layer) == "GROUP");
    r = standing("PB NADIR", 2, -1);
    CHECK(r.standing == Standing::Friendly && std::string(r.layer) == "FACTION");
    CHECK(ResolveStanding(Claim{}).standing == Standing::Unknown && std::string(ResolveStanding(Claim{}).layer).empty());
    // The corridor's mix: corporate freight, independents, patrols and illegal ships in their shares.
    int corp = 0, free = 0, patrol = 0, illegal = 0, off_ = 0, falseTx = 0;
    for (int i = 0; i < 1000; ++i) {
        const double u = (i + 0.5) / 1000.0;
        const ShipTruth t = CorridorShip(u, u * 7.0 - std::floor(u * 7.0), u * 3.0 - std::floor(u * 3.0), u * 11.0 - std::floor(u * 11.0));
        CHECK(!t.name.empty());
        if (t.authority > 0) { ++patrol; CHECK(t.faction == kFactionPatrol && t.answers && t.transponder == Transponder::On); }
        else if (t.org == kOrgRedTallow) { ++illegal; CHECK(!t.answers && t.transponder != Transponder::On); off_ += t.transponder == Transponder::Off; falseTx += t.transponder == Transponder::False; }
        else if (t.org == kOrgFreeTraders) ++free;
        else { ++corp; CHECK(t.org >= 0 && t.org < kOrgCorporations && t.answers); }
    }
    CHECK(corp == 750 && free == 150 && patrol == 50 && illegal == 50 && off_ > 0 && falseTx > 0);
    // Hail replies: an answer to each message.
    CHECK(HailReply(honest, HailMessage::AskIntent) == "\"TRANSIT, BOUND FOR KESS\"" && HailReply(honest, HailMessage::WarnZone) == "\"ACKNOWLEDGED, KEEPING CLEAR\"");
    // The decision record: FIRING names the target, its standing and how old that knowledge is.
    EventLog log;
    ConsoleSnapshot rest;
    log.Observe(0.0, 0.1, rest);
    ConsoleSnapshot firing = rest;
    firing.firing = true;
    firing.requested = 150.0;
    firing.target = "T-0017 NEUTRAL CORP CLAIMED 12 s AGO";
    log.Observe(0.1, 0.1, firing);
    bool found = false;
    for (const auto& e : log.Entries()) found = found || e.text == "FIRING  T-0017 NEUTRAL CORP CLAIMED 12 s AGO  REQ 150/MIN  ALL";
    CHECK(found);
}

void SightConflictAndDecision() {
    // A camera sees the truth: the liar's hull, not its claim; an unmarked drone shows nothing.
    ShipTruth liar;
    liar.name = "RT LUMEN"; liar.org = kOrgRedTallow; liar.faction = 0; liar.transponder = Transponder::False;
    liar.falseName = "MV LUMEN"; liar.falseOrg = 1; liar.falseFaction = 0;
    const Claim claim = ReadTransponder(liar), seen = SightOf(liar);
    CHECK(seen.present && seen.name == "RT LUMEN" && seen.org == kOrgRedTallow && !SightOf(ShipTruth{}).present);
    CHECK(Conflicts(claim, seen) && !Conflicts(seen, seen) && !Conflicts(Claim{}, seen));
    // Radar only, then a claim, then a sighting that contradicts it: CONFLICT, no standing.
    CHECK(ResolveKnown(false, Claim{}, false, Claim{}, Decision::None).how == Known::Radar);
    auto k = ResolveKnown(true, claim, false, Claim{}, Decision::None);
    CHECK(k.how == Known::Claimed && k.standing.standing == Standing::Friendly && std::string(k.standing.layer) == "CORP");
    k = ResolveKnown(true, claim, true, seen, Decision::None);
    CHECK(k.how == Known::Conflict && k.standing.standing == Standing::Unknown);
    // CONFIRM: the sighting stands (hostile, by group). ACCEPT CLAIM: the claim stands.
    k = ResolveKnown(true, claim, true, seen, Decision::Confirmed);
    CHECK(k.how == Known::Seen && k.standing.standing == Standing::Hostile && std::string(k.standing.layer) == "GROUP");
    k = ResolveKnown(true, claim, true, seen, Decision::ClaimAccepted);
    CHECK(k.how == Known::Claimed && k.standing.standing == Standing::Friendly);
    // A sighting that agrees, or one with no claim to contradict, is simply seen.
    ShipTruth honest;
    honest.name = "FV MARROW"; honest.org = kOrgFreeTraders; honest.faction = 2; honest.transponder = Transponder::On;
    k = ResolveKnown(true, ReadTransponder(honest), true, SightOf(honest), Decision::None);
    CHECK(k.how == Known::Seen && k.standing.standing == Standing::Neutral && std::string(k.standing.layer) == "GROUP");
    ShipTruth dark = liar;
    dark.transponder = Transponder::Off;
    k = ResolveKnown(true, ReadTransponder(dark), true, SightOf(dark), Decision::None);
    CHECK(k.how == Known::Seen && k.standing.standing == Standing::Hostile);
    // An unmarked hull seen: seen, standing unknown.
    k = ResolveKnown(false, Claim{}, true, SightOf(ShipTruth{}), Decision::None);
    CHECK(k.how == Known::Seen && k.standing.standing == Standing::Unknown);
    CHECK(std::string(CameraRole(1)) == "TURRET" && std::string(CameraRole(2)) == "WIDE" && std::string(CameraRole(3)) == "TARGET" && kCamerasFitted == 3);
}

void AuthoredRelationsAndMix() {
    // The relations table is data: change a corporation's standing or the captain's relations and the
    // standing follows; an index outside the table resolves nothing.
    Catalog table = DefaultCatalog();
    Claim c; c.present = true; c.name = "MV LUMEN"; c.faction = 0; c.org = 1;
    CHECK(ResolveStanding(c, table).standing == Standing::Friendly);
    table.organisations[1].standing = Standing::Hostile;
    CHECK(ResolveStanding(c, table).standing == Standing::Hostile && ResolveStanding(c).standing == Standing::Friendly);
    Claim mer; mer.present = true; mer.name = "TV MERIDIAN"; mer.faction = 1;
    table.captain.clear();
    CHECK(ResolveStanding(mer, table).standing == Standing::Neutral && std::string(ResolveStanding(mer, table).layer) == "FACTION");
    table.captain.push_back({"TV MERIDIAN", Standing::Friendly});
    CHECK(ResolveStanding(mer, table).standing == Standing::Friendly && std::string(ResolveStanding(mer, table).layer) == "PERSONAL");
    Claim lost; lost.present = true; lost.name = "X"; lost.org = 42; lost.faction = 42;
    CHECK(ResolveStanding(lost, table).standing == Standing::Unknown);
    // The mix is data: all illegal, all lying; organisations by kind; patrols under the patrolling faction.
    TrafficMix pirates{0.0, 0.0, 0.0, 1.0, 1.0};
    for (int i = 0; i < 50; ++i) {
        const double u = (i + 0.5) / 50.0;
        const ShipTruth t = CorridorShip(u, u, u, u, DefaultCatalog(), pirates);
        CHECK(t.org == kOrgRedTallow && t.transponder == Transponder::False && t.falseOrg >= 0 && t.falseOrg < kOrgCorporations);
    }
    Catalog other = DefaultCatalog();
    other.factions[0].patrols = true;
    other.factions[1].patrols = false;
    const ShipTruth patrol = CorridorShip(0.5, 0.1, 0.9, 0.5, other, TrafficMix{0.0, 0.0, 1.0, 0.0, 0.0});
    CHECK(patrol.authority >= 1 && patrol.faction == 0);
    // A table without corporations gives corporate freight no organisation, never an invalid index.
    Catalog bare = DefaultCatalog();
    bare.organisations.clear();
    const ShipTruth freight = CorridorShip(0.1, 0.2, 0.3, 0.4, bare);
    CHECK(freight.org == -1 && ResolveStanding(ReadTransponder(freight), bare).layer == std::string("FACTION"));
}

void CorridorSpawning() {
    const auto bands = CorridorSpawnBands();
    // The named bands, contiguous out to the deep band, caps 1 to 5, groups from the medium band out.
    CHECK(bands.size() == 7 && bands.front().inner == 0.7 && bands.back().outer == 9000.0);
    for (std::size_t i = 1; i < bands.size(); ++i) CHECK(bands[i].inner == bands[i - 1].outer);
    for (const auto& b : bands) CHECK(b.birthThreshold >= 1 && b.birthThreshold <= 5 && b.groupMin == 1 && b.groupMax >= 1);
    CHECK(bands[4].groupMax == 3 && bands[5].groupMax == 4 && bands[6].groupMax == 4 && bands[6].birthThreshold == 1);
    CHECK(bands[0].interval == 20.0 && bands[6].interval == 7200.0);
    // Much sparser than the test range: births over an hour with nothing in the way.
    {
        auto timers = InitialSpawnTimers(bands);
        std::vector<int> births(bands.size(), 0), occupancy(bands.size(), 0);
        for (int step = 0; step < 35990; ++step)
            for (const int b : StepSpawnBands(timers, bands, occupancy, 0, 1000, 0.1).births) ++births[static_cast<std::size_t>(b)];
        CHECK(births[0] == 180 && births[3] == 12 && births[5] == 2 && births[6] == 0);
    }
    // Births to starboard (up), and traffic along the lane (horizontal: the bow to the left, +Y down).
    const pxPoint pivot{100.0, 200.0};
    for (int i = 0; i <= 10; ++i) {
        const pxPoint p = CorridorStart(pivot, 1000.0, i / 10.0);
        CHECK(std::abs(std::hypot(p.x - pivot.x, p.y - pivot.y) - 1000.0) < 1e-9);
        const double bearing = BowBearing(p.x - pivot.x, p.y - pivot.y) * 360.0 / kTwoPi;
        CHECK(bearing >= 10.0 - 1e-9 && bearing <= 170.0 + 1e-9 && p.y < pivot.y);
    }
    CHECK(std::abs(CorridorVelocity(true, 80.0).x + 80.0) < 1e-9 && std::abs(CorridorVelocity(false, 80.0).x - 80.0) < 1e-9 &&
          std::abs(CorridorVelocity(true, 80.0).y) < 1e-9);
    // A group keeps astern of its leader, `spacing` apart, staggered sideways.
    const pxPoint lead = GroupOffset(1, 0.0, -80.0, 700.0), second = GroupOffset(2, 0.0, -80.0, 700.0), third = GroupOffset(3, 0.0, -80.0, 700.0);
    CHECK(lead.x == 0.0 && lead.y == 0.0);
    CHECK(std::abs(second.y - 700.0) < 1e-9 && std::abs(third.y - 1400.0) < 1e-9 && second.x * third.x < 0.0);
}

} // namespace

int main() {
    Run("sensors: named bands, ARC, resolution and blobs", RadarBandsArcAndBlobs);
    Run("sensors: the neutral corridor's bands, births and lanes", CorridorSpawning);
    Run("sensors: transponder claims, standing layers, the corridor's mix, the decision record", IdentityClaimsAndStanding);
    Run("sensors: sight, conflict with the claim, CONFIRM and ACCEPT CLAIM", SightConflictAndDecision);
    Run("sensors: the relations table and the traffic mix are data", AuthoredRelationsAndMix);
    Run("workshop: draft isolation, material profiles, finite ranges and ordered spawn bands", [] {
        WorkshopDraft original;original.barrels.resize(3);original.spawners.push_back({});original.spawners[0].bands=DefaultSpawnBands();
        CHECK(original.Errors().empty());
        auto draft=original;
        CHECK(draft.Set(WorkshopDraft::Length,2.0,0,0,0,0));
        CHECK(original.barrels[0].length==1.6 && draft.barrels[0].length==2);
        CHECK(draft.Changes(original).size()==1);
        CHECK(!draft.Set(WorkshopDraft::GlobalCap,2.5,3,0,0,0));
        CHECK(!draft.Set(WorkshopDraft::Interval,std::numeric_limits<double>::quiet_NaN(),3,0,0,0));
        CHECK(!draft.Set(WorkshopDraft::InputPower,0,1,0,0,0));
        CHECK(draft.Set(WorkshopDraft::GlobalCap,0,3,0,0,0));
        CHECK(draft.Set(WorkshopDraft::Threshold,0,3,0,0,0));
        CHECK(draft.Errors().empty());
        CHECK(draft.Set(WorkshopDraft::Inner,.5,3,0,0,1));
        CHECK(!draft.Errors().empty());
        draft=original;draft.barrels[1].thickness=.4;
        CHECK(!draft.Errors().empty());
        draft=original;draft.Material(1,1);
        CHECK(draft.barrels[1].density<original.barrels[1].density);
        CHECK(draft.barrels[1].thermalMaterial.capacityScale<original.barrels[1].thermalMaterial.capacityScale);
        CHECK(draft.MaterialProfile(1)==1 && draft.MaterialProfile(0)==0);
        draft.capacity*=2;
        CHECK(draft.inputPower==original.inputPower);
    });
    Run("selection: priority, first spawned, unknown HP and stable ties", [] {
        const auto ids = [](const std::vector<TargetScore>& v) { std::vector<std::uint64_t> r; for (const auto& c : v) r.push_back(c.id); return r; };
        // {id, distance, health, healthKnown, local}
        const std::vector<TargetScore> base{{21, 62, 90, true, true}, {34, 35, 40, true, true}, {57, 88, 0, false, false}, {12, 70, 40, true, true}};
        auto c = base;
        RankTargets(c, TargetPriority::Closest, false);
        CHECK((ids(c) == std::vector<std::uint64_t>{34, 21, 12, 57}));
        RankTargets(c, TargetPriority::Farthest, false);
        CHECK((ids(c) == std::vector<std::uint64_t>{57, 12, 21, 34}));
        RankTargets(c, TargetPriority::HighestHealth, false);   // known first; equal HP: the oldest
        CHECK((ids(c) == std::vector<std::uint64_t>{21, 12, 34, 57}));
        RankTargets(c, TargetPriority::LowestHealth, false);    // unknown HP still ranks after known
        CHECK((ids(c) == std::vector<std::uint64_t>{12, 34, 21, 57}));
        // FIRST SPAWNED ON: the oldest wins, whatever the priority.
        for (const auto p : {TargetPriority::Closest, TargetPriority::Farthest, TargetPriority::HighestHealth, TargetPriority::LowestHealth}) {
            RankTargets(c, p, true);
            CHECK((ids(c) == std::vector<std::uint64_t>{12, 21, 34, 57}));
        }
        // All HP unknown: spawn order for the HP priorities; equal distances: the oldest.
        for (auto& t : c) { t.healthKnown = false; t.distance = 1; }
        RankTargets(c, TargetPriority::HighestHealth, false);
        CHECK((ids(c) == std::vector<std::uint64_t>{12, 21, 34, 57}));
        RankTargets(c, TargetPriority::LowestHealth, false);
        CHECK((ids(c) == std::vector<std::uint64_t>{12, 21, 34, 57}));
        RankTargets(c, TargetPriority::Farthest, false);
        CHECK((ids(c) == std::vector<std::uint64_t>{12, 21, 34, 57}));
    });
    Run("selection: source and range rules, radius within reach, movement fallback, auto fire gates only", [] {
        const double r0 = 1750.0, fullReach = 30.0 * r0;
        // Range: only with a radar source; L otherwise. Radius never beyond the reach.
        CHECK(EffectiveAcquisitionRange(TargetSource::Off, 3) == 0);
        CHECK(EffectiveAcquisitionRange(TargetSource::Local, 3) == 0);
        CHECK(EffectiveAcquisitionRange(TargetSource::Radar, 3) == 3);
        CHECK(EffectiveAcquisitionRange(TargetSource::Both, 5) == 5);
        const double expected[] = {0.0, r0, 5 * r0, 10 * r0, 20 * r0, 30 * r0};
        for (int r = 0; r < kAcquisitionRangeCount; ++r) {
            CHECK(std::abs(RequestedAcquisitionRadius(r0, r) - expected[r]) < 1e-9);
            CHECK(std::abs(AcquisitionRadius(r0, r, fullReach) - expected[r]) < 1e-9);
            CHECK(!AcquisitionBeyondReach(r0, r, fullReach));
        }
        CHECK(std::abs(AcquisitionRadius(r0, 5, 0.5 * fullReach) - 0.5 * fullReach) < 1e-9);
        CHECK(AcquisitionBeyondReach(r0, 5, 0.5 * fullReach) && !AcquisitionBeyondReach(r0, 3, 0.5 * fullReach));
        CHECK(AcquisitionRadius(r0, 2, 0.0) == 0.0 && AcquisitionBeyondReach(r0, 2, 0.0));
        CHECK(!AcquisitionBeyondReach(r0, 0, 0.0));
        // Sightings: {id, visible, contact, visibleDistance, contactDistance, health}
        const Sighting seen{1, true, false, 500, 0, 3};          // visible, not (yet) a contact
        const Sighting both{2, true, true, 600, 610, 3};          // visible and a contact
        const Sighting far{3, false, true, 0, 4000, 3};           // a contact out of sight, 4000 away
        TargetScore t;
        for (const auto source : {TargetSource::Off, TargetSource::Local}) {
            CHECK(Eligible(seen, source, 0, 0, t) && t.healthKnown && t.health == 3 && t.distance == 500);
            CHECK(Eligible(both, source, 0, 0, t) && t.healthKnown);
            CHECK(!Eligible(far, source, 0, 0, t));
        }
        // RADAR: radar knowledge only, never HP; a visible contact counts as a contact.
        CHECK(!Eligible(seen, TargetSource::Radar, 1, r0, t));
        CHECK(Eligible(both, TargetSource::Radar, 1, r0, t) && !t.healthKnown && t.distance == 610);
        CHECK(!Eligible(far, TargetSource::Radar, 1, r0, t));          // beyond R1
        CHECK(Eligible(far, TargetSource::Radar, 2, 5 * r0, t) && !t.healthKnown);
        CHECK(Eligible(both, TargetSource::Radar, 0, 0, t) && !Eligible(far, TargetSource::Radar, 0, 0, t)); // L: visible contacts only
        // BOTH: visible with HP, plus contacts not visible within the radius.
        CHECK(Eligible(seen, TargetSource::Both, 1, r0, t) && t.healthKnown);
        CHECK(Eligible(both, TargetSource::Both, 1, r0, t) && t.healthKnown && t.distance == 600);
        CHECK(!Eligible(far, TargetSource::Both, 1, r0, t) && Eligible(far, TargetSource::Both, 2, 5 * r0, t) && !t.healthKnown);
        CHECK(!Eligible(far, TargetSource::Both, 0, 0, t));
        // Movement: Automatic acts as Manual only while SOURCE is OFF; the setting itself is kept.
        CHECK(EffectiveMovement(MovementMode::Automatic, TargetSource::Off) == MovementMode::Manual);
        CHECK(EffectiveMovement(MovementMode::Automatic, TargetSource::Radar) == MovementMode::Automatic);
        CHECK(EffectiveMovement(MovementMode::TrackSelected, TargetSource::Off) == MovementMode::TrackSelected);
        // AUTO FIRE gates firing only.
        CHECK(!AutoFireEligible(AutoFire::Off, true, true));
        CHECK(AutoFireEligible(AutoFire::Visible, true, true) && !AutoFireEligible(AutoFire::Visible, false, true));
        CHECK(AutoFireEligible(AutoFire::VisibleAndRadar, false, true) && !AutoFireEligible(AutoFire::VisibleAndRadar, true, false));
    });
    Run("energy: depletion, net recharge and smooth recovery", EnergyDepletionRechargeRecovery);
    Run("energy: simultaneous demand, no negative reserve, ledger balances", EnergySimultaneousDemandLedger);
    Run("energy: supply loss keeps angle and velocity; smooth recovery", DriveSupplyLossKeepsMotion);
    Run("energy: heat is part of the draw, never charged twice", HeatIsPartOfDraw);
    Run("shots: faster projectiles cost more energy", ShotCostGrowsWithSpeed);
    Run("shots: shared size proxy and reference calibration", AmmunitionUsesOneSizeProxy);
    Run("cycle: sequential return then reload, energy f^k, governor and custom speeds, wear, jams, sustain lamps, protection", PoweredCadenceAndJam);
    Run("damping: accepted stroke work stays inside the shot heat budget", DampingUsesOneShotHeatBudget);
    Run("coolant: competing priorities, flow, return heat and electrical demand", ClosedCircuitSharesFlowAndConservesHeat);
    Run("thermal material: material and geometry contribute independently", ThermalMaterialAndGeometryAreIndependent);
    Run("radar: supplied power changes reach while display scale stays fixed", RadarReachUsesDeliveredPower);
    Run("shots: rejected events are atomic in All and Alt", RejectedShotAtomicity);
    Run("transmission: automatic shifting without hunting", AutomaticShiftingWithoutHunting);
    Run("transmission: shifts preserve angle and velocity", ShiftPreservesMotion);
    Run("transmission: degraded, disabled and inoperative gears", DegradedDisabledInoperativeGears);
    Run("transmission: a degraded gear is kept only while no alternative is in range", DegradedGearKeptOnlyWithoutAlternative);
    Run("transmission: disabling or failing the active/pending gear during a shift", DisableActiveOrPendingDuringShift);
    Run("transmission: no usable gear", NoUsableGear);
    Run("wear: precursors, determinism, no failure in normal operation", WearHasPrecursorsAndNoRandomFailure);
    Run("wear: a failing gear jams only under load", NaturalJamNeedsLoad);
    Run("maintenance: jam, prerequisites, repair, reconnect", JamMaintenanceAndReconnect);
    Run("motor: regulation semantics intact", RegulationSemanticsIntact);
    Run("radar: centre-safe log mapping, rings, labels, staleness", RadarLogMapping);
    Run("spawning: band frequencies, global cap, no backlog, birth-only thresholds", SpawnBandsFrequencyCapAndBacklog);
    Run("turntable: radar heat is small and timestep-stable", TurntableHeatTimestepStable);
    Run("shot heat: formula, radius to diameter, shares accounted once, cooling separate", ShotHeatFormulaAndShares);
    Run("stabilizer: combined (All) and successive (Alt) loading, hard stop, exact recovery", StabilizerLoadingAndRecovery);
    Run("stabilizer: no penetration under random firing, large steps and layout changes", StabilizerNonPenetration);
    Run("stabilizer: mass counted once with two and three cannons", StabilizerMassCountedOnce);
    Run("recoil line: heat redistribution conserves the shot budget with independent capacities", RecoilLineContactHeat);
    Run("absorber heat: exact network, conduction split, absorber > Turntable, anchor slowest and last", AbsorberNetworkExactAndOrdered);
    Run("hud: bar blocks in order, inside the view, exact at the reference, closing up without a block", HudRegionPlacement);
    Run("hud: the firing panel's LIMIT latch, window fill and power flow", FiringPanelReadings);
    Run("console: the event log's events, condition bands with hysteresis, settled LIMIT, bounded history", ConsoleEventLog);
    Run("wear: degraded barrels heat more and shoot slower, worn barrels sit out of the salvo", BarrelWearConsequences);
    Run("cooling force: flow capped, pump power and rejection follow the flow", CoolingForceLimitsFlow);
    Run("layouts: offsets, fit on a fixed Turntable, auto spacing, draft round trip, mass and inertia", LayoutsFitAndMass);
    Run("projectile speed: more energy, stronger recoil, more shot and absorber heat", ProjectileSpeedCostsEnergyRecoilAndHeat);
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
