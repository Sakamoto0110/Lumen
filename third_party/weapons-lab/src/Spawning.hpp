#pragma once

// Distance-band spawning. Plain game code, no engine types.
//
// Targets are born in non-overlapping bands of distance from the turret, in multiples of R0, so the
// bands do not move with the window. Each band has its own interval and its own birth-occupancy
// threshold; a global cap bounds the whole population.
// - Thresholds and the cap control births only: a target crossing into a band that is already
//   populated is never removed for it.
// - No backlog: when a band's interval elapses it either gives birth or skips, and its clock restarts
//   either way, so a cap reached for minutes does not release a burst of overdue targets afterwards.
// The test range (DefaultSpawnBands): 0.7-1 R0 every 1.5 s (the old spawn interval, at the old spawn
// distance), 1-5 R0 every 6 s, 5-15 R0 every 15 s, 15-30 R0 every 30 s; thresholds 12/8/6/4; cap 40.
// The neutral corridor (CorridorSpawnBands): the named bands out to 9000 R0, births minutes to hours
// apart, groups from the medium band out, and some ships placed when Play starts.

#include "RadarModel.hpp"
#include "WeaponsLabGame.hpp"

#include <algorithm>
#include <vector>

namespace weapons_lab {

struct SpawnBand {
    double inner = 0.7;        // R0
    double outer = 1.0;        // R0
    double interval = 1.5;     // s between births
    int birthThreshold = 12;   // no birth while this many live targets are in the band
    bool enabled = true;
    int groupMin = 1;          // ships per birth: a group of groupMin..groupMax flying together
    int groupMax = 1;
    int initial = 0;           // births placed when Play starts, so far bands are not empty for hours
};

// Where the spawner puts its ships and how they move.
// TestRange: today's lab. Births in the upper half-plane, flying toward the viewport's bottom edge.
// Corridor: a neutral transport corridor whose edge the ship sits on, to starboard (the ship lies
// horizontal, its bow to the left, so starboard is up). Births anywhere to starboard, flying along the
// lane (toward the bow or the stern, horizontally), passing the ship rather than at it.
enum class SpawnZone { TestRange, Corridor };

// The test range: today's four bands near the turret, saturating it with approaching targets.
inline std::vector<SpawnBand> DefaultSpawnBands() {
    return {{0.7, 1.0, 1.5, 12, true}, {1.0, 5.0, 6.0, 8, true}, {5.0, 15.0, 15.0, 6, true}, {15.0, 30.0, 30.0, 4, true}};
}

// The neutral corridor (docs/proposals/cdc-sensors.md): the named bands out to the deep band, a much
// lower cadence, caps of 1 to 5, groups (blobs) from the medium band out, and a few ships already
// under way when Play starts.
inline std::vector<SpawnBand> CorridorSpawnBands() {
    return {{0.7, 5.0, 20.0, 4, true, 1, 1, 0},          // local B1
            {5.0, 15.0, 45.0, 3, true, 1, 1, 1},         // local B2
            {15.0, 30.0, 90.0, 3, true, 1, 1, 1},        // local B3
            {30.0, 150.0, 300.0, 5, true, 1, 2, 2},      // in reach
            {150.0, 500.0, 900.0, 4, true, 1, 3, 2},     // medium
            {500.0, 4500.0, 1800.0, 3, true, 1, 4, 2},   // long
            {4500.0, 9000.0, 7200.0, 1, true, 1, 4, 1}}; // deep
}

// A corridor birth: a bearing from the bow between 10 and 170 degrees, to starboard (`u` in [0, 1]),
// at `distance` from the pivot.
inline pxPoint CorridorStart(pxPoint pivot, double distance, double u) {
    constexpr double kDegree = kTwoPi / 360.0;
    const double screen = kBowAngle + (10.0 + 160.0 * std::clamp(u, 0.0, 1.0)) * kDegree; // bearing from the bow, as a screen angle
    return {pivot.x + std::cos(screen) * distance, pivot.y + std::sin(screen) * distance};
}
// Corridor traffic flies along the lane: toward the bow or the stern.
inline pxPoint CorridorVelocity(bool towardBow, double speed) {
    const double s = towardBow ? speed : -speed;
    return {std::cos(kBowAngle) * s, std::sin(kBowAngle) * s};
}

// Where a group's member flies relative to its leader: astern of it along its heading, `spacing` apart,
// with a small sideways stagger, so the group stays together and keeps its shape.
inline pxPoint GroupOffset(int member, double headingX, double headingY, double spacing) {
    const double length = std::max(1e-9, std::hypot(headingX, headingY));
    const double ax = headingX / length, ay = headingY / length;
    const double back = -(member - 1) * spacing, side = (member % 2 == 0 ? 0.35 : -0.35) * spacing * (member > 1 ? 1.0 : 0.0);
    return {ax * back - ay * side, ay * back + ax * side};
}

// The band (list index) a distance in R0 falls in; -1 outside every band. Bands are taken in list
// order, the first match winning, so overlapping authored bands still give one answer.
inline int BandOf(double distanceInR0, const std::vector<SpawnBand>& bands) {
    for (int i = 0; i < static_cast<int>(bands.size()); ++i) {
        const auto& b = bands[static_cast<std::size_t>(i)];
        if (distanceInR0 >= b.inner && distanceInR0 < b.outer) return i;
    }
    return -1;
}

// The first countdown of each band: half its interval, so every band contributes early.
inline std::vector<double> InitialSpawnTimers(const std::vector<SpawnBand>& bands) {
    std::vector<double> timers;
    for (const auto& b : bands) timers.push_back(std::max(0.05, b.interval) * 0.5);
    return timers;
}

struct BirthDecision {
    std::vector<int> births;   // bands that give birth this step (at most one each)
    int skippedByBand = 0;     // due births refused by a band's occupancy threshold
    int skippedByCap = 0;      // due births refused by the global cap
};

// One step of the band clocks. `occupancy[i]` counts live targets now in band i; `population`
// counts all live targets.
inline BirthDecision StepSpawnBands(std::vector<double>& timers, const std::vector<SpawnBand>& bands,
                                    std::vector<int> occupancy, int population, int cap, double dt) {
    BirthDecision d;
    timers.resize(bands.size(), 0.0);
    occupancy.resize(bands.size(), 0);
    for (std::size_t i = 0; i < bands.size(); ++i) {
        const auto& b = bands[i];
        if (!b.enabled) continue;
        timers[i] -= dt;
        if (timers[i] > 0.0) continue;
        timers[i] = std::max(0.05, b.interval); // restart: no backlog, whatever the outcome
        if (population >= std::max(0, cap)) { ++d.skippedByCap; continue; }
        if (occupancy[i] >= std::max(0, b.birthThreshold)) { ++d.skippedByBand; continue; }
        d.births.push_back(static_cast<int>(i));
        ++population;
        ++occupancy[i];
    }
    return d;
}

} // namespace weapons_lab
