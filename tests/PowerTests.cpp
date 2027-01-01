// The electrical network on its own, and then inside the ship. No engine here either.

#include "sim/ShipSimulation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <vector>

namespace {

using titan::Breaker;
using titan::LoadGroup;
using titan::PowerEvent;
using titan::PowerNetwork;
using titan::ShipEvent;
using titan::ShipLoad;
using titan::Station;
using titan::TieMode;

constexpr double kStep = 1.0 / 60.0;

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

bool Near(double value, double expected, double tolerance = 1e-9) { return std::abs(value - expected) <= tolerance; }

// Percent of the full combat load: 100 in all, and 70 for each distributor.
titan::PowerSetup Percent() {
    return {{{"A", 70}, {"B", 70}}, {{0, 1}},
            {{LoadGroup::ActiveStation, {0, 1}, 1200, 6}, {LoadGroup::RadarSearch, {0}}, {LoadGroup::Cooling, {1}},
             {LoadGroup::HullServices, {0}}, {LoadGroup::Essential, {0, 1}, 600, 3}}};
}
constexpr std::array<double, 5> kCombat{65, 10, 10, 10, 5};

struct Net {
    PowerNetwork power;
    std::vector<PowerEvent> log;
    std::array<double, 5> demand = kCombat;

    explicit Net(const titan::PowerSetup& setup = Percent()) { power.Reset(setup); }

    void Run(double seconds, const std::function<void()>& every = {}) {
        for (int step = 0; step < std::lround(seconds / kStep); ++step) {
            power.Step(demand, kStep);
            for (const auto& event : power.TakeEvents()) log.push_back(event);
            if (every) every();
        }
    }
    // Seconds until the distributor trips, or a negative number if it holds.
    double UntilTrip(std::size_t distributor, double limit) {
        for (int step = 0; step < std::lround(limit / kStep); ++step) {
            Run(kStep);
            if (!power.Distributors()[distributor].Delivering()) return step * kStep;
        }
        return -1.0;
    }
    int Count(PowerEvent::Kind kind) const { return static_cast<int>(std::ranges::count(log, kind, &PowerEvent::kind)); }
    double Total() const {
        double watts = 0.0;
        for (const auto& distributor : power.Distributors()) watts += distributor.loadWatts;
        return watts;
    }
};

void CheckNormalFlow() {
    Net net;
    net.Run(600);
    const auto [a, b] = std::array{net.power.Distributors()[0], net.power.Distributors()[1]};
    Check(Near(a.loadWatts, 55) && Near(b.loadWatts, 45), "The two sides do not share the combat load");
    Check(a.Delivering() && b.Delivering() && a.celsius < PowerNetwork::kRatedCelsius && !net.power.Ties()[0].closed && net.log.empty(),
          "Normal combat is not a quiet state");
}

void CheckLossAndTransfer() {
    Net net;
    net.Run(400);
    net.power.Fail(0);
    double worst = 1.0, darkest = 1.0;
    net.Run(0.4, [&] {
        worst = std::min(worst, net.power.LoadAt(0).Fraction());
        darkest = std::min(darkest, net.power.LoadAt(1).Fraction());
    });
    Check(worst == 1.0 && net.power.LoadAt(0).Charge() < 1.0, "The mount's reserve did not cover the transfer");
    Check(darkest == 0.0 && net.power.LoadAt(2).Fraction() == 1.0, "A load with one feed did not go out with its side alone");
    net.Run(0.2);
    Check(net.power.Ties()[0].closed && net.power.LoadAt(1).Fraction() == 1.0 && net.Count(PowerEvent::Kind::TieClosed) == 1,
          "The automatic tie did not bring the dead side back");
    Check(net.power.Distributors()[0].loadWatts == 0.0 && net.power.Distributors()[1].LoadFraction() > 1.4,
          "The other distributor is not carrying everything");

    // Full load: about a minute. Resetting works once.
    const double held = net.UntilTrip(1, 120);
    Check(held > 45 && held < 70, "One distributor does not hold the full combat load for about a minute");
    Check(net.power.Distributors()[1].breaker == Breaker::Tripped && net.power.ResetBreaker(1), "A first trip cannot be reset");
    net.Run(5);
    Check(net.power.Distributors()[1].breaker == Breaker::Locked && !net.power.ResetBreaker(1) && !net.power.Switch(1, true),
          "A distributor that tripped twice came back without repair");
    net.Run(30);
    Check(net.Total() == 0.0 && net.power.LoadAt(4).Fraction() == 1.0 && net.power.LoadAt(0).Fraction() == 0.0,
          "With both out, the reserves did not decide what stays on");
    Check(net.power.Repair(0) && net.power.Repair(1), "A distributor could not be repaired");
    net.Run(1);
    Check(net.power.LoadAt(1).Fraction() == 1.0 && !net.power.Ties()[0].closed, "The repaired network did not return to normal");
}

void CheckTheChoice() {
    // The same loss, with the loads cut in time: 70% can be carried for as long as it takes.
    Net net;
    net.Run(400);
    net.power.Fail(0);
    net.Run(20);
    net.power.Cut(LoadGroup::HullServices, true);
    net.power.Cut(LoadGroup::RadarSearch, true);
    net.power.Cut(LoadGroup::Cooling, true);
    Check(net.UntilTrip(1, 1800) < 0.0 && net.power.LoadAt(0).Fraction() == 1.0 && net.power.LoadAt(1).Fraction() == 0.0,
          "Cutting down to the rating did not save the last distributor");
    Check(!net.power.Cut(LoadGroup::Essential, true), "The essential loads were cut");
    Check(net.Count(PowerEvent::Kind::DistributorTripped) == 1, "Something else tripped");
}

void CheckTieByHand() {
    Net net;
    net.power.SetTie(0, TieMode::Open);
    net.power.Fail(0);
    net.Run(10);
    Check(!net.power.Ties()[0].closed && net.power.LoadAt(1).Fraction() == 0.0, "An open tie closed by itself");
    // Loads with a second feed move one at a time, the essential ones first.
    Check(net.power.LoadAt(4).moved && net.power.LoadAt(0).moved && Near(net.power.Distributors()[1].loadWatts, 65 + 10 + 5 + 6 + 3, 9.1),
          "The loads with a second feed did not move to it");
    net.power.SetTie(0, TieMode::Closed);
    net.Run(kStep);
    Check(net.power.LoadAt(1).Fraction() == 1.0, "Closing the tie by hand did not feed the dead side");
}

void CheckShort() {
    Net automatic;
    automatic.power.Short(0);
    automatic.Run(5);
    Check(!automatic.power.Ties()[0].closed && automatic.power.Distributors()[1].Delivering() &&
          automatic.power.LoadAt(0).Fraction() == 1.0 && automatic.power.LoadAt(1).Fraction() == 0.0,
          "The automatic tie closed onto a short, or the healthy side fell");
    automatic.power.ResetBreaker(0);
    automatic.Run(kStep);
    Check(automatic.power.Distributors()[0].breaker == Breaker::Locked, "Resetting onto a short did not trip it for good");

    Net forced;
    forced.power.SetTie(0, TieMode::Closed);
    forced.Run(1);
    Check(Near(forced.power.Distributors()[0].loadWatts, 50) && Near(forced.power.Distributors()[1].loadWatts, 50),
          "Two distributors on one bus do not share it");
    forced.power.Short(0);
    forced.Run(kStep);
    Check(!forced.power.Distributors()[0].Delivering() && !forced.power.Distributors()[1].Delivering(),
          "A tie held closed did not carry the short to the other side");
}

void CheckCeilingAndPriority() {
    Net net;
    net.power.Fail(0);
    net.Run(2);
    net.demand[0] = 130; // 165 in all, for a ceiling of 105
    net.power.Cut(LoadGroup::ReserveCharging, true);
    net.Run(kStep);
    Check(Near(net.Total(), 105) && net.power.LoadAt(4).Fraction() == 1.0 && net.power.LoadAt(2).Fraction() == 0.0,
          "Past the ceiling, the least important loads did not run short first");
    Check(net.power.LoadAt(0).Fraction() == 1.0 && net.power.LoadAt(0).Charge() < 1.0, "The reserve did not make up the difference");
}

void CheckLedger() {
    // What leaves the distributors is what the loads got, less what came from the reserves, plus what went into them.
    Net net;
    double stored = net.power.LoadAt(0).storedJoules + net.power.LoadAt(4).storedJoules;
    int step = 0;
    net.Run(300, [&] {
        ++step;
        if (step == 600) net.power.Fail(0);
        if (step == 4000) net.power.Short(1);
        if (step == 6000) { net.power.Repair(0); net.power.Repair(1); }
        net.demand[0] = 65.0 * (0.5 + 0.5 * std::sin(step * 0.01));
        double supplied = 0.0;
        for (std::size_t index = 0; index < net.power.LoadCount(); ++index) {
            const auto& load = net.power.LoadAt(index);
            supplied += load.suppliedWatts;
            Check(load.storedJoules >= 0.0 && load.storedJoules <= load.reserveJoules && load.suppliedWatts <= load.demandWatts + 1e-9,
                  "A load got more than it asked for, or a reserve left its range");
            double fed = 0.0;
            for (const double watts : load.feedWatts) fed += watts;
            Check(Near(fed + load.reserveWatts, load.suppliedWatts + load.chargeWatts, 1e-6),
                  "What a load is shown to draw is not what it got");
        }
        const double now = net.power.LoadAt(0).storedJoules + net.power.LoadAt(4).storedJoules;
        Check(Near(net.Total() * kStep, supplied * kStep + now - stored, 1e-6), "Energy appeared or vanished");
        stored = now;
    });
}

void CheckThreeDistributors() {
    auto setup = Percent();
    setup.distributors.push_back({"C", 70});
    setup.ties = {{0, 1}, {1, 2}};
    Net net(setup);
    net.power.Fail(0);
    net.power.Fail(1);
    net.Run(3);
    Check(net.power.Ties()[0].closed && net.power.Ties()[1].closed && net.power.LoadAt(1).Fraction() == 1.0 &&
          net.power.Distributors()[2].LoadFraction() > 1.4, "Power did not reach the far side through two ties");
    const auto closings = net.Count(PowerEvent::Kind::TieClosed);
    net.Run(10);
    Check(net.Count(PowerEvent::Kind::TieClosed) == closings, "The automatic ties keep opening and closing");
}

void CheckInsideTheShip() {
    constexpr titan::AxisSetup axis{1000, 6000, 4000, 1000, 2.0, 10, 20, -60, 60};
    const titan::MountSetup mount{axis, axis, {}, {}};
    const std::array contacts{titan::ContactTrack{.positionKm = {10'000, 0, 0}}, titan::ContactTrack{.positionKm = {-100, 0, 5'000}}};
    titan::ShipSetup setup{{mount, mount, mount, mount}, 0.01};
    titan::AddTwoDistributors(setup);

    const auto fly = [&](bool faulty) {
        titan::ShipSimulation ship;
        ship.Reset(setup, contacts);
        titan::ShipOrders orders;
        orders.aim[0] = {1, 0};
        std::vector<ShipEvent> log;
        for (int step = 0; step < 900; ++step) {
            if (faulty && step == 60) ship.Submit(titan::FailDistributor{0});
            ship.Step(orders, kStep);
            log.insert(log.end(), ship.Events().begin(), ship.Events().end());
        }
        return std::pair{std::move(ship), log};
    };
    const auto [healthy, quiet] = fly(false);
    const auto [hurt, events] = fly(true);
    Check(healthy.MountAt(0).traverse.Angle() == hurt.MountAt(0).traverse.Angle(), "Losing one distributor disturbed the turn");
    const auto tripped = std::ranges::find(events, ShipEvent::Kind::DistributorTripped, &ShipEvent::kind);
    const auto closed = std::ranges::find(events, ShipEvent::Kind::TieClosed, &ShipEvent::kind);
    Check(tripped != events.end() && closed != events.end() && Near(closed->time - tripped->time, 0.5, 0.05),
          "The ship did not report the loss and the transfer");
    Check(std::ranges::none_of(quiet, [](const ShipEvent& event) { return event.kind >= ShipEvent::Kind::DistributorTripped; }),
          "The healthy ship reported a power event");

    // No power at all: the reserve turns the mount for a while, then it stops, and the radar goes blind.
    titan::ShipSimulation ship;
    ship.Reset(setup, contacts);
    titan::ShipOrders orders;
    for (int step = 0; step < 600; ++step) ship.Step(orders, kStep);
    Check(ship.Radar().Echoes().size() == 2, "The radar did not work with power");
    ship.Submit(titan::ShortDistributor{0});
    ship.Submit(titan::ShortDistributor{1});
    orders.aim[0] = {1, 1};
    ship.Step(orders, kStep);
    const double beam = ship.Radar().BeamDegrees();
    for (int step = 0; step < 60; ++step) ship.Step(orders, kStep);
    Check(ship.MountAt(0).traverse.Rpm() > 0.0, "The mount did not run on its reserve");
    bool empty = false;
    for (int step = 0; step < 60 * 900; ++step) {
        ship.Step(orders, kStep);
        empty |= std::ranges::any_of(ship.Events(), [](const ShipEvent& event) {
            return event.kind == ShipEvent::Kind::ReserveEmpty && event.subject == 0;
        });
        orders.aim[0] = step / 600 % 2 ? titan::AimOrder{1, 1} : titan::AimOrder{-1, -1};
    }
    Check(empty && ship.MountAt(0).traverse.Rpm() == 0.0 && ship.LoadOf(ShipLoad::Essential).Fraction() == 0.0,
          "The mount kept turning on nothing");
    Check(ship.Radar().BeamDegrees() == beam && ship.Radar().Echoes().empty(), "The radar kept sweeping without power");
}

} // namespace

void CheckPower() {
    CheckNormalFlow();
    CheckLossAndTransfer();
    CheckTheChoice();
    CheckTieByHand();
    CheckShort();
    CheckCeilingAndPriority();
    CheckLedger();
    CheckThreeDistributors();
    CheckInsideTheShip();
}
