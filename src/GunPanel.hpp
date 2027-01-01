#pragma once

// The GUNS page of the present console, and the developer keys that stand in for the firing controls
// until the next console has them.

#include "sim/ShipSimulation.hpp"
#include "pixie/platform/Input.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <string>

namespace titan {

class GunPanel {
public:
    static void Draw(pixie::ScreenCanvas& screen, const ShipSimulation& ship, std::size_t station) {
        constexpr pixie::TextStyle row{"fonts/inter-regular.ttf", 15, {224, 235, 246}};
        constexpr pixie::TextStyle small{"fonts/inter-regular.ttf", 11, {153, 175, 193}};
        const auto& guns = ship.MountAt(station).guns;
        const auto& controls = guns.Controls();
        screen.Text(std::format("{}   {}   {:.0f}%   {:.0f}/min{}", FireLimitName(guns.Limit()),
                                controls.salvo == weapons_lab::SalvoMode::All ? "all" : "alternate", 100.0 * controls.cadence,
                                guns.RoundsPerMinute(), controls.heatLock ? "" : "   UNSTABLE"), {18, 72}, row);
        double y = 94.0;
        for (std::size_t index = 0; index < guns.Barrels().size(); ++index) {
            screen.Text(std::format("{}   {}   {:3.0f} °C   {:3.0f}%", index + 1, StateOf(guns, index),
                                    guns.Barrels()[index].state.baseTemp, 100.0 * (1.0 - guns.Barrels()[index].state.wear)), {18, y}, row);
            y += 20.0;
        }
        const auto& cooling = ship.Cooling();
        screen.Text(std::format("Rounds {}/{}   Absorber {:.0f} °C   Coolant {:.0f}%  {:.0f} °C{}", guns.Buffer(), guns.BufferCapacity(),
                                guns.AbsorberCelsius(), 100.0 * cooling.Force(), cooling.LoopAt(station % 2).circuit.temperature,
                                cooling.Joined() ? "  joined" : ""), {18, y}, row);
        screen.Text("M arm  Space fire  N salvo  [/] cadence  H heat lock  B/Shift+B coolant  J join  U service",
                    {18, screen.Size().y - 18}, small);
    }

    // The rear gun and the top gun, which carry their own state.
    static void DrawBig(pixie::ScreenCanvas& screen, const ShipSimulation& ship, Station station) {
        constexpr pixie::TextStyle row{"fonts/inter-regular.ttf", 15, {224, 235, 246}};
        constexpr pixie::TextStyle small{"fonts/inter-regular.ttf", 11, {153, 175, 193}};
        const auto& gun = ship.GunAt(station);
        screen.Text(FireLimitName(ship.LimitOf(station)), {18, 72}, row);
        screen.Text(std::format("Capacitors {:.0f}%   Pressure {:.0f}%", 100.0 * ship.Charge(station),
                                100.0 * ship.Pressure().Pressure(static_cast<std::size_t>(station))), {18, 94}, row);
        screen.Text(std::format("Rounds {} ready, {} below   Reload {:.0f} s", gun.Ready(), gun.Magazine(), gun.ReloadSeconds()), {18, 116}, row);
        screen.Text("I install  G extend  M arm  Space fire  W/S counter", {18, screen.Size().y - 18}, small);
    }

    static void ReadKeys(const pixie::Input& input, ShipSimulation& ship, Station station) {
        using pixie::Key;
        const auto& controls = ship.MountAt(static_cast<std::size_t>(station)).guns.Controls();
        const bool shift = input.IsDown(Key::LeftShift) || input.IsDown(Key::RightShift);
        if (input.WasPressed(Key::M)) ship.Submit(ArmGuns{station, !controls.armed});
        if (input.WasPressed(Key::N)) {
            ship.Submit(SetSalvoMode{station, controls.salvo == weapons_lab::SalvoMode::All ? weapons_lab::SalvoMode::Alt
                                                                                             : weapons_lab::SalvoMode::All});
        }
        const int pace = int(input.WasPressed(Key::RightBracket)) - int(input.WasPressed(Key::LeftBracket));
        if (pace != 0) ship.Submit(SetCadence{station, controls.cadence + pace / 12.0});
        if (input.WasPressed(Key::H)) ship.Submit(SetHeatLock{station, !controls.heatLock});
        if (input.WasPressed(Key::B)) ship.Submit(SetCoolantForce{ship.Cooling().Force() + (shift ? -0.1 : 0.1)});
        if (input.WasPressed(Key::J)) ship.Submit(JoinCoolantLoops{!ship.Cooling().Joined()});
        if (input.WasPressed(Key::U)) ship.Submit(ServiceGuns{station});
    }

private:
    static std::string StateOf(const GunBattery& guns, std::size_t index) {
        const auto& barrel = guns.Barrels()[index];
        if (barrel.stalled) return "STALLED";
        if (barrel.state.worn) return "WORN";
        if (barrel.state.locked && guns.Controls().heatLock) return "HEAT LOCK";
        return weapons_lab::BarrelPhaseName(guns.Phase(index));
    }
};

} // namespace titan
