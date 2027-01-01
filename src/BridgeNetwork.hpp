#pragma once

#include "BridgeGlass.generated.hpp"
#include "sim/Engineering.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>

namespace titan::crew::bridge {

inline constexpr auto size = stations.size();
inline constexpr auto none = size;
inline constexpr auto main = 0u;
inline constexpr auto engineering = 5u;
inline constexpr auto table = size - 1;
inline constexpr std::array<std::string_view, static_cast<int>(Channel::Count)> channels{
    "Power", "Drives", "Habitat", "Transit", "Alerts"
};
static_assert(stations[main].kind == Kind::Desk && stations[engineering].kind == Kind::Engineer &&
              stations[table].kind == Kind::Table);

constexpr int Deck(std::size_t i) { return int(stations[i].seat.y / 4.); }

constexpr auto glassCounts = [] {
    std::array<int, size> counts{};
    for (const auto& pane : glass) ++counts[pane.owner];
    // Eight cabinet readouts, seven authored glasses and two end panels.
    // A different layout or an additional tile does not add a physical screen.
    counts[main] = 17;
    counts[engineering] = 2;
    return counts;
}();

constexpr bool Routable(std::size_t i) {
    // The main desk and engineering have dedicated large instruments.
    return i < size && glassCounts[i] > 0 && i != main && i != engineering;
}

inline std::size_t Nearest(pxVec3 feet) {
    double best = std::numeric_limits<double>::infinity();
    auto result = none;
    for (std::size_t i = 0; i < size; ++i) {
        const auto& s = stations[i];
        const auto d = feet - s.seat;
        if (std::abs(d.y) > .87) continue;
        const auto front = glm::dot(s.facing, d);
        const auto side = std::abs(d.x*s.facing.z - d.z*s.facing.x);
        const auto radius = d.x*d.x + d.z*d.z;
        if (s.kind == Kind::Table) {
            if (radius > 2.12*2.12) continue;
        } else {
            const double reach = s.kind == Kind::Pod ? 1.06 : s.kind == Kind::Engineer ? 5.96 :
                                 i == main || glassCounts[i] >= 14 ? 4.2 :
                                 s.kind == Kind::Repeater && s.seat.y == 8. ? .74 : 1.76;
            if (front > .83 || front < (s.kind == Kind::Engineer ? -2.22 : -1.88) || side > reach) continue;
        }
        if (radius < best) { best = radius; result = i; }
    }
    return result;
}

// Session-local switchboard. A station may follow any crew data channel.
// A sleeping glass retains its assignment and draws standby power.
class Network {
public:
    Network() {
        for (std::size_t i = 0; i < size; ++i) channels_[i] = stations[i].channel;
    }
    Channel Feed(std::size_t i) const { return channels_.at(i); }
    bool Awake(std::size_t i) const { return !sleeping_.at(i); }
    bool Online(std::size_t i, const electrical::Meters& grid) const { return grid.DisplaysOn() && Awake(i); }
    bool Identifying(std::size_t i, double now) const { return identify_ == i && now < until_; }
    std::uint64_t Revision() const { return revision_; }
    void Route(std::size_t i, Channel channel) {
        if (!Routable(i) || channel >= Channel::Count || channels_[i] == channel) return;
        channels_[i] = channel;
        ++revision_;
    }
    void Toggle(std::size_t i) {
        if (i >= size || !glassCounts[i]) return;
        sleeping_[i] = !sleeping_[i];
        if (identify_ == i) identify_ = none;
        ++revision_;
    }
    void Identify(std::size_t i, double now) {
        if (i >= size || !glassCounts[i] || !Awake(i)) return;
        identify_ = i;
        until_ = now + 5.;
        ++revision_;
    }
    void Wake() {
        sleeping_.fill(false);
        ++revision_;
    }
    std::size_t Sleeping() const { return std::ranges::count(sleeping_, true); }
    double Load(double now) const {
        double total = 0., active = 0.;
        for (std::size_t i = 0; i < size; ++i) {
            const double cost = 1. + .42 * glassCounts[i];
            total += cost;
            active += cost * (sleeping_[i] ? .06 : Identifying(i, now) ? 1.28 : 1.);
        }
        return active / total;
    }

private:
    std::array<Channel, size> channels_{};
    std::array<bool, size> sleeping_{};
    std::uint64_t revision_ = 0;
    std::size_t identify_ = none;
    double until_ = 0.;
};

} // namespace titan::crew::bridge
