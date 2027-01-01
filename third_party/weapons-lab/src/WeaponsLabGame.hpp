#pragma once

// Plain runtime data and helpers shared by Weapons-Lab's components and Project. None of these
// structs is registered with the editor: projectiles, targets and the play field are created by
// code each time the World is built, and are never saved with the scene.

#include "Identity.hpp"

#include <pixie/pxPoint.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace weapons_lab {

constexpr double kTwoPi = 2.0 * std::numbers::pi;

// The part of the World the player can see above the control panel (the viewport), and the larger
// simulated field around it, in world units (+Y down). Enemies spawn and live in the outer field, so
// radar can detect them before they become visible; lifetime and cleanup use the outer field.
// Project::BeforeStep refreshes both from the camera every step.
struct PlayField {
    double left = -400.0;
    double top = -300.0;
    double right = 400.0;
    double bottom = 300.0;
    double outerLeft = -1000.0;
    double outerTop = -1000.0;
    double outerRight = 1000.0;
    double outerBottom = 300.0;
    // Where shots live: the local bands (30 R0) around each turret, a much smaller box than the
    // targets' field (which reaches the deep band). A shot leaving it is spent.
    double shotLeft = -1000.0;
    double shotTop = -1000.0;
    double shotRight = 1000.0;

    // "Local": inside the scene viewport. HUD overlays do not change it.
    bool IsLocal(pxPoint p) const { return p.x >= left && p.x <= right && p.y >= top && p.y <= bottom; }
    bool InOuter(pxPoint p, double margin) const {
        return p.x >= outerLeft - margin && p.x <= outerRight + margin && p.y >= outerTop - margin && p.y <= outerBottom + margin;
    }
    bool InShotField(pxPoint p, double margin) const {
        return p.x >= shotLeft - margin && p.x <= shotRight + margin && p.y >= shotTop - margin && p.y <= outerBottom + margin;
    }
};

// How far the simulated field reaches beyond the viewport, world units.
inline constexpr double kOuterSideMargin = 600.0;
inline constexpr double kOuterTopMargin = 700.0;

struct Projectile {
    double radius = 5.0;
    double damage = 1.0;
    bool spent = false;
};

// Size (radius: drawing and collision) and health are independent properties.
struct Target {
    std::uint64_t id = 0;   // Stable identity in spawn order (1, 2, ...); radar contacts use it too.
    std::uint64_t group = 0; // A group spawned together: its first member's id (0: a single ship).
    int member = 0;          // 1..N inside its group.
    ShipTruth truth;         // Who it is (Identity.hpp); the console sees only what a read claims.
    double radius = 16.0;
    double maxHealth = 3.0;
    double health = 3.0;
    bool hit = false;       // Destroyed this step: ignored by everything else.
};

// An angle in [0, 2pi).
inline double WrapAngle(double radians) {
    double wrapped = std::fmod(radians, kTwoPi);
    if (wrapped < 0.0) wrapped += kTwoPi;
    return wrapped;
}

// The signed shortest turn from `from` to `to`, in (-pi, pi].
inline double ShortestTurn(double from, double to) {
    return std::remainder(to - from, kTwoPi);
}

// Where a shot from `pivot` at `speed` meets a target at `position` moving at constant `velocity`:
// the smallest positive t of |d + v t| = s t. Without a solution, the target's current position.
inline pxPoint InterceptPoint(pxPoint pivot, pxPoint position, double vx, double vy, double speed) {
    const double dx = position.x - pivot.x, dy = position.y - pivot.y;
    const double a = vx * vx + vy * vy - speed * speed;
    const double b = 2.0 * (dx * vx + dy * vy);
    const double c = dx * dx + dy * dy;
    double t = -1.0;
    if (std::abs(a) < 1e-9) {
        if (std::abs(b) > 1e-9) t = -c / b;
    } else if (const double disc = b * b - 4.0 * a * c; disc >= 0.0) {
        const double root = std::sqrt(disc);
        const double t1 = (-b - root) / (2.0 * a), t2 = (-b + root) / (2.0 * a);
        t = std::min(t1, t2) > 0.0 ? std::min(t1, t2) : std::max(t1, t2);
    }
    return t > 0.0 ? pxPoint(position.x + vx * t, position.y + vy * t) : position;
}

// Whether the segment a-b passes within `radius` of `center`: a swept test, so a fast shot cannot
// step over a target between two ticks.
inline bool SegmentHitsCircle(pxPoint a, pxPoint b, pxPoint center, double radius) {
    const double dx = b.x - a.x, dy = b.y - a.y;
    const double lengthSquared = dx * dx + dy * dy;
    double t = 0.0;
    if (lengthSquared > 0.0) {
        t = std::clamp(((center.x - a.x) * dx + (center.y - a.y) * dy) / lengthSquared, 0.0, 1.0);
    }
    const double cx = a.x + dx * t - center.x, cy = a.y + dy * t - center.y;
    return cx * cx + cy * cy <= radius * radius;
}

} // namespace weapons_lab
