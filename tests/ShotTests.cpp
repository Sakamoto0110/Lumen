// From a contact to the result of a shot, against the rules of the design document. No engine here either.

#include "TitanAssetData.hpp"
#include "sim/ShipSimulation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

using titan::FireDirector;
using titan::Impact;
using titan::LockMode;
using titan::RadarMode;
using titan::RadarSimulation;
using titan::ShipEvent;
using titan::SolutionState;
using titan::Station;

constexpr double kStep = 1.0 / 60.0;
constexpr auto kMain = Station::MainStarboard;
// The real main turret on the right side, as the export gives it.
const titan::WeaponGeometry kStarboard{{1100.0, 0.0, -920.0}, {0.0, 0.0, -1.0}, {0.0, -1.0, 0.0},
                                       titan::Unit({-0.55238, 0.0, -0.833592})};

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

// Off the right side and a little ahead, inside the turret's cone.
titan::ContactTrack Far(double rangeKm = 1'000'000.0, std::array<double, 3> velocity = {-8.0, 0.5, 15.0}) {
    return {.positionKm = {0.82 * rangeKm, 0.05 * rangeKm, 0.57 * rangeKm}, .velocityKmPerSecond = velocity};
}

class Ship {
public:
    explicit Ship(std::vector<titan::ContactTrack> contacts = {Far()}) {
        const titan::AxisSetup traverse{titan_asset::kTraverseMassKg, titan_asset::kTraverseInertia, titan_asset::kTraversePowerWatts,
                                        titan_asset::kTraverseTorque, 188.0, titan_asset::kTurretReduction, 0.8, -180, 180};
        auto elevation = traverse;
        elevation.lowDegrees = -30;
        elevation.highDegrees = 25;
        const titan::MountSetup main{traverse, elevation, {}, {3, 6, 1800}};
        titan::ShipSetup setup{{main, main, main, main}, 0.007};
        titan::AddTwoDistributors(setup);
        simulation.Reset(setup, contacts);
        simulation.ConfigureWeapon(kMain, kStarboard);
        Do(titan::ArmGuns{kMain, true});
    }

    void Run(double seconds, const std::function<void()>& every = {}) {
        for (int step = 0; step < std::lround(seconds / kStep); ++step) {
            simulation.Step(orders, kStep);
            log.insert(log.end(), simulation.Events().begin(), simulation.Events().end());
            for (const auto& impact : simulation.Director().Impacts()) impacts.push_back(impact.result);
            if (every) every();
        }
    }
    template<class Command> void Do(const Command& command) { simulation.Submit(command); }
    int Count(ShipEvent::Kind kind) const { return static_cast<int>(std::ranges::count(log, kind, &ShipEvent::kind)); }
    int Results(Impact::Result result) const { return static_cast<int>(std::ranges::count(impacts, result)); }
    SolutionState State() const { return simulation.Director().State(); }
    // Sweeps until the contact shows, and picks it.
    void Pick() {
        Run(14.0);
        Do(titan::SelectNextContact{});
        Run(kStep);
        Check(simulation.Director().Target().has_value(), "The radar found nothing to pick");
    }
    void LockOn() {
        Pick();
        Do(titan::SetRadarMode{RadarMode::Track});
        Run(3.0);
        Do(titan::SetLock{kMain, LockMode::Solution});
        Run(60.0, [&] { if (State() == SolutionState::Valid) return; });
    }

    titan::ShipSimulation simulation;
    titan::ShipOrders orders;
    std::vector<ShipEvent> log;
    std::vector<Impact::Result> impacts;
};

void CheckGeometry() {
    std::mt19937 random(3);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    int tried = 0;
    for (int index = 0; index < 400; ++index) {
        const auto wanted = titan::Unit({unit(random), unit(random), unit(random)});
        const double pitch = 0.5 * unit(random);
        const auto angles = kStarboard.Aim(wanted, pitch);
        if (std::abs(angles.elevation) > 1.2) continue;
        ++tried;
        Check(titan::AngleBetween(kStarboard.Direction(angles, pitch), wanted) < 1e-6, "The angles do not point the barrel where it was asked");
    }
    Check(tried > 200, "The geometry was hardly tried");
    const auto raised = kStarboard.Direction({0.0, 0.2}, 0.0);
    Check(titan::Dot(raised, kStarboard.traverseAxis) > titan::Dot(kStarboard.barrel, kStarboard.traverseAxis),
          "Raising the barrel does not move it away from the hull");
}

// The two tables of the design document, section 4.1.
void CheckNoticeTable() {
    const auto noticed = [](double flight, int rounds, double left) {
        int count = 0;
        constexpr int draws = 100'000;
        for (int index = 0; index < draws; ++index) count += FireDirector::NoticedBefore(flight, rounds, (index + 0.5) / draws) >= left;
        return 100.0 * count / draws;
    };
    struct Row { double flight; int rounds; double left; double percent; };
    for (const auto& row : {Row{30, 1, 25, 2}, Row{30, 1, 15, 10}, Row{30, 1, 7, 28}, Row{30, 1, 3, 59}, Row{30, 1, 1, 94},
                            Row{30, 3, 7, 63}, Row{30, 5, 7, 81}, Row{15, 1, 7, 11}, Row{15, 3, 7, 29}, Row{15, 5, 7, 44}, Row{15, 20, 7, 90}}) {
        Check(std::abs(noticed(row.flight, row.rounds, row.left) - row.percent) < 1.0, "A salvo is not noticed as often as the design document says");
    }
    // A contact that runs away faster than the round is never met, and one that comes closer that fast is.
    Check(!titan::Intercept({1000, 0, 0}, {120, 0, 0}, 100.0) && titan::Intercept({1000, 0, 0}, {-120, 0, 0}, 100.0) &&
          !titan::Intercept({0, 0, 0}, {1, 0, 0}, 100.0), "The intercept does not tell what can be met");
    const double nominal = FireDirector::FlightSeconds(1e6, 1.0);
    Check(nominal > 15.0 && nominal < 30.0 && FireDirector::FlightSeconds(1e6, 1.5) < nominal, "The flight to one million km is not 15 to 30 s");
}

void CheckTrackAndAge() {
    Ship ship;
    ship.Do(titan::SetRadarMode{RadarMode::Track});
    ship.Run(kStep);
    Check(ship.State() == SolutionState::None && !ship.simulation.Director().Tracking(), "TRACK started with no target");
    // The switch is already there, so the target is tracked as soon as it is picked.
    ship.Pick();
    ship.Run(2.0);
    Check(ship.State() == SolutionState::None, "TRACK gave a solution at once");
    ship.Run(1.0);
    Check(ship.State() == SolutionState::Valid, "TRACK did not give a solution in three seconds");

    ship.Do(titan::SetRadarMode{RadarMode::Standby});
    ship.Do(titan::SetLock{kMain, LockMode::Solution});
    ship.Run(9.0);
    Check(ship.State() == SolutionState::Sure && ship.simulation.MountAt(0).lock == LockMode::Solution, "A fresh solution did not hold the lock");
    ship.Run(9.0);
    Check(ship.State() == SolutionState::Unsure && ship.simulation.MountAt(0).lock == LockMode::Solution, "The solution aged too fast");
    ship.Run(3.0);
    Check(ship.State() == SolutionState::Expired && ship.simulation.MountAt(0).lock == LockMode::Off &&
          ship.Count(ShipEvent::Kind::LockLost) == 1, "An expired solution kept the lock");
    ship.Do(titan::SetLock{kMain, LockMode::Solution});
    ship.Do(titan::SetLock{Station::TopGun, LockMode::Target});
    ship.Run(kStep);
    Check(ship.Count(ShipEvent::Kind::LockRefused) == 2, "An expired solution or a big gun took a lock");
    ship.Do(titan::SetLock{kMain, LockMode::Target});
    ship.Run(kStep);
    Check(ship.simulation.MountAt(0).lock == LockMode::Target, "What was read did not stay good enough to follow the target");

    // The 15 seconds add up over every time it was lit.
    Check(ship.Count(ShipEvent::Kind::TargetAlerted) == 0, "The target noticed a short TRACK");
    ship.Do(titan::SetRadarMode{RadarMode::Search});
    for (int time = 0; time < 5; ++time) {
        ship.Do(titan::SetRadarMode{RadarMode::Track});
        ship.Run(2.6);
        ship.Do(titan::SetRadarMode{RadarMode::Search});
        ship.Run(5.0);
    }
    Check(ship.Count(ShipEvent::Kind::TargetAlerted) == 1, "Fifteen seconds of TRACK in pieces went unnoticed");
}

void CheckStare() {
    Ship near({Far(100'000.0)}), mid({Far(300'000.0)}), distant({Far(1'000'000.0)});
    for (auto* ship : {&near, &mid, &distant}) {
        ship->Pick();
        ship->Do(titan::SetRadarMode{RadarMode::Stare});
        ship->Run(27.0);
    }
    Check(mid.State() == SolutionState::Valid && near.State() == SolutionState::None && distant.State() == SolutionState::None,
          "STARE does not take longer up close, or works at any range");
    near.Run(25.0);
    Check(near.State() == SolutionState::Valid && near.Count(ShipEvent::Kind::TargetAlerted) == 0, "STARE failed up close, or was noticed");
    Check(!mid.simulation.RadarOn() && mid.simulation.Radar().Echoes().empty(), "STARE was not silent");
    Ship asked;
    asked.Pick();
    asked.Do(titan::InterrogateContact{});
    asked.Run(15.0);
    Check(asked.Count(ShipEvent::Kind::TargetAlerted) == 1, "An interrogated target did not notice the ping");
}

void CheckAHitAndAMiss() {
    Ship ship;
    ship.LockOn();
    const auto aim = ship.simulation.AimOf(kMain);
    Check(aim && aim->inArc && aim->errorDegrees < FireDirector::kAlignedDegrees, "LOCK SOLUTION did not bring the turret onto the solution");
    Check(titan::AngleBetween(aim->solution.direction, aim->solution.toTarget) > 0.05, "The solution does not lead a crossing target");
    ship.orders.fire[0] = true;
    ship.Run(kStep);
    ship.orders.fire[0] = false;
    Check(ship.simulation.Director().Rounds().size() == 3, "The salvo did not leave with three rounds");
    const double flight = ship.simulation.Director().Rounds().front().flightSeconds;
    ship.Run(flight - 1.0);
    Check(ship.impacts.empty(), "The rounds arrived early");
    ship.Run(2.0);
    Check(ship.impacts.size() == 3 && ship.Count(ShipEvent::Kind::RoundHit) + ship.Count(ShipEvent::Kind::RoundMissed) == 3,
          "Not every round had a result");

    // On the other side of the ship: the turret turns toward it, and cannot reach it.
    auto across = Far();
    across.positionKm[0] = -across.positionKm[0];
    Ship behind({across});
    behind.LockOn();
    const auto blocked = behind.simulation.AimOf(kMain);
    Check(blocked && !blocked->inArc && blocked->errorDegrees > 10.0, "A target behind the hull was reported within the turret's arc");

    // Pointed anywhere else, the same shot goes wide.
    Ship wide;
    wide.Pick();
    wide.Do(titan::SetRadarMode{RadarMode::Track});
    wide.Run(3.0);
    wide.orders.fire[0] = true;
    wide.Run(kStep);
    wide.orders.fire[0] = false;
    wide.Run(40.0);
    Check(wide.Results(Impact::Result::Wide) == 3, "A shot away from the solution did not go wide");
}

// Many single salvos, each from a fresh start: how often they hit follows the notice table.
void CheckOddsAndEvasion() {
    int hits = 0, evaded = 0, fired = 0;
    Ship ship;
    ship.LockOn();
    for (int salvo = 0; salvo < 60; ++salvo) {
        ship.orders.fire[0] = true;
        ship.Run(kStep);
        ship.orders.fire[0] = false;
        ship.Run(35.0);
    }
    fired = static_cast<int>(ship.impacts.size());
    hits = ship.Results(Impact::Result::Hit);
    evaded = ship.Results(Impact::Result::Evaded);
    // Three rounds are noticed in time about 57% of the times at this range, and then most of them are dodged.
    Check(fired >= 170 && hits > 0.35 * fired && hits < 0.75 * fired && evaded > 0.2 * fired, "The odds of a salvo are far from the design document's");
    Check(ship.Results(Impact::Result::Outdated) == 0, "A solution under TRACK did not follow the target's change of course");

    // With the sensors off, a target that changed course makes the old solution worthless.
    Ship blind;
    blind.LockOn();
    blind.Do(titan::SetSalvoMode{kMain, weapons_lab::SalvoMode::Alt});
    blind.Do(titan::SetCadence{kMain, 1.0});
    blind.Do(titan::SetRadarMode{RadarMode::Search});
    blind.orders.fire[0] = true;
    blind.Run(70.0);
    Check(blind.Results(Impact::Result::Outdated) + blind.Results(Impact::Result::Evaded) > 0 &&
          blind.simulation.Director().Alerted(*blind.simulation.Director().Target()), "A long burst was never noticed");

    Ship again;
    again.LockOn();
    again.orders.fire[0] = true;
    again.Run(30.0);
    Ship same;
    same.LockOn();
    same.orders.fire[0] = true;
    same.Run(30.0);
    Check(again.impacts == same.impacts && !again.impacts.empty(), "The same shot gave two different results");
}

void CheckFineAimAndPitch() {
    Ship ship;
    ship.orders.aim[0] = {1, 0};
    ship.Run(12.0);
    const double free = ship.simulation.MountAt(0).traverse.Rpm();
    ship.orders.counter[0].traverse = 0.7;
    ship.Run(6.0);
    const double fine = ship.simulation.MountAt(0).traverse.Rpm();
    ship.orders.counter[0].traverse = 1.0;
    ship.Run(6.0);
    Check(free > 0.75 && fine > 0.0 && fine < 0.15 * free && ship.simulation.MountAt(0).traverse.Rpm() == 0.0,
          "The left stick does not slow the turret down, or does not hold it");
    // It weighs more than the right stick: half a pull takes most of the movement away, and a full one stops the turret
    // in less than half the time that letting go does.
    const auto stopping = [](bool pull) {
        Ship turning;
        turning.orders.aim[0] = {1, 0};
        turning.Run(12.0);
        if (pull) turning.orders.counter[0].traverse = 1.0;
        else turning.orders.aim[0] = {};
        double seconds = 0.0;
        turning.Run(6.0, [&] { if (turning.simulation.MountAt(0).traverse.Rpm() > 0.0) seconds += kStep; });
        return seconds;
    };
    Check(titan::Counterweight::Left(0.5) < 0.15 && stopping(true) < 0.5 * stopping(false),
          "The counterweight does not outweigh the right stick");
    // Each axis on its own, and nothing to push against on its own.
    ship.orders.aim[0] = {1, 1};
    ship.Run(3.0);
    Check(ship.simulation.MountAt(0).traverse.Rpm() == 0.0 && ship.simulation.MountAt(0).elevation.Rpm() > 0.0,
          "Holding one axis held the other");
    Ship alone;
    alone.orders.counter[0] = {0.7, 0.7};
    alone.Run(3.0);
    Check(alone.simulation.MountAt(0).traverse.Angle() == 0.0 && alone.simulation.MountAt(0).elevation.Angle() == 0.0,
          "The counterweight moved the turret on its own");

    // The lock holds while the ship pitches under it.
    Ship pitching;
    pitching.LockOn();
    pitching.orders.pitchRadians = 0.15;
    double worst = 0.0;
    pitching.Run(30.0, [&] {
        if (const auto aim = pitching.simulation.AimOf(kMain)) worst = std::max(worst, aim->errorDegrees);
    });
    const auto aim = pitching.simulation.AimOf(kMain);
    Check(aim && aim->errorDegrees < FireDirector::kAlignedDegrees && worst < 5.0, "The lock was lost while the ship pitched");
    // The stick wins while it is held, and the lock takes over again.
    pitching.orders.aim[0] = {-1, 0};
    pitching.Run(3.0);
    Check(pitching.simulation.AimOf(kMain)->errorDegrees > 1.0, "The stick did not move a locked turret");
    pitching.orders.aim[0] = {};
    pitching.Run(30.0);
    Check(pitching.simulation.AimOf(kMain)->errorDegrees < FireDirector::kAlignedDegrees, "The lock did not take over again");
}

void CheckRadarArcAndReach() {
    const std::array contacts{titan::ContactTrack{.positionKm = {50'000, 0, 0}}, titan::ContactTrack{.positionKm = {-50'000, 0, 0}},
                              titan::ContactTrack{.positionKm = {1'500'000, 0, 100'000}}};
    RadarSimulation radar;
    radar.Reset(contacts);
    radar.SetArc(RadarSimulation::Arc::Starboard);
    int refreshed = 0;
    double last = -1.0;
    for (int step = 0; step < 60 * 40; ++step) {
        radar.Step(kStep);
        Check(radar.BeamDegrees() < 180.0 + 1e-6, "The beam left its arc");
        const auto echo = std::ranges::find(radar.Echoes(), 1, &titan::RadarEcho::id);
        if (echo != radar.Echoes().end() && echo->sampledAt != last) { last = echo->sampledAt; ++refreshed; }
    }
    Check(refreshed >= 19 && refreshed <= 21, "Half the arc does not come round twice as often");
    Check(std::ranges::none_of(radar.Echoes(), [](const auto& echo) { return echo.id == 2; }), "The radar saw outside its arc");
    radar.SetArc(RadarSimulation::Arc::Full);
    radar.SetPowerShare(0.5);
    for (int step = 0; step < 60 * 40; ++step) radar.Step(kStep);
    Check(radar.Echoes().size() == 2 && radar.ReachKm() == 1'000'000.0, "Half the power does not give half the range");
}

} // namespace

void CheckShots() {
    CheckGeometry();
    CheckNoticeTable();
    CheckTrackAndAge();
    CheckStare();
    CheckAHitAndAMiss();
    CheckOddsAndEvasion();
    CheckFineAimAndPitch();
    CheckRadarArcAndReach();
}
