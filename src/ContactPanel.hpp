#pragma once

// The target camera and what is known of the target, on the present console, with the developer keys that stand in
// for its controls until the next console has them.

#include "sim/ShipSimulation.hpp"
#include "pixie/platform/Input.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <string>

namespace titan {

class ContactPanel {
public:
    // One line: who it is, as far as the ship knows, and the layer the standing comes from.
    static std::string Identity(const ShipFile& file) {
        using weapons_lab::Known;
        const auto known = file.Known();
        if (known.how == Known::Conflict) return std::format("CONFLICT: claims {}, seen {}", file.claim.name, file.sighting.name);
        if (known.how == Known::Radar) return file.read ? "No transponder" : "Not read";
        std::string line = known.identity.name;
        if (const auto* organisation = Traffic::Table().OrgAt(known.identity.org)) line += std::format("  {}", organisation->name);
        if (known.identity.authority > 0) line += std::format("  AUTHORITY {}", known.identity.authority);
        line += std::format("  {}", weapons_lab::StandingName(known.standing.standing));
        return line;
    }

    static void Draw(pixie::ScreenCanvas& screen, const ShipSimulation& ship) {
        constexpr pixie::TextStyle row{"fonts/inter-regular.ttf", 15, {224, 235, 246}};
        constexpr pixie::TextStyle small{"fonts/inter-regular.ttf", 11, {153, 175, 193}};
        const pxVec2 size = screen.Size();
        const double bottom = size.y * 0.56;
        const pxPoint center{size.x * 0.5, bottom * 0.5};
        const auto target = ship.Director().Target();

        Dice stars{target.value_or(0) + 7};
        for (int star = 0; star < 40; ++star) {
            const double x = stars.Draw();
            const double y = stars.Draw();
            screen.Circle({x * size.x, y * bottom}, 0.9, {170, 188, 214, 200});
        }
        const auto sightings = ship.InSight();
        const auto seen = std::ranges::find_if(sightings, [&](const Sighting& sighting) { return sighting.contact == target; });
        const auto* file = target ? ship.Contacts().File(*target) : nullptr;
        const double range = seen == sightings.end() ? Traffic::kCameraKm : seen->rangeKm;
        screen.Text(std::format("TARGET CAM  {:.0f}x", Traffic::CameraZoom(range)), {12, 8}, small);
        if (!file) {
            screen.Text("No target", {12, bottom + 10}, row);
        } else {
            if (seen != sightings.end()) {
                // Never less than a point of light.
                const double plain = 2.0 * range * std::tan(0.5 * Traffic::kPlainFieldDegrees * std::numbers::pi / 180.0);
                const double kilometer = Traffic::CameraZoom(range) * bottom / plain;
                screen.Circle(center, std::clamp(0.5 * kShipKm * kilometer, 0.8, 0.4 * bottom), {214, 232, 255});
                screen.Ring(center, 16.0, {238, 192, 108});
                screen.Rect({size.x - 14 - 10.0 * kilometer, bottom - 10}, {10.0 * kilometer, 1}, {153, 175, 193});
                screen.Text("10 km", {size.x - 48, bottom - 26}, small);
            }
            screen.Text(std::format("{:02}  {}", *target, Identity(*file)), {12, bottom + 8}, row);
            screen.Text(How(*file), {12, bottom + 30}, row);
            screen.Text(Hail(*file), {12, bottom + 52}, row);
        }
        screen.Text("\\ read  7 camera  8 ask  9 warn  0 confirm  Shift+0 accept", {12, size.y - 18}, small);
    }

    static void ReadKeys(const pixie::Input& input, ShipSimulation& ship) {
        using pixie::Key;
        using weapons_lab::Decision;
        using weapons_lab::HailMessage;
        if (input.WasPressed(Key::Backslash)) ship.Submit(InterrogateContact{});
        if (input.WasPressed(Key::Num7)) ship.Submit(PointTargetCamera{!ship.Contacts().CameraOn()});
        if (input.WasPressed(Key::Num8)) ship.Submit(HailTarget{HailMessage::AskIntent});
        if (input.WasPressed(Key::Num9)) ship.Submit(HailTarget{HailMessage::WarnZone});
        if (input.WasPressed(Key::Num0)) {
            const bool shift = input.IsDown(Key::LeftShift) || input.IsDown(Key::RightShift);
            ship.Submit(DecideIdentity{shift ? Decision::ClaimAccepted : Decision::Confirmed});
        }
    }

private:
    static constexpr double kShipKm = 1.0; // until contacts have a size of their own

    static std::string How(const ShipFile& file) {
        using weapons_lab::Known;
        std::string line;
        if (file.read) line = file.claim.present ? std::format("Transponder: {}", file.claim.name) : "Transponder: none";
        if (file.seen) line += std::format("{}Hull: {}", line.empty() ? "" : "   ", file.sighting.present ? file.sighting.name : "no markings");
        return line;
    }

    static std::string Hail(const ShipFile& file) {
        if (file.hail == weapons_lab::HailMessage::None) return {};
        const std::string sent = weapons_lab::HailMessageName(file.hail);
        return file.answered ? file.reply : sent + (file.unanswered ? ": NO REPLY" : ": waiting");
    }
};

} // namespace titan
