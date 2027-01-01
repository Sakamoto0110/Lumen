#pragma once

// The bus on a screen of the next console: five sliders, and what a finger on the glass touches. The model has no part for
// them, so they live on a page that any of the versatile screens can show. EnergyScreens draws it.

#include "BenchWiring.hpp"

#include "pixie/core/Spatial3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>

namespace titan {

struct BusPage {
    static constexpr BenchWiring::Page kPage = BenchWiring::Page::LogWeapons;
    static constexpr double kWidth = 512.0, kHeight = 243.0; // of the sheet, as the other working drawings
    static constexpr double kLow = 178.0, kHigh = 392.0;     // where every slider starts and ends
    static constexpr double kReach = 15.0;                   // above and below a slider's middle
    static constexpr double kBox = 448.0, kBoxWidth = 56.0;  // says whether a part follows the release

    struct Row {
        std::string_view control, name;
        double y; // of its middle
    };
    static constexpr std::array<Row, 5> kRows{{{"bus_release", "RELEASE", 42}, {"bus_clusters", "CLUSTERS", 92}, {"bus_ammunition", "AMMUNITION", 125},
                                               {"bus_recoil", "RECOIL BRAKE", 158}, {"bus_cooling", "COOLANT PUMPS", 191}}};

    struct Touch {
        std::string_view control;
        double x;         // on the sheet
        bool box = false; // on the box, and not on the slider
    };

    // `uv` on a page as wide as `aspect` times its height.
    static pxVec2 OnSheet(pxVec2 uv, double aspect) {
        const double scale = std::min(aspect / kWidth, 1.0 / kHeight);
        return {uv.x * aspect / scale, uv.y / scale};
    }
    static std::optional<Touch> At(pxVec2 sheet) {
        for (const auto& row : kRows) {
            if (std::abs(sheet.y - row.y) > kReach) continue;
            if (sheet.x >= kLow - 8.0 && sheet.x <= kHigh + 8.0) return Touch{row.control, sheet.x};
            if (&row != &kRows.front() && sheet.x >= kBox && sheet.x <= kBox + kBoxWidth) return Touch{row.control, sheet.x, true};
        }
        return std::nullopt;
    }

    // All five share one scale, so a part that follows stands right under the release.
    static double X(double factor) { return std::lerp(kLow, kHigh, BenchWiring::BusPlace(factor)); }
    static double Factor(double x) { return BenchWiring::BusFactor((x - kLow) / (kHigh - kLow)); }
};

} // namespace titan
