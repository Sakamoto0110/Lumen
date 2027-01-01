#pragma once

// The radar's ranges and its display mapping. Plain game code, no engine types.
//
// R0 is an explicit, configurable baseline: the radar's old effective range for the reference
// scene and camera. It used to be derived every step from the outer field's corners, so it moved with
// the window: 1750 world units at 1440x900 and 1024x640, 1822.5 at 1280x720, 1956 at 1880x900
// (measured 2026-11-12 before the world was enlarged). Prototype default: R0 = 1750, the 1440x900
// reference window's value. Nothing derives it from the window, the enlarged field or the display range.
//
// The range switch selects the display radius only, as a multiple of R0 (not of the previous
// position): R1 = R0, R2 = 5 R0, R3 = 10 R0, R4 = 20 R0, R5 = 30 R0, then one position per band edge
// beyond the local bands: R6 = 150 R0, R7 = 500 R0, R8 = 4500 R0, R9 = 9000 R0. The scanner reaches R9
// at rated power (docs/proposals/cdc-sensors.md). Acquisition stays within the local bands (R1..R5).
//
// Named bands, measured from the turret in R0: local B1 (to 5), B2 (5 to 15) and B3 (15 to 30), then
// IN REACH (to 150), MEDIUM (to 500), LONG (to 4500) and DEEP (to 9000).
//
// Resolution falls with range: returns closer together than RadarResolution at their range merge
// into one blob. ARC FULL sweeps the circle; PORT or STBD sweeps one side of the ship, at the same
// angular speed, so each track there is revisited twice as often. The ship lies horizontal, its bow to
// the left of the screen: STBD is the upper half, PORT the lower.

#include <pixie/pxPoint.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string>
#include <vector>

namespace weapons_lab {

inline constexpr std::array<double, 9> kRadarRangeMultipliers{1.0, 5.0, 10.0, 20.0, 30.0, 150.0, 500.0, 4500.0, 9000.0};
inline constexpr double kLocalBandsEdge = 30.0; // R0: the outer edge of the local bands (B1..B3)

struct RadarBand { double outer; const char* name; };
inline constexpr std::array<RadarBand, 7> kRadarBands{{
    {5.0, "B1"}, {15.0, "B2"}, {30.0, "B3"}, {150.0, "IN REACH"}, {500.0, "MEDIUM"}, {4500.0, "LONG"}, {9000.0, "DEEP"}}};

// The band a distance (in R0) falls in; "BEYOND" past the deep band.
inline const char* RadarBandName(double distanceInR0) {
    for (const auto& b : kRadarBands) if (distanceInR0 <= b.outer * (1.0 + 1e-9)) return b.name;
    return "BEYOND";
}

// The smallest separation the radar tells apart at a distance: 1 % of the range, never under 0.02 R0.
inline constexpr double kRadarResolutionFraction = 0.01;
inline double RadarResolution(double distance, double baseRange) {
    return std::max(0.02 * std::max(1.0, baseRange), kRadarResolutionFraction * std::max(0.0, distance));
}

// ARC: which part of the circle the beam sweeps. Bearings are measured from the bow (screen left, -X),
// clockwise: 90 degrees is starboard (screen up, -Y; +Y is down).
enum class RadarArc { Full, Port, Starboard };
inline constexpr int kRadarArcCount = 3;
inline constexpr double kBowAngle = 0.5 * 6.283185307179586; // the bow, as a screen angle (atan2, +Y down): left
inline const char* RadarArcName(RadarArc arc) { return arc == RadarArc::Port ? "PORT" : arc == RadarArc::Starboard ? "STBD" : "FULL"; }
// The swept span and where it starts, as a screen angle. FULL keeps the old beam (starting at 0).
inline double RadarArcSpan(RadarArc arc) { return arc == RadarArc::Full ? 6.283185307179586 : 3.141592653589793; }
inline double RadarArcStart(RadarArc arc) {
    return arc == RadarArc::Full ? 0.0 : arc == RadarArc::Starboard ? kBowAngle : kBowAngle + 3.141592653589793;
}
// A screen offset's bearing from the bow, in [0, 2pi): 0 ahead (left), pi/2 starboard (up).
inline double BowBearing(double dx, double dy) {
    double a = std::fmod(std::atan2(dy, dx) - kBowAngle, 6.283185307179586);
    return a < 0.0 ? a + 6.283185307179586 : a;
}
inline constexpr int kRadarRangePositions = static_cast<int>(kRadarRangeMultipliers.size());

inline double RadarScanRange(double baseRange) { return std::max(1.0, baseRange) * kRadarRangeMultipliers.back(); }
inline double RadarDetectionRange(double baseRange, double deliveredWatts, double ratedWatts, bool operating) {
    if (!operating || deliveredWatts <= 0.0) return 0.0;
    return RadarScanRange(baseRange) * std::clamp(deliveredWatts / std::max(1e-6, ratedWatts), 0.0, 1.0);
}

inline double RadarDisplayRange(double baseRange, int position) {
    return std::max(1.0, baseRange) * kRadarRangeMultipliers[static_cast<std::size_t>(std::clamp(position, 0, kRadarRangePositions - 1))];
}

// One tick of the beam inside its arc: it moves at one revolution per sweep interval and, past the
// arc's end, starts again from its beginning (with FULL, a plain rotation). `phase` is the beam's
// angle from the arc's start.
struct BeamStep {
    double previous = 0.0, next = 0.0; // the phase before and after the tick
    bool wrapped = false;              // it passed the arc's end and started again
    // Whether the beam passed a screen bearing this tick (and the bearing lies inside the arc).
    bool Passed(RadarArc arc, double screenBearing) const {
        constexpr double twoPi = 6.283185307179586;
        double u = std::fmod(screenBearing - RadarArcStart(arc), twoPi);
        if (u < 0.0) u += twoPi;
        if (u >= RadarArcSpan(arc)) return false;
        return wrapped ? (u >= previous || u <= next) : (u >= previous && u <= next);
    }
};
inline BeamStep AdvanceBeam(double& phase, RadarArc arc, double sweepInterval, double dt) {
    const double span = RadarArcSpan(arc);
    BeamStep s;
    s.previous = std::clamp(phase, 0.0, span);
    s.next = s.previous + std::min(span, 6.283185307179586 / std::max(0.05, sweepInterval) * std::max(0.0, dt));
    s.wrapped = s.next >= span;
    if (s.wrapped) s.next -= span;
    phase = s.next;
    return s;
}

// What the radar shows: one entry per resolved return or blob.
struct RadarTrack {
    std::uint64_t number = 0;      // T-0042: the group's first id, or the ship's own
    int member = 0;                // T-0042.2 when a resolved member of a group; 0 otherwise
    int count = 1;                 // returns merged (above 1: a blob, its count unknown to the crew)
    pxPoint position;              // last observed (the blob's centre)
    double observedAt = 0.0;       // the newest observation among its returns
    bool local = false;
    std::uint64_t id = 0;          // the contact, when resolved (for the selection)
    bool Blob() const { return count > 1; }
};

// Groups contacts closer together than the resolution at their range (single linkage).
// `Returns` holds contacts with id, group, member, position, observedAt, local, lockResolved and
// resolved (set here). A return a sensor lock resolved never merges again.
template<class Returns>
std::vector<RadarTrack> ResolveTracks(Returns& contacts, pxPoint pivot, double baseRange) {
    const std::size_t n = contacts.size();
    constexpr std::size_t none = static_cast<std::size_t>(-1);
    std::vector<std::size_t> root(n);
    for (std::size_t i = 0; i < n; ++i) root[i] = i;
    const auto find = [&](std::size_t i) { while (root[i] != i) i = root[i] = root[root[i]]; return i; };
    std::vector<double> range(n);
    for (std::size_t i = 0; i < n; ++i) range[i] = std::hypot(contacts[i].position.x - pivot.x, contacts[i].position.y - pivot.y);
    for (std::size_t i = 0; i < n; ++i) {
        if (contacts[i].lockResolved) continue; // a sensor lock told it apart: it never merges again
        for (std::size_t j = i + 1; j < n; ++j) {
            if (contacts[j].lockResolved) continue;
            const double gap = std::hypot(contacts[i].position.x - contacts[j].position.x, contacts[i].position.y - contacts[j].position.y);
            if (gap <= RadarResolution(std::max(range[i], range[j]), baseRange)) root[find(i)] = find(j);
        }
    }
    std::vector<RadarTrack> tracks;
    std::vector<std::size_t> owner(n, none); // root -> track index
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t r = find(i);
        if (owner[r] == none) {
            owner[r] = tracks.size();
            tracks.push_back({});
            tracks.back().count = 0;
        }
        auto& t = tracks[owner[r]];
        const auto& c = contacts[i];
        const std::uint64_t number = c.group ? c.group : c.id;
        if (t.count == 0 || number < t.number) t.number = number;
        t.position = {t.position.x + c.position.x, t.position.y + c.position.y};
        t.observedAt = t.count == 0 ? c.observedAt : std::max(t.observedAt, c.observedAt);
        t.local = t.local || c.local;
        t.member = c.group ? c.member : 0;
        t.id = c.id;
        ++t.count;
    }
    for (auto& t : tracks) {
        t.position = {t.position.x / t.count, t.position.y / t.count};
        if (t.Blob()) { t.member = 0; t.id = 0; }
    }
    for (std::size_t i = 0; i < n; ++i) contacts[i].resolved = !tracks[owner[find(i)]].Blob();
    return tracks;
}

// A centre-safe logarithmic radial mapping: a point at distance d is drawn at
//   log(1 + d / d0) / log(1 + D / d0)
// of the scope radius, D being the display range. It is 0 at the centre (finite, no singularity),
// strictly increasing, 1 at D, and keeps the bearing. d0 (the linear core near the centre) is a
// fixed fraction of R0, so the compact and the expanded scope use the same mapping.
struct RadarMapping {
    double displayRange = 1750.0;
    double core = 175.0; // d0, world units

    static RadarMapping For(double baseRange, int position, double coreFraction = 0.1) {
        RadarMapping m;
        m.displayRange = RadarDisplayRange(baseRange, position);
        m.core = std::max(1e-3, std::max(1.0, baseRange) * std::max(1e-3, coreFraction));
        return m;
    }
    // 0 at the centre, 1 at the display range, above 1 beyond it.
    double Fraction(double distance) const {
        return std::log1p(std::max(0.0, distance) / core) / std::log1p(std::max(core, displayRange) / core);
    }
    bool Inside(double distance) const { return distance <= displayRange * (1.0 + 1e-9); }
    // A world offset from the turret to a scope point (`radius` pixels for the display range).
    pxPoint Map(pxPoint offset, pxPoint centre, double radius) const {
        const double d = std::hypot(offset.x, offset.y);
        if (d <= 1e-12) return centre;
        const double r = Fraction(d) * radius / d;
        return {centre.x + offset.x * r, centre.y + offset.y * r};
    }
};

// The distance rings drawn for a display range: R0 fractions and multiples up to 30 R0; beyond the
// local bands, one ring per band edge.
inline std::vector<double> RadarRings(double baseRange, double displayRange) {
    static constexpr double local[] = {0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 30.0};
    static constexpr double edges[] = {5.0, 15.0, 30.0, 150.0, 500.0, 4500.0, 9000.0};
    const bool wide = displayRange > kLocalBandsEdge * std::max(1.0, baseRange) * (1.0 + 1e-9);
    std::vector<double> rings;
    for (const double m : wide ? std::span<const double>(edges) : std::span<const double>(local)) {
        const double d = std::max(1.0, baseRange) * m;
        if (d <= displayRange * (1.0 + 1e-9)) rings.push_back(d);
    }
    return rings;
}

// A world distance as a short label: 438, 1.75k, 17.5k, 52.5k, 263k, 1.75M, 15.75M.
inline std::string DistanceLabel(double d) {
    char text[32];
    if (d < 1000.0) std::snprintf(text, sizeof text, "%.0f", d);
    else if (d < 10000.0) std::snprintf(text, sizeof text, "%.2fk", d / 1000.0);
    else if (d < 100000.0) std::snprintf(text, sizeof text, "%.1fk", d / 1000.0);
    else if (d < 1e6) std::snprintf(text, sizeof text, "%.0fk", d / 1000.0);
    else std::snprintf(text, sizeof text, "%.2fM", d / 1e6);
    std::string s = text;
    // 1.50k -> 1.5k, 2.00k -> 2k, 9.00M -> 9M
    if (s.find('.') != std::string::npos && (s.back() == 'k' || s.back() == 'M')) {
        const char unit = s.back();
        s.pop_back();
        while (s.back() == '0') s.pop_back();
        if (s.back() == '.') s.pop_back();
        s += unit;
    }
    return s;
}

// A radar-only observation is stale after `staleSweeps` sweep intervals without a fresh one.
inline bool ObservationStale(double age, double sweepInterval, double staleSweeps = 2.0) {
    return age > std::max(0.0, staleSweeps) * std::max(1e-6, sweepInterval);
}

} // namespace weapons_lab
