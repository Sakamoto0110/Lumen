#pragma once

#include "sim/TurretAxis.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <numbers>
#include <optional>
#include <string_view>

namespace titan {

using TurretTemperatures = std::array<ComponentTemperature, 4>;

class CdcThermalView {
public:
    static void DrawMap(pixie::ScreenCanvas& screen, std::string_view station, int barrels,
                        const std::optional<TurretTemperatures>& temperatures) {
        const double w = screen.Size().x;
        const double h = screen.Size().y;
        screen.Text("THERMAL", {14, 11}, kTitle);
        screen.Text(station, {w * 0.56, 15}, kLabel);

        const pxPoint center{w * 0.5, h * 0.61};
        const double radius = h * 0.21;
        const double barrelWidth = radius * 0.14;
        const double spacing = radius * 0.35;
        const pxColorRgba silhouette{66, 89, 111};
        for (int index = 0; index < barrels; ++index) {
            const double x = center.x + (static_cast<double>(index) - (barrels - 1.0) / 2.0) * spacing;
            screen.Rect({x - barrelWidth / 2.0, h * 0.20}, {barrelWidth, h * 0.40}, silhouette);
        }
        screen.Circle(center, radius, {23, 42, 62});
        screen.Ring(center, radius, {88, 131, 166});
        if (temperatures) {
            const auto& values = *temperatures;
            constexpr std::array labels{"TRV MOTOR", "TRV GEAR", "ELV MOTOR", "ELV GEAR"};
            for (std::size_t index = 0; index < values.size(); ++index) {
                const bool elevation = index >= 2;
                const bool motor = index % 2 == 0;
                const double x = center.x + (elevation ? 0.35 : -0.35) * radius;
                const double y = center.y + (motor ? -0.35 : 0.35) * radius;
                const double labelX = elevation ? w * 0.70 : w * 0.12;
                const pxColorRgba color = Palette(Load(values[index]));
                screen.Circle({x, y}, radius * 0.27, color);
                const std::array path{pxPoint{x + (elevation ? 1.0 : -1.0) * radius * 0.27, y},
                                      pxPoint{elevation ? labelX - 8.0 : labelX + 91.0, y}};
                screen.Path(path, 1.0, {103, 144, 175});
                screen.Text(labels[index], {labelX, y - 10}, kLabel);
            }
        } else {
            screen.Text("Thermal channels unavailable", {14, h * 0.38}, kLabel);
        }

        const double legendY = h - 22.0;
        screen.Text("GRAY  NO THERMAL CHANNEL", {14, legendY - 21}, kSmall);
        for (int index = 0; index < 20; ++index) {
            const double width = w * 0.37 / 20.0;
            screen.Rect({w * 0.315 + index * width, legendY}, {width + 0.25, 6}, Palette((index + 0.5) / 20.0));
        }
        screen.Text("AMBIENT", {w * 0.15, legendY - 5}, kSmall);
        screen.Text("LIMIT", {w * 0.705, legendY - 5}, kSmall);
    }

    static void DrawInstruments(pixie::ScreenCanvas& screen, std::string_view station,
                                const std::optional<TurretTemperatures>& temperatures) {
        const double w = screen.Size().x;
        const double h = screen.Size().y;
        screen.Text("THERMAL INSTRUMENTS", {14, 10}, kTitle);
        screen.Text(station, {w - screen.MeasureText(station, kLabel).x - 11, 16}, kLabel);
        if (!temperatures) {
            screen.Text("No thermal channels for this station", {14, h * 0.45}, kLabel);
            return;
        }
        const double radius = std::min(w * 0.12, (h - 58.0) * 0.20);
        const double upper = 58.0 + (h - 58.0) * 0.23;
        const double lower = 58.0 + (h - 58.0) * 0.72;
        const double motor = w * 0.30;
        const double gear = w * 0.74;
        screen.Text("MOTOR", {motor - screen.MeasureText("MOTOR", kLabel).x * 0.5, 40}, kLabel);
        screen.Text("GEARBOX", {gear - screen.MeasureText("GEARBOX", kLabel).x * 0.5, 40}, kLabel);
        screen.Text("TRAVERSE", {13, upper - 5}, kSmall);
        screen.Text("ELEVATION", {13, lower - 5}, kSmall);
        const std::array centers{pxPoint{motor, upper}, pxPoint{gear, upper}, pxPoint{motor, lower}, pxPoint{gear, lower}};
        for (std::size_t index = 0; index < centers.size(); ++index) {
            DrawGauge(screen, centers[index], radius, (*temperatures)[index]);
        }
    }

private:
    static constexpr pixie::TextStyle kTitle{"fonts/inter-regular.ttf", 22, {111, 224, 235}};
    static constexpr pixie::TextStyle kLabel{"fonts/inter-regular.ttf", 15, {220, 233, 243}};
    static constexpr pixie::TextStyle kSmall{"fonts/inter-regular.ttf", 12, {147, 178, 197}};

    static double Load(const ComponentTemperature& reading) {
        return std::clamp((reading.celsius - reading.ambient) / (reading.critical - reading.ambient), 0.0, 1.0);
    }

public:
    static pxColorRgba Palette(double fraction) {
        // The Weapons Lab thermal-camera palette, normalized to each component's own limit.
        constexpr std::array<std::array<double, 3>, 5> colors{{{50, 70, 170}, {130, 50, 170},
            {225, 55, 65}, {250, 155, 35}, {255, 245, 180}}};
        const double index = std::clamp(fraction, 0.0, 1.0) * (colors.size() - 1);
        const std::size_t left = std::min<std::size_t>(colors.size() - 2, static_cast<std::size_t>(index));
        const auto mix = [&](std::size_t channel) {
            return static_cast<unsigned char>(std::lround(std::lerp(colors[left][channel], colors[left + 1][channel], index - left)));
        };
        return {mix(0), mix(1), mix(2)};
    }

private:
    static void DrawGauge(pixie::ScreenCanvas& screen, pxPoint center, double radius, const ComponentTemperature& reading) {
        const auto at = [&](double fraction, double distance) {
            const double angle = std::lerp(145.0, 395.0, fraction) * std::numbers::pi / 180.0;
            return pxPoint{center.x + std::cos(angle) * distance, center.y + std::sin(angle) * distance};
        };
        screen.Circle(center, radius, {17, 30, 47});
        for (int index = 0; index < 24; ++index) {
            const double from = index / 24.0;
            const double to = (index + 1) / 24.0;
            const std::array arc{at(from, radius), at(to, radius)};
            screen.Path(arc, 3, Palette((from + to) / 2.0));
        }
        for (int index = 0; index <= 4; ++index) {
            const double position = index / 4.0;
            const std::array tick{at(position, radius * 0.72), at(position, radius * 0.86)};
            screen.Path(tick, 1.4, {191, 212, 224});
        }
        const std::array needle{center, at(Load(reading), radius * 0.72)};
        screen.Path(needle, 2.5, {240, 248, 252});
        screen.Circle(center, 3, {210, 238, 247});
        const auto temperature = std::format("{:.0f} °C", reading.celsius);
        screen.Text(temperature, {center.x - screen.MeasureText(temperature, kLabel).x * 0.5, center.y + radius * 0.16}, kLabel);
        const std::string_view status = reading.celsius >= reading.critical ? "CRITICAL" :
            reading.celsius >= reading.hot ? "HOT" : reading.celsius >= reading.warm ? "WARM" : "NORMAL";
        screen.Text(status, {center.x - screen.MeasureText(status, kSmall).x * 0.5, center.y + radius * 0.52}, kSmall);
    }
};

} // namespace titan
