#pragma once

// HUD regions and the blocks (items) placed in them. Plain game code, no engine types beyond pxPoint,
// so the model tests can check the placement.
//
// A region holds blocks in order. Each block says whether it is available and how wide it is
// (its measure, in reference pixels at the 1440x720 reference); one block may fill the width its
// region has left. Placement puts the available blocks side by side, `pad` apart, so a block can
// move to another region, or drop out, without touching the others.

#include <pixie/pxPoint.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace weapons_lab {

struct HudRect {
    double x = 0, y = 0, width = 0, height = 0;
    bool Contains(pxPoint p) const { return p.x >= x && p.y >= y && p.x < x + width && p.y < y + height; }
    double Right() const { return x + width; }
    double Bottom() const { return y + height; }
};

// The panel's blocks. A block is drawn and read only where its region placed it.
enum class HudBlock {
    Drive, Transmission, Firing, PowerCooling, Radar, Target,       // the lower console (the bar)
    Cameras, Electrical, Cooling, Thermal, CycleSetup, EventLog,  // the upper panel
};
inline constexpr int kHudBlockCount = 12;

// What a block's availability and width may depend on. Input is read without the full view, so
// this holds only what the Project keeps current on the panel itself.
struct HudContext {
    int gearCount = 4;
    bool upper = false; // the upper panel is shown (the view is large enough for it)
};

// The upper panel needs room: from 1680 x 900 up it holds the cameras, power, cooling, thermal, cycle
// setup and the event log; on a smaller view the bar keeps POWER COOLING and the rest open as overlays.
inline constexpr double kUpperPanelMinWidth = 1680.0, kUpperPanelMinHeight = 900.0;
inline constexpr double kUpperPanelHeight = 150.0; // reference pixels
inline bool UpperPanelFits(double width, double height) { return width >= kUpperPanelMinWidth && height >= kUpperPanelMinHeight; }

struct HudItem {
    HudBlock block;
    const char* name;
    bool (*available)(const HudContext&);
    double (*measure)(const HudContext&); // reference pixels
    bool fills = false;                    // takes the width its region has left (at least its measure)
};
struct HudRegion {
    const char* name;
    std::vector<HudItem> items; // left to right
};

// The bar along the bottom of the view, the CDC console's lower console: every block, in order, as
// the hands use them (drive, transmission, firing), then the fixed homes of power and cooling, the
// radar and the target selector. At the reference width the boxes and their gaps fill exactly
// 1440 px; Target takes whatever a wider view adds. With the upper panel, POWER COOLING moves up there
// and the hands' blocks widen.
inline const HudRegion& BarRegion() {
    const auto always = [](const HudContext&) { return true; };
    static const HudRegion bar{"bar", {
        {HudBlock::Drive, "DRIVE", always, [](const HudContext& c) { return c.upper ? 260.0 : 240.0; }},
        {HudBlock::Transmission, "TRANSMISSION", always, [](const HudContext& c) { return c.upper ? 240.0 : 220.0; }},
        {HudBlock::Firing, "FIRING", always, [](const HudContext& c) { return c.upper ? 390.0 : 330.0; }},
        {HudBlock::PowerCooling, "POWER  COOLING", [](const HudContext& c) { return !c.upper; }, [](const HudContext&) { return 190.0; }},
        {HudBlock::Radar, "RADAR", always, [](const HudContext& c) { return c.upper ? 220.0 : 170.0; }},
        {HudBlock::Target, "TARGET SELECTOR", always, [](const HudContext&) { return 220.0; }, true},
    }};
    return bar;
}

// The upper panel along the top of the view: what is read or set between engagements, left to
// right: the cameras, the electrical reserve and power flow, cooling, the thermal readings, the cycle
// setup and the event log, which takes whatever a wider view adds.
inline const HudRegion& UpperRegion() {
    const auto shown = [](const HudContext& c) { return c.upper; };
    static const HudRegion upper{"upper", {
        {HudBlock::Cameras, "CAMERAS", shown, [](const HudContext&) { return 160.0; }},
        {HudBlock::Electrical, "ELECTRICAL", shown, [](const HudContext&) { return 240.0; }},
        {HudBlock::Cooling, "COOLING", shown, [](const HudContext&) { return 260.0; }},
        {HudBlock::Thermal, "THERMAL", shown, [](const HudContext&) { return 190.0; }},
        {HudBlock::CycleSetup, "CYCLE SETUP", shown, [](const HudContext&) { return 220.0; }},
        {HudBlock::EventLog, "EVENT LOG", shown, [](const HudContext&) { return 250.0; }, true},
    }};
    return upper;
}

struct HudPlacement {
    std::array<HudRect, kHudBlockCount> boxes{};
    std::array<bool, kHudBlockCount> shown{};
};

// Places a region's available blocks left to right in `area`, `pad` apart, at `scale`.
inline void PlaceRegion(const HudRegion& region, const HudContext& context, const HudRect& area, double pad, double scale,
                        HudPlacement& placement) {
    double fixed = 0.0;
    int count = 0;
    for (const auto& item : region.items) {
        if (!item.available(context)) continue;
        if (!item.fills) fixed += item.measure(context) * scale;
        ++count;
    }
    const double gaps = pad * std::max(0, count - 1);
    double x = area.x;
    for (const auto& item : region.items) {
        if (!item.available(context)) continue;
        double width = item.measure(context) * scale;
        if (item.fills) width = std::max(width, area.width - fixed - gaps);
        const auto index = static_cast<std::size_t>(item.block);
        placement.boxes[index] = {x, area.y, width, area.height};
        placement.shown[index] = true;
        x += width + pad;
    }
}

} // namespace weapons_lab
