#pragma once

// A temporary menu, for tests: what stands on the ship's weapon positions. One row for each, one button for each choice, and the
// lit one is what the ship has now. It goes away once weapons are bought and installed in the game itself.

#include "SideGuns.hpp"
#include "sim/ShipSimulation.hpp"

#include "pixie/runtime/ScreenCanvas.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace titan {

class LoadoutMenu {
public:
    enum class Row : std::size_t { MainStarboard, MainPort, SideStarboard, SidePort, RearGun, TopGun };
    static constexpr std::size_t kRows = 6;
    struct Choice {
        Row row;
        std::size_t option;
        bool operator==(const Choice&) const = default;
    };

    static constexpr pxPoint kOrigin{744.0, 16.0};
    static constexpr pxVec2 kSize{352.0, 232.0};

    static std::span<const std::string_view> Options(Row row) {
        static constexpr std::array<std::string_view, 3> guns{"1", "2", "3"};
        static constexpr std::array<std::string_view, SideGuns::kLoadouts> sides{"Empty", "1+1+1", "2+1", "3"};
        static constexpr std::array<std::string_view, 2> slot{"Empty", "Installed"};
        if (row <= Row::MainPort) return guns;
        if (row <= Row::SidePort) return sides;
        return slot;
    }

    static pxPoint ButtonAt(const Choice& choice) {
        return kOrigin + pxVec2{118.0 + static_cast<double>(choice.option) * Step(choice.row), 38.0 + 30.0 * static_cast<double>(choice.row)};
    }
    static pxVec2 ButtonSize(Row row) { return {Step(row) - 6.0, 24.0}; }

    static std::optional<Choice> Pick(pxPoint cursor) {
        for (std::size_t row = 0; row < kRows; ++row) {
            const auto which = static_cast<Row>(row);
            for (std::size_t option = 0; option < Options(which).size(); ++option) {
                const pxPoint at = ButtonAt({which, option});
                const pxVec2 size = ButtonSize(which);
                if (cursor.x >= at.x && cursor.y >= at.y && cursor.x < at.x + size.x && cursor.y < at.y + size.y) return Choice{which, option};
            }
        }
        return std::nullopt;
    }

    static std::size_t Current(Row row, const ShipSimulation& ship, const SideGuns& sides) {
        switch (row) {
            case Row::MainStarboard:
            case Row::MainPort: return ship.MountAt(static_cast<std::size_t>(row)).guns.Barrels().size() - 1;
            case Row::SideStarboard: return static_cast<std::size_t>(sides.Installed(SideGuns::Flank::Starboard));
            case Row::SidePort: return static_cast<std::size_t>(sides.Installed(SideGuns::Flank::Port));
            case Row::RearGun: return ship.GunAt(Station::RearGun).Installed() ? 1 : 0;
            case Row::TopGun: return ship.GunAt(Station::TopGun).Installed() ? 1 : 0;
        }
        return 0;
    }

    static void Draw(pixie::ScreenCanvas& screen, const ShipSimulation& ship, const SideGuns& sides) {
        constexpr std::array<std::string_view, kRows> names{"Main Starboard", "Main Port", "Side Starboard", "Side Port", "Aft gun", "Top gun"};
        constexpr pixie::TextStyle title{kFont, 16.0, {111, 224, 235}}, text{kFont, 13.0, {224, 235, 246}}, quiet{kFont, 11.0, {142, 161, 177}};
        screen.Rect(kOrigin, kSize, {10, 20, 30, 235});
        screen.Text("WEAPONS  /  TEST LOADOUT", kOrigin + pxVec2{12.0, 10.0}, title);
        for (std::size_t row = 0; row < kRows; ++row) {
            const auto which = static_cast<Row>(row);
            screen.Text(names[row], pxPoint{kOrigin.x + 12.0, ButtonAt({which, 0}).y + 4.0}, text);
            const auto options = Options(which);
            for (std::size_t option = 0; option < options.size(); ++option) {
                const pxPoint at = ButtonAt({which, option});
                const bool on = option == Current(which, ship, sides);
                screen.Rect(at, ButtonSize(which), on ? pxColorRgba{40, 104, 120, 255} : pxColorRgba{24, 38, 52, 255});
                if (on) screen.Rect(at, {3.0, ButtonSize(which).y}, {111, 224, 235});
                screen.Text(options[option], at + pxVec2{10.0, 4.0}, on ? text : quiet);
            }
        }
        screen.Text("Side guns: hardpoints of each weapon. They do not fire yet.", kOrigin + pxVec2{12.0, 214.0}, quiet);
    }

private:
    static constexpr const char* kFont = "fonts/inter-regular.ttf";
    static double Step(Row row) { return row <= Row::MainPort ? 74.0 : row <= Row::SidePort ? 56.0 : 111.0; }
};

} // namespace titan
