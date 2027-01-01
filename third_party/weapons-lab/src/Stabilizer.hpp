#pragma once

// The shared recoil absorber (the shared stabilizer) and the shot heat. Plain game code, no engine types.
//
// Absorber: a shock absorber on the Turntable shared by the whole cannon row, as drawn by the user:
// - a yoke across the row that the cannon breeches rest against;
// - a stem from the yoke's centre straight back;
// - an anchor at the end of the stem, inside the Turntable and behind the yoke's full travel.
// The yoke, stem and anchor lie under the Turntable and are drawn in the thermal view. What the scene
// shows of the absorber is a white recoil line across the row:
// - it sits `recoilLine` behind the breeches' rest position and no breech passes it;
// - at contact, part of the body and shared absorber heat is redirected to the cannon's rear.
// It follows the Turntable's rotation (it is posed in the Turntable's frame), its mass is counted once
// in the rotating assembly, and it is the single shared absorber of the cannons' recoil:
// - every committed shot adds its absorbed recoil energy, and the yoke is pushed back toward the anchor
//   by energy / stiffness (bounded by its travel, a hard stop), then recovers exponentially: All loads
//   it with the whole group at once, Alt shot by shot;
// - each cannon keeps its own recoil and recovery, but its breech cannot pass the yoke's face:
//   recoil <= min(restGap + compression, recoilLine). With the breeches resting on the yoke (restGap
//   0) a barrel goes back exactly as far as the yoke yields, and the recovering yoke brings it forward
//   again. The yoke itself stops where the barrels meet the line (or at its own hard stop). The
//   constraint is applied after every update, so it holds at rest, at maximum travel, through repeated
//   shots, during rotation and for any timestep.
//
// Heat: the absorber is its own reservoir. It takes damping heat up to its shot share and passes heat
// on by conduction, `turntableShare` of it into the Turntable and the rest down the stem into the
// anchor; the Turntable also passes heat to the anchor (Thermal.hpp, AbsorberThermalStep).
//
// Shot heat (the requested gameplay relationship):
//   shotHeat = coefficient x |projectileSpeed| x projectileDiameter^2,  diameter = 2 x radius,
// in world units. The configurable base/rear, body and shared absorber shares sum to one before
// and after contact. Reference mechanical loads scale with the shared ammunition calibration.

#include "Energy.hpp"

#include <algorithm>
#include <cmath>

namespace weapons_lab {

struct StabilizerConfig {
    double mass = 60.0;            // kg: yoke, stem and anchor together, counted once
    double depth = 0.06;           // m: the yoke's thickness along the barrels
    double margin = 0.05;          // m: the yoke beyond the outer breeches
    double restGap = 0.0;          // m between each breech and the yoke at rest (0: resting on it)
    double maxCompression = 0.35;  // m: the yoke's travel toward the anchor, a hard stop
    double stiffness = 42000.0;    // J/m: absorbed recoil energy per metre of travel
    double recovery = 2.5;         // 1/s: the travel decays toward zero
    double heatCapacity = 1500.0;  // J/K: the absorber's own reservoir (yoke and stem)
    double dampingHeatFraction = 1.0; // fraction of the accepted stroke work available as shot heat
    double cooling = 0.002;        // 1/s toward ambient, passive
    double conductance = 30.0;     // W/K: heat passed on by conduction, per K of difference
    double turntableShare = 0.20;  // of that conduction into the Turntable; the rest down the stem to the anchor
    double hot = 120.0, critical = 200.0; // °C, display bands
    double anchorClearance = 0.03; // m of clearance behind the yoke at full travel
    double anchorDepth = 0.08;     // m, along the barrels
    double anchorWidth = 0.80;     // m, across
    double recoilLine = 0.25;      // m behind the breeches' rest position: no breech passes it
    double lineHeatRedirect = 0.25; // fraction of body and shared heat moved to the rear on contact
};

// The white recoil line's thickness, m (drawn in front of the line position, toward the breeches).
inline constexpr double kRecoilLineThickness = 0.04;

struct StabilizerState {
    double compression = 0.0;      // m: how far the yoke is pushed back
    double lastDampingWork = 0.0;  // J accepted during compression, excluding overflow at the stop
    double lastLoad = 0.0;         // J submitted by the last firing event
    double peakCompression = 0.0;  // m, the largest so far this Play
    double absorbed = 0.0;         // J of submitted load so far this Play
    int events = 0;                // firing events absorbed
};

// Where the absorber sits in the Turntable frame (x forward along the barrels, y to the right).
struct StabilizerGeometry {
    double front = 0.0;        // m: the yoke's face at rest (it moves back by the compression)
    double centre = 0.0;       // m: the yoke's centre at rest
    double width = 0.0;        // m: the yoke, across the row
    double depth = 0.0;        // m: the yoke's thickness
    double anchorCentre = 0.0; // m (negative: behind the axis)
    double anchorDepth = 0.0, anchorWidth = 0.0;
    double massCentre = 0.0;   // m: the whole absorber's centre, for its mass element
    double massLength = 0.0;   // m: yoke face to anchor back
    double line = 0.0;         // m: the recoil line, where the breeches stop (its back is line - thickness)
    double yokeStop = 0.0;     // m: the yoke's largest travel (its hard stop or the line, whichever is nearer)
};

// How far the yoke can travel: its own hard stop, or where the barrels resting on it meet the line.
inline double YokeStop(const StabilizerConfig& c) {
    return std::min(std::max(0.0, c.maxCompression), std::max(0.0, c.recoilLine - std::max(0.0, c.restGap)));
}

// The yoke spans the barrel row: `barrelSpan` is the distance between the outermost barrels' axes
// (their real offsets, so an AB CD row's centre gap counts), plus the widest half-width on each side
// and the margin.
inline StabilizerGeometry StabilizerPlacement(const StabilizerConfig& c, double mountForward, double barrelSpan,
                                              double widestHalfWidth) {
    StabilizerGeometry g;
    g.depth = std::max(0.01, c.depth);
    g.front = mountForward - std::max(0.0, c.restGap);
    g.centre = g.front - g.depth * 0.5;
    const double span = std::max(0.0, barrelSpan) + 2.0 * std::max(0.0, widestHalfWidth);
    g.width = span + 2.0 * std::max(0.0, c.margin);
    g.anchorDepth = std::max(0.01, c.anchorDepth);
    g.anchorWidth = std::max(0.01, c.anchorWidth);
    g.line = mountForward - std::max(0.0, c.recoilLine);
    g.yokeStop = YokeStop(c);
    const double yokeBackAtStop = g.front - g.depth - g.yokeStop;
    const double anchorFront = std::min(0.0, yokeBackAtStop) - std::max(0.01, c.anchorClearance);
    g.anchorCentre = anchorFront - g.anchorDepth * 0.5;
    const double back = g.anchorCentre - g.anchorDepth * 0.5;
    g.massCentre = (g.front + back) * 0.5;
    g.massLength = g.front - back;
    return g;
}
// Equal spacing: the span of `cannonCount` barrels `cannonSpacing` apart.
inline StabilizerGeometry StabilizerPlacement(const StabilizerConfig& c, double mountForward, double cannonSpacing, int cannonCount,
                                              double widestHalfWidth) {
    return StabilizerPlacement(c, mountForward, std::max(0, cannonCount - 1) * std::abs(cannonSpacing), widestHalfWidth);
}

// How far back a cannon may recoil: to the yoke's face, and never past the recoil line.
inline double RecoilTravelLimit(const StabilizerConfig& c, const StabilizerState& s) {
    const double yoke = std::max(0.0, c.restGap) + std::clamp(s.compression, 0.0, YokeStop(c));
    return std::min(yoke, std::max(0.0, c.recoilLine));
}

// Whether a firing cannon's breech reaches the recoil line: its own recoil after the shot, as far as
// the yoke (pushed to `wantedTravel` by this event, before any stop) lets it go.
inline bool ReachesRecoilLine(const StabilizerConfig& c, double ownRecoil, double wantedTravel) {
    const double yoke = std::max(0.0, c.restGap) + std::min(std::max(0.0, wantedTravel), std::max(0.0, c.maxCompression));
    return ownRecoil > 0.0 && std::min(ownRecoil, yoke) >= std::max(0.0, c.recoilLine) - 1e-9;
}

// Recovery over dt (exact exponential: timestep-independent). A stop moved nearer (the line, the
// rest gap or the yoke's own stop changed) brings the yoke forward to it at once.
inline void RecoverStabilizer(StabilizerState& s, const StabilizerConfig& c, double dt) {
    s.compression = std::min(s.compression, YokeStop(c));
    if (dt <= 0.0) return;
    s.compression *= std::exp(-std::max(0.0, c.recovery) * dt);
    if (s.compression < 1e-9) s.compression = 0.0;
}

// One committed firing event's combined recoil energy (all of its shots together). Returns the travel
// the event asked for before any stop (for ReachesRecoilLine).
inline double AbsorbRecoil(StabilizerState& s, const StabilizerConfig& c, double joules) {
    const double e = std::max(0.0, joules);
    const double stiffness = std::max(1.0, c.stiffness);
    const double before = std::clamp(s.compression, 0.0, YokeStop(c));
    const double wanted = before + e / stiffness;
    s.compression = std::min(YokeStop(c), wanted);
    s.lastDampingWork = std::min(e, (s.compression - before) * stiffness);
    s.peakCompression = std::max(s.peakCompression, s.compression);
    s.lastLoad = e;
    s.absorbed += e;
    ++s.events;
    return wanted;
}

// The shot heat, J, with the radius converted to a diameter.
inline double ShotHeat(double coefficient, double projectileSpeed, double projectileRadius) {
    return std::max(0.0, coefficient) * std::abs(projectileSpeed) * ProjectileSizeProxy(projectileRadius);
}

// The shares of one shot's heat, normalised to sum to one (all zero: everything to the base).
struct ShotHeatShares {
    double base = 0.55, body = 0.30, absorber = 0.15;

    ShotHeatShares Normalised() const {
        ShotHeatShares n{std::max(0.0, base), std::max(0.0, body), std::max(0.0, absorber)};
        const double sum = n.base + n.body + n.absorber;
        if (sum <= 1e-12) return {1.0, 0.0, 0.0};
        n.base /= sum;
        n.body /= sum;
        n.absorber /= sum;
        return n;
    }

    // Damping fills up to the reserved absorber share. The rest of the shot's
    // heat stays with its cannon in the original rear-to-body proportion.
    ShotHeatShares WithDamping(double fractionUsed) const {
        const double actual = absorber * std::clamp(fractionUsed, 0.0, 1.0);
        const double rearFraction = base + body > 0.0 ? base / (base + body) : 1.0;
        const double remaining = absorber - actual;
        return {base + remaining * rearFraction, body + remaining * (1.0 - rearFraction), actual};
    }

    // The input shares are already normalised.
    ShotHeatShares AtRecoilLine(double fraction) const {
        const double redirect = std::clamp(fraction, 0.0, 1.0);
        return {base + redirect * (body + absorber), (1.0 - redirect) * body, (1.0 - redirect) * absorber};
    }
};

} // namespace weapons_lab
