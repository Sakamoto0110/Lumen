#pragma once

#include "ContactPanel.hpp"
#include "sim/ShipSimulation.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"

#include <array>
#include <format>
#include <optional>

namespace titan {

class CdcRadar {
public:
    void Draw(pixie::ScreenCanvas& screen, const ShipSimulation& ship) {
        const auto& radar = ship.Radar();
        origin_ = screen.Size().x >= 728.0 ? pxPoint{476.0, 16.0} : pxPoint{16.0, 322.0};
        screen.Rect(origin_, {252.0, 258.0}, {10, 20, 30, 235});
        DrawScope(screen, radar, {origin_.x + 126.0, origin_.y + 123.0}, kHudRadius);
        DrawRounds(screen, ship.Director(), {origin_.x + 126.0, origin_.y + 123.0}, kHudRadius);
        DrawReadout(screen, ship, {origin_.x + 12.0, origin_.y + 8.0}, 210.0, false);
    }

    static void DrawFace(pixie::ScreenCanvas& screen, const ShipSimulation& ship) {
        const auto& radar = ship.Radar();
        const auto size = screen.Size();
        const pxPoint center{size.x * 0.5, size.y * kFaceCenterY};
        const double radius = std::min(size.x, size.y) * kFaceRadius;
        DrawScope(screen, radar, center, radius);
        DrawRounds(screen, ship.Director(), center, radius);
        DrawReadout(screen, ship, {16, 12}, size.y - 70, true);
    }

    // A round scope with nothing around it, as far as `reachKm`. The data is on another screen.
    static constexpr double kRoundRadius = 0.485;
    static void DrawRound(pixie::ScreenCanvas& screen, const ShipSimulation& ship, double reachKm) {
        const auto size = screen.Size();
        const pxPoint center{size.x * 0.5, size.y * 0.5};
        const double radius = std::min(size.x, size.y) * kRoundRadius;
        DrawScope(screen, ship.Radar(), center, radius, reachKm);
        DrawRounds(screen, ship.Director(), center, radius, reachKm);
    }
    static std::optional<SelectContactAt> ClickRound(pxVec2 uv, double reachKm) {
        const auto offset = (uv - pxVec2{0.5, 0.5}) / kRoundRadius;
        if (glm::length(offset) >= 1.02) return std::nullopt;
        const double share = RadarMapping::Radius(reachKm);
        return SelectContactAt{offset.x * share, offset.y * share, 0.06 * share};
    }

    std::optional<SelectContactAt> Click(pxPoint cursor) const {
        if (cursor.x < origin_.x || cursor.x >= origin_.x + 252.0 ||
            cursor.y < origin_.y || cursor.y >= origin_.y + 258.0) return std::nullopt;
        const pxPoint center{origin_.x + 126.0, origin_.y + 123.0};
        const auto distance = cursor - center;
        if (std::hypot(distance.x, distance.y) > kHudRadius + 8.0) return std::nullopt;
        return SelectContactAt{distance.x / kHudRadius, distance.y / kHudRadius, 8.0 / kHudRadius};
    }

    static std::optional<SelectContactAt> ClickFace(pxVec2 uv) {
        const auto offset = (uv - pxVec2{0.5, kFaceCenterY}) / kFaceRadius;
        if (glm::length(offset) >= 1.08) return std::nullopt;
        return SelectContactAt{offset.x, offset.y, 0.075};
    }

private:
    static constexpr double kHudRadius = 73.0;
    static constexpr double kFaceCenterY = 0.48;
    static constexpr double kFaceRadius = 0.32;
    static constexpr pxColorRgba kGrid{54, 106, 119};
    static constexpr pxColorRgba kAccent{111, 230, 214};
    static constexpr pxColorRgba kSecondary{146, 182, 196};

    static void DrawScope(pixie::ScreenCanvas& screen, const RadarSimulation& radar, pxPoint center, double radius,
                          double reachKm = RadarMapping::kRangeKm) {
        const double share = RadarMapping::Radius(reachKm);
        const bool round = radius > 200.0;
        const int fontSize = radius > 100.0 ? 14 : 9;
        const pixie::TextStyle tick{"fonts/inter-regular.ttf", static_cast<double>(fontSize), kSecondary};
        const bool local = reachKm <= 1'000.0;
        const auto rangeTicks = local ? std::array{100.0, 250.0, 500.0, 1'000.0} :
                                        std::array{10'000.0, 100'000.0, 1'000'000.0, RadarMapping::kRangeKm};
        for (const double range : rangeTicks) if (range <= reachKm) screen.Ring(center, radius * RadarMapping::Radius(range) / share, kGrid);
        if (round) screen.Ring(center, radius, kGrid);
        screen.Rect({center.x - radius, center.y}, {2 * radius, 1}, kGrid);
        screen.Rect({center.x, center.y - radius}, {1, 2 * radius}, kGrid);
        if (!round) {
            screen.Text("FWD", {center.x - fontSize, center.y - radius - fontSize - 3}, tick);
            screen.Text("AFT", {center.x - fontSize, center.y + radius + 4}, tick);
        }
        if (radius > 100.0) {
            const double bearing = 144.0;
            const auto labels = local ? std::array{"100", "250", "500"} : std::array{"10k", "100k", "1M"};
            for (std::size_t index = 0; index < labels.size(); ++index) {
                if (rangeTicks[index] > reachKm) continue;
                const auto point = RadarMapping::Position(bearing, RadarMapping::Radius(rangeTicks[index]) / share * radius);
                screen.Text(labels[index], {center.x + point[0] + 3, center.y + point[1]}, tick);
            }
        }
        for (int trail = 14; trail >= 0; --trail) {
            const auto tip = RadarMapping::Position(radar.BeamDegrees() - trail * 2.2, radius);
            const std::array ray{center, pxPoint{center.x + tip[0], center.y + tip[1]}};
            const auto alpha = static_cast<unsigned char>(trail == 0 ? 210 : (15 - trail) * 5);
            screen.Path(ray, trail == 0 ? 2.0 : 1.15, {61, 238, 180, alpha});
        }

        const auto* chosen = radar.Selected();
        for (const auto& echo : radar.Echoes()) {
            if (echo.measurement.RangeKm() > reachKm) continue;
            const auto offset = RadarMapping::Position(echo.measurement);
            const pxPoint point{center.x + offset[0] / share * radius, center.y + offset[1] / share * radius};
            const double freshness = std::clamp(1.0 - radar.Age(echo) / radar.EchoSeconds(), 0.0, 1.0);
            const auto alpha = static_cast<unsigned char>(std::lerp(48.0, 255.0, freshness));
            screen.Circle(point, radius > 100.0 ? 5.0 : 2.5, {111, 230, 214, alpha});
            if (chosen && chosen->id == echo.id) {
                screen.Ring(point, radius > 100.0 ? 11.0 : 7.0, kAccent);
                screen.Text(std::format("{:02}", echo.id), {point.x + 9, point.y - 12}, tick);
            }
        }
    }

    // On this scale a round that speeds up with the distance crosses the screen at a steady pace.
    static void DrawRounds(pixie::ScreenCanvas& screen, const FireDirector& director, pxPoint center, double radius,
                           double reachKm = RadarMapping::kRangeKm) {
        const double share = RadarMapping::Radius(reachKm);
        for (const auto& round : director.Rounds()) {
            const double flown = std::clamp(1.0 - director.Remaining(round) / round.flightSeconds, 0.0, 1.0);
            const double bearing = std::atan2(-round.direction[2], -round.direction[0]) * 180.0 / std::numbers::pi;
            const double out = flown * RadarMapping::Radius(round.distanceKm) / share;
            if (out > 1.0) continue;
            const auto at = RadarMapping::Position(bearing, out * radius);
            screen.Circle({center.x + at[0], center.y + at[1]}, radius > 100.0 ? 2.5 : 1.5, {255, 196, 92});
        }
    }

    static void DrawReadout(pixie::ScreenCanvas& screen, const ShipSimulation& ship, pxPoint origin,
                            double bottomOffset, bool large) {
        const auto& radar = ship.Radar();
        const pixie::TextStyle title{"fonts/inter-regular.ttf", large ? 23.0 : 15.0, kAccent};
        const pixie::TextStyle data{"fonts/inter-regular.ttf", large ? 18.0 : 12.0, {224, 235, 246}};
        const pixie::TextStyle detail{"fonts/inter-regular.ttf", large ? 15.0 : 11.0, kSecondary};
        screen.Text("RADAR", origin, title);
        const auto status = large ? std::format("{} returns   LOG   {:.0f}s SWEEP", radar.Echoes().size(), radar.SweepSeconds())
                                  : std::format("{} returns   LOG", radar.Echoes().size());
        screen.Text(status,
                    {origin.x + (large ? 116.0 : 70.0), origin.y + 3.0}, detail);
        const auto* target = radar.Selected();
        const pxPoint bottom{origin.x, origin.y + bottomOffset};
        if (!target) {
            screen.Text(radar.Echoes().empty() ? "Acquiring contacts" : "Select a contact", bottom, data);
            return;
        }
        const auto& measured = target->measurement;
        screen.Text(std::format("{:02}   {:.0f} km    {:03}°", target->id, measured.RangeKm(),
                                static_cast<int>(std::lround(measured.BearingDegrees())) % 360), bottom, data);
        std::string age = std::format("Measurement {:.1f}s old", radar.MeasurementAge(*target));
        if (radar.InterrogateRemaining() > 0.0) {
            age = std::format("Interrogating contact {:.1f}s", radar.InterrogateRemaining());
        } else if (const auto* file = ship.Contacts().File(target->id); file && (file->read || file->seen)) {
            age = ContactPanel::Identity(*file);
        }
        screen.Text(age, {bottom.x, bottom.y + (large ? 27.0 : 19.0)}, detail);
    }

    pxPoint origin_{476.0, 16.0};
};

} // namespace titan
