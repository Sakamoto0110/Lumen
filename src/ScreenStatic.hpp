#pragma once

// The screens of the bridge when no bus feeds them. They live on the reserve of the essential loads, and every so often
// one of them fails: it blinks, shows static, and comes back. Asked for by the owner on 2026-12-30.
//
// Each screen has a clock of its own, and draws how long it waits every time, so nothing repeats at a fixed pace. The
// lower the reserve, the shorter the waits. A screen never stays off: in an emergency they are what is left to the
// operator. One failure has no more than three changes from dark to light, and its static has no full white.

#include "sim/Dice.hpp"

#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace titan {

class ScreenStatic {
public:
    // What covers the picture, from 0 to 1. `torn`: the picture is back, with bands of static across it.
    struct Look {
        double dark = 0.0;
        double noise = 0.0;
        double torn = 0.0;
        bool Clear() const { return dark <= 0.0 && noise <= 0.0 && torn <= 0.0; }
    };

    // `fed`: whether any bus has power. `reserve`: what is left for the essential loads, from 0 to 1.
    void Step(bool fed, double reserve, double seconds) {
        clock_ += seconds;
        if (fed) {
            for (auto& screen : screens_) screen.left = 0.0;
            failing_ = false;
            return;
        }
        if (!failing_) {
            failing_ = true;
            for (auto& screen : screens_) screen.wait = 6.0 + 20.0 * dice_.Draw();
        }
        const double pace = 0.4 + 0.6 * std::clamp(reserve, 0.0, 1.0);
        for (auto& screen : screens_) {
            if (screen.left > 0.0) {
                screen.left -= seconds;
                if (screen.left <= 0.0) screen.wait = pace * (9.0 + 27.0 * dice_.Draw());
            } else if ((screen.wait -= seconds) <= 0.0) {
                screen.length = screen.left = 0.7 + 0.9 * dice_.Draw();
                screen.returns = 0.50 + 0.25 * dice_.Draw();
            }
        }
    }

    Look Of(std::string_view face) const {
        const auto& screen = screens_[Clock(face)];
        if (screen.left <= 0.0) return {};
        const double at = 1.0 - screen.left / screen.length;
        if (at < 0.08) return {0.6, 0.0, 0.0};
        if (at < 0.16) return {};
        if (at < 0.24) return {1.0, 0.0, 0.0};
        if (at < screen.returns) return {0.0, 1.0, 0.0};
        if (at < screen.returns + 0.07) return {1.0, 0.0, 0.0};
        return {0.0, 0.0, 1.0};
    }

    // Over whatever the screen already shows.
    void Draw(pixie::ScreenCanvas& canvas, std::string_view face) const {
        const auto look = Of(face);
        if (look.Clear()) return;
        const auto size = canvas.Size();
        canvas.FlushLayer();
        if (look.dark > 0.0) return canvas.Rect({0, 0}, size, {2, 5, 8, static_cast<unsigned char>(255.0 * look.dark)});
        // A new picture of static, some 24 times a second.
        Dice grain{static_cast<std::uint64_t>(clock_ * 24.0) * 64 + Clock(face)};
        const double line = std::max(2.0, size.y / 64.0);
        const double bar = grain.Draw() * size.y; // a brighter band, somewhere else in each picture
        if (look.noise > 0.0) {
            canvas.Rect({0, 0}, size, {12, 18, 22});
            canvas.FlushLayer();
            for (double y = 0.0; y < size.y; y += line) Streaks(canvas, grain, y, line, std::abs(y - bar) < 0.08 * size.y ? 1.0 : 0.6);
            return;
        }
        for (int band = 0; band < 4; ++band) {
            const double top = grain.Draw() * size.y;
            for (double y = top; y < std::min(size.y, top + line * (1.0 + 4.0 * grain.Draw())); y += line) Streaks(canvas, grain, y, line, 0.7);
        }
    }

private:
    struct Screen {
        double wait = 0.0;
        double left = 0.0; // of the failure it is in
        double length = 1.0;
        double returns = 0.6; // when the static ends, as a share of the failure
    };

    // Which clock a screen follows: by its name, so that the model decides which screens there are.
    static std::size_t Clock(std::string_view face) {
        std::uint32_t hash = 2166136261u;
        for (const char letter : face) hash = (hash ^ static_cast<unsigned char>(letter)) * 16777619u;
        return hash % kClocks;
    }

    static void Streaks(pixie::ScreenCanvas& canvas, Dice& grain, double y, double height, double strength) {
        const double width = canvas.Size().x;
        for (double x = 0.0; x < width;) {
            const double draw = grain.Draw(), across = 3.0 + 0.11 * width * draw * draw;
            const double shade = grain.Draw();
            const auto light = static_cast<unsigned char>(20.0 + 180.0 * strength * shade * shade);
            canvas.Rect({x, y}, {std::min(across, width - x), height}, {light, static_cast<unsigned char>(light + 8), static_cast<unsigned char>(light + 14)});
            x += across;
        }
    }

    static constexpr std::size_t kClocks = 21; // enough for every screen of the next console to have its own
    std::array<Screen, kClocks> screens_{};
    Dice dice_{1};
    double clock_ = 0.0;
    bool failing_ = false;
};

} // namespace titan
