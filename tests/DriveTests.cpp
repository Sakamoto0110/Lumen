// What turns a mount, against the numbers in the design document. No engine here either.

#include "TitanAssetData.hpp"
#include "sim/ShipSimulation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace {

using titan::ShipEvent;
using titan::Station;
using titan::TraverseDrive;

constexpr double kStep = 1.0 / 60.0;
constexpr double kDegree = weapons_lab::kTwoPi / 360.0;

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

titan::AxisSetup MainTurret() {
    return {titan_asset::kTraverseMassKg, titan_asset::kTraverseInertia, titan_asset::kTraversePowerWatts,
            titan_asset::kTraverseTorque, 188.0, titan_asset::kTurretReduction, 0.8, -180, 180};
}

bool There(const TraverseDrive& drive, double target) {
    return std::abs(weapons_lab::ShortestTurn(target, drive.Angle())) < 0.0035 && std::abs(drive.Rpm()) < 0.02;
}

double SecondsToTurn(TraverseDrive drive, double degrees) {
    for (int step = 1; step < 60 * 600; ++step) {
        drive.Step({0, degrees * kDegree}, kStep);
        if (There(drive, degrees * kDegree)) return step * kStep;
    }
    return -1.0;
}

// How many 90 degree turns, back and forth, before the gearbox jams. Negative: it does not.
int TurnsToJam(TraverseDrive drive) {
    int turns = 0;
    for (int step = 0; step < 60 * 3600; ++step) {
        const double target = turns % 2 == 0 ? 90.0 * kDegree : 0.0;
        drive.Step({0, target}, kStep);
        if (drive.Gears().jammed) return turns;
        if (There(drive, target)) ++turns;
    }
    return -1;
}

// The table of the design document: today's turret with one gear, up to 1.2 RPM.
void CheckInjectionTable() {
    struct Row { double power, injection; bool overload; double at30, at90; int jam; };
    constexpr std::array rows{Row{0.6, 0.0, false, 11.8, 22.2, -1}, Row{1.0, 0.5, false, 10.1, 18.7, 26},
                              Row{1.0, 1.0, false, 10.1, 18.6, 7}, Row{1.0, 0.5, true, 9.4, 18.0, 38}, Row{1.0, 1.0, true, 8.8, 17.2, 13}};
    for (const auto& row : rows) {
        titan::GearboxPart one;
        one.gears = {1.0};
        TraverseDrive drive(MainTurret(), one);
        drive.SetPower(row.power);
        drive.SetInjection(row.injection);
        drive.SetOverload(row.overload);
        drive.SetRequestedRpm(1.2);
        Check(std::abs(SecondsToTurn(drive, 30) - row.at30) < 0.15 && std::abs(SecondsToTurn(drive, 90) - row.at90) < 0.15,
              "The turret does not turn as fast as the design document says");
        Check(std::abs(TurnsToJam(drive) - row.jam) <= 2, "The gearbox does not wear as the design document says");
    }
}

void CheckGearChoice() {
    // At full injection the low gears only strain the gearbox: without them the turn is as fast, and wears far less.
    const auto run = [](int without) {
        TraverseDrive drive(MainTurret());
        drive.SetInjection(1.0);
        drive.SetRequestedRpm(3.0);
        for (int gear = 0; gear < without; ++gear) drive.EnableGear(static_cast<std::size_t>(gear), false);
        const double seconds = SecondsToTurn(drive, 170);
        for (int step = 0; step < seconds / kStep; ++step) drive.Step({0, 170 * kDegree}, kStep);
        double worn = 0.0;
        for (const auto& gear : drive.Gears().gears) worn = std::max(worn, 1.0 - gear.health);
        return std::array{seconds, worn, drive.MotorTemperature().celsius};
    };
    const auto all = run(0), high = run(2);
    Check(high[0] < 1.05 * all[0] && high[1] < 0.25 * all[1] && high[2] > all[2] + 20.0,
          "The choice of gears does not trade wear for heat");
}

// The screen of the motor shows where the electricity goes: nothing may be missing from it.
void CheckFlow() {
    for (const double injection : {0.0, 1.0}) {
        TraverseDrive drive(MainTurret());
        drive.SetInjection(injection);
        drive.SetOverload(injection > 0.0);
        double strongest = 0.0, braked = 0.0;
        for (int step = 0; step < 1800; ++step) {
            drive.Step({step < 1200 ? 1 : 0, {}}, kStep);
            const auto flow = drive.Flow();
            const double out = flow.motorHeat + flow.gearHeat + flow.friction + flow.speedingUp;
            Check(std::abs(out - flow.electric) <= 1e-6 * drive.RatedWatts(), "Electricity appeared or vanished inside the motor");
            Check(flow.motorHeat >= 0.0 && flow.gearHeat >= 0.0 && flow.friction >= 0.0 && flow.speedingUp >= -1e-6 * drive.RatedWatts(),
                  "A part of the motor's power is negative");
            if (flow.gear >= 0) {
                Check(flow.turretTorque <= drive.TorqueAt(static_cast<std::size_t>(flow.gear), 0.0) * (1.0 + 1e-9), "The turret has more torque than its gear can give");
                Check(std::abs(flow.motorRpm - flow.ratio * flow.turretRpm) < 1e-9, "The gearbox changed the speed by more than its ratio");
            }
            strongest = std::max(strongest, flow.speedingUp);
            braked = std::max(braked, flow.braking);
        }
        Check(strongest > 0.5 * drive.RatedWatts() && braked > drive.RatedWatts(), "The turn and its braking do not show");
        Check(drive.TorqueAt(0, 0.0) > drive.TorqueAt(3, 0.0) && drive.TorqueAt(0, TraverseDrive::kMaxRpm) == 0.0, "The gears' curves are wrong");
        // With the gearbox locked, injection holds the same torque for longer. Unlocked, it also gives more of it.
        const auto plain = drive.TorqueCurve(0, 0.0, 49), half = drive.TorqueCurve(0, 0.5, 49), full = drive.TorqueCurve(0, 1.0, 49);
        Check(plain[24] < half[24] && half[24] < full[24] && full.back() == 0.0, "Injection does not lift the curve of the motor");
        Check(injection > 0.0 ? full[0] > 2.0 * drive.RatedTorque() : full[0] == drive.RatedTorque(), "The gearbox's lock does not hold the curve");
        const auto now = drive.TorqueCurve(0, injection, 49);
        Check(now[0] == drive.TorqueAt(0, 0.0) && now[16] == drive.TorqueAt(0, 1.0), "The curve is not the one the drive follows");
        drive.EnableGear(1, false);
        Check(drive.TorqueAt(1, 0.0) == 0.0 && drive.TorqueCurve(1, 0.0, 49)[0] == 0.0, "A gear that is out still pulls");
    }
}

void CheckBrakeAndRepair() {
    TraverseDrive drive(MainTurret());
    for (int step = 0; step < 720; ++step) drive.Step({1, {}}, kStep);
    const double from = drive.Angle();
    Check(drive.Rpm() > 0.75 && !drive.StartRepair(), "A repair started with the turret turning");
    Check(drive.Couple(false), "The gearbox did not disconnect");
    double seconds = 0.0;
    for (; drive.Rpm() > 0.0 && seconds < 60.0; seconds += kStep) drive.Step({1, {}}, kStep);
    const double swept = (drive.Angle() - from) / kDegree;
    Check(drive.BrakeDropped() && seconds > 2.5 && seconds < 4.0 && swept > 5.0 && swept < 10.0,
          "The brake did not drop and stop the turret in about 3 seconds and 8 degrees");
    Check(!drive.StartRepair(), "A repair started with nothing to repair");

    // Jammed: held, and the only way back is to disconnect, repair and connect.
    // The automatic gearbox avoids a worn gear while it has another, so this one is left alone.
    drive.Couple(true);
    for (std::size_t gear = 1; gear < titan::kGearCount; ++gear) drive.EnableGear(gear, false);
    drive.WearGear(0, 0.151);
    drive.SetInjection(1.0);
    for (int step = 0; step < 600 && !drive.Gears().jammed; ++step) drive.Step({-1, {}}, kStep);
    Check(drive.Gears().jammed, "A worn gear under load did not jam");
    for (int step = 0; step < 600; ++step) drive.Step({-1, {}}, kStep);
    const double held = drive.Angle();
    drive.Step({-1, {}}, kStep);
    Check(drive.BrakeDropped() && drive.Rpm() == 0.0 && drive.Angle() == held, "A jammed turret kept moving");
    Check(!drive.StartRepair() && drive.Couple(false) && drive.StartRepair() && !drive.Couple(true), "The repair did not ask for its conditions");
    for (int step = 0; step < 60 * 41; ++step) drive.Step({}, kStep);
    Check(!drive.Gears().jammed && drive.Gears().gears[0].health == 1.0 && drive.Couple(true), "The repair did not restore the gear");
    for (int step = 0; step < 300; ++step) drive.Step({-1, {}}, kStep);
    Check(!drive.BrakeDropped() && drive.Rpm() < 0.0, "The repaired turret does not turn");
}

void CheckGearboxWithoutOverload() {
    titan::GearboxPart plain;
    plain.overloadCapable = false;
    TraverseDrive drive(MainTurret(), plain);
    Check(!drive.SetOverload(true), "A gearbox without overload accepted it");
    for (int step = 0; step < 300; ++step) drive.Step({1, {}}, kStep);
    Check(!drive.Gears().disconnected, "The gearbox let go at full power without injection");
    drive.SetInjection(0.5);
    for (int step = 0; step < 300; ++step) drive.Step({-1, {}}, kStep);
    Check(drive.Gears().disconnected && drive.BrakeDropped(), "The gearbox did not let go past its strain");
}

void CheckInsideTheShip() {
    titan::ShipSetup setup{{titan::MountSetup{MainTurret(), MainTurret(), {}, {}}, titan::MountSetup{MainTurret(), MainTurret(), {}, {}},
                            titan::MountSetup{MainTurret(), MainTurret(), {}, {}}, titan::MountSetup{MainTurret(), MainTurret(), {}, {}}}, 0.007};
    titan::AddTwoDistributors(setup);
    titan::ShipSimulation ship;
    ship.Reset(setup, {});
    titan::ShipOrders orders;
    std::vector<ShipEvent> log;
    const auto run = [&](double seconds) {
        for (int step = 0; step < std::lround(seconds / kStep); ++step) {
            ship.Step(orders, kStep);
            log.insert(log.end(), ship.Events().begin(), ship.Events().end());
        }
    };
    const auto count = [&](ShipEvent::Kind kind) { return std::ranges::count(log, kind, &ShipEvent::kind); };

    // All the way round, past half a turn.
    orders.aim[0] = {1, 0};
    double swept = 0.0, last = 0.0;
    for (int second = 0; second < 90; ++second) {
        run(1.0);
        const double angle = ship.MountAt(0).traverse.Angle();
        swept += weapons_lab::ShortestTurn(last, angle);
        last = angle;
    }
    Check(swept > 1.1 * weapons_lab::kTwoPi, "The turret stops before it goes all the way round");

    // Injection is a load of its own, and cutting it takes it away from the motor.
    ship.Submit(titan::SetRequestedRpm{Station::MainStarboard, 3.0});
    ship.Submit(titan::SetInjection{Station::MainStarboard, 1.0});
    run(2.0);
    const auto injection = static_cast<std::size_t>(titan::ShipLoad::Injection);
    Check(ship.Power().LoadAt(injection).demandWatts > 0.0 && ship.MountAt(0).traverse.Strain() > 1.0, "Injection draws nothing");
    ship.Submit(titan::CutLoads{titan::LoadGroup::Injection, true});
    run(2.0);
    Check(ship.Power().LoadAt(injection).demandWatts == 0.0 && ship.MountAt(0).traverse.Controls().injection == 1.0,
          "Cutting the injection did not reach the motor");

    ship.Submit(titan::CoupleGearbox{Station::MainStarboard, false});
    run(10.0);
    ship.Submit(titan::RepairGearbox{Station::MainPort});
    ship.Submit(titan::SetInjection{Station::TopGun, 1.0});
    run(kStep);
    Check(ship.MountAt(0).traverse.Rpm() == 0.0 && count(ShipEvent::Kind::BrakeDropped) == 1 &&
          count(ShipEvent::Kind::DriveOrderRefused) == 2, "The ship did not report the brake or the refused orders");
    ship.Submit(titan::CoupleGearbox{Station::MainStarboard, true});
    run(3.0);
    Check(count(ShipEvent::Kind::BrakeReleased) == 1 && ship.MountAt(0).traverse.Rpm() > 0.0, "The brake was not released");
}

} // namespace

void CheckDrive() {
    CheckInjectionTable();
    CheckGearChoice();
    CheckFlow();
    CheckBrakeAndRepair();
    CheckGearboxWithoutOverload();
    CheckInsideTheShip();
}
