// The big guns and the hydraulics that move them. No engine here either.

#include "TitanAssetData.hpp"
#include "sim/ShipSimulation.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <vector>

namespace {

using titan::BigGun;
using titan::FireLimit;
using titan::ShipEvent;
using titan::Station;

constexpr double kStep = 1.0 / 60.0;
constexpr auto kTop = Station::TopGun;
constexpr std::size_t kTopIndex = static_cast<std::size_t>(kTop);
constexpr titan::BigGunSetup kGun{-30, 30, 2, 40, 5, -5, 50};
// On top of the bow, firing ahead.
const titan::WeaponGeometry kAhead{{-900.0, 300.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, -1.0}, titan::Unit({-1.0, 0.03, 0.0})};

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

class Ship {
public:
    Ship() {
        const titan::AxisSetup axis{titan_asset::kTraverseMassKg, titan_asset::kTraverseInertia, titan_asset::kTraversePowerWatts,
                                    titan_asset::kTraverseTorque, 188.0, titan_asset::kTurretReduction, 0.8, -180, 180};
        const titan::MountSetup main{axis, axis, {}, {}};
        titan::ShipSetup setup{{main, main, main, main}, 0.007};
        titan::AddTwoDistributors(setup);
        const std::vector contacts{titan::ContactTrack{.positionKm = {120'000, 40'000, 700'000}, .velocityKmPerSecond = {2, 0, -1}}};
        simulation.Reset(setup, contacts);
        simulation.ConfigureGun(kTop, kGun);
        simulation.ConfigureWeapon(kTop, kAhead);
        Do(titan::ToggleGunInstallation{kTop});
        Do(titan::OrderGunExtension{kTop, true});
        Do(titan::ArmGuns{kTop, true});
    }
    void Run(double seconds, const std::function<void()>& every = {}) {
        for (int step = 0; step < std::lround(seconds / kStep); ++step) {
            simulation.Step(orders, kStep);
            log.insert(log.end(), simulation.Events().begin(), simulation.Events().end());
            shots += static_cast<int>(simulation.Shots().size());
            if (every) every();
        }
    }
    template<class Command> void Do(const Command& command) { simulation.Submit(command); }
    const BigGun& Gun() const { return simulation.GunAt(kTop); }
    int Count(ShipEvent::Kind kind) const { return static_cast<int>(std::ranges::count(log, kind, &ShipEvent::kind)); }

    titan::ShipSimulation simulation;
    titan::ShipOrders orders;
    std::vector<ShipEvent> log;
    int shots = 0;
};

void CheckOneShotAtATime() {
    Ship ship;
    ship.orders.fire[kTopIndex] = true;
    ship.Run(1.0);
    Check(ship.shots == 0 && ship.simulation.LimitOf(kTop) == FireLimit::NotExtended, "The gun fired inside the hull");
    ship.Run(5.0);
    Check(ship.shots == 1 && ship.simulation.Charge(kTop) < 0.1, "The shot did not take the whole bank");
    double second = 0.0, clock = 0.0;
    ship.Run(420.0, [&] {
        clock += kStep;
        if (ship.shots == 2 && second == 0.0) second = clock;
    });
    Check(ship.shots == 2 && second > 285.0 && second < 305.0, "The bank does not take about five minutes to charge");
    Check(ship.Gun().Magazine() < 50, "The hoists did not bring up another round");
}

void CheckItMovesByPressure() {
    Ship ship;
    ship.Run(3.0);
    ship.orders.aim[kTopIndex] = {1, 0};
    ship.Run(0.5);
    const double early = ship.Gun().TraverseDegrees();
    ship.Run(3.0);
    ship.orders.aim[kTopIndex] = {};
    const double released = ship.Gun().TraverseDegrees();
    ship.Run(3.0);
    Check(early < 0.5 && ship.Gun().TraverseDegrees() > released + 1.0 && ship.Gun().Moving() == 0.0,
          "The gun does not gather speed and drift to a stop");

    // Without pumps, what is left in the accumulator moves it, slower and slower, and then not at all.
    for (std::size_t pump : {0, 1}) ship.Do(titan::SetHydraulicPump{pump, false});
    double slowest = 1.0;
    ship.Run(90.0, [&] {
        const double at = ship.Gun().TraverseDegrees();
        if (at >= 29.0) ship.orders.aim[kTopIndex] = {-1, 0};
        if (at <= -29.0 || ship.orders.aim[kTopIndex].traverse == 0) ship.orders.aim[kTopIndex] = {1, 0};
        slowest = std::min(slowest, ship.simulation.Pressure().Pressure(kTopIndex));
    });
    const double stopped = ship.Gun().TraverseDegrees();
    ship.Run(5.0);
    Check(slowest == 0.0 && std::abs(ship.Gun().TraverseDegrees() - stopped) < 0.01, "The gun kept moving without pressure");
}

void CheckTheLastShot() {
    // The whole ship out: the turrets stop, and the top gun still has one shot.
    Ship ship;
    ship.Run(5.0);
    ship.Do(titan::ArmGuns{Station::MainStarboard, true});
    ship.Do(titan::ShortDistributor{0});
    ship.Do(titan::ShortDistributor{1});
    ship.Run(30.0);
    Check(ship.Count(ShipEvent::Kind::BrakeDropped) == 0, "The brakes dropped before the pressure was gone");
    ship.Run(400.0);
    ship.orders.aim[0] = {1, 0};
    ship.Run(10.0);
    Check(ship.Count(ShipEvent::Kind::BrakeDropped) == 4 && ship.simulation.MountAt(0).traverse.Rpm() == 0.0,
          "The turrets still turn with the ship shut down");
    ship.orders.fire[kTopIndex] = true;
    ship.Run(600.0);
    Check(ship.shots == 1 && ship.simulation.LimitOf(kTop) != FireLimit::None, "The top gun did not have exactly one shot left");
}

void CheckAimedByHand() {
    Ship ship;
    ship.Run(14.0);
    ship.Do(titan::SelectNextContact{});
    ship.Do(titan::SetRadarMode{titan::RadarMode::Track});
    ship.Run(4.0);
    ship.Do(titan::SetLock{kTop, titan::LockMode::Solution});
    ship.Run(kStep);
    Check(ship.Count(ShipEvent::Kind::LockRefused) == 1, "A big gun took a lock");
    // A hand on the sticks: toward the mark, and slower as it gets close.
    const auto& geometry = *ship.simulation.WeaponAt(kTop);
    ship.Run(60.0, [&] {
        const auto aim = ship.simulation.AimOf(kTop);
        const auto wanted = geometry.Aim(aim->solution.direction, 0.0);
        const double across = wanted.traverse * 57.29578 - ship.Gun().TraverseDegrees();
        const double up = wanted.elevation * 57.29578 - ship.Gun().RaisedDegrees();
        const auto side = [](double error) { return error > 0.05 ? 1 : error < -0.05 ? -1 : 0; };
        ship.orders.aim[kTopIndex] = {side(across), side(up)};
        // Each axis on its own, as the left stick works.
        ship.orders.counter[kTopIndex] = {std::abs(across) < 2.0 ? 0.6 : 0.0, std::abs(up) < 2.0 ? 0.6 : 0.0};
    });
    const auto aim = ship.simulation.AimOf(kTop);
    Check(aim && aim->errorDegrees < titan::FireDirector::kAlignedDegrees, "The gun could not be aimed by hand");
    ship.orders.fire[kTopIndex] = true;
    ship.Run(kStep);
    ship.orders.fire[kTopIndex] = false;
    Check(ship.simulation.Director().Rounds().size() == 1 &&
          ship.simulation.Director().Rounds()[0].flightSeconds < titan::FireDirector::FlightSeconds(700'000, 1.0) &&
          !ship.simulation.Director().Rounds()[0].wide, "The top gun's round is not faster, or left wide of the mark");
    ship.Run(30.0);
    Check(ship.Count(ShipEvent::Kind::RoundHit) + ship.Count(ShipEvent::Kind::RoundMissed) == 1, "The shot had no result");
}

} // namespace

void CheckBigGuns() {
    CheckOneShotAtATime();
    CheckItMovesByPressure();
    CheckTheLastShot();
    CheckAimedByHand();
}
