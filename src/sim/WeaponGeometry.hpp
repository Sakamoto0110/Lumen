#pragma once

// Where a weapon sits on the hull and where its barrel points, in the hull's own axes: glTF, right-handed,
// with the bow along -X, starboard along -Z and up along +Y. The game reads it once from the models.

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace titan {

using Vector3 = std::array<double, 3>;

inline double Dot(const Vector3& a, const Vector3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline Vector3 Cross(const Vector3& a, const Vector3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
inline Vector3 Along(const Vector3& from, const Vector3& direction, double distance) {
    return {from[0] + direction[0] * distance, from[1] + direction[1] * distance, from[2] + direction[2] * distance};
}
inline double Length(const Vector3& v) { return std::sqrt(Dot(v, v)); }
inline Vector3 Unit(const Vector3& v) {
    const double length = Length(v);
    return length > 0.0 ? Vector3{v[0] / length, v[1] / length, v[2] / length} : v;
}
// Turns `v` about a unit axis, by the right hand.
inline Vector3 Turned(const Vector3& v, const Vector3& axis, double radians) {
    const double c = std::cos(radians), s = std::sin(radians), along = Dot(axis, v) * (1.0 - c);
    const auto across = Cross(axis, v);
    return {v[0] * c + across[0] * s + axis[0] * along, v[1] * c + across[1] * s + axis[1] * along,
            v[2] * c + across[2] * s + axis[2] * along};
}
inline double AngleBetween(const Vector3& a, const Vector3& b) { return std::atan2(Length(Cross(a, b)), Dot(a, b)); }

// The radar's axes are starboard, up and forward.
inline Vector3 FromRadar(const Vector3& v) { return {-v[2], v[1], -v[0]}; }

inline constexpr Vector3 kPitchAxis{0.0, 0.0, -1.0};

struct WeaponGeometry {
    Vector3 pivotMeters{};
    Vector3 traverseAxis{};
    Vector3 elevationAxis{}; // with the traverse at zero
    Vector3 barrel{};        // with both at zero

    struct Angles {
        double traverse;
        double elevation;
    };

    // Relative to the stars, with the ship pitched.
    Vector3 Direction(const Angles& angles, double pitch) const {
        const auto raised = Turned(barrel, elevationAxis, angles.elevation);
        return Turned(Turned(raised, traverseAxis, angles.traverse), kPitchAxis, pitch);
    }

    // The angles that point the barrel along `direction`. Raising the barrel moves it toward the traverse axis,
    // so the elevation sets how far from the axis it is, and the traverse on which side.
    Angles Aim(const Vector3& direction, double pitch) const {
        const auto wanted = Turned(direction, kPitchAxis, -pitch);
        const double rest = AngleBetween(barrel, traverseAxis);
        const double toward = Dot(Cross(elevationAxis, barrel), traverseAxis) >= 0.0 ? 1.0 : -1.0;
        const double elevation = toward * (rest - AngleBetween(wanted, traverseAxis));
        const auto raised = Turned(barrel, elevationAxis, elevation);
        const auto flat = [this](const Vector3& v) { return Along(v, traverseAxis, -Dot(v, traverseAxis)); };
        const auto from = flat(raised), to = flat(wanted);
        return {std::atan2(Dot(Cross(from, to), traverseAxis), Dot(from, to)), elevation};
    }
};

} // namespace titan
