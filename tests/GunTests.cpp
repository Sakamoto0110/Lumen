// The guns and the cooling, inside the ship. No engine here either.

#include "TitanAssetData.hpp"
#include "sim/ShipSimulation.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

using titan::FireLimit;
using titan::GunBattery;
using titan::ShipEvent;
using titan::Station;
using weapons_lab::SalvoMode;

constexpr double kStep = 1.0 / 60.0;
constexpr auto kMain = Station::MainStarboard;

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

class Ship {
public:
    Ship() {
        const titan::AxisSetup axis{titan_asset::kTraverseMassKg, titan_asset::kTraverseInertia, titan_asset::kTraversePowerWatts,
                                    titan_asset::kTraverseTorque, 188.0, titan_asset::kTurretReduction, 0.8, -180, 180};
        const titan::MountSetup main{axis, axis, {}, {3, 6, 1800}}, front{axis, axis, {}, {1, 2, 24}};
        titan::ShipSetup setup{{main, main, front, front}, 0.007};
        titan::AddTwoDistributors(setup);
        simulation.Reset(setup, {});
        simulation.Submit(titan::ArmGuns{kMain, true});
    }

    void Run(double seconds, const std::function<void()>& every = {}) {
        for (int step = 0; step < std::lround(seconds / kStep); ++step) {
            simulation.Step(orders, kStep);
            log.insert(log.end(), simulation.Events().begin(), simulation.Events().end());
            rounds += static_cast<int>(simulation.Shots().size());
            if (every) every();
        }
    }
    template<class Command> void Do(const Command& command) { simulation.Submit(command); }
    const GunBattery& Guns(Station station = kMain) const { return simulation.MountAt(static_cast<std::size_t>(station)).guns; }
    int Count(ShipEvent::Kind kind) const { return static_cast<int>(std::ranges::count(log, kind, &ShipEvent::kind)); }
    // Seconds of holding the trigger until something happens, or a negative number.
    double Until(double limit, const std::function<bool()>& happened) {
        for (double time = 0.0; time < limit; time += kStep) {
            Run(kStep);
            if (happened()) return time;
        }
        return -1.0;
    }
    double Hottest() const {
        double hottest = 0.0;
        for (const auto& barrel : Guns().Barrels()) hottest = std::max(hottest, barrel.state.baseTemp);
        return hottest;
    }

    titan::ShipSimulation simulation;
    titan::ShipOrders orders;
    std::vector<ShipEvent> log;
    int rounds = 0;
};

void CheckPaceAndSafety() {
    Ship ship;
    ship.Do(titan::ArmGuns{kMain, false});
    ship.orders.fire[0] = true;
    ship.Run(20);
    Check(ship.rounds == 0 && ship.Guns().Limit() == FireLimit::Safe, "The guns fired with the arming switch on safe");
    ship.Do(titan::ArmGuns{kMain, true});
    ship.Run(100);
    Check(ship.rounds >= 30 && ship.rounds <= 33, "The nominal pace is not three rounds every ten seconds");
    Check(std::abs(ship.Guns().RoundsPerMinute() - 18.0) < 4.0, "The achieved rate does not read what was fired");

    Ship alternate;
    alternate.Do(titan::SetSalvoMode{kMain, SalvoMode::Alt});
    alternate.orders.fire[0] = true;
    int most = 0;
    alternate.Run(100, [&] { most = std::max(most, static_cast<int>(alternate.simulation.Shots().size())); });
    Check(most == 1 && alternate.rounds >= 29 && alternate.rounds <= 33, "Alternate fire does not spread the same pace over the barrels");
    alternate.Do(titan::SetCadence{kMain, 0.0});
    alternate.Run(1);
    const int before = alternate.rounds;
    alternate.Run(30);
    Check(alternate.rounds == before && alternate.Guns().Limit() == FireLimit::CadenceZero, "A cadence of zero did not hold the fire");
}

void CheckHeatAndCooling() {
    // Fast fire locks the barrels, and they come back by themselves once cool.
    const auto lockAndReturn = [](int first) {
        Ship ship;
        ship.Do(titan::SetCadence{kMain, 1.0});
        ship.Do(titan::SetCoolantForce{0.6});
        ship.orders.fire[0] = true;
        const double locked = ship.Until(600, [&] { return ship.Count(ShipEvent::Kind::BarrelLocked) > 0; });
        Check(locked > 10.0, "Fast fire does not lock a barrel by heat, or does it at once");
        ship.orders.fire[0] = false;
        ship.Do(titan::SetCoolantFirst{kMain, first});
        return ship.Until(900, [&] { return !ship.Guns().Barrels()[0].state.locked; });
    };
    const double shared = lockAndReturn(-1), preferred = lockAndReturn(3);
    Check(shared > 0.0 && preferred > 0.0 && preferred < 0.95 * shared, "Cooling a barrel first does not bring it back sooner");

    Ship nominal;
    nominal.orders.fire[0] = true;
    nominal.Run(400);
    Check(nominal.Count(ShipEvent::Kind::BarrelLocked) == 0, "The nominal pace overheats the guns");
}

void CheckOverheatedBarrel() {
    Ship ship;
    ship.Do(titan::SetHeatLock{kMain, false});
    ship.Do(titan::SetCadence{kMain, 1.0});
    ship.Do(titan::SetCoolantForce{0.0});
    ship.Run(kStep);
    Check(ship.Count(ShipEvent::Kind::ChamberUnstable) == 1 && ship.Guns().Spread(0) == 1.0,
          "Taking the lock off did not report an unstable chamber, or a cold barrel already shoots wide");
    ship.orders.fire[0] = true;
    double spread = 1.0, shake = 0.0, hottest = 0.0;
    const double stalled = ship.Until(900, [&] {
        spread = std::max(spread, ship.Guns().Spread(0));
        shake = std::max(shake, ship.Guns().Shake());
        hottest = std::max(hottest, ship.Hottest());
        return ship.Count(ShipEvent::Kind::BarrelStalled) > 0;
    });
    Check(stalled > 0.0 && hottest > 150.0 && spread > 3.0 && shake > 0.3, "An unlocked barrel did not go past the lock, wide and shaking");
    ship.Run(120);
    Check(std::ranges::all_of(ship.Guns().Barrels(), [](const auto& barrel) { return barrel.stalled; }) &&
          ship.Guns().Limit() == FireLimit::Stalled, "The barrels did not all stall");
    ship.Do(titan::SetHeatLock{kMain, true});
    ship.Do(titan::SetCoolantForce{1.0});
    const int before = ship.rounds;
    ship.Run(700);
    Check(ship.rounds == before && ship.Hottest() < 60.0, "A stalled barrel fired again without maintenance");
    ship.Do(titan::ServiceGuns{kMain});
    ship.Run(5);
    Check(ship.rounds > before, "Maintenance did not bring the guns back");
}

void CheckTheStallHoldsBeforeTheBurst() {
    // The worst the operator can do, in many ways: nothing may reach the temperature where the chamber bursts.
    std::mt19937 random(7);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    for (int run = 0; run < 6; ++run) {
        Ship ship;
        ship.Do(titan::SetHeatLock{kMain, false});
        ship.Do(titan::SetSalvoMode{kMain, run % 2 ? SalvoMode::Alt : SalvoMode::All});
        ship.Do(titan::SetProjectileSpeed{kMain, 1.5});
        ship.orders.fire[0] = true;
        for (int change = 0; change < 30; ++change) {
            ship.Do(titan::SetCadence{kMain, unit(random)});
            ship.Do(titan::SetCoolantForce{unit(random) < 0.5 ? 0.0 : unit(random)});
            if (unit(random) < 0.1) ship.Do(titan::ServiceGuns{kMain});
            ship.Run(20 * unit(random), [&] {
                for (const auto& barrel : ship.Guns().Barrels())
                    Check(barrel.state.baseTemp < GunBattery::kBurstBase && barrel.state.bodyTemp < GunBattery::kBurstBody,
                          "A barrel reached the temperature where its chamber bursts");
            });
        }
    }
}

void CheckRounds() {
    Ship ship;
    ship.Do(titan::SetFeeders{kMain, 0});
    ship.orders.fire[0] = true;
    ship.Run(90);
    Check(ship.rounds == 9 && ship.Guns().Limit() == FireLimit::NoRounds && ship.Count(ShipEvent::Kind::BufferEmpty) == 1,
          "Without feeders, the turret did not fire what it had and stop");
    ship.Do(titan::SetFeeders{kMain, 1});
    ship.Run(20);
    const int from = ship.rounds;
    ship.Run(180);
    const double perMinute = (ship.rounds - from) / 3.0;
    Check(std::abs(ship.Guns().RoundsPerMinute() - perMinute) < 3.0, "The achieved rate counts rounds that were not fired");
    Check(perMinute > 9.0 && perMinute < 12.5, "One feeder does not keep about half the pace");
    Check(ship.Guns().Magazine() < 1800 && ship.Guns(Station::FrontStarboard).Buffer() == 2, "The rounds did not come out of the magazine");
}

void CheckSalvoEnergy() {
    Ship ship;
    ship.Do(titan::ShortDistributor{0});
    ship.Do(titan::ShortDistributor{1});
    ship.Do(titan::SetFeeders{kMain, 2});
    ship.orders.fire[0] = true;
    ship.orders.aim[0] = {1, 1};
    bool partial = false, energy = false;
    ship.Run(300, [&] {
        const auto shots = ship.simulation.Shots().size();
        partial |= shots != 0 && shots != 3;
        energy |= ship.Guns().Limit() == FireLimit::Energy || ship.Guns().Limit() == FireLimit::CyclePower;
    });
    Check(ship.rounds > 0 && !partial && energy, "A salvo was fired in part, or the empty reserve did not hold it");
    const int before = ship.rounds;
    ship.Run(60);
    Check(ship.rounds == before, "The guns kept firing on nothing");
}

void CheckCoolantLoops() {
    const auto after = [](bool join) {
        Ship ship;
        ship.Do(titan::SetHeatLock{kMain, true});
        ship.Do(titan::SetCadence{kMain, 0.4});
        ship.orders.fire[0] = true;
        ship.Run(200);
        // Measured while it cools: under fire, the heat lock would hold both cases at the same temperature.
        ship.orders.fire[0] = false;
        ship.Do(titan::SetCoolantPump{0, false});
        ship.Do(titan::JoinCoolantLoops{join});
        ship.Run(60);
        Check(ship.Count(ShipEvent::Kind::PumpLost) == 1 && ship.simulation.Cooling().LoopAt(0).Flow() == 0.0, "The dead pump still moves coolant");
        Check((ship.simulation.Cooling().LoopAt(1).Flow() > 0.1) == join, "The other loop does not serve what it is joined to");
        return ship.Hottest();
    };
    Check(after(true) + 10.0 < after(false), "Joining the loops does not help the side that lost its pump");
}

// Rounds of one main turret with the trigger held at the fastest cadence, after what `prepare` orders.
Ship FastFire(double seconds, const std::function<void(Ship&)>& prepare) {
    Ship ship;
    ship.Do(titan::SetCadence{kMain, 1.0});
    prepare(ship);
    ship.orders.fire[0] = true;
    ship.Run(seconds);
    return ship;
}

double Wear(const Ship& ship) {
    double wear = 0.0;
    for (const auto& barrel : ship.Guns().Barrels()) wear = std::max(wear, barrel.state.wear);
    return wear;
}

void CheckBusControl() {
    using titan::BusPart;
    titan::BusControl bus;
    Check(bus.Release() == 1.0 && bus.Factor(BusPart::Cooling) == 1.0, "The bus does not start at its nominal shares");
    bus.Release(4.0);
    for (const auto part : {BusPart::Clusters, BusPart::Ammunition, BusPart::Recoil, BusPart::Cooling})
        Check(bus.Factor(part) == 4.0, "Releasing the bus left a part behind");
    bus.Tune(BusPart::Recoil, 0.0);
    bus.Release(6.0);
    Check(bus.Factor(BusPart::Recoil) == 0.0 && bus.Factor(BusPart::Clusters) == 6.0, "A tuned part followed the rest, or took the rest with it");
    bus.Tune(BusPart::Recoil, std::nullopt);
    Check(bus.Factor(BusPart::Recoil) == 6.0, "A part did not go back to following the rest");
    bus.Release(1000.0);
    Check(bus.Release() == titan::BusControl::kMaxRelease, "The bus went past its range");
}

void CheckReleasedBus() {
    using titan::BusPart;
    const auto release = [](double factor) {
        return [factor](Ship& ship) { ship.Do(titan::ReleaseBus{factor}); };
    };
    const Ship nominal = FastFire(60, release(1.0)), released = FastFire(60, release(4.0));
    Check(released.rounds > 1.7 * nominal.rounds, "Releasing the bus does not raise the rate of fire");
    // One part held back is enough to lose it.
    const Ship slowFeed = FastFire(60, [&](Ship& ship) {
        release(4.0)(ship);
        ship.Do(titan::TuneBus{BusPart::Ammunition, 1.0});
    });
    Check(slowFeed.rounds < 0.7 * released.rounds, "The rounds do not come faster with more energy for the ammunition");
    const Ship noCharge = FastFire(300, [&](Ship& ship) {
        release(4.0)(ship);
        ship.Do(titan::TuneBus{BusPart::Clusters, 0.0});
    });
    Check(noCharge.Guns().Limit() == FireLimit::Energy, "The guns fire without charging their clusters");

    // What is left to wait for is the barrel coming back, and then the heat.
    const auto slowShots = [&](double factor) {
        return FastFire(40, [&, factor](Ship& ship) {
            release(factor)(ship);
            ship.Do(titan::SetProjectileSpeed{kMain, 0.5});
        });
    };
    Check(slowShots(8.0).rounds < 1.3 * slowShots(5.0).rounds, "The barrels' return does not hold the rate of fire in the end");
    const Ship hot = FastFire(120, release(6.0));
    Check(hot.Count(ShipEvent::Kind::BarrelLocked) > 0 && nominal.Count(ShipEvent::Kind::BarrelLocked) == 0,
          "The heat does not hold a released bus in the end");
}

void CheckRecoilBrake() {
    using titan::BusPart;
    const auto braked = [](double speed, double brake) {
        return FastFire(60, [=](Ship& ship) {
            ship.Do(titan::SetCadence{kMain, 0.5});
            ship.Do(titan::SetProjectileSpeed{kMain, speed});
            ship.Do(titan::TuneBus{BusPart::Recoil, brake});
        });
    };
    const Ship nominal = braked(1.0, 1.0), friction = braked(1.0, 0.0), electric = braked(1.0, 2.0);
    Check(friction.Guns().ElectricBraking() == 0.0 && electric.Guns().ElectricBraking() == 1.0, "The brake does not take what the bus gives it");
    Check(Wear(friction) > Wear(nominal) + 0.05 && Wear(electric) < Wear(nominal) + 1e-9, "Less energy for the brake does not wear the barrels more");
    Check(friction.Guns().AbsorberCelsius() + 5.0 < nominal.Guns().AbsorberCelsius() &&
          nominal.Guns().AbsorberCelsius() + 5.0 < electric.Guns().AbsorberCelsius(), "More energy for the brake does not heat the absorber more");
    const Ship fast = braked(1.5, 1.0);
    Check(Wear(fast) > Wear(nominal) + 0.05 && fast.Guns().ElectricBraking() < 0.3, "A faster projectile does not bring a harder recoil");

    // An empty reserve leaves the brake out before it leaves the shot out.
    Ship dark;
    dark.Do(titan::ShortDistributor{0});
    dark.Do(titan::ShortDistributor{1});
    dark.orders.fire[0] = true;
    bool frictionOnly = false;
    dark.Run(600, [&] { frictionOnly |= !dark.simulation.Shots().empty() && dark.Guns().ElectricBraking() == 0.0; });
    Check(dark.rounds > 0, "The guns did not fire on their reserve");
    Check(frictionOnly || dark.Guns().Limit() != FireLimit::None, "The last shots of an empty reserve were braked for free");
}

void CheckForcedBus() {
    // Both main turrets turning and firing. Pushed too far, the bus trips, and the ship goes dark.
    const auto fight = [](double factor) {
        Ship ship;
        ship.Do(titan::ReleaseBus{factor});
        ship.Do(titan::ArmGuns{Station::MainPort, true});
        for (const auto station : {Station::MainStarboard, Station::MainPort}) {
            ship.Do(titan::SetCadence{station, 1.0});
            ship.orders.fire[static_cast<std::size_t>(station)] = true;
            ship.orders.aim[static_cast<std::size_t>(station)] = {1, 1};
        }
        ship.Run(300);
        return ship;
    };
    Check(fight(1.0).Count(ShipEvent::Kind::DistributorTripped) == 0, "The nominal bus trips in a fight");
    const Ship forced = fight(20.0);
    Check(forced.Count(ShipEvent::Kind::DistributorTripped) == 2 && forced.simulation.Power().Distributors()[0].loadWatts == 0.0,
          "Forcing the bus never leaves the ship without power");
}

void CheckClusters() {
    const auto with = [](int working) {
        return FastFire(300, [working](Ship& ship) {
            ship.Do(titan::ReleaseBus{4.0});
            ship.Do(titan::TuneBus{titan::BusPart::Clusters, 1.0});
            ship.Do(titan::SetClusters{kMain, working});
        });
    };
    const Ship whole = with(titan::ShipSimulation::kClusters), quarter = with(3), none = with(0);
    Check(quarter.rounds > 0 && quarter.rounds < 0.6 * whole.rounds, "Losing clusters does not slow the turret down, or stops it");
    Check(none.rounds == 0 && none.Guns().Limit() == FireLimit::Energy, "A turret without clusters fired");
    Check(whole.simulation.Clusters(Station::MainPort) == titan::ShipSimulation::kClusters, "Losing one turret's clusters reached the other's");
}

void CheckInstalledGuns() {
    const titan::AxisSetup axis{titan_asset::kTraverseMassKg, titan_asset::kTraverseInertia, titan_asset::kTraversePowerWatts,
                                titan_asset::kTraverseTorque, 188.0, titan_asset::kTurretReduction, 0.8, -180, 180};
    const auto with = [&](int guns) {
        auto lighter = axis;
        lighter.fullMassKg = axis.massKg;
        lighter.massKg -= (3 - guns) * titan_asset::kGunMassKg;
        lighter.inertia -= (3 - guns) * titan_asset::kGunTraverseInertia;
        return titan::InstallGuns{kMain, {lighter, lighter, {}, {guns, 6, 1800}}};
    };
    Ship ship;
    ship.orders.fire[0] = true;
    ship.Run(30);
    ship.orders.fire[0] = false;
    const double hot = ship.Guns().Barrels()[0].state.baseTemp;
    const int left = ship.Guns().Magazine() + ship.Guns().Buffer();
    // The coolant goes first to the front gun's barrel, in the same loop. It is still there after the turret changes.
    ship.Do(titan::SetCoolantFirst{Station::FrontStarboard, 3});
    ship.Do(with(1));
    ship.Run(kStep);
    Check(ship.Guns().Barrels().size() == 1 && ship.Count(ShipEvent::Kind::GunRemoved) == 1, "The guns were not taken off");
    Check(std::abs(ship.Guns().Barrels()[0].state.baseTemp - hot) < 1.0 && ship.Guns().Magazine() + ship.Guns().Buffer() == left,
          "Taking guns off cooled the one that stayed, or lost rounds");
    Check(ship.simulation.CoolantFirst(Station::FrontStarboard) == 3 && ship.simulation.CoolantFirst(kMain) == -1,
          "The coolant went to another part");
    for (const int guns : {2, 3, 1}) {
        ship.Do(with(guns));
        ship.Run(60);
        const int before = ship.rounds;
        ship.orders.fire[0] = true;
        Check(ship.Until(30, [&] { return ship.rounds > before; }) >= 0.0 && ship.rounds == before + guns, "A salvo is not one round of each gun");
        ship.orders.fire[0] = false;
        ship.Run(1);
    }
    Check(ship.simulation.CoolantFirst(Station::FrontStarboard) == 3, "The coolant did not stay on its part");
    ship.Do(titan::SetCoolantFirst{kMain, 3});
    ship.Do(with(3));
    ship.Do(titan::SetCoolantFirst{kMain, 5});
    ship.Do(with(1));
    ship.Run(kStep);
    Check(ship.simulation.CoolantFirst(kMain) == -1, "The coolant stays on a barrel that is gone");

    // The same motors turn a lighter turret faster.
    const auto turned = [&](int guns) {
        Ship turning;
        turning.Do(with(guns));
        turning.orders.aim[0] = {1, 0};
        turning.Run(8);
        return turning.simulation.MountAt(0).traverse.Angle();
    };
    Check(turned(1) > 1.02 * turned(3), "A turret without its outer guns is not lighter");
}

} // namespace

void CheckGuns() {
    CheckInstalledGuns();
    CheckBusControl();
    CheckReleasedBus();
    CheckRecoilBrake();
    CheckForcedBus();
    CheckClusters();
    CheckPaceAndSafety();
    CheckHeatAndCooling();
    CheckOverheatedBarrel();
    CheckTheStallHoldsBeforeTheBurst();
    CheckRounds();
    CheckSalvoEnergy();
    CheckCoolantLoops();
}
