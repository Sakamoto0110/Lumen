// Runs the ship's simulation on its own: this target has no engine on its include path.

#include "sim/ShipSimulation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

void CheckPower(); // PowerTests.cpp
void CheckDrive(); // DriveTests.cpp
void CheckGuns();  // GunTests.cpp
void CheckShots(); // ShotTests.cpp
void CheckBigGuns(); // BigGunTests.cpp
void CheckTraffic(); // TrafficTests.cpp
void CheckBenchWiring(); // BenchWiringTests.cpp

namespace {

using titan::ShipEvent;
using titan::Station;

constexpr double kStep = 1.0 / 60.0;
constexpr titan::AxisSetup kAxis{1000, 6000, 4000, 1000, 2.0, 10, 20, -60, 60};
constexpr titan::BigGunSetup kGun{-30, 30, 2, 40, 10, -5};
constexpr std::array kContacts{
    titan::ContactTrack{.positionKm = {10'000, 0, 0}, .velocityKmPerSecond = {10, 0, 0}},
    titan::ContactTrack{.positionKm = {-100, 0, 5'000}},
};

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

titan::ShipSetup Setup() {
    const titan::MountSetup mount{kAxis, kAxis, {}, {}};
    titan::ShipSetup setup{{mount, mount, mount, mount}, 0.01};
    titan::AddTwoDistributors(setup);
    return setup;
}

class Ship {
public:
    Ship() { simulation.Reset(Setup(), kContacts); }

    void Run(double seconds) {
        for (int step = 0; step < std::lround(seconds / kStep); ++step) {
            simulation.Step(orders, kStep);
            log.insert(log.end(), simulation.Events().begin(), simulation.Events().end());
        }
    }

    int Count(ShipEvent::Kind kind) const {
        return static_cast<int>(std::ranges::count(log, kind, &ShipEvent::kind));
    }

    titan::ShipSimulation simulation;
    titan::ShipOrders orders;
    std::vector<ShipEvent> log;
};

void CheckMountsAreIndependent() {
    Ship ship;
    ship.orders.aim[1] = {1, -1};
    ship.Run(3.0);
    for (std::size_t index = 0; index < titan::kMountCount; ++index) {
        const auto& mount = ship.simulation.MountAt(index);
        Check((mount.traverse.Angle() > 0.0) == (index == 1) && (mount.elevation.Angle() < 0.0) == (index == 1),
              "An order moved the wrong mount");
    }
    ship.orders.aim[1] = {};
    ship.orders.aim[0] = {-1, 0};
    ship.Run(3.0);
    Check(ship.simulation.MountAt(0).traverse.Angle() < 0.0 && ship.simulation.MountAt(1).traverse.Rpm() == 0.0,
          "A mount did not stop when its order ended");
}

void CheckBigGunSequence() {
    Ship ship;
    ship.simulation.Submit(titan::ToggleGunInstallation{Station::TopGun});
    ship.Run(kStep);
    Check(ship.Count(ShipEvent::Kind::GunOrderRefused) == 1, "A gun without geometry was installed");

    ship.simulation.ConfigureGun(Station::TopGun, kGun);
    ship.simulation.Submit(titan::OrderGunExtension{Station::TopGun, true});
    ship.Run(kStep);
    Check(ship.Count(ShipEvent::Kind::GunOrderRefused) == 2, "An empty slot extended");

    // Two orders in one step act in the order they were given.
    ship.simulation.Submit(titan::ToggleGunInstallation{Station::TopGun});
    ship.simulation.Submit(titan::OrderGunExtension{Station::TopGun, true});
    ship.orders.aim[static_cast<std::size_t>(Station::TopGun)] = {1, 1};
    ship.Run(1.0);
    const auto& gun = ship.simulation.GunAt(Station::TopGun);
    Check(gun.Installed() && !gun.Extended() && gun.TraverseDegrees() == 0.0, "The gun aimed before it was extended");
    ship.Run(20.0);
    Check(gun.Extended() && gun.TraverseDegrees() == kGun.traverseHighDegrees &&
          gun.ElevationDegrees() == kGun.elevationHighDegrees, "The gun did not stop at its limits");
    Check(!ship.simulation.GunAt(Station::RearGun).Installed(), "The order reached the other gun");

    ship.simulation.Submit(titan::ToggleGunInstallation{Station::TopGun});
    ship.simulation.Submit(titan::OrderGunExtension{Station::TopGun, false});
    ship.Run(20.0);
    Check(gun.Installed() && gun.CurrentPhase() == titan::BigGun::Phase::Stowed && gun.TraverseDegrees() == 0.0,
          "The gun was removed while extended, or did not stow");
    Check(ship.Count(ShipEvent::Kind::GunInstalled) == 1 && ship.Count(ShipEvent::Kind::GunExtended) == 1 &&
          ship.Count(ShipEvent::Kind::GunStowed) == 1 && ship.Count(ShipEvent::Kind::GunOrderRefused) == 3,
          "The gun's events do not tell what happened");
}

void CheckContactEvents() {
    Ship ship;
    ship.Run(0.5);
    Check(ship.log.empty(), "A contact was reported before the beam reached it");
    ship.Run(4.0);
    Check(ship.Count(ShipEvent::Kind::ContactDetected) == 2, "The sweep did not report both contacts once");
    ship.Run(8.0);
    Check(ship.Count(ShipEvent::Kind::ContactDetected) == 2 && ship.Count(ShipEvent::Kind::ContactLost) == 0,
          "A contact seen again was reported as new");

    ship.simulation.Submit(titan::InterrogateContact{});
    ship.Run(kStep);
    const auto* selected = ship.simulation.Radar().Selected();
    Check(selected && ship.simulation.Radar().InterrogateRemaining() > 0.0, "Interrogation did not pick a contact");
    const auto id = selected->id;
    ship.Run(6.0);
    const auto identified = std::ranges::find(ship.log, ShipEvent::Kind::ContactIdentified, &ShipEvent::kind);
    Check(identified != ship.log.end() && identified->subject == id && ship.Count(ShipEvent::Kind::ContactIdentified) == 1,
          "The identification was not reported once, for the interrogated contact");
    ship.simulation.Submit(titan::ClearContact{});
    ship.Run(kStep);
    Check(!ship.simulation.Radar().Selected(), "The contact was not cleared");
}

void CheckPitch() {
    Ship ship;
    ship.orders.pitchRadians = 0.3;
    double highest = 0.0;
    for (int second = 0; second < 20; ++second) {
        ship.Run(1.0);
        highest = std::max(highest, ship.simulation.PitchRadians());
    }
    Check(ship.simulation.PitchRadians() == 0.3 && highest == 0.3, "The ship did not settle on its pitch order");
}

void CheckSameOrdersSameResult() {
    std::array<Ship, 2> ships;
    for (auto& ship : ships) {
        ship.simulation.ConfigureGun(Station::RearGun, kGun);
        ship.simulation.Submit(titan::ToggleGunInstallation{Station::RearGun});
        ship.simulation.Submit(titan::OrderGunExtension{Station::RearGun, true});
        ship.orders.aim[0] = {1, 1};
        ship.Run(20.0);
    }
    const auto& [first, second] = ships;
    Check(first.log == second.log && !first.log.empty(), "Two equal runs reported different events");
    Check(first.simulation.MountAt(0).traverse.Angle() == second.simulation.MountAt(0).traverse.Angle() &&
          first.simulation.MountAt(0).traverse.MotorTemperature().celsius ==
              second.simulation.MountAt(0).traverse.MotorTemperature().celsius,
          "Two equal runs ended in different states");
    ships[0].simulation.Reset(Setup(), kContacts);
    Check(ships[0].simulation.Time() == 0.0 && ships[0].simulation.MountAt(0).traverse.Angle() == 0.0 &&
          !ships[0].simulation.GunAt(Station::RearGun).Available(), "Reset kept something of the last run");
}

} // namespace

int main() {
    try {
        CheckMountsAreIndependent();
        CheckBigGunSequence();
        CheckContactEvents();
        CheckPitch();
        CheckSameOrdersSameResult();
        CheckPower();
        CheckDrive();
        CheckGuns();
        CheckShots();
        CheckBigGuns();
        CheckTraffic();
        CheckBenchWiring();
        std::cout << "Mounts, big guns, contact events, pitch, repeatability, power, drive, guns, shots, hydraulics, traffic and the next console's wiring passed without the engine.\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
