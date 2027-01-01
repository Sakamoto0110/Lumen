#include "Power.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>

namespace titan {

namespace {

constexpr std::size_t kNone = std::numeric_limits<std::size_t>::max();

} // namespace

void PowerNetwork::Reset(const PowerSetup& setup) {
    *this = {};
    for (const auto& entry : setup.distributors) {
        Distributor distributor;
        distributor.name = entry.name;
        distributor.ratedWatts = entry.ratedWatts;
        distributor.celsius = kAmbientCelsius;
        distributors_.push_back(std::move(distributor));
    }
    for (const auto& entry : setup.ties) ties_.push_back({entry.first, entry.second});
    for (const auto& entry : setup.loads) {
        Load load;
        load.group = entry.group;
        load.feeds = entry.feeds;
        load.reserveJoules = load.storedJoules = entry.reserveJoules;
        load.rechargeWatts = entry.rechargeWatts;
        loads_.push_back(std::move(load));
    }
}

bool PowerNetwork::Switch(std::size_t index, bool on) {
    if (index >= distributors_.size()) return false;
    auto& distributor = distributors_[index];
    if (distributor.breaker != Breaker::On && distributor.breaker != Breaker::Off) return false;
    if (on) TurnOn(index);
    else distributor.breaker = Breaker::Off;
    return true;
}

bool PowerNetwork::ResetBreaker(std::size_t index) {
    if (index >= distributors_.size() || distributors_[index].breaker != Breaker::Tripped) return false;
    TurnOn(index);
    return true;
}

bool PowerNetwork::SetTie(std::size_t index, TieMode mode) {
    if (index >= ties_.size()) return false;
    ties_[index].mode = mode;
    return true;
}

bool PowerNetwork::Cut(LoadGroup group, bool cut) {
    if (group == LoadGroup::Essential) return false;
    cut_[static_cast<std::size_t>(group)] = cut;
    return true;
}

bool PowerNetwork::Fail(std::size_t index) {
    if (index >= distributors_.size() || distributors_[index].breaker != Breaker::On) return false;
    Trip(index);
    return true;
}

bool PowerNetwork::Short(std::size_t index) {
    if (index >= distributors_.size() || distributors_[index].shorted) return false;
    distributors_[index].shorted = true;
    return true;
}

bool PowerNetwork::Repair(std::size_t index) {
    if (index >= distributors_.size()) return false;
    auto& distributor = distributors_[index];
    if (!distributor.shorted && distributor.trips == 0) return false;
    distributor.shorted = false;
    distributor.trips = 0;
    TurnOn(index);
    return true;
}

bool PowerNetwork::Spend(std::size_t index, double joules) {
    if (index >= loads_.size() || loads_[index].storedJoules < joules) return false;
    loads_[index].storedJoules -= std::max(0.0, joules);
    return true;
}

void PowerNetwork::SetReserve(std::size_t index, double joules, double rechargeWatts) {
    auto& load = loads_.at(index);
    load.reserveJoules = std::max(0.0, joules);
    load.rechargeWatts = std::max(0.0, rechargeWatts);
    load.storedJoules = std::min(load.storedJoules, load.reserveJoules);
}

void PowerNetwork::TurnOn(std::size_t index) {
    if (distributors_[index].breaker == Breaker::On) return;
    distributors_[index].breaker = Breaker::On;
    events_.push_back({PowerEvent::Kind::DistributorOn, index});
}

void PowerNetwork::Trip(std::size_t index) {
    auto& distributor = distributors_[index];
    if (distributor.breaker != Breaker::On) return;
    ++distributor.trips;
    distributor.breaker = distributor.trips > 1 ? Breaker::Locked : Breaker::Tripped;
    events_.push_back({PowerEvent::Kind::DistributorTripped, index});
}

std::vector<std::size_t> PowerNetwork::Buses(std::size_t without) const {
    std::vector<std::size_t> bus(distributors_.size());
    std::iota(bus.begin(), bus.end(), std::size_t{0});
    // Few enough for the plain way: repeat until no closed tie joins two different numbers.
    for (bool changed = true; changed;) {
        changed = false;
        for (std::size_t index = 0; index < ties_.size(); ++index) {
            const auto& tie = ties_[index];
            if (index == without || !tie.closed || bus[tie.first] == bus[tie.second]) continue;
            bus[tie.first] = bus[tie.second] = std::min(bus[tie.first], bus[tie.second]);
            changed = true;
        }
    }
    return bus;
}

std::vector<bool> PowerNetwork::Energised(const std::vector<std::size_t>& buses) const {
    std::vector<bool> result(buses.size());
    for (std::size_t index = 0; index < buses.size(); ++index) {
        for (std::size_t source = 0; source < buses.size(); ++source) {
            if (buses[source] == buses[index] && distributors_[source].Delivering()) result[index] = true;
        }
    }
    return result;
}

void PowerNetwork::StepTies(double seconds) {
    for (std::size_t index = 0; index < ties_.size(); ++index) {
        auto& tie = ties_[index];
        const bool before = tie.closed;
        if (tie.mode == TieMode::Auto) {
            // Judged as if this tie were open, or closing it would remove its own reason to be closed.
            const auto buses = Buses(index);
            const auto energised = Energised(buses);
            const bool shorted = std::ranges::any_of(std::array{tie.first, tie.second}, [&](std::size_t side) {
                for (std::size_t other = 0; other < buses.size(); ++other) {
                    if (buses[other] == buses[side] && distributors_[other].shorted) return true;
                }
                return false;
            });
            const bool wanted = !shorted && energised[tie.first] != energised[tie.second];
            tie.waiting = wanted ? tie.waiting + seconds : 0.0;
            tie.closed = wanted && tie.waiting >= kTieSeconds - 1e-9;
        } else {
            tie.closed = tie.mode == TieMode::Closed;
            tie.waiting = 0.0;
        }
        if (tie.closed != before) {
            events_.push_back({tie.closed ? PowerEvent::Kind::TieClosed : PowerEvent::Kind::TieOpened, index});
        }
    }
}

// A load that lost a feed moves to what is left: the most important first, one at a time.
void PowerNetwork::StepFeeds(double seconds) {
    std::size_t next = kNone;
    for (std::size_t index = 0; index < loads_.size(); ++index) {
        auto& load = loads_[index];
        const auto live = std::ranges::count_if(load.feeds, [&](std::size_t feed) { return distributors_[feed].energised; });
        if (live == static_cast<std::ptrdiff_t>(load.feeds.size())) load.moved = false;
        if (live == 0 || live == static_cast<std::ptrdiff_t>(load.feeds.size()) || load.moved) continue;
        if (next == kNone || load.group > loads_[next].group) next = index;
    }
    moving_ = next == kNone ? 0.0 : moving_ + seconds;
    if (next != kNone && moving_ >= kMoveSeconds - 1e-9) {
        loads_[next].moved = true;
        moving_ = 0.0;
    }
}

void PowerNetwork::SelectFeeds(std::size_t index, std::span<const std::size_t> feeds) {
    auto& load = loads_.at(index);
    if (std::ranges::equal(load.feeds, feeds)) return;
    for (const auto feed : feeds) (void)distributors_.at(feed);
    load.feeds.assign(feeds.begin(), feeds.end());
    load.moved = false;
}

void PowerNetwork::Step(std::span<const double> demandWatts, double seconds, PowerSource* supply) {
    if (!std::isfinite(seconds) || seconds <= 0.0) return;
    StepTies(seconds);
    const auto buses = Buses(kNone);
    // A short trips whatever still feeds it, through closed ties too.
    for (std::size_t faulty = 0; faulty < distributors_.size(); ++faulty) {
        if (!distributors_[faulty].shorted) continue;
        for (std::size_t source = 0; source < distributors_.size(); ++source) {
            if (buses[source] == buses[faulty]) Trip(source);
        }
    }
    const auto energised = Energised(buses);
    for (std::size_t index = 0; index < distributors_.size(); ++index) distributors_[index].energised = energised[index];
    StepFeeds(seconds);

    // What each load asks from each bus. Charging a reserve is a request of its own, in its own group.
    struct Request {
        std::size_t load;
        std::size_t feed; // which of the load's
        std::size_t bus;
        std::size_t priority;
        bool charging;
        double watts;
        double granted;
    };
    std::vector<Request> requests;
    for (std::size_t index = 0; index < loads_.size(); ++index) {
        auto& load = loads_[index];
        load.demandWatts = index < demandWatts.size() ? std::max(0.0, demandWatts[index]) : 0.0;
        load.suppliedWatts = load.reserveWatts = load.chargeWatts = 0.0;
        load.feedWatts.assign(load.feeds.size(), 0.0);
        std::vector<std::size_t> live; // which of its feeds
        for (std::size_t feed = 0; feed < load.feeds.size(); ++feed) if (energised[load.feeds[feed]]) live.push_back(feed);
        if (live.empty()) continue;
        const double parts = static_cast<double>(load.moved ? live.size() : load.feeds.size());
        const double missing = load.reserveJoules - load.storedJoules;
        const double charge = std::min(load.rechargeWatts, missing / seconds);
        for (const auto feed : live) {
            if (!IsCut(load.group) && load.demandWatts > 0.0)
                requests.push_back({index, feed, buses[load.feeds[feed]], static_cast<std::size_t>(load.group), false, load.demandWatts / parts, 0.0});
            if (!IsCut(LoadGroup::ReserveCharging) && charge > 0.0)
                requests.push_back({index, feed, buses[load.feeds[feed]], static_cast<std::size_t>(LoadGroup::ReserveCharging), true, charge / parts, 0.0});
        }
    }

    // Each bus serves its requests from the most important group down, sharing equally inside a group.
    for (std::size_t bus = 0; bus < distributors_.size(); ++bus) {
        double rated = 0.0;
        for (std::size_t index = 0; index < distributors_.size(); ++index) {
            if (buses[index] == bus && distributors_[index].Delivering()) rated += distributors_[index].ratedWatts;
        }
        double left = kCeiling * rated;
        for (std::size_t priority = kLoadGroupCount; priority-- > 0;) {
            double asked = 0.0;
            for (const auto& request : requests) {
                if (request.bus == bus && request.priority == priority) asked += request.watts;
            }
            if (asked <= 0.0) continue;
            const double share = std::clamp(left / asked, 0.0, 1.0); // what is left can round to just under nothing
            for (auto& request : requests) {
                if (request.bus == bus && request.priority == priority) request.granted = request.watts * share;
            }
            left -= asked * share;
        }
    }

    if (supply) {
        PowerBands requested{};
        for (const auto& entry : requests) requested[entry.priority] += entry.granted;
        const auto shares = supply->Dispatch(requested, seconds);
        if (!supply->LinkLive()) {
            for (auto& node : distributors_) node.energised = false;
        }
        for (auto& entry : requests) entry.granted *= std::clamp(shares[entry.priority], 0.0, 1.0);
    }

    for (std::size_t bus = 0; bus < distributors_.size(); ++bus) {
        if (buses[bus] != bus) continue;
        double total = 0.0, rated = 0.0;
        for (const auto& entry : requests) if (entry.bus == bus) total += entry.granted;
        for (std::size_t index = 0; index < distributors_.size(); ++index) {
            if (buses[index] == bus && distributors_[index].Delivering()) rated += distributors_[index].ratedWatts;
        }
        for (std::size_t index = 0; index < distributors_.size(); ++index) {
            if (buses[index] != bus) continue;
            auto& distributor = distributors_[index];
            distributor.loadWatts = distributor.Delivering() && rated > 0.0 ? total * distributor.ratedWatts / rated : 0.0;
        }
    }

    for (const auto& request : requests) {
        auto& load = loads_[request.load];
        load.feedWatts[request.feed] += request.granted;
        if (request.charging) {
            load.storedJoules = std::min(load.reserveJoules, load.storedJoules + request.granted * seconds);
            load.chargeWatts += request.granted;
        } else {
            load.suppliedWatts += request.granted;
        }
    }
    // The reserve is on the load's side of the breaker, so it also covers a load that was cut.
    for (std::size_t index = 0; index < loads_.size(); ++index) {
        auto& load = loads_[index];
        const double missing = load.demandWatts - load.suppliedWatts;
        if (missing <= 1e-9 * load.demandWatts) {
            load.suppliedWatts = load.demandWatts;
            continue;
        }
        if (load.storedJoules <= 0.0) continue;
        const double drawn = std::min(load.storedJoules, missing * seconds);
        load.storedJoules -= drawn;
        load.reserveWatts = drawn / seconds;
        load.suppliedWatts += load.reserveWatts;
        if (load.storedJoules <= 0.0) events_.push_back({PowerEvent::Kind::ReserveEmpty, index});
    }

    const double decay = std::exp(-seconds / kThermalSeconds);
    for (std::size_t index = 0; index < distributors_.size(); ++index) {
        auto& distributor = distributors_[index];
        const double load = distributor.LoadFraction();
        const double settles = kAmbientCelsius + (kRatedCelsius - kAmbientCelsius) * load * load;
        distributor.celsius = settles + (distributor.celsius - settles) * decay;
        if (distributor.celsius >= kTripCelsius) Trip(index);
    }
}

} // namespace titan
