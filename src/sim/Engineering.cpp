#include "Engineering.hpp"

#include <cmath>
#include <numeric>
#include <stdexcept>

namespace titan::electrical {
namespace {
constexpr std::array<double, count> shares{.022, .048, .042, .024, .018, .006};
constexpr std::array<double, count> motorStart{.32, .62, .56, .10, .08, .12};
constexpr double startupTime = .23;
constexpr double settlingTime = .34;
constexpr std::array<double, 2> limits{.130, .064};
constexpr std::array<std::size_t, 2> both{0, 1};
constexpr double ratedGenerator = 2.00;
constexpr double ratedDrives = 1.80;
constexpr double chargePort = .11;
constexpr double dischargePort = 1.12;

double Unit(double v) { return std::isfinite(v) ? std::clamp(v, 0., 1.) : 0.; }
double Ease(double a, double b, double seconds, double time) {
    return b + (a - b) * std::exp(-seconds / time);
}
std::span<const std::size_t> Feeds(Route route) {
    switch (route) {
    case Route::Auto: return both;
    case Route::A: return std::span(both).first(1);
    case Route::B: return std::span(both).last(1);
    default: return {};
    }
}
} // namespace

double Engineering::Boost(double extra) {
    const double x = std::clamp(extra, 0., .60);
    return 1. + .5 * std::log1p(10. * std::min(x, .30)) + .1 * std::log1p(4. * std::max(x - .30, 0.));
}

void Engineering::Install(PowerSetup& grid, double hotelWatts, Initial initial) {
    if (grid.distributors.size() < 2 || !std::isfinite(hotelWatts) || hotelWatts <= 0.)
        throw std::invalid_argument("Engineering needs two ship distributors and a positive hotel budget");
    *this = {};
    first_ = grid.loads.size();
    for (std::size_t i = 0; i < count; ++i) {
        const bool priority = i == Id(Circuit::Air) || i == Id(Circuit::Pumps);
        grid.loads.push_back({priority ? LoadGroup::Essential : LoadGroup::HullServices, {0, 1}});
    }
    requests_.resize(first_ + count);
    m_.installed = true;
    m_.reference = hotelWatts * 10.;
    for (std::size_t j = 0; j < limits.size(); ++j) m_.rails[j].rated = limits[j] * m_.reference;
    m_.linkLimit = 2.75 * m_.reference;
    m_.temperature = Unit(initial.heat);
    m_.fuel = Unit(initial.fuel);
    tankSeconds_ = m_.fuel * ratedEndurance;
    for (std::size_t i = 0; i < m_.banks.size(); ++i) {
        auto& bank = m_.banks[i];
        bank.capacity = 60. * m_.reference;
        bank.energy = bank.capacity * Unit(initial.charge[i]);
    }
    governor_ = 1.50 * m_.reference;
}

void Engineering::SetInputs(const Policy& policy, const Demand& demand) {
    policy_ = policy;
    policy_.drive = std::clamp(policy_.drive, 0, 130);
    policy_.injection = std::clamp(policy_.injection, 0, 60);
    demand_ = demand;
    for (auto& use : demand_.use) use = std::isfinite(use) ? std::clamp(use, 0., 2.) : 0.;
}

void Engineering::Regulate(double seconds) {
    m_.testCooldown = std::max(0., m_.testCooldown - seconds);
    if (m_.testCooldown < 1.e-8) m_.testCooldown = 0.;
    if (policy_.request == Command::TestAC || policy_.request == Command::TestDC) {
        const auto rail = policy_.request == Command::TestAC ? Rail::AC : Rail::DC;
        if (m_.TestReady(rail)) {
            testTap_ = rail == Rail::AC ? Circuit::Air : Circuit::Bridge;
            testRemaining_ = testSeconds;
            m_.testCooldown = testInterval;
        }
    }
    if (tankSeconds_ <= 0.) m_.reactor = Reactor::Empty;
    else if (m_.temperature >= .95) m_.reactor = Reactor::Stalled;
    else if (policy_.request == Command::Standby && m_.reactor == Reactor::Online)
        m_.reactor = Reactor::Standby;
    else if (policy_.request == Command::Start &&
             (m_.reactor == Reactor::Standby || m_.reactor == Reactor::Stalled) &&
             m_.temperature <= coolToStart) {
        m_.reactor = Reactor::Starting;
        m_.restartSeconds = restartTime;
    }
    policy_.request = Command::None;
    if (m_.reactor == Reactor::Starting) {
        // A dedicated starter cell cannot energize the main link.
        m_.restartSeconds = std::max(0., m_.restartSeconds - seconds);
        if (m_.restartSeconds < 1e-8) {
            m_.restartSeconds = 0.;
            m_.reactor = Reactor::Online;
        }
    }
    if (m_.reactor == Reactor::Stalled || m_.temperature >= .85) m_.shed = true;
    else if (m_.temperature < .78) m_.shed = false;
    if (m_.reactor != Reactor::Online) governor_ = 0.;
}

void Engineering::RouteServices(PowerNetwork& grid, double seconds) {
    // The AC conversion stage has its own throughput. Keep circulation and
    // drainage ahead of a new lift departure. Meter useful power after losses.
    double acLeft = m_.rails[Id(Rail::AC)].rated;
    double dcLeft = m_.rails[Id(Rail::DC)].rated;
    const double spent = -std::expm1(-seconds / startupTime);
    for (std::size_t i = 0; i < count; ++i) {
        const bool ac = Alternating(static_cast<Circuit>(i));
        const auto route = ac ? policy_.ac : policy_.dc;
        auto& b = m_.circuits[i];
        b = {};
        b.isolated = policy_.open[i] || route == Route::Isolated || m_.shed;
        const double steady = shares[i] * m_.reference * demand_.use[i];
        // Integrate the start envelope over the whole step. An already
        // commissioned running plant must not simulate a simultaneous start.
        if (b.isolated) starting_[i] = 0.;
        else if (m_.seconds > 0. && steady > running_[i])
            starting_[i] += (steady - running_[i]) * motorStart[i];
        running_[i] = b.isolated ? 0. : steady;
        starting_[i] = std::min(starting_[i], motorStart[i] * running_[i]);
        b.startup = starting_[i] * startupTime * spent / seconds;
        starting_[i] *= 1. - spent;
        if (i == Id(testTap_) && !b.isolated && testRemaining_ > 0.) {
            // The load bank is on the service side of the converter. Its
            // fractional last step is billed just like any other load.
            b.test = (ac ? .042 : .016) * m_.reference * std::min(testRemaining_, seconds) / seconds;
        }
        b.wanted = steady + b.startup + b.test;
        const auto feeds = b.isolated ? std::span<const std::size_t>{} : Feeds(route);
        grid.SelectFeeds(first_ + i, feeds);
        auto& left = ac ? acLeft : dcLeft;
        const double useful = b.isolated ? 0. : std::min(b.wanted, left);
        left -= useful;
        b.limited = !b.isolated && useful < b.wanted;
        requests_[first_ + i] = useful / (ac ? inverterEfficiency : 1.);
    }
    testRemaining_ = std::max(0., testRemaining_ - seconds);
    if (testRemaining_ < 1.e-8) testRemaining_ = 0.;
}

void Engineering::MeasureBoards(const std::array<Branch, count>& before, double seconds) {
    for (const auto rail : {Rail::AC, Rail::DC}) {
        auto& q = m_.rails[Id(rail)];
        const auto feeds = Feeds(rail == Rail::AC ? policy_.ac : policy_.dc);
        const bool live = m_.linkLive && !m_.shed && std::ranges::any_of(feeds,
            [&](std::size_t f) { return m_.feeders[f].connected; });
        double sum = 0., biggest = 0., unmet = 0.;
        q.origin = Circuit::Count;
        for (std::size_t i = 0; i < count; ++i) {
            const auto circuit = static_cast<Circuit>(i);
            if (OnRail(circuit) != rail) continue;
            const auto& b = m_.circuits[i];
            sum += b.delivered;
            if (!b.isolated) unmet += b.wanted - b.delivered;
            const double change = std::abs(b.delivered - before[i].delivered);
            if (change > biggest) {
                q.origin = circuit;
                biggest = change;
            }
        }
        // A fast increase in real demand briefly depresses the indication.
        // A rejection overshoots it. Opening a board is a loss, not a swell.
        q.jump = live && q.live ? sum - q.watts : 0.;
        const double damping = std::exp(-seconds / settlingTime);
        q.excursion = live ? std::clamp((q.excursion - .34 * q.jump / q.rated) * damping, -.30, .30) : 0.;
        q.voltage = live ? std::clamp(1. + q.excursion - .22 * std::max(0., unmet) / q.rated, .4, 1.3) : 0.;
        q.live = live;
        q.watts = sum;
    }
    m_.seconds += seconds;
}

void Engineering::Step(PowerNetwork& grid, std::span<const double> shipWatts, double seconds) {
    if (!std::isfinite(seconds) || seconds <= 0.) return;
    if (!Installed()) {
        grid.Step(shipWatts, seconds);
        return;
    }
    if (shipWatts.size() != first_ || grid.LoadCount() != requests_.size())
        throw std::invalid_argument("Engineering load order does not match the commissioned ship");
    Regulate(seconds);
    std::ranges::copy(shipWatts, requests_.begin());
    const auto before = m_.circuits;
    RouteServices(grid, seconds);
    grid.Step(requests_, seconds, this);
    ReadBack(grid);
    MeasureBoards(before, seconds);
}

PowerBands Engineering::Dispatch(const PowerBands& watts, double seconds) {
    const double unit = m_.reference;
    const double normal = ratedGenerator * unit;
    const double extra = policy_.injection * .01;
    m_.driveRequest = ratedDrives * unit * (.01 * policy_.drive);
    m_.requested = std::accumulate(watts.begin(), watts.end(), m_.driveRequest);

    std::array<double, 2> sink{}, source{};
    for (std::size_t i = 0; i < m_.banks.size(); ++i) {
        auto& bank = m_.banks[i];
        bank.watts = 0.;
        // A thermal stop disconnects both ports until a cold start. Voluntary
        // standby still runs on stored power. The starter has a separate cell.
        if (m_.reactor == Reactor::Stalled || policy_.bank[i] == BankMode::Isolated) continue;
        sink[i] = std::min(chargePort * unit, (bank.capacity - bank.energy) / (seconds * chargeEfficiency));
        if (policy_.bank[i] == BankMode::Auto)
            source[i] = std::min(dischargePort * unit, bank.energy * dischargeEfficiency / seconds);
    }
    const double chargeRoom = sink[0] + sink[1];
    const double dischargeRoom = source[0] + source[1];
    const bool online = m_.reactor == Reactor::Online;
    const double rating = normal * Boost(extra) * (1. - .18 * m_.wear);
    const double target = std::min({rating, m_.linkLimit, m_.requested + chargeRoom});
    // The governor follows load with a short lag. Headroom is not free energy.
    if (online) governor_ = std::min(rating, Ease(governor_, target, seconds, .74));
    const double tankLimit = tankSeconds_ / (seconds * (1. + extra));
    const double fuelCap = tankLimit >= 1. ? rating : std::max(0., tankLimit) * normal;
    m_.generationLimit = online ? std::min({rating, fuelCap, m_.linkLimit}) : 0.;
    m_.capacity = online ? std::min(governor_, fuelCap) : 0.;
    m_.linkLive = online || dischargeRoom > 0.;
    double available = std::min(m_.linkLimit, m_.capacity + dischargeRoom);

    PowerBands sharesGiven{};
    m_.distribution = 0.;
    // The indispensable group has first claim, followed by the main drives.
    // The downstream network has already accounted for local limits and ties.
    for (std::size_t band = watts.size(); band-- > 0;) {
        const double fed = std::min(watts[band], available);
        sharesGiven[band] = watts[band] > 0. ? fed / watts[band] : 1.;
        m_.distribution += fed;
        available -= fed;
        if (band == static_cast<std::size_t>(LoadGroup::Essential)) {
            m_.driveWatts = std::min(m_.driveRequest, available);
            available -= m_.driveWatts;
        }
    }
    m_.delivered = m_.distribution + m_.driveWatts;
    m_.curtailed = m_.delivered + 1.e-8 * unit < m_.requested;
    m_.output = std::min({m_.capacity, m_.linkLimit, m_.delivered + chargeRoom});
    const double gap = m_.delivered - m_.output;
    m_.storageLoss = 0.;
    for (std::size_t i = 0; i < m_.banks.size(); ++i) {
        auto& bank = m_.banks[i];
        if (gap > 0. && dischargeRoom > 0.) bank.watts = gap * source[i] / dischargeRoom;
        if (gap < 0. && chargeRoom > 0.) bank.watts = gap * sink[i] / chargeRoom;
        const double drain = bank.watts > 0. ? bank.watts / dischargeEfficiency : bank.watts * chargeEfficiency;
        m_.storageLoss += drain - bank.watts;
        bank.energy = std::clamp(bank.energy - drain * seconds, 0., bank.capacity);
    }

    const double fuelUse = online ? std::clamp(m_.output / normal, .012, 1.) * (1. + extra) : 0.;
    m_.fuelRate = std::min(tankSeconds_, fuelUse * seconds) / (ratedEndurance * seconds);
    tankSeconds_ = std::max(0., tankSeconds_ - fuelUse * seconds);
    m_.fuel = tankSeconds_ / ratedEndurance;

    // Fictional thermal curves. The electrical order stays linear as a hot
    // drive loses useful thrust. Reduced thrust also limits further heating.
    const double driveInput = m_.driveWatts / (ratedDrives * unit);
    const double reduction = Unit((m_.driveHeat - .68) / .36);
    m_.thrust = driveInput * (1. - .52 * reduction);
    const double hot = .10 + .44 * std::expm1(3.5 * m_.thrust) / std::expm1(3.15)
                       + .16 * std::max(0., driveInput - m_.thrust);
    m_.driveHeat = Unit(Ease(m_.driveHeat, hot, seconds, 14.));
    const double load = m_.output / normal;
    const double temperature = online ? .15 + .35 * load * load + 1.52 * extra * (.62 + .38 * load) : .09;
    m_.temperature = Unit(Ease(m_.temperature, temperature, seconds, online ? 24. : 15.));
    m_.wear = Unit(m_.wear + std::max(0., m_.temperature - .60) * seconds / 600.);
    return sharesGiven;
}

void Engineering::ReadBack(const PowerNetwork& grid) {
    m_.tie = !grid.Ties().empty() && grid.Ties().front().closed;
    for (std::size_t i = 0; i < m_.feeders.size(); ++i) {
        const auto& d = grid.Distributors()[i];
        m_.feeders[i] = {d.energised, d.loadWatts, d.ratedWatts, d.celsius, d.breaker};
    }
    m_.conversionLoss = 0.;
    for (std::size_t i = 0; i < count; ++i) {
        auto& b = m_.circuits[i];
        const auto& load = grid.LoadAt(first_ + i);
        b.input = load.suppliedWatts;
        b.delivered = b.input * (Alternating(static_cast<Circuit>(i)) ? inverterEfficiency : 1.);
        const bool live = !grid.IsCut(load.group) && std::ranges::any_of(load.feeds,
            [&](std::size_t feed) { return m_.feeders[feed].connected; });
        b.fraction = b.wanted > 0. ? Unit(b.delivered / b.wanted) : (live ? 1. : 0.);
        m_.conversionLoss += b.input - b.delivered;
    }
}

} // namespace titan::electrical
