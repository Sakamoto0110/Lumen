#pragma once

// The target on the present console: the lines under the DRIVE page, the marks on the main camera, and the
// developer keys that stand in for the sensors and locks until the next console has them.

#include "CharacterControls.hpp"
#include "sim/AutoFire.hpp"
#include "sim/ShipSimulation.hpp"
#include "pixie/platform/Input.hpp"
#include "pixie/render/View.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <string>

namespace titan {

class TargetPanel {
public:
    static void Draw(pixie::ScreenCanvas& screen, const ShipSimulation& ship, Station station, const Counterweight& counter,
                     AutoFire::Mode automatic) {
        constexpr pixie::TextStyle row{"fonts/inter-regular.ttf", 15, {224, 235, 246}};
        constexpr pixie::TextStyle small{"fonts/inter-regular.ttf", 11, {153, 175, 193}};
        const auto& director = ship.Director();
        const auto index = static_cast<std::size_t>(station);
        constexpr std::array locks{"no lock", "LOCK TARGET", "LOCK SOLUTION"};
        std::string first = std::format("Solution {}", SolutionStateName(director.State()));
        if (director.State() != SolutionState::None) first += std::format(" {:.0f} s", director.Age());
        if (index < kMountCount) first += std::format("   {}", locks[static_cast<std::size_t>(ship.MountAt(index).lock)]);
        if (const auto aim = ship.AimOf(station))
            first += std::format("   {:03.0f}°  error {:.2f}°{}", aim->bearingDegrees, aim->errorDegrees, aim->inArc ? "" : "  OUT OF ARC");
        screen.Text(first, {18, 138}, row);

        constexpr std::array modes{"RADAR STANDBY", "SEARCH", "TRACK", "STARE"};
        std::string second = modes[static_cast<std::size_t>(ship.CurrentRadarMode())];
        if (director.Staring()) second += std::format(" {:.0f}%", 100.0 * director.StareProgress());
        if (director.Target() && director.Alerted(*director.Target())) second += "   TARGET ALERTED";
        if (counter.traverse > 0.0) second += std::format("   Counter {:.0f}%", 100.0 * counter.traverse);
        if (automatic != AutoFire::Mode::Off) second += automatic == AutoFire::Mode::Visible ? "   AUTO visible" : "   AUTO radar";
        screen.Text(second, {18, 159}, row);

        std::string third;
        if (!director.Rounds().empty()) {
            double next = 1e9;
            for (const auto& round : director.Rounds()) next = std::min(next, director.Remaining(round));
            third = std::format("{} in flight, impact in {:.0f} s", director.Rounds().size(), next);
        }
        if (director.LastImpact()) third += std::format("{}{}", third.empty() ? "" : "   ", ImpactName(director.LastImpact()->result));
        screen.Text(third, {18, 180}, row);
        screen.Text("Y track  End stare  ' standby  Home lock  W/S counter  ; arc  / auto", {18, screen.Size().y - 32}, small);
    }

    // A ring where the weapon has to point, and a cross where it points. `toWorld` turns the ship's rest axes.
    template<class ToWorld>
    static void DrawMarks(pixie::ScreenCanvas& screen, const pixie::View& view, const pxVec3& eye, const ShipSimulation& ship,
                          Station station, ToWorld&& toWorld, pxPoint origin = {}, pxVec2 size = {}) {
        if (size.x <= 0.0) size = screen.Size();
        const auto place = [&](const Vector3& direction) -> std::optional<pxPoint> {
            const pxVec3 far = eye + toWorld(pxVec3{direction[0], direction[1], direction[2]}) * 50'000.0;
            const pxVec4 clip = view.ViewProjection() * pxVec4(far, 1.0);
            if (clip.w <= 0.0) return std::nullopt;
            const pxPoint point{(clip.x / clip.w + 1.0) * 0.5 * size.x, (1.0 - clip.y / clip.w) * 0.5 * size.y};
            const bool inside = point.x >= 0.0 && point.x <= size.x && point.y >= 0.0 && point.y <= size.y;
            return inside ? std::optional{pxPoint{origin.x + point.x, origin.y + point.y}} : std::nullopt;
        };
        // Even the nearest ship is only a point of light at this zoom.
        for (const auto& sighting : ship.InSight()) {
            if (const auto at = place(sighting.direction)) screen.Circle(*at, 1.0, {206, 226, 255, 190});
        }
        if (const auto barrel = ship.BarrelDirection(station)) {
            if (const auto at = place(*barrel)) {
                screen.Rect({at->x - 9, at->y - 0.5}, {18, 1}, {224, 235, 246});
                screen.Rect({at->x - 0.5, at->y - 9}, {1, 18}, {224, 235, 246});
            }
        }
        if (const auto aim = ship.AimOf(station)) {
            const auto state = ship.Director().State();
            const pxColorRgba color = state == SolutionState::Expired ? pxColorRgba{140, 150, 160} :
                                      state == SolutionState::Unsure ? pxColorRgba{238, 192, 108} : pxColorRgba{111, 230, 214};
            if (const auto at = place(aim->solution.direction)) screen.Ring(*at, 13.0, color);
        }
    }

    static void ReadSensors(const pixie::Input& input, ShipSimulation& ship) {
        using pixie::Key;
        // Each key goes to its mode, and back to searching.
        const auto toggle = [&](Key key, RadarMode mode) {
            if (input.WasPressed(key)) ship.Submit(SetRadarMode{ship.CurrentRadarMode() == mode ? RadarMode::Search : mode});
        };
        toggle(Key::Y, RadarMode::Track);
        toggle(kPanelView, RadarMode::Stare);
        toggle(Key::Apostrophe, RadarMode::Standby);
        if (input.WasPressed(Key::Semicolon)) {
            const auto next = (static_cast<int>(ship.Radar().CurrentArc()) + 1) % 3;
            ship.Submit(SetRadarArc{static_cast<RadarSimulation::Arc>(next)});
        }
    }

    // The left stick stays where it is put. These keys move both of its axes together.
    static void ReadCounterweight(const pixie::Input& input, Counterweight& counter, double seconds) {
        const int pull = int(input.IsDown(pixie::Key::S)) - int(input.IsDown(pixie::Key::W));
        counter.traverse = counter.elevation = std::clamp(counter.traverse + pull * seconds, 0.0, 1.0);
    }

    static void ReadKeys(const pixie::Input& input, ShipSimulation& ship, Station station, Counterweight& counter, AutoFire& automatic,
                         double seconds) {
        using pixie::Key;
        ReadSensors(input, ship);
        if (input.WasPressed(kPanelCenter)) {
            const auto next = (static_cast<int>(ship.MountAt(static_cast<std::size_t>(station)).lock) + 1) % 3;
            ship.Submit(SetLock{station, static_cast<LockMode>(next)});
        }
        if (input.WasPressed(Key::Slash)) {
            const auto next = (static_cast<int>(automatic.Of(station)) + 1) % 3;
            automatic.Set(station, static_cast<AutoFire::Mode>(next));
        }
        ReadCounterweight(input, counter, seconds);
    }
};

} // namespace titan
