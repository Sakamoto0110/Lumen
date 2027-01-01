#pragma once

// The automatic transmission in the fixed base: a small list of gears between the motor and the
// rotating assembly, chosen automatically and supervised by the player. Plain game code: the
// drivetrain evaluates each usable gear (it knows the motor and the load) and this file decides
// engagement, shifting, wear, jams and maintenance. Every coefficient is a gameplay approximation.
//
// Gear conditions follow each gear's health (0..1):
//   Operational  health >= degradedBelow
//   Degraded     still usable; efficiency falls with health (its extra losses become heat)
//   Inoperative  health < inoperativeBelow: cannot engage
// Jammed is not a gear condition: it blocks the whole transmission until it is repaired.
//
// Maintenance: disconnect (the motor keeps running), let the assembly coast to rest, run the
// timed repair (it pauses whenever either prerequisite stops holding), then reconnect explicitly;
// reconnection engages through the normal shift ramp.

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace weapons_lab {

enum class ShiftPolicy { Economy, Responsiveness, Preservation };
enum class GearCondition { Operational, Degraded, Inoperative };
enum class Coupling { Coupled, Shifting, NoUsableGear, Disconnected, Repairing, Jammed };

// One authored gear. `id` is its stable identity (shown as G<id>); the list order is not.
struct GearSpec {
    int id = 1;
    double ratio = 40.0;           // motor turns per assembly turn
    double efficiency = 0.85;      // baseline, at full health
    double torqueLimit = 1500.0;   // N·m at the output, gameplay operating limit
    double rpmLimit = 60.0;        // assembly RPM, gameplay operating limit
    double initialHealth = 1.0;    // 0..1 at Play start
    bool enabled = true;           // authored default; the player may toggle it at runtime
};

inline std::vector<GearSpec> DefaultGears() {
    return {{1, 80.0, 0.82, 1500.0, 35.0, 1.0, true},
            {2, 56.0, 0.84, 1500.0, 50.0, 1.0, true},
            {3, 40.0, 0.85, 1500.0, 70.0, 1.0, true},
            {4, 28.0, 0.87, 1100.0, 100.0, 1.0, true}};
}

struct AutoShiftConfig {
    ShiftPolicy policy = ShiftPolicy::Preservation; // conservative default
    double bandLow = 0.25;               // preferred motor-speed band while moving, fraction of no-load speed
    double bandHigh = 0.85;
    double minDwell = 1.5;               // s in a gear before a voluntary shift
    double shiftDelay = 0.35;            // s from release to engagement
    double effortRelief = 0.25;          // fraction of the new gear's torque carried while shifting
    double permittedEffort = 1.0;        // motor effort (used / available power) above this is stress: Overload
    double degradationAvoidance = 0.45;  // degraded gears below this health are bypassed when possible
    double hysteresis = 0.15;            // score margin a better gear must win by
};

struct WearConfig {
    double degradedBelow = 0.6;
    double inoperativeBelow = 0.15;
    double degradedEfficiencyLoss = 0.25; // efficiency lost at health 0, scaled within Degraded
    double stressWear = 0.03;             // health per second per unit of stress
    double shiftWear = 0.005;             // health per shift, per unit of its demand (load + excess effort)
    double jamLoad = 0.5;                 // an engaged gear failing above this load jams the transmission
    double repairTime = 8.0;              // s of uninterrupted repair work
    double securedSpeed = 0.02;           // rad/s: assembly motion counts as secured below this
};

struct TransmissionThermalConfig {
    double heatCapacity = 800.0;   // J/K
    double cooling = 0.01;         // 1/s toward ambient (passive)
    double ambient = 25.0;
    double hot = 90.0, critical = 120.0;
};

struct TransmissionSettings {
    std::vector<GearSpec> gears = DefaultGears();
    AutoShiftConfig autoShift;
    WearConfig wear;
    TransmissionThermalConfig thermal;
};

struct GearRuntime {
    double health = 1.0;
    bool enabled = true;
};

// Runtime state, owned by DriveAssembly's transmission and stepped by the drivetrain.
struct TransmissionState {
    std::vector<GearRuntime> gears;
    int active = -1;             // engaged gear index (list order); -1: none
    int pending = -1;            // gear being engaged; -1: no shift in progress
    double shiftTimer = 0.0;     // s left in the shift
    double dwell = 0.0;          // s since the last engagement
    bool disconnected = false;   // operator disconnect (the motor keeps running)
    bool jammed = false;
    int jammedGear = -1;
    bool repairing = false;
    int repairGear = -1;
    double repairProgress = 0.0; // 0..1
    double temperature = 25.0;   // °C
    double stress = 0.0;         // last step's stress (0 when within the permitted effort)
    int shifts = 0;
    int countedShifts = 0;       // shifts already charged for wear
    double lastShiftLoad = 0.0;
    const char* waiting = "";    // why the transmission is not simply transmitting
};

inline GearCondition ConditionOf(const WearConfig& w, double health) {
    if (health < w.inoperativeBelow) return GearCondition::Inoperative;
    if (health < w.degradedBelow) return GearCondition::Degraded;
    return GearCondition::Operational;
}

inline const char* ConditionName(GearCondition c) {
    switch (c) {
    case GearCondition::Operational: return "OK";
    case GearCondition::Degraded: return "DEGRADED";
    case GearCondition::Inoperative: return "INOPERATIVE";
    }
    return "";
}

inline const char* PolicyName(ShiftPolicy p) {
    switch (p) {
    case ShiftPolicy::Economy: return "ECONOMY";
    case ShiftPolicy::Responsiveness: return "RESPONSIVE";
    case ShiftPolicy::Preservation: return "PRESERVE";
    }
    return "";
}

// A degraded gear loses efficiency as its health falls; its extra losses become heat.
inline double EffectiveEfficiency(const GearSpec& g, double health, const WearConfig& w) {
    const double base = std::clamp(g.efficiency, 0.01, 1.0);
    if (health >= w.degradedBelow) return base;
    const double depth = std::clamp((w.degradedBelow - health) / std::max(1e-6, w.degradedBelow), 0.0, 1.0);
    return std::max(0.01, base * (1.0 - std::clamp(w.degradedEfficiencyLoss, 0.0, 0.95) * depth));
}

inline bool GearUsable(const TransmissionState& s, const WearConfig& w, int i) {
    if (i < 0 || i >= static_cast<int>(s.gears.size())) return false;
    const auto& g = s.gears[static_cast<std::size_t>(i)];
    return g.enabled && ConditionOf(w, g.health) != GearCondition::Inoperative;
}

inline Coupling CouplingOf(const TransmissionState& s) {
    if (s.jammed && !s.disconnected) return Coupling::Jammed;
    if (s.disconnected) return s.repairing ? Coupling::Repairing : Coupling::Disconnected;
    if (s.pending >= 0) return Coupling::Shifting;
    if (s.active >= 0) return Coupling::Coupled;
    return Coupling::NoUsableGear;
}

inline const char* CouplingName(Coupling c) {
    switch (c) {
    case Coupling::Coupled: return "COUPLED";
    case Coupling::Shifting: return "SHIFTING";
    case Coupling::NoUsableGear: return "NO USABLE GEAR";
    case Coupling::Disconnected: return "DISCONNECTED";
    case Coupling::Repairing: return "REPAIRING";
    case Coupling::Jammed: return "JAMMED";
    }
    return "";
}

inline void ResetTransmission(TransmissionState& s, const TransmissionSettings& t) {
    s = {};
    s.gears.reserve(t.gears.size());
    for (const auto& g : t.gears) s.gears.push_back({std::clamp(g.initialHealth, 0.0, 1.0), g.enabled});
    s.temperature = t.thermal.ambient;
}

// The list may change size between steps (an authored edit): keep the runtime list in step with it.
inline void SyncGears(TransmissionState& s, const TransmissionSettings& t) {
    while (s.gears.size() < t.gears.size()) {
        const auto& g = t.gears[s.gears.size()];
        s.gears.push_back({std::clamp(g.initialHealth, 0.0, 1.0), g.enabled});
    }
    s.gears.resize(t.gears.size());
    const int n = static_cast<int>(t.gears.size());
    if (s.active >= n) s.active = -1;
    if (s.pending >= n) s.pending = -1;
    if (s.jammedGear >= n) s.jammedGear = -1;
    if (s.repairGear >= n) s.repairGear = -1;
}

// What the drive transmits through this step.
struct Engagement {
    bool transmits = false;
    int gear = -1;
    double ratio = 1.0, efficiency = 0.0, torqueLimit = 0.0, rpmLimit = 0.0;
    double torqueScale = 0.0;   // 1 coupled; effortRelief while shifting or engaging
};

inline Engagement EngagementOf(const TransmissionState& s, const TransmissionSettings& t) {
    Engagement e;
    if (s.jammed || s.disconnected) return e;
    const int gear = s.pending >= 0 ? s.pending : s.active;
    if (!GearUsable(s, t.wear, gear)) return e;
    const auto& spec = t.gears[static_cast<std::size_t>(gear)];
    e.transmits = true;
    e.gear = gear;
    e.ratio = std::max(1.0, spec.ratio);
    e.efficiency = EffectiveEfficiency(spec, s.gears[static_cast<std::size_t>(gear)].health, t.wear);
    e.torqueLimit = std::max(0.0, spec.torqueLimit);
    e.rpmLimit = std::max(0.1, spec.rpmLimit);
    e.torqueScale = s.pending >= 0 ? std::clamp(t.autoShift.effortRelief, 0.0, 1.0) : 1.0;
    return e;
}

// How one usable gear would serve the current request, as the drivetrain evaluates it.
struct GearEvaluation {
    int index = -1;
    bool feasible = true;      // within its motor-speed and operating limits at the current speed
    double reach = 1.0;        // 1 when it can reach the requested speed, else the fraction it can
    double accel = 0.0;        // rad/s² of spare acceleration at the current speed
    double efficiency = 1.0;   // effective, with degradation
    double shaftFraction = 0.0;// motor speed / no-load speed at the current assembly speed
    double health = 1.0;
    double effort = 0.0;       // torque to hold the requested speed / torque available there
    bool moving = false;
    bool bypass = false;       // Degraded, and the policy avoids it while a feasible alternative exists
};

inline double GearScore(const AutoShiftConfig& a, const GearEvaluation& e, double maxAccel, double supplyFraction,
                        double thermalStress) {
    const double resp = maxAccel > 1e-9 ? std::clamp(e.accel / maxAccel, 0.0, 1.0) : 0.0;
    const double econ = e.efficiency * (1.0 - 0.5 * std::clamp(e.shaftFraction, 0.0, 1.0));
    double band = 1.0;
    if (e.shaftFraction > a.bandHigh) band = std::max(0.0, 1.0 - (e.shaftFraction - a.bandHigh) * 5.0);
    else if (e.moving && e.shaftFraction < a.bandLow) band = std::max(0.0, 1.0 - (a.bandLow - e.shaftFraction) * 3.0);
    const double strain = std::max(0.0, e.effort - a.permittedEffort);
    double s = 3.0 * std::clamp(e.reach, 0.0, 1.0) + band;
    switch (a.policy) {
    case ShiftPolicy::Economy: s += 2.0 * econ + 0.4 * resp + 0.4 * e.health - 1.0 * strain; break;
    case ShiftPolicy::Responsiveness: s += 2.0 * resp + 0.3 * econ + 0.4 * e.health - 0.5 * strain; break;
    case ShiftPolicy::Preservation: s += 1.5 * e.health + 0.8 * econ + 0.5 * resp - 2.0 * strain; break;
    }
    // Short of energy or running hot: favour efficient, low-strain gears.
    s += 2.0 * (1.0 - std::clamp(supplyFraction, 0.0, 1.0)) * econ;
    s -= std::clamp(thermalStress, 0.0, 1.0) * (strain + (1.0 - e.efficiency));
    return s;
}

// Whether the policy avoids gear `i`: Preservation avoids every Degraded gear, the other policies
// those below degradationAvoidance. An avoided gear is still used when no feasible alternative exists.
inline bool PolicyBypasses(const TransmissionState& s, const TransmissionSettings& t, int i) {
    const double health = s.gears[static_cast<std::size_t>(i)].health;
    if (ConditionOf(t.wear, health) != GearCondition::Degraded) return false;
    return t.autoShift.policy == ShiftPolicy::Preservation || health < t.autoShift.degradationAvoidance;
}

// The gears the controller may choose from: the usable ones. Disabled and Inoperative gears are
// never candidates.
inline std::vector<int> CandidateGears(const TransmissionState& s, const TransmissionSettings& t) {
    std::vector<int> usable;
    for (int i = 0; i < static_cast<int>(s.gears.size()); ++i) if (GearUsable(s, t.wear, i)) usable.push_back(i);
    return usable;
}

// One supervision step: finishes or cancels a shift in progress, and chooses whether to start one.
// `evaluations` covers CandidateGears (in any order).
inline void SuperviseTransmission(TransmissionState& s, const TransmissionSettings& t,
                                  const std::vector<GearEvaluation>& evaluations, double supplyFraction,
                                  double thermalStress, double dt) {
    s.dwell += dt;
    s.waiting = "";
    if (s.jammed && !s.disconnected) { s.pending = -1; s.waiting = "JAMMED: DISCONNECT TO REPAIR"; return; }
    if (s.disconnected) {
        s.pending = -1;
        s.waiting = s.repairing ? "REPAIR IN PROGRESS" : s.jammed ? "JAMMED: REPAIR NEEDED" : "DISCONNECTED";
        return;
    }
    if (s.pending >= 0) {
        if (!GearUsable(s, t.wear, s.pending)) {
            // The gear being engaged was disabled or failed: cancel, and choose again below.
            s.pending = -1;
            s.shiftTimer = 0.0;
        } else {
            s.shiftTimer -= dt;
            if (s.shiftTimer > 0.0) { s.waiting = "SHIFTING"; return; }
            s.active = s.pending;
            s.pending = -1;
            s.dwell = 0.0;
            ++s.shifts;
        }
    }
    if (evaluations.empty()) {
        s.active = -1;
        s.waiting = "NO USABLE GEAR";
        return;
    }
    double maxAccel = 0.0;
    for (const auto& e : evaluations) if (e.feasible) maxAccel = std::max(maxAccel, e.accel);
    const GearEvaluation* activeEval = nullptr;
    std::vector<double> scores;
    for (const auto& e : evaluations) {
        scores.push_back(GearScore(t.autoShift, e, maxAccel, supplyFraction, thermalStress));
        if (e.index == s.active) activeEval = &e;
    }
    // The best feasible gear the policy does not avoid; failing that, the best feasible one at all.
    int pick = -1;
    bool pickBypassed = false;
    double pickScore = -1e9, activeScore = -1e9, fallbackScore = -1e9;
    int fallback = -1;
    for (int pass = 0; pass < 2 && pick < 0; ++pass) {
        for (std::size_t k = 0; k < evaluations.size(); ++k) {
            const auto& e = evaluations[k];
            if (!e.feasible || (pass == 0 && e.bypass)) continue;
            if (scores[k] > pickScore) { pickScore = scores[k]; pick = e.index; pickBypassed = e.bypass; }
        }
    }
    for (std::size_t k = 0; k < evaluations.size(); ++k) {
        if (evaluations[k].index == s.active) activeScore = scores[k];
        if (scores[k] > fallbackScore) { fallbackScore = scores[k]; fallback = evaluations[k].index; }
    }
    const bool activeUsable = GearUsable(s, t.wear, s.active) && activeEval;
    int target = -1;
    if (!activeUsable) {
        // Forced: the engaged gear was disabled, failed or never chosen. Take the best feasible gear,
        // or the least bad one when none is feasible.
        target = pick >= 0 ? pick : fallback;
    } else if (pick >= 0 && pick != s.active) {
        const bool avoidActive = activeEval->bypass && !pickBypassed; // policy: leave the degraded gear
        const bool outOfRange = !activeEval->feasible;                // the motor would overspeed
        const bool better = pickScore > activeScore + t.autoShift.hysteresis;
        if (outOfRange || ((avoidActive || better) && s.dwell >= t.autoShift.minDwell)) target = pick;
    }
    if (target >= 0 && target != s.active) {
        if (!activeUsable) s.active = -1;
        s.pending = target;
        s.shiftTimer = std::max(0.0, t.autoShift.shiftDelay);
        s.waiting = "SHIFTING";
    } else if (activeUsable && activeEval->bypass) {
        s.waiting = "DEGRADED GEAR KEPT: NO ALTERNATIVE IN RANGE";
    }
}

// After the drive step: heat from the gear losses, wear from stress and demanding shifts, and
// failure. `effort` is the motor's used / available power, `load` the output torque / the gear's
// torque limit, `lossHeat` the watts lost in the gear.
inline void AccountTransmission(TransmissionState& s, const TransmissionSettings& t, int gear, double effort,
                                double load, double lossHeat, double dt) {
    const auto& th = t.thermal;
    s.temperature += (std::max(0.0, lossHeat) / std::max(1.0, th.heatCapacity) -
                      std::max(0.0, th.cooling) * (s.temperature - th.ambient)) * dt;
    const double thermal = 1.0 + std::clamp((s.temperature - th.hot) / std::max(1.0, th.critical - th.hot), 0.0, 2.0);
    // Effort exactly at the permitted level (a saturated Power Balance drive) is not stress.
    const double excess = effort - t.autoShift.permittedEffort, overload = load - 1.0;
    s.stress = (excess > 1e-6 ? excess : 0.0) + (overload > 1e-6 ? overload : 0.0);
    if (gear < 0 || gear >= static_cast<int>(s.gears.size())) return;
    auto& g = s.gears[static_cast<std::size_t>(gear)];
    const bool wasUsable = ConditionOf(t.wear, g.health) != GearCondition::Inoperative;
    if (s.stress > 0.0) g.health -= std::max(0.0, t.wear.stressWear) * s.stress * thermal * dt;
    // A shift completed under load wears the gear it engaged, once.
    if (s.shifts > s.countedShifts) {
        g.health -= std::max(0.0, t.wear.shiftWear) * std::max(0.0, s.lastShiftLoad);
        s.countedShifts = s.shifts;
    }
    g.health = std::clamp(g.health, 0.0, 1.0);
    if (wasUsable && ConditionOf(t.wear, g.health) == GearCondition::Inoperative) {
        // Failing while it carries load jams the whole transmission; failing lightly loaded only
        // takes this gear out of service.
        if (load > t.wear.jamLoad) {
            s.jammed = true;
            s.jammedGear = gear;
            s.pending = -1;
        }
    }
}

// ---- Player actions (supervision and maintenance) --------------------------------------------

// Disconnects the motor from the assembly and releases the brake. The motor keeps running.
inline bool DisconnectTransmission(TransmissionState& s) {
    if (s.disconnected) return false;
    s.disconnected = true;
    s.pending = -1;
    return true;
}

// Why reconnecting is not possible now; empty when it is.
inline const char* ReconnectBlocker(const TransmissionState& s) {
    if (!s.disconnected) return "ALREADY CONNECTED";
    if (s.repairing) return "REPAIR IN PROGRESS";
    if (s.jammed) return "JAMMED: REPAIR FIRST";
    return "";
}

// Reconnects through the normal engagement ramp (the next supervision step chooses a gear).
inline bool ReconnectTransmission(TransmissionState& s) {
    if (*ReconnectBlocker(s) != '\0') return false;
    s.disconnected = false;
    s.active = -1;
    s.pending = -1;
    s.dwell = 0.0;
    return true;
}

// The gear a repair would restore: the jammed one, else the most worn gear below Operational.
inline int RepairTarget(const TransmissionState& s, const WearConfig& w) {
    if (s.jammed) return s.jammedGear;
    int target = -1;
    for (int i = 0; i < static_cast<int>(s.gears.size()); ++i) {
        const double h = s.gears[static_cast<std::size_t>(i)].health;
        if (ConditionOf(w, h) == GearCondition::Operational) continue;
        if (target < 0 || h < s.gears[static_cast<std::size_t>(target)].health) target = i;
    }
    return target;
}

// Why a repair cannot start now; empty when it can.
inline const char* RepairBlocker(const TransmissionState& s, const WearConfig& w, double assemblySpeed) {
    if (s.repairing) return "REPAIR IN PROGRESS";
    if (RepairTarget(s, w) < 0) return "NOTHING TO REPAIR";
    if (!s.disconnected) return "DISCONNECT FIRST";
    if (std::abs(assemblySpeed) > w.securedSpeed) return "WAITING: ASSEMBLY MOVING";
    return "";
}

inline bool StartRepair(TransmissionState& s, const WearConfig& w, double assemblySpeed) {
    if (*RepairBlocker(s, w, assemblySpeed) != '\0') return false;
    s.repairing = true;
    s.repairGear = RepairTarget(s, w);
    s.repairProgress = 0.0;
    return true;
}

// Advances a repair while its prerequisites hold (disconnected, motion secured); pauses otherwise.
// Returns true on the step it completes. Virtual servicing draws nothing from the turret's reserve.
inline bool StepRepair(TransmissionState& s, const TransmissionSettings& t, double assemblySpeed, double dt) {
    if (!s.repairing) return false;
    const bool holds = s.disconnected && std::abs(assemblySpeed) <= t.wear.securedSpeed;
    if (!holds) { s.waiting = "REPAIR PAUSED"; return false; }
    s.repairProgress += dt / std::max(0.1, t.wear.repairTime);
    if (s.repairProgress < 1.0) return false;
    const int gear = s.repairGear;
    if (gear >= 0 && gear < static_cast<int>(s.gears.size())) s.gears[static_cast<std::size_t>(gear)].health = 1.0;
    if (s.jammed && s.jammedGear == gear) { s.jammed = false; s.jammedGear = -1; }
    s.repairing = false;
    s.repairGear = -1;
    s.repairProgress = 0.0;
    return true;
}

inline void SetGearEnabled(TransmissionState& s, int gear, bool enabled) {
    if (gear >= 0 && gear < static_cast<int>(s.gears.size())) s.gears[static_cast<std::size_t>(gear)].enabled = enabled;
}

// ---- Diagnostics: fault injection, kept apart from the player's controls ----------------------

inline void InjectGearHealth(TransmissionState& s, int gear, double health) {
    if (gear >= 0 && gear < static_cast<int>(s.gears.size())) s.gears[static_cast<std::size_t>(gear)].health = std::clamp(health, 0.0, 1.0);
}

inline void InjectJam(TransmissionState& s, int gear) {
    s.jammed = true;
    s.jammedGear = gear >= 0 ? gear : s.active;
    s.pending = -1;
}

} // namespace weapons_lab
