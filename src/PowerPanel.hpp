#pragma once

// The POWER page of the present console, and the developer keys that stand in for the switches the next
// console will have. Both only read the ship's state and send it commands.

#include "sim/ShipSimulation.hpp"
#include "pixie/platform/Input.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace titan {

class PowerPanel {
public:
    static void Draw(pixie::ScreenCanvas& screen, const ShipSimulation& ship, std::size_t station) {
        constexpr pixie::TextStyle row{"fonts/inter-regular.ttf", 15, {224, 235, 246}};
        constexpr pixie::TextStyle small{"fonts/inter-regular.ttf", 11, {153, 175, 193}};
        const auto& power = ship.Power();
        double y = 76.0;
        const auto line = [&](const std::string& text) {
            screen.Text(text, {18, y}, row);
            y += 21.0;
        };
        for (const auto& distributor : power.Distributors()) {
            line(std::format("{}   {:3.0f}%   {:3.0f} °C   {}", distributor.name, 100.0 * distributor.LoadFraction(),
                             distributor.celsius, StateOf(distributor)));
        }
        for (const auto& tie : power.Ties()) {
            constexpr std::array modes{"open", "auto", "closed"};
            line(std::format("Tie   {}   {}", modes[static_cast<std::size_t>(tie.mode)], tie.closed ? "CLOSED" : "OPEN"));
        }
        if (station < kMountCount) line(std::format("Reserve   {:3.0f}%", 100.0 * power.LoadAt(station).Charge()));
        std::string cut;
        for (const auto& [group, name] : kGroups) {
            if (power.IsCut(group)) cut += std::format("{}{}", cut.empty() ? "" : ", ", name);
        }
        line(std::format("Cut   {}", cut.empty() ? "none" : cut));
        screen.Text("F1/F2 fail, repair A/B (Shift short)   F5 reset   F6 tie   F7-F9 cut hull, radar, cooling",
                    {18, screen.Size().y - 18}, small);
    }

    static void ReadKeys(const pixie::Input& input, ShipSimulation& ship) {
        using pixie::Key;
        const auto& power = ship.Power();
        const bool shift = input.IsDown(Key::LeftShift) || input.IsDown(Key::RightShift);
        constexpr std::array faults{Key::F1, Key::F2};
        for (std::size_t index = 0; index < std::min(faults.size(), power.Distributors().size()); ++index) {
            if (!input.WasPressed(faults[index])) continue;
            const auto& distributor = power.Distributors()[index];
            if (distributor.shorted || distributor.trips > 0) ship.Submit(RepairDistributor{index});
            else if (shift) ship.Submit(ShortDistributor{index});
            else ship.Submit(FailDistributor{index});
        }
        if (input.WasPressed(Key::F5)) {
            for (std::size_t index = 0; index < power.Distributors().size(); ++index) {
                if (power.Distributors()[index].breaker == Breaker::Tripped) ship.Submit(ResetDistributor{index});
            }
        }
        if (input.WasPressed(Key::F6) && !power.Ties().empty()) {
            const auto next = (static_cast<int>(power.Ties()[0].mode) + 1) % 3;
            ship.Submit(SetTieMode{0, static_cast<TieMode>(next)});
        }
        constexpr std::array cuts{Key::F7, Key::F8, Key::F9};
        for (std::size_t index = 0; index < cuts.size(); ++index) {
            if (input.WasPressed(cuts[index])) ship.Submit(CutLoads{kGroups[index].first, !power.IsCut(kGroups[index].first)});
        }
    }

private:
    static constexpr std::array<std::pair<LoadGroup, std::string_view>, 3> kGroups{{
        {LoadGroup::HullServices, "hull services"}, {LoadGroup::RadarSearch, "radar"}, {LoadGroup::Cooling, "cooling"}}};

    static std::string_view StateOf(const Distributor& distributor) {
        if (distributor.shorted) return "SHORT";
        switch (distributor.breaker) {
            case Breaker::On: return "ON";
            case Breaker::Off: return "OFF";
            case Breaker::Tripped: return "TRIPPED";
            case Breaker::Locked: return "OUT, NEEDS REPAIR";
        }
        return {};
    }
};

} // namespace titan
