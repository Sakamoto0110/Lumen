#pragma once

// Target ranking: plain game code, no engine types.
//
// PRIORITY orders the eligible contacts: Closest, Farthest, Highest HP or Lowest HP. The FIRST
// SPAWNED switch overrides it: ON, the oldest contact (lowest stable spawn ID) wins and PRIORITY is
// ignored; OFF, PRIORITY decides. Ties always go to the oldest contact. Only observed information
// enters ranking: a radar contact carries no HP, so for the HP priorities known HP ranks before
// unknown, and when no HP is known spawn order decides.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace weapons_lab {

enum class TargetPriority { Closest, Farthest, HighestHealth, LowestHealth };
inline constexpr int kTargetPriorityCount = 4;

inline const char* TargetPriorityName(TargetPriority priority) {
    switch (priority) {
    case TargetPriority::Closest: return "CLOSEST";
    case TargetPriority::Farthest: return "FARTHEST";
    case TargetPriority::HighestHealth: return "HIGHEST HP";
    case TargetPriority::LowestHealth: return "LOWEST HP";
    }
    return "CLOSEST";
}

struct TargetScore {
    std::uint64_t id = 0;
    double distance = 0.0, health = 0.0;
    bool healthKnown = false, local = false;
};

inline bool BetterTarget(const TargetScore& a, const TargetScore& b, TargetPriority priority, bool firstSpawned) {
    if (!firstSpawned) {
        switch (priority) {
        case TargetPriority::Closest:
            if (a.distance != b.distance) return a.distance < b.distance;
            break;
        case TargetPriority::Farthest:
            if (a.distance != b.distance) return a.distance > b.distance;
            break;
        case TargetPriority::HighestHealth:
        case TargetPriority::LowestHealth:
            if (a.healthKnown != b.healthKnown) return a.healthKnown;
            if (a.healthKnown && a.health != b.health)
                return priority == TargetPriority::HighestHealth ? a.health > b.health : a.health < b.health;
            break;
        }
    }
    return a.id < b.id;
}

template<class Candidate>
void RankTargets(std::vector<Candidate>& candidates, TargetPriority priority, bool firstSpawned) {
    std::sort(candidates.begin(), candidates.end(), [=](const Candidate& a, const Candidate& b) {
        return BetterTarget(a, b, priority, firstSpawned);
    });
}

// ---- Where automatic acquisition looks: SOURCE and RANGE ----
//
// SOURCE: OFF acquires nothing automatically (an operator's click still selects a visible target).
// LOCAL: visible targets, with their HP. RADAR: radar knowledge only, fresh contacts with no HP; a
// visible target that is also a contact counts as a contact. BOTH: visible targets with HP plus the
// fresh contacts that are not visible.
// RANGE: L (visible targets only) or R1..R5, an acquisition radius of 1, 5, 10, 20 or 30 R0 for
// radar contacts. It applies only with SOURCE RADAR or BOTH; otherwise it is L. The radius never
// exceeds the radar's real reach, which depends on its delivered power.
enum class TargetSource { Off, Local, Radar, Both };
inline constexpr int kTargetSourceCount = 4;
inline constexpr std::array<double, 5> kAcquisitionMultipliers{1.0, 5.0, 10.0, 20.0, 30.0};
inline constexpr int kAcquisitionRangeCount = 6; // L, R1..R5

inline const char* TargetSourceName(TargetSource source) {
    switch (source) {
    case TargetSource::Off: return "OFF";
    case TargetSource::Local: return "LOCAL";
    case TargetSource::Radar: return "RADAR";
    case TargetSource::Both: return "BOTH";
    }
    return "OFF";
}
inline bool SourceUsesRadar(TargetSource source) { return source == TargetSource::Radar || source == TargetSource::Both; }
// The range in effect: the chosen one with a radar source, else L (0).
inline int EffectiveAcquisitionRange(TargetSource source, int chosen) {
    return SourceUsesRadar(source) ? std::clamp(chosen, 0, kAcquisitionRangeCount - 1) : 0;
}
// The radius a range asks for (0 for L), world units.
inline double RequestedAcquisitionRadius(double baseRange, int range) {
    if (range <= 0) return 0.0;
    return std::max(1.0, baseRange) * kAcquisitionMultipliers[static_cast<std::size_t>(std::min(range, kAcquisitionRangeCount - 1) - 1)];
}
// The radius in effect: never beyond the radar's real reach.
inline double AcquisitionRadius(double baseRange, int effectiveRange, double reach) {
    return std::min(RequestedAcquisitionRadius(baseRange, effectiveRange), std::max(0.0, reach));
}
inline bool AcquisitionBeyondReach(double baseRange, int effectiveRange, double reach) {
    return effectiveRange > 0 && RequestedAcquisitionRadius(baseRange, effectiveRange) > std::max(0.0, reach) + 1e-9;
}

// What the turret knows of one target: seen in the viewport now, and/or a fresh radar contact.
struct Sighting {
    std::uint64_t id = 0;
    bool visible = false;
    bool contact = false;          // a fresh (not stale) radar contact
    double visibleDistance = 0.0;  // true distance, when visible
    double contactDistance = 0.0;  // the contact's extrapolated distance, when a contact
    double health = 0.0;           // observed HP, when visible
};

// The candidate a sighting gives under SOURCE and the range in effect, if any. `radius` is the
// acquisition radius in effect (ignored with L).
inline bool Eligible(const Sighting& s, TargetSource source, int effectiveRange, double radius, TargetScore& out) {
    out = {};
    out.id = s.id;
    const auto visibleWithHealth = [&] {
        out.local = out.healthKnown = true;
        out.distance = s.visibleDistance;
        out.health = s.health;
        return true;
    };
    const auto asContact = [&] {
        if (!s.contact) return false;
        if (effectiveRange == 0 ? !s.visible : s.contactDistance > radius) return false;
        out.local = s.visible;
        out.distance = s.contactDistance;
        return true;
    };
    switch (source) {
    case TargetSource::Off:
    case TargetSource::Local:
        return s.visible && visibleWithHealth();
    case TargetSource::Radar:
        return asContact();
    case TargetSource::Both:
        return s.visible ? visibleWithHealth() : asContact();
    }
    return false;
}

// ---- Movement and AUTO FIRE ----
// Value 1 retains compatibility with old scripts; it follows the replaceable selection.
enum class MovementMode { Manual, TrackSelected, SemiAutomatic, Automatic, Locked = TrackSelected };
// AUTO FIRE only gates firing; it never changes which target is selected.
enum class AutoFire { Off, Visible, VisibleAndRadar };

// Automatic movement needs a source to acquire from: with SOURCE OFF it acts as Manual. The
// switch keeps the operator's choice and the HUD says it is falling back.
inline MovementMode EffectiveMovement(MovementMode movement, TargetSource source) {
    return movement == MovementMode::Automatic && source == TargetSource::Off ? MovementMode::Manual : movement;
}
// Whether AUTO FIRE may fire at the selected target: VISIBLE needs it in the viewport, VISIBLE+RADAR
// also takes a radar solution; either needs it engageable (in range, not a stale observation).
inline bool AutoFireEligible(AutoFire mode, bool visible, bool engageable) {
    switch (mode) {
    case AutoFire::Off: return false;
    case AutoFire::Visible: return visible && engageable;
    case AutoFire::VisibleAndRadar: return engageable;
    }
    return false;
}

} // namespace weapons_lab
