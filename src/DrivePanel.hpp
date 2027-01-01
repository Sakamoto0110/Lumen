#pragma once

// The DRIVE page of the present console, and the developer keys that stand in for the drive's controls
// until the next console has them.

#include "CharacterControls.hpp"
#include "sim/ShipSimulation.hpp"
#include "pixie/platform/Input.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <string>

namespace titan {

class DrivePanel {
public:
    static void Draw(pixie::ScreenCanvas& screen, const TraverseDrive& drive) {
        constexpr pixie::TextStyle row{"fonts/inter-regular.ttf", 15, {224, 235, 246}};
        constexpr pixie::TextStyle small{"fonts/inter-regular.ttf", 11, {153, 175, 193}};
        const auto& controls = drive.Controls();
        const auto& gears = drive.Gears();
        std::string condition;
        for (std::size_t index = 0; index < gears.gears.size(); ++index) {
            const auto& gear = gears.gears[index];
            condition += gear.enabled ? std::format("  {}{:.0f}", static_cast<int>(index) == gears.active ? "*" : "", 100.0 * gear.health)
                                      : std::string("  off");
        }
        screen.Text(std::format("{}   gears %{}   strain {:.2f}", weapons_lab::CouplingName(drive.Coupling()), condition, drive.Strain()),
                    {18, 72}, row);
        constexpr std::array policies{"economy", "responsive", "preserve"};
        screen.Text(std::format("Power {:.0f}%   {:.1f} RPM   Injection {:.0f}%   {}   {}", 100.0 * controls.power, controls.requestedRpm,
                                100.0 * controls.injection, controls.overload ? "OVERLOAD" : "locked",
                                policies[static_cast<std::size_t>(controls.policy)]), {18, 94}, row);
        const auto brake = drive.BrakeDropped() ? "BRAKE DOWN" : "Brake released";
        screen.Text(gears.repairing ? std::format("{}   Repairing {:.0f}%", brake, 100.0 * gears.repairProgress) : brake, {18, 116}, row);
        screen.Text("-/= injection   O overload   K couple   R repair   Ins policy   ,/. RPM   Shift+1-4 gears",
                    {18, screen.Size().y - 18}, small);
    }

    static void ReadKeys(const pixie::Input& input, ShipSimulation& ship, Station station) {
        using pixie::Key;
        const auto& drive = ship.MountAt(static_cast<std::size_t>(station)).traverse;
        const auto& controls = drive.Controls();
        const int injection = int(input.WasPressed(Key::Equal)) - int(input.WasPressed(Key::Minus));
        if (injection != 0) ship.Submit(SetInjection{station, controls.injection + 0.1 * injection});
        const int speed = int(input.WasPressed(Key::Period)) - int(input.WasPressed(Key::Comma));
        if (speed != 0) ship.Submit(SetRequestedRpm{station, controls.requestedRpm + 0.2 * speed});
        if (input.WasPressed(Key::O)) ship.Submit(SetOverload{station, !controls.overload});
        if (input.WasPressed(Key::K)) ship.Submit(CoupleGearbox{station, drive.Gears().disconnected});
        if (input.WasPressed(Key::R)) ship.Submit(RepairGearbox{station});
        if (input.WasPressed(kPanelPolicy)) {
            const auto next = (static_cast<int>(controls.policy) + 1) % 3;
            ship.Submit(SetShiftPolicy{station, static_cast<weapons_lab::ShiftPolicy>(next)});
        }
    }

    // Shift with a number switches a gear, so the caller must not read it as a station.
    static bool ReadGearKeys(const pixie::Input& input, ShipSimulation& ship, Station station) {
        using pixie::Key;
        if (!input.IsDown(Key::LeftShift) && !input.IsDown(Key::RightShift)) return false;
        constexpr std::array keys{Key::Num1, Key::Num2, Key::Num3, Key::Num4};
        const auto& gears = ship.MountAt(static_cast<std::size_t>(station)).traverse.Gears().gears;
        for (std::size_t index = 0; index < std::min(keys.size(), gears.size()); ++index) {
            if (input.WasPressed(keys[index])) ship.Submit(EnableGear{station, index, !gears[index].enabled});
        }
        return true;
    }
};

} // namespace titan
