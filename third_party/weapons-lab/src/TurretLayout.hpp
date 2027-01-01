#pragma once

// Where the barrels sit on the Turntable, and whether they fit. Plain game code (no engine types), so
// the model tests can check it.
//
// Six layouts: A, AB, ABC, ABCD (four at equal spacing), AB CD (four with a centre gap as wide as a
// fifth slot: offsets +-1 and +-2 pitches) and ABCDE. Offsets are in pitches (the mount spacing)
// from the barrel line, left (-) to right (+).
//
// Fit: the Turntable has a fixed size (its Shape, 26 world units by default; one parameter). The
// farthest corner of the absorber's yoke, hypot(mountForward, farthest offset + half-width + yoke
// margin), must lie within (size - 1) / 40 m of the axis, and neighbouring barrels must leave 0.02 m
// between their half-widths. A layout that does not fit is an error, never a larger Turntable.

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace weapons_lab {

inline constexpr double kTurntableSize = 26.0;          // world units (the Turntable's Shape size)
inline constexpr double kTurntableRim = 1.0;            // world units kept free at the rim
inline constexpr double kBarrelClearance = 0.02;        // m between neighbouring half-widths
inline constexpr double kLayoutWorldUnitsPerMetre = 40.0;

enum class BarrelLayout { A, AB, ABC, ABCD, AB_CD, ABCDE };
inline constexpr int kBarrelLayoutCount = 6;

inline const char* BarrelLayoutName(BarrelLayout layout) {
    switch (layout) {
    case BarrelLayout::A: return "A";
    case BarrelLayout::AB: return "AB";
    case BarrelLayout::ABC: return "ABC";
    case BarrelLayout::ABCD: return "ABCD";
    case BarrelLayout::AB_CD: return "AB CD";
    case BarrelLayout::ABCDE: return "ABCDE";
    }
    return "";
}
inline int BarrelCount(BarrelLayout layout) {
    switch (layout) {
    case BarrelLayout::A: return 1;
    case BarrelLayout::AB: return 2;
    case BarrelLayout::ABC: return 3;
    case BarrelLayout::ABCD: case BarrelLayout::AB_CD: return 4;
    case BarrelLayout::ABCDE: return 5;
    }
    return 1;
}
inline bool HasCentreGap(BarrelLayout layout) { return layout == BarrelLayout::AB_CD; }
// The layout a barrel count and centre-gap flag describe (counts beyond five keep equal spacing).
inline BarrelLayout LayoutOf(int count, bool centreGap) {
    switch (count) {
    case 1: return BarrelLayout::A;
    case 2: return BarrelLayout::AB;
    case 3: return BarrelLayout::ABC;
    case 4: return centreGap ? BarrelLayout::AB_CD : BarrelLayout::ABCD;
    default: return BarrelLayout::ABCDE;
    }
}

// Barrel `index` of `count`'s offset from the barrel line, in pitches.
inline double BarrelOffset(int index, int count, bool centreGap) {
    if (count == 4 && centreGap) {
        static constexpr double gapped[] = {-2.0, -1.0, 1.0, 2.0};
        return gapped[std::clamp(index, 0, 3)];
    }
    return index - (count - 1) * 0.5;
}
inline double FarthestOffset(int count, bool centreGap) {
    double farthest = 0.0;
    for (int i = 0; i < count; ++i) farthest = std::max(farthest, std::abs(BarrelOffset(i, count, centreGap)));
    return farthest;
}

// How far from the axis the yoke's corners may reach, m.
inline double FitRadius(double tableSize) { return std::max(0.0, tableSize - kTurntableRim) / kLayoutWorldUnitsPerMetre; }

// Empty when the barrels fit; otherwise why not.
inline std::string LayoutFitError(double mountForward, double spacing, bool centreGap, const std::vector<double>& halfWidths,
                                  double yokeMargin, double tableSize = kTurntableSize) {
    const int count = static_cast<int>(halfWidths.size());
    if (count <= 0) return "No barrels.";
    for (int i = 1; i < count; ++i) {
        const double gap = (BarrelOffset(i, count, centreGap) - BarrelOffset(i - 1, count, centreGap)) * spacing;
        if (gap < halfWidths[static_cast<std::size_t>(i - 1)] + halfWidths[static_cast<std::size_t>(i)] + kBarrelClearance - 1e-9)
            return "Barrels overlap: leave 0.02 m between neighbouring half-widths.";
    }
    double reach = 0.0;
    for (int i = 0; i < count; ++i) {
        const double side = std::abs(BarrelOffset(i, count, centreGap)) * spacing + halfWidths[static_cast<std::size_t>(i)] + std::max(0.0, yokeMargin);
        reach = std::max(reach, std::hypot(mountForward, side));
    }
    if (reach > FitRadius(tableSize) + 1e-9) return "Does not fit on the Turntable.";
    return {};
}

// The largest pitch that fits with this half-width (0 when none does), m, to 0.01 m.
inline double MaxPitch(double mountForward, int count, bool centreGap, double halfWidth, double yokeMargin, double tableSize = kTurntableSize) {
    const double limit = FitRadius(tableSize);
    if (mountForward >= limit) return 0.0;
    const double across = std::sqrt(limit * limit - mountForward * mountForward) - halfWidth - std::max(0.0, yokeMargin);
    const double farthest = FarthestOffset(count, centreGap);
    if (across < 0.0) return 0.0;
    if (farthest <= 0.0) return 1e9;
    return std::floor(across / farthest * 100.0 + 1e-9) / 100.0;
}

// The auto-spacing helper: keep the widest half-width when a fitting pitch exists for it, with the
// largest such pitch; otherwise shrink the half-width to the largest that fits with the smallest
// clearance-respecting pitch. Returns false when nothing fits (mount forward beyond the rim).
struct AutoSpacing { double spacing = 0.0, halfWidth = 0.0; bool changedHalfWidth = false; };
inline bool AutoSpace(double mountForward, int count, bool centreGap, double halfWidth, double yokeMargin, AutoSpacing& out,
                      double tableSize = kTurntableSize) {
    out = {};
    const double limit = FitRadius(tableSize);
    if (mountForward >= limit || count <= 0) return false;
    const double across = std::sqrt(limit * limit - mountForward * mountForward) - std::max(0.0, yokeMargin);
    const double farthest = FarthestOffset(count, centreGap);
    // The smallest adjacent gap is one pitch (two across the centre gap: never the binding one).
    const auto fits = [&](double h, double p) { return farthest * p + h <= across + 1e-9 && (count < 2 || p + 1e-9 >= 2.0 * h + kBarrelClearance); };
    if (count == 1) {
        out.halfWidth = std::min(halfWidth, std::floor(across * 100.0 + 1e-9) / 100.0);
        out.changedHalfWidth = out.halfWidth < halfWidth;
        out.spacing = 0.0;
        return out.halfWidth > 0.0;
    }
    double p = MaxPitch(mountForward, count, centreGap, halfWidth, yokeMargin, tableSize);
    if (fits(halfWidth, p)) { out.spacing = p; out.halfWidth = halfWidth; return true; }
    // Shrink: farthest x (2h + c) + h <= across.
    double h = std::floor((across - farthest * kBarrelClearance) / (1.0 + 2.0 * farthest) * 100.0 + 1e-9) / 100.0;
    for (; h > 0.0; h -= 0.01) {
        p = MaxPitch(mountForward, count, centreGap, h, yokeMargin, tableSize);
        if (fits(h, p)) { out.spacing = p; out.halfWidth = h; out.changedHalfWidth = true; return true; }
    }
    return false;
}

} // namespace weapons_lab
