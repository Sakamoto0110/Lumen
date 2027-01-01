#pragma once

// The cannons (any number) on the rotating assembly: per-cannon readiness, recoil and regional temperature,
// and the salvo cadence that decides which cannon fires. Plain game code owned by the TurretController; all
// coefficients are arbitrary and configurable.
//
// Thermal regions of one cannon (fictional). The base is the cannon's start (its breech, nearest the
// assembly); the scope's "rear region" is read as this same region, so each cannon has two:
// - base/rear: the cannon's own recoil absorber. It takes the base share of each shot's heat
//   (Stabilizer.hpp), including any heat redirected at the recoil line; small heat capacity
//   and a heat exchanger connected to the shared coolant circuit;
// - body: heats continuously from its magnetic suspension and takes the body share of each shot's
//   heat; larger heat capacity and passive cooling (recovers slowly).
// The shared absorber's share of each shot goes to the shared absorber's reservoir (TurretController).
//
// Powered cycling and suspension share the continuous reserve. Shot propulsion and the
// individual absorber charge are paid atomically by the firing transaction.
//
// The cycle after a shot, one barrel at a time: RETURNING (the barrel slides back to its rest
// position), IN POSITION (back, still empty), RELOADING, LOADED (ready). Reload starts only once the
// barrel is back in position. Each actuator runs at a speed factor f (1 = nominal: reloadTime,
// recoilRecovery); a faster action costs more energy per action, (nominal time / time)^k = f^k times
// the nominal energy, k = cycleEnergyExponent. At nominal speed the two actuators each draw half
// of recoveryPower while they work.
//
// Wear (per barrel): +wearPerShot per shot, decaying continuously at wearRecoveryFactor x
// wearPerShot x the nominal per-barrel rate (shots per nominal cycle), so a barrel fired faster
// than wearRecoveryFactor x its nominal rate wears steadily.
//
// Since v6.11 wear has consequences, in the bands the gears use (condition = 1 - wear):
// - DEGRADED below wearDegradedBelow (60 %): like a degraded gear's efficiency, scaled from nothing at
//   the threshold to its full value at condition 0, each shot puts more heat into the barrel's base
//   (up to +degradedHeatGain) and leaves the muzzle slower (up to -degradedSpeedLoss): the energy the
//   shot no longer carries becomes heat;
// - WORN below wearWornBelow (15 %): like an inoperative gear, the barrel sits out of the salvo, and
//   fires again once wear has decayed past wearWornBelow + wearWornRecovery.
// There are no wear-driven jams: WearJamChance stays the hook for that.

#include "Thermal.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace weapons_lab {

inline constexpr double kDefaultRecoilLoad = 4200.0;
inline constexpr double kDefaultRecoilEnergy = 1000.0;
inline constexpr double kDefaultBaseHeatCapacity = 1500.0;
inline constexpr double kDefaultBodyHeatCapacity = 6000.0;
inline constexpr double kMinCycleSpeed = 0.35; // actuator speed factors, x nominal
inline constexpr double kMaxCycleSpeed = 3.0;

enum class SalvoMode { All, Alt };
enum class CannonHeat { Normal, Warm, Hot, Critical };
enum class BarrelPhase { Returning, InPosition, Reloading, Loaded };

inline const char* BarrelPhaseName(BarrelPhase phase) {
    switch (phase) {
    case BarrelPhase::Returning: return "RETURNING";
    case BarrelPhase::InPosition: return "IN POSITION";
    case BarrelPhase::Reloading: return "RELOADING";
    case BarrelPhase::Loaded: return "LOADED";
    }
    return "";
}

struct ThermalLimits {
    double warm = 80.0, hot = 120.0, critical = 150.0; // °C
    CannonHeat Level(double t) const {
        return t >= critical ? CannonHeat::Critical : t >= hot ? CannonHeat::Hot : t >= warm ? CannonHeat::Warm : CannonHeat::Normal;
    }
};

struct CannonConfig {
    double reloadTime = 0.6;            // s before a cannon can fire again
    double recoilDistance = 0.35;       // m the cannon slides back per shot (capped at 2x)
    double recoilRecovery = 0.9;        // m/s it returns forward
    double recoilEnergy = kDefaultRecoilEnergy; // J of electrical work by this cannon's absorber per shot
    double shotEnergy = 30000.0;        // J of electrical consumption per shot (paid by the firing transaction)
    double shotHeat = 28000.0;          // J of heat per shot: coefficient x |speed| x diameter^2
    double baseHeatShare = 0.55;        // normalised share of shotHeat into the base/rear region
    double bodyHeatShare = 0.30;        // normalised share of shotHeat into the body
    double baseHeatCapacity = kDefaultBaseHeatCapacity; // J/K
    double baseCooling = 0.30;          // 1/s: rear heat exchanger conductance divided by capacity
    double basePassiveCooling = 0.02;   // 1/s toward ambient: passive, independent of the supply
    double coolingPower = 250.0;        // W the rear branch equipment draws at rated flow
    double recoveryPower = 450.0;       // W of active cycling at nominal speed (half per actuator)
    double cycleEnergyExponent = 2.0;   // k: energy per action grows as (nominal time / time)^k
    double wearPerShot = 0.02;          // wear added by each shot (0..1 scale)
    double wearRecoveryFactor = 1.2;    // wear decay = factor x wearPerShot x nominal per-barrel rate
    double wearDegradedBelow = 0.60;    // condition (1 - wear) below which a barrel is DEGRADED
    double wearWornBelow = 0.15;        // condition below which it is WORN: out of the salvo
    double wearWornRecovery = 0.03;     // condition it must regain past wearWornBelow to fire again
    double degradedHeatGain = 0.5;      // extra base heat per shot at condition 0 (scaled within DEGRADED)
    double degradedSpeedLoss = 0.15;    // muzzle speed lost at condition 0 (scaled within DEGRADED)
    double suspensionPower = 300.0;     // W the body's magnetic suspension draws and dissipates continuously
    double bodyHeatCapacity = kDefaultBodyHeatCapacity; // J/K
    double bodyCooling = 0.02;          // 1/s toward ambient: passive cooling
    double ambient = 25.0;              // °C
    ThermalLimits baseLimits{80.0, 120.0, 150.0};
    ThermalLimits bodyLimits{60.0, 90.0, 120.0};
    double allInterval = 1.2;           // s between All salvos (both cannons)
    double altInterval = 0.4;           // s between Alt shots (one cannon each)

    // The nominal cycle after a shot: return over the full recoil travel, then reload.
    double NominalReturnTime() const { return recoilRecovery > 0.0 ? std::max(0.0, recoilDistance) / recoilRecovery : 0.0; }
    double NominalCycleTime() const { return std::max(0.0, reloadTime) + NominalReturnTime(); }
    // Shots per second one barrel can fire at nominal speed, and the rate its wear can sustain.
    double NominalBarrelRate() const { return NominalCycleTime() > 0.0 ? 1.0 / NominalCycleTime() : 0.0; }
    double SustainableBarrelRate() const { return std::max(0.0, wearRecoveryFactor) * NominalBarrelRate(); }
    // Energy of one action at speed factor f: nominal energy x f^k.
    double ActionEnergy(double nominalSeconds, double speed) const {
        return 0.5 * std::max(0.0, recoveryPower) * std::max(0.0, nominalSeconds) *
               std::pow(std::clamp(speed, kMinCycleSpeed, kMaxCycleSpeed), std::max(0.0, cycleEnergyExponent));
    }
    // Energy of a whole cycle (return over `travel` m, then reload) at the given speeds.
    double CycleEnergy(double travel, double reloadSpeed, double returnSpeed) const {
        const double returnSeconds = recoilRecovery > 0.0 ? std::max(0.0, travel) / recoilRecovery : 0.0;
        return ActionEnergy(returnSeconds, returnSpeed) + ActionEnergy(reloadTime, reloadSpeed);
    }
};

// What a barrel does over one step: the return first, then the reload once it is back in position.
struct CannonCycleStep {
    double loadProgress = 0.0;   // nominal loader seconds
    double returnProgress = 0.0; // m
    double power = 0.0;          // W to make both increments over the frame
    double reloadSpeed = 1.0, returnSpeed = 1.0; // speed factors used
    double activeTime = 0.0;     // s of planned cycling
};

// The hook for wear-driven jams: the chance per shot that a barrel at this wear jams. None yet.
inline double WearJamChance(double /*wear*/) { return 0.0; }

// How deep into the DEGRADED band a barrel at this wear is: 0 at or above wearDegradedBelow, 1 at
// condition 0. Its consequences scale with it, as a degraded gear's efficiency loss does.
inline double DegradedDepth(const CannonConfig& c, double wear) {
    const double threshold = std::clamp(c.wearDegradedBelow, 0.0, 1.0);
    const double condition = 1.0 - std::clamp(wear, 0.0, 1.0);
    if (threshold <= 0.0 || condition >= threshold) return 0.0;
    return std::clamp((threshold - condition) / threshold, 0.0, 1.0);
}
// The base heat of a shot, and its muzzle speed, as factors of a barrel in condition.
inline double WearHeatFactor(const CannonConfig& c, double wear) { return 1.0 + std::max(0.0, c.degradedHeatGain) * DegradedDepth(c, wear); }
inline double WearSpeedFactor(const CannonConfig& c, double wear) {
    return std::clamp(1.0 - std::max(0.0, c.degradedSpeedLoss) * DegradedDepth(c, wear), 0.0, 1.0);
}

struct CannonState {
    double recoil = 0.0;      // m behind the rest position
    double reload = 0.0;      // s until loaded
    double baseTemp = 25.0, bodyTemp = 25.0;
    bool locked = false;      // thermal lockout: a region reached critical; clears once both are below hot
    bool jammed = false;      // a jam persists for the current Play session (InjectJam in tests)
    double wear = 0.0;        // 0..1: rises with each shot, decays continuously
    bool worn = false;        // WORN: condition below wearWornBelow, out of the salvo until it recovers
    int shots = 0;
    double recoilEnergySpent = 0.0; // J paid by this cannon's absorber during committed shots
    int lineContacts = 0;     // shots whose recoil reached the recoil line
    double lineContactAge = 1e9; // s since the last one

    bool Cycling() const { return reload > 1e-9 || recoil > 1e-6; }
    bool Ready() const { return !Cycling() && !locked && !jammed && !worn; }
    BarrelPhase Phase(const CannonConfig& c) const {
        if (recoil > 1e-6) return BarrelPhase::Returning;
        if (reload <= 1e-9) return BarrelPhase::Loaded;
        return reload >= std::max(0.0, c.reloadTime) - 1e-9 ? BarrelPhase::InPosition : BarrelPhase::Reloading;
    }

    // The return runs first; the reload starts only once the barrel is back in position, using what
    // is left of the step. Each actuator's energy is its nominal work x f^k.
    CannonCycleStep PlanCycle(const CannonConfig& c, double dt, double reloadSpeed, double returnSpeed) const {
        if (dt <= 0.0 || !Cycling() || jammed) return {};
        CannonCycleStep step;
        step.reloadSpeed = std::clamp(reloadSpeed, kMinCycleSpeed, kMaxCycleSpeed);
        step.returnSpeed = std::clamp(returnSpeed, kMinCycleSpeed, kMaxCycleSpeed);
        double time = dt;
        const double nominalReturn = std::max(0.0, c.recoilRecovery);
        const double returnRate = nominalReturn * step.returnSpeed; // m/s
        if (recoil > 1e-6 && returnRate > 0.0) {
            const double used = std::min(time, recoil / returnRate);
            step.returnProgress = std::min(recoil, used * returnRate);
            time -= used;
        }
        if (recoil - step.returnProgress <= 1e-6 && reload > 1e-9 && time > 0.0) {
            step.loadProgress = std::min(reload, time * step.reloadSpeed);
            time -= step.loadProgress / step.reloadSpeed;
        }
        const double returnWork = nominalReturn > 0.0 ? step.returnProgress / nominalReturn : 0.0;
        step.power = (c.ActionEnergy(returnWork, step.returnSpeed) + c.ActionEnergy(step.loadProgress, step.reloadSpeed)) / dt;
        step.activeTime = dt - time;
        return step;
    }

    void Step(const CannonConfig& c, double dt, double supply, const CannonCycleStep& cycle) {
        if (dt <= 0.0) return;
        const double share = std::clamp(supply, 0.0, 1.0);
        recoil = std::max(0.0, recoil - cycle.returnProgress * share);
        // With a short supply the return may not finish: the reload waits for it.
        if (recoil <= 1e-6) reload = std::max(0.0, reload - cycle.loadProgress * share);
        lineContactAge += dt;
        // Wear decays all the time (a stationary barrel is always recovering).
        wear = std::max(0.0, wear - std::max(0.0, c.wearRecoveryFactor) * std::max(0.0, c.wearPerShot) * c.NominalBarrelRate() * dt);
        UpdateWorn(c);
        baseTemp = LumpedThermalStep(baseTemp, c.ambient, 0.0, c.baseHeatCapacity, c.basePassiveCooling, dt);
        bodyTemp = LumpedThermalStep(bodyTemp, c.ambient, std::max(0.0, c.suspensionPower) * share,
                                    c.bodyHeatCapacity, c.bodyCooling, dt);
        UpdateLock(c);
    }

    void Step(const CannonConfig& c, double dt, double supply = 1.0) {
        Step(c, dt, supply, PlanCycle(c, dt, 1.0, 1.0));
    }

    double RecoilAfterShot(const CannonConfig& c) const {
        const double travel = std::max(0.0, c.recoilDistance);
        return std::min(recoil + travel, 2.0 * travel);
    }

    // A committed shot: reload, recoil, regional heat and the already-paid absorber energy.
    void Fire(const CannonConfig& c, bool lineContact = false) {
        reload = std::max(0.0, c.reloadTime);
        recoil = RecoilAfterShot(c);
        // A degraded barrel's base takes more of the shot's heat (judged before this shot's wear).
        baseTemp += std::max(0.0, c.shotHeat) * std::max(0.0, c.baseHeatShare) * WearHeatFactor(c, wear) / std::max(1.0, c.baseHeatCapacity);
        bodyTemp += std::max(0.0, c.shotHeat) * std::max(0.0, c.bodyHeatShare) / std::max(1.0, c.bodyHeatCapacity);
        recoilEnergySpent += std::max(0.0, c.recoilEnergy);
        wear = std::min(1.0, wear + std::max(0.0, c.wearPerShot));
        UpdateWorn(c);
        if (lineContact) {
            ++lineContacts;
            lineContactAge = 0.0;
        }
        ++shots;
        UpdateLock(c);
    }

    // Contact with the stabilizer: the rear edge stops at its front face.
    void ConstrainRecoil(double travelLimit) { recoil = std::clamp(recoil, 0.0, std::max(0.0, travelLimit)); }

    // WORN below wearWornBelow; back in the salvo once the condition has recovered past it by
    // wearWornRecovery.
    void UpdateWorn(const CannonConfig& c) {
        const double condition = 1.0 - std::clamp(wear, 0.0, 1.0);
        if (!worn && condition < c.wearWornBelow) worn = true;
        else if (worn && condition >= c.wearWornBelow + std::max(0.0, c.wearWornRecovery)) worn = false;
    }

    void UpdateLock(const CannonConfig& c) {
        if (c.baseLimits.Level(baseTemp) == CannonHeat::Critical || c.bodyLimits.Level(bodyTemp) == CannonHeat::Critical) locked = true;
        else if (locked && baseTemp < c.baseLimits.hot && bodyTemp < c.bodyLimits.hot) locked = false;
    }

    void Reset(const CannonConfig& c) { *this = CannonState{}; baseTemp = bodyTemp = c.ambient; }
};

// One firing event as the selector proposes it: which cannons, and the cadence afterwards. Nothing
// changes until it is committed, so an event the reserve or the projectile cap cannot cover is
// simply dropped: no cooldown, no salvo advancement.
struct SalvoPlan {
    std::vector<int> fire;  // cannon indices, left to right; empty: nothing to fire
    double cooldown = 0.0;  // the cadence after the event
    int next = 0;           // Alt: whose turn comes after the event
};

// Which cannons fire for one trigger, under the salvo mode and cadence. All: every ready cannon
// together, at most once per allInterval. Alt: one cannon per altInterval, taking turns left to
// right; when the cannon whose turn it is is not ready, the next ready one fires instead.
class SalvoSelector {
public:
    void Step(double dt) { cooldown_ = std::max(0.0, cooldown_ - dt); }
    double Cooldown() const { return cooldown_; }
    int NextAlt() const { return next_; }

    // `ready[i]` is cannon i's readiness, left to right; each Cannon component reports its own.
    SalvoPlan Plan(SalvoMode mode, const CannonConfig& c, const std::vector<bool>& ready) const {
        const int count = static_cast<int>(ready.size());
        SalvoPlan plan;
        plan.cooldown = cooldown_;
        plan.next = count > 0 && next_ < count ? next_ : 0;
        if (count == 0 || cooldown_ > 0.0) return plan;
        if (mode == SalvoMode::All) {
            for (int i = 0; i < count; ++i) if (ready[static_cast<std::size_t>(i)]) plan.fire.push_back(i);
            if (!plan.fire.empty()) plan.cooldown = std::max(0.0, c.allInterval);
        } else {
            for (int k = 0; k < count; ++k) {
                const int pick = (plan.next + k) % count;
                if (!ready[static_cast<std::size_t>(pick)]) continue;
                plan.fire.push_back(pick);
                plan.next = (pick + 1) % count;
                plan.cooldown = std::max(0.0, c.altInterval);
                break;
            }
        }
        return plan;
    }
    // Applies a planned event that fired.
    void Commit(const SalvoPlan& plan) {
        if (plan.fire.empty()) return;
        cooldown_ = plan.cooldown;
        next_ = plan.next;
    }
    // Plan and commit at once (no transaction to check).
    std::vector<int> Trigger(SalvoMode mode, const CannonConfig& c, const std::vector<bool>& ready) {
        const auto plan = Plan(mode, c, ready);
        Commit(plan);
        return plan.fire;
    }

private:
    double cooldown_ = 0.0;
    int next_ = 0;
};

} // namespace weapons_lab
