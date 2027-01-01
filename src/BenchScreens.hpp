#pragma once

// What the next console's screens show. The screens are coarse on purpose: the gauges carry the detail. Nothing here
// forecasts or recommends, and what is not known is left out.

#include "BenchWiring.hpp"
#include "CdcRadar.hpp"
#include "CdcThermalView.hpp"

#include "pixie/render/View.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace titan {

class BenchScreens {
public:
    struct Area {
        pxPoint origin{};
        pxVec2 size{};
    };
    static constexpr pxColorRgba kBright{232, 240, 244};
    static constexpr pxColorRgba kMint{150, 232, 208};
    static constexpr pxColorRgba kCream{246, 230, 196};
    static constexpr pxColorRgba kLine{72, 140, 134};

    // The nine scales of the radar: how far each one reaches, in km.
    static double ScaleKm(int scale) {
        constexpr std::array reach{1'000.0, 10'000.0, 50'000.0, 100'000.0, 200'000.0, 500'000.0, 1'000'000.0, 1'500'000.0, RadarMapping::kRangeKm};
        return reach[static_cast<std::size_t>(std::clamp(scale, 0, 8))];
    }

    static Area Whole(const pixie::ScreenCanvas& screen) { return {{0, 0}, screen.Size()}; }
    // The four quarters of the main screen, in reading order.
    static Area Quarter(pxVec2 size, std::size_t index) {
        const pxVec2 half = size * 0.5;
        return {{index % 2 == 0 ? 0.0 : half.x, index < 2 ? 0.0 : half.y}, half};
    }

    static void Radar(pixie::ScreenCanvas& screen, const ShipSimulation& ship, int scale) {
        CdcRadar::DrawRound(screen, ship, ScaleKm(scale));
    }

    static void Plate(pixie::ScreenCanvas& screen, std::string_view text) {
        screen.Rect({0, 0}, screen.Size(), {186, 236, 222});
        screen.FlushLayer();
        Centered(screen, Whole(screen), text, screen.Size().y * 0.62, {18, 34, 36});
    }

    static void LimitLine(pixie::ScreenCanvas& screen, std::string_view text) {
        Centered(screen, Whole(screen), text, screen.Size().y * 0.78, text == "READY" ? kMint : kCream);
    }

    static void TargetData(pixie::ScreenCanvas& screen, const Area& area, const ShipSimulation& ship) {
        const auto target = ship.Director().Target();
        const auto* file = target ? ship.Contacts().File(*target) : nullptr;
        if (!file) return Title(screen, area, "NO TARGET", {});
        const auto& radar = ship.Radar();
        const auto* echo = radar.Selected();
        const auto* reading = ship.Director().Reading();
        const auto known = file->Known();
        std::vector<Row> rows;
        const auto heading = [](double across, double ahead) {
            const double degrees = std::atan2(across, ahead) * 180.0 / std::numbers::pi;
            return std::format("{:03.0f}°", degrees < 0.0 ? degrees + 360.0 : degrees);
        };
        std::string age;
        if (echo && echo->id == *target) {
            rows.push_back({"RANGE", Kilometers(echo->measurement.RangeKm())});
            rows.push_back({"BEARING", std::format("{:03.0f}°", echo->measurement.BearingDegrees())});
            age = std::format("{:.1f} S", radar.MeasurementAge(*echo));
        } else if (reading) {
            const auto& p = reading->positionKm;
            rows.push_back({"RANGE", Kilometers(std::hypot(p[0], p[1], p[2]))});
            rows.push_back({"BEARING", heading(-p[2], -p[0])});
            age = std::format("{:.0f} S", ship.Director().Age());
        }
        if (reading) {
            const auto& v = reading->velocityKmPerSecond;
            rows.push_back({"SPEED", std::format("{:.1f} KM/S", std::hypot(v[0], v[1], v[2]))});
            rows.push_back({"COURSE", heading(-v[2], -v[0])});
        }
        using weapons_lab::Known;
        if (known.how == Known::Conflict) {
            rows.push_back({"CLAIMS", file->claim.name});
            rows.push_back({"SEEN", file->sighting.name});
        } else if (known.how != Known::Radar) {
            rows.push_back({known.how == Known::Seen ? "HULL" : "CLAIMS", known.identity.name});
            if (const auto* owner = Traffic::Table().OrgAt(known.identity.org)) rows.push_back({"OWNER", owner->name});
            if (known.identity.authority > 0) rows.push_back({"AUTHORITY", std::format("LEVEL {}", known.identity.authority)});
        } else if (file->read) {
            rows.push_back({"TRANSPONDER", "NONE"});
        }
        if (file->hail != weapons_lab::HailMessage::None)
            rows.push_back({"HAIL", file->answered ? "ANSWERED" : file->unanswered ? "NO REPLY" : "WAITING"});
        if (ship.Director().Alerted(*target)) rows.push_back({"TARGET", "ALERTED"});
        const std::string standing = known.how == Known::Conflict ? "CONFLICT" :
                                     known.how == Known::Radar ? "" : weapons_lab::StandingName(known.standing.standing);
        Title(screen, area, std::format("{:02}   {}", *target, standing), age);
        Rows(screen, area, rows);
    }

    static void FiringData(pixie::ScreenCanvas& screen, const Area& area, const ShipSimulation& ship, const BenchWiring& wiring) {
        const auto& director = ship.Director();
        const auto state = director.State();
        Title(screen, area, std::format("SOLUTION   {}", SolutionStateName(state)),
              state == SolutionState::None ? "" : std::format("{:.1f} S", director.Age()));
        std::vector<Row> rows;
        const auto station = wiring.Selected();
        const auto index = static_cast<std::size_t>(station);
        if (index < kMountCount) {
            constexpr std::array locks{"OFF", "TARGET", "SOLUTION"};
            rows.push_back({"LOCK", locks[static_cast<std::size_t>(ship.MountAt(index).lock)]});
        }
        if (const auto aim = ship.AimOf(station)) {
            rows.push_back({"ERROR", aim->inArc ? std::format("{:.2f}°", aim->errorDegrees) : "OUT OF ARC"});
            rows.push_back({"FLIGHT", std::format("{:.0f} S", aim->solution.flightSeconds)});
        }
        if (!director.Rounds().empty()) {
            double next = 1e9;
            for (const auto& round : director.Rounds()) next = std::min(next, director.Remaining(round));
            rows.push_back({"IN FLIGHT", std::format("{}   {:.0f} S", director.Rounds().size(), next)});
        }
        if (director.LastImpact()) rows.push_back({"LAST", ImpactName(director.LastImpact()->result)});
        if (index < kMountCount) {
            const auto& guns = ship.MountAt(index).guns;
            rows.push_back({"CHAMBER", guns.Controls().heatLock ? "STABLE" : "UNSTABLE"});
            std::string barrels;
            for (std::size_t barrel = 0; barrel < guns.Barrels().size(); ++barrel) {
                const auto lamp = wiring.Lamp("lamp_barrel_state_" + std::to_string(barrel + 1), ship);
                barrels += std::format("{}{} {}", barrels.empty() ? "" : "  ", barrel + 1,
                                       guns.Barrels()[barrel].stalled ? "STALL" : lamp == "ready" ? "RDY" : lamp == "reload" ? "RLD" : "OUT");
            }
            rows.push_back({"BARRELS", barrels});
            rows.push_back({"ROUNDS", std::format("{} / {}", guns.Buffer(), guns.Magazine())});
        } else {
            const auto& gun = ship.GunAt(station);
            rows.push_back({"BANK", std::format("{:.0f}%", 100.0 * ship.Charge(station))});
            rows.push_back({"ROUNDS", std::format("{} / {}", gun.Ready(), gun.Magazine())});
        }
        Rows(screen, area, rows);
    }

    static void GearSetup(pixie::ScreenCanvas& screen, const Area& area, const ShipSimulation& ship, Station station) {
        const auto index = static_cast<std::size_t>(station);
        if (index >= kMountCount) return Title(screen, area, "NO GEARBOX", {});
        const auto& drive = ship.MountAt(index).traverse;
        const auto& gears = drive.Gears();
        Title(screen, area, "GEARBOX", Upper(weapons_lab::CouplingName(drive.Coupling())));
        std::vector<Row> rows;
        for (std::size_t gear = 0; gear < gears.gears.size(); ++gear) {
            rows.push_back({std::format("GEAR {}{}", gear + 1, static_cast<int>(gear) == gears.active ? "  <" : ""),
                            gears.gears[gear].enabled ? std::format("{:.0f}%", 100.0 * gears.gears[gear].health) : "OFF"});
        }
        rows.push_back({"STRAIN", std::format("{:.2f}", drive.Strain())});
        if (gears.repairing) rows.push_back({"REPAIR", std::format("{:.0f}%", 100.0 * gears.repairProgress)});
        Rows(screen, area, rows);
    }

    // Scale the lens before rendering. Keep depth, clip planes and the screen layout unchanged.
    static pixie::View CameraView(const pixie::View& original, int magnification) {
        auto projection = original.ProjectionMatrix();
        projection[0][0] *= magnification;
        projection[1][1] *= magnification;
        return {original.ViewMatrix(), projection, original.Viewport()};
    }

    static void TargetCamera(pixie::ScreenCanvas& screen, const Area& area, const ShipSimulation& ship, int magnification) {
        const auto target = ship.Director().Target();
        const auto sightings = ship.InSight();
        const auto seen = std::ranges::find_if(sightings, [&](const Sighting& sighting) { return sighting.contact == target; });
        const pxPoint center{area.origin.x + area.size.x * 0.5, area.origin.y + area.size.y * 0.5};
        screen.Rect(area.origin, area.size, {9, 20, 30});
        screen.FlushLayer();
        Dice stars{target.value_or(0) + 7};
        for (int star = 0; star < 60; ++star) {
            const double x = (stars.Draw() - 0.5) * magnification + 0.5;
            const double y = (stars.Draw() - 0.5) * magnification + 0.5;
            if (x < 0.0 || x > 1.0 || y < 0.0 || y > 1.0) continue;
            screen.Circle({area.origin.x + x * area.size.x, area.origin.y + y * area.size.y}, 0.7, {150, 178, 204, 190});
        }
        const double text = Text(area);
        const pixie::TextStyle style{kFont, text, kMint};
        screen.Text("TARGET CAM", {area.origin.x + text, area.origin.y + text * 0.6}, style);
        if (!ship.Contacts().CameraOn()) return Right(screen, area, "OFF", area.origin.y + text * 0.6, text, kCream);
        Right(screen, area, std::format("{}x", magnification), area.origin.y + text * 0.6, text, kCream);
        if (seen == sightings.end()) return;
        const double range = std::max(seen->rangeKm, 0.001);
        const double plain = 2.0 * range * std::tan(0.5 * Traffic::kPlainFieldDegrees * std::numbers::pi / 180.0);
        const double kilometer = magnification * area.size.y / plain;
        screen.Circle(center, std::clamp(0.5 * kilometer, 1.1, area.size.y * 0.035), {222, 238, 255});
        const double box = area.size.y * 0.09, arm = box * 0.45;
        for (const int x : {-1, 1}) {
            for (const int y : {-1, 1}) {
                const pxPoint corner{center.x + x * box, center.y + y * box};
                const std::array path{pxPoint{corner.x - x * arm, corner.y}, corner, pxPoint{corner.x, corner.y - y * arm}};
                screen.Path(path, 1.2, kCream);
            }
        }
        const double ruler = area.origin.y + area.size.y - text;
        // Choose a 1, 2 or 5 scale that fits inside this pane even at 300x.
        const double span = area.size.x * 0.25 / kilometer;
        const double decade = std::pow(10.0, std::floor(std::log10(span)));
        const double length = decade * (span >= 5 * decade ? 5 : span >= 2 * decade ? 2 : 1);
        const double pixels = length * kilometer;
        screen.Rect({area.origin.x + area.size.x - text - pixels, ruler}, {pixels, 1.2}, kBright);
        const auto label = length >= 1.0 ? std::format("{:.0f} KM", length) : std::format("{:g} M", length * 1000.0);
        Right(screen, area, label, ruler - text * 1.3, text * 0.8, kBright);
    }

    static void CameraLabel(pixie::ScreenCanvas& screen, const Area& area, std::string_view label, int magnification,
                            std::string_view flight) {
        const double text = Text(area);
        const double natural = screen.MeasureText(label, {kFont, text, kMint}).x;
        const double fit = text * std::min(1.0, area.size.x * 0.72 / std::max(natural, 1.0));
        screen.Text(label, {area.origin.x + text, area.origin.y + text * 0.6}, {kFont, fit, kMint});
        if (magnification > 0) Right(screen, area, std::format("{}x", magnification), area.origin.y + text * 0.6, text, kCream);
        if (flight.empty()) return;
        const pixie::TextStyle style{kFont, text * 0.85, kCream};
        const auto width = screen.MeasureText(flight, style).x;
        const pxPoint at = area.origin + pxVec2{area.size.x - width - text, area.size.y - text * 1.7};
        screen.Rect(at - pxVec2{text * 0.4, text * 0.15}, {width + text * 0.8, 1.25 * text}, {7, 16, 27, 204});
        screen.Text(flight, at, style);
    }

    // The turret from above, in colors and without a number.
    static void Thermal(pixie::ScreenCanvas& screen, const ShipSimulation& ship, Station station) {
        const double w = screen.Size().x, h = screen.Size().y;
        const auto index = static_cast<std::size_t>(station);
        const pxPoint middle{w * 0.5, h * 0.68};
        const double radius = h * 0.22;
        const pxColorRgba unknown{58, 74, 86};
        const auto heat = [](double celsius, double limit) { return CdcThermalView::Palette((celsius - 25.0) / (limit - 25.0)); };
        const bool turret = index < kMountCount;
        const int barrels = turret ? static_cast<int>(ship.MountAt(index).guns.Barrels().size()) : 1;
        const double width = radius * 0.26, spacing = radius * 0.5;
        const auto block = [&](double x, double y, double across, double down, pxColorRgba color) {
            screen.Rect({x - across * 0.5, y - down * 0.5}, {across, down}, color);
        };
        // Mounting, then the turntable and the absorber in the middle, then the barrels on top.
        const auto* guns = turret ? &ship.MountAt(index).guns : nullptr;
        block(middle.x, middle.y + radius * 0.98, radius * 1.1, radius * 0.24, guns ? heat(guns->AnchorCelsius(), 150.0) : unknown);
        if (turret) {
            const auto& mount = ship.MountAt(index);
            const auto part = [](const ComponentTemperature& t) { return CdcThermalView::Palette((t.celsius - t.ambient) / (t.critical - t.ambient)); };
            block(middle.x - radius * 1.24, middle.y - radius * 0.2, radius * 0.3, radius * 0.36, part(mount.traverse.MotorTemperature()));
            block(middle.x - radius * 1.24, middle.y + radius * 0.24, radius * 0.3, radius * 0.36, part(mount.traverse.TransmissionTemperature()));
            block(middle.x + radius * 1.24, middle.y - radius * 0.2, radius * 0.3, radius * 0.36, part(mount.elevation.MotorTemperature()));
            block(middle.x + radius * 1.24, middle.y + radius * 0.24, radius * 0.3, radius * 0.36, part(mount.elevation.TransmissionTemperature()));
        }
        screen.FlushLayer();
        screen.Circle(middle, radius, guns ? heat(guns->TurntableCelsius(), 150.0) : unknown);
        screen.FlushLayer();
        screen.Circle(middle, radius * 0.46, guns ? heat(guns->AbsorberCelsius(), 150.0) : unknown);
        screen.FlushLayer();
        for (int barrel = 0; barrel < barrels; ++barrel) {
            const double x = middle.x + (barrel - (barrels - 1) * 0.5) * spacing;
            const auto* state = guns ? &guns->Barrels()[static_cast<std::size_t>(barrel)].state : nullptr;
            block(x, h * 0.26, width * 0.72, h * 0.36, state ? heat(state->bodyTemp, GunBattery::kStallBody) : unknown);
            block(x, h * 0.50, width, h * 0.14, state ? heat(state->baseTemp, GunBattery::kStallBase) : unknown);
        }
    }

private:
    struct Row {
        std::string name, value;
    };
    static constexpr const char* kFont = "fonts/inter-regular.ttf";

    static double Text(const Area& area) { return std::clamp(area.size.y / 11.5, 9.0, 24.0); }

    static std::string Upper(std::string text) {
        for (auto& letter : text) letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
        return text;
    }

    static std::string Kilometers(double range) {
        auto digits = std::to_string(std::llround(range));
        for (auto at = static_cast<std::ptrdiff_t>(digits.size()) - 3; at > 0; at -= 3) digits.insert(static_cast<std::size_t>(at), ",");
        return digits + " KM";
    }

    static void Centered(pixie::ScreenCanvas& screen, const Area& area, std::string_view text, double size, pxColorRgba color) {
        // Smaller when it would not fit.
        const double natural = screen.MeasureText(text, {kFont, size, color}).x;
        const pixie::TextStyle style{kFont, natural > 0.92 * area.size.x ? size * 0.92 * area.size.x / natural : size, color};
        const auto extent = screen.MeasureText(text, style);
        screen.Text(text, {area.origin.x + (area.size.x - extent.x) * 0.5, area.origin.y + (area.size.y - extent.y) * 0.5}, style);
    }

    static void Right(pixie::ScreenCanvas& screen, const Area& area, std::string_view text, double y, double size, pxColorRgba color) {
        const pixie::TextStyle style{kFont, size, color};
        screen.Text(text, {area.origin.x + area.size.x - Text(area) - screen.MeasureText(text, style).x, y}, style);
    }

    static void Title(pixie::ScreenCanvas& screen, const Area& area, std::string_view left, std::string_view right) {
        const double text = Text(area);
        screen.Text(left, {area.origin.x + text, area.origin.y + text * 0.6}, {kFont, text, kCream});
        Right(screen, area, right, area.origin.y + text * 0.6, text, kCream);
        screen.Rect({area.origin.x + text * 0.7, area.origin.y + text * 2.05}, {area.size.x - text * 1.4, 1.0}, kLine);
    }

    // As many rows as fit: the first ones matter most.
    static void Rows(pixie::ScreenCanvas& screen, const Area& area, const std::vector<Row>& rows) {
        const double text = Text(area), step = text * 1.42;
        double y = area.origin.y + text * 2.5;
        for (const auto& row : rows) {
            if (y + step > area.origin.y + area.size.y) break;
            screen.Text(row.name, {area.origin.x + text, y}, {kFont, text, kMint});
            Right(screen, area, row.value, y, text, kBright);
            y += step;
        }
    }
};

} // namespace titan
