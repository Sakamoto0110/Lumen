#pragma once

// The firing cadence: FIRE RATE (the master request, firing events per minute) and the governor
// that sets the barrels' actuator speeds from it.
//
// Governor: each barrel must finish its cycle (return, then reload) before its next shot. At the
// requested rate one barrel fires every 60 / rate seconds (Alt: times the barrel count, as the
// barrels take turns). The governor runs both actuators at f = nominal cycle / that interval,
// clamped to [kMinCycleSpeed, kMaxCycleSpeed]: slower than nominal at low rates (cheaper, as the
// energy per action is nominal x f^k), faster at high ones. RELOAD and RECOVERY follow it while they
// are AUTO; a CUSTOM value set by the operator replaces it for that actuator alone, until the operator
// returns it to AUTO. Nothing feeds back into the request.
//
// Sustain lamps: steady-state estimates of whether the turret can keep up the requested rate:
// ENERGY (power for shots, cycling and the continuous consumers against the recharge input), HEAT
// (a barrel's region heating faster than it can shed heat at its hot limit), WEAR (each barrel's
// shot rate above its sustainable rate) and COOLING (the coolant loop unable to reject the heat).

#include "Cannons.hpp"

#include <algorithm>
#include <cmath>
#include <deque>

namespace weapons_lab {

enum class CadenceLimit {
    Idle, RequestedRate, SalvoInterval, Recovery, RecoverySupply, BarrelThermal,
    AbsorberThermal, BarrelJam, ShotEnergy, ProjectileSlots, BarrelWorn
};

inline const char* CadenceLimitName(CadenceLimit limit) {
    switch (limit) {
    case CadenceLimit::Idle: return "Idle";
    case CadenceLimit::RequestedRate: return "Requested cadence";
    case CadenceLimit::SalvoInterval: return "Salvo interval";
    case CadenceLimit::Recovery: return "Barrel reload or return";
    case CadenceLimit::RecoverySupply: return "Recovery power";
    case CadenceLimit::BarrelThermal: return "Barrel thermal lock";
    case CadenceLimit::AbsorberThermal: return "Shared absorber thermal protection";
    case CadenceLimit::BarrelJam: return "Barrel jam";
    case CadenceLimit::ShotEnergy: return "Shot energy";
    case CadenceLimit::ProjectileSlots: return "Projectile slots";
    case CadenceLimit::BarrelWorn: return "Barrel worn";
    }
    return "";
}

// Whether a limit explains a gap between the request and the achieved rate (Idle and the request's
// own spacing do not).
inline bool LimitsRate(CadenceLimit limit) { return limit != CadenceLimit::Idle && limit != CadenceLimit::RequestedRate; }

// The LIMIT line on the firing panel. The controller's limit changes every step (between two salvos
// it reads the request's own spacing), so the line holds the last limit that held the rate back for
// the same 5 s the achieved rate is measured over, and clears when firing stops. The barrels' own
// lock state is shown apart from it (the panel turns it red).
struct LimitLatch {
    CadenceLimit shown = CadenceLimit::Idle;
    double age = 1e9; // s since `shown` last held

    void Reset() { *this = {}; }
    void Step(CadenceLimit current, bool firing, double dt, double hold = 5.0) {
        if (!firing) { Reset(); return; }
        if (LimitsRate(current)) { shown = current; age = 0.0; return; }
        age += dt;
        if (age > hold) shown = CadenceLimit::Idle;
    }
};

// How much of the achieved rate's window has been firing: under 1 the achieved rate still
// under-reads, because the window holds time before the trigger was pressed.
inline double CadenceWindowFill(double firingFor, double window = 5.0) {
    return window > 0.0 ? std::clamp(firingFor / window, 0.0, 1.0) : 1.0;
}

// One actuator's speed dial: AUTO follows the governor; CUSTOM holds the operator's factor.
struct SpeedDial {
    bool automatic = true;
    double custom = 1.0;  // x nominal, used while not automatic
    double Value(double governed) const {
        return std::clamp(automatic ? governed : custom, kMinCycleSpeed, kMaxCycleSpeed);
    }
    void Adjust(double governed, double steps, double stepSize = 0.05) {
        const double from = automatic ? governed : custom;
        custom = std::clamp(std::round((from + steps * stepSize) / stepSize) * stepSize, kMinCycleSpeed, kMaxCycleSpeed);
        automatic = false;
    }
};

// The governor's speed factor for a request: nominal cycle / the interval one barrel has.
inline double GovernedSpeed(double eventsPerMinute, double nominalCycle, int barrelsTakingTurns) {
    if (eventsPerMinute <= 0.0 || nominalCycle <= 0.0) return 1.0; // finish cycles already in progress
    const double interval = 60.0 / eventsPerMinute * std::max(1, barrelsTakingTurns);
    return std::clamp(nominalCycle / interval, kMinCycleSpeed, kMaxCycleSpeed);
}

struct CadenceController {
    static constexpr double kDefaultRequest = 150.0;
    static constexpr double kMaxRequest = 600.0;
    static constexpr double kSampleSeconds = 5.0;

    double requested = kDefaultRequest; // firing events per minute (FIRE RATE)
    SpeedDial reload, recovery;        // RELOAD and RECOVERY
    double achieved = 0.0;            // committed events per minute in trailing sample
    CadenceLimit limit = CadenceLimit::Idle;
    bool absorberLocked = false;

    void SetRequest(double eventsPerMinute) {
        requested = std::isfinite(eventsPerMinute) ? std::clamp(eventsPerMinute, 0.0, kMaxRequest) : kDefaultRequest;
    }

    void Step(double dt, double absorberTemperature, double hot, double critical) {
        time_ += dt;
        while (!events_.empty() && events_.front() <= time_ - kSampleSeconds) events_.pop_front();
        achieved = 60.0 * static_cast<double>(events_.size()) / kSampleSeconds;
        UpdateAbsorberProtection(absorberTemperature, hot, critical);
    }

    void UpdateAbsorberProtection(double temperature, double hot, double critical) {
        if (temperature >= critical) absorberLocked = true;
        else if (temperature < std::min(hot, critical)) absorberLocked = false;
    }

    // The governor's factor for one barrel's cycle, and the factors each actuator uses.
    double Governed(const CannonConfig& cannon, int barrelsTakingTurns) const {
        return GovernedSpeed(requested, cannon.NominalCycleTime(), barrelsTakingTurns);
    }
    double ReloadSpeed(const CannonConfig& cannon, int barrelsTakingTurns) const { return reload.Value(Governed(cannon, barrelsTakingTurns)); }
    double RecoverySpeed(const CannonConfig& cannon, int barrelsTakingTurns) const { return recovery.Value(Governed(cannon, barrelsTakingTurns)); }

    // The cooldown after an event: the nominal salvo interval, shortened as the actuators run faster.
    static double SalvoInterval(double nominal, double speed) { return std::max(0.0, nominal) / std::max(1.0, speed); }

    bool RequestReady() const {
        return requested > 0.0 && time_ - lastEvent_ + 1e-9 >= 60.0 / requested;
    }

    void RecordEvent() {
        lastEvent_ = time_;
        events_.push_back(time_);
        achieved = 60.0 * static_cast<double>(events_.size()) / kSampleSeconds;
    }

private:
    double time_ = 0.0;
    double lastEvent_ = -1e9;
    std::deque<double> events_;
};

// ---- Sustain lamps ----
struct SustainInputs {
    double eventsPerMinute = 0.0;
    int barrels = 0;
    bool all = true;                 // All: every barrel fires each event; Alt: one barrel per event
    double shotEnergy = 0.0;         // J per projectile
    double cycleEnergy = 0.0;        // J per barrel cycle at the speeds in use
    double continuousPower = 0.0;    // W: radar, suspension, cooling, motor
    double rechargePower = 0.0;      // W into the reserve
    double baseHeatPerShot = 0.0;    // J into one barrel's base region per shot
    double bodyHeatPerShot = 0.0;    // J into one barrel's body per shot
    double absorberHeatPerShot = 0.0; // J into the shared absorber per shot
    CannonConfig cannon;             // a representative barrel
    double branchFlowShare = 1.0;    // the share of its rated coolant flow one barrel's branch can get
    double rejectionConductance = 0.0; // W/K the radiator rejects at the cooling force in use
};

struct SustainLamps {
    bool energy = false, heat = false, wear = false, cooling = false;
    double barrelRate = 0.0;         // shots per second per barrel at the request
    // The numbers behind each lamp, for the caution line: what is needed against what is available.
    double powerNeeded = 0.0, powerInput = 0.0;      // W
    double sustainableRate = 0.0;                    // shots per second per barrel
    double heatIn = 0.0, heatShed = 0.0;             // W, the worse of a barrel's base and body
    double loopLoad = 0.0, loopCapacity = 0.0;       // W
    bool Any() const { return energy || heat || wear || cooling; }
};

inline SustainLamps EvaluateSustain(const SustainInputs& in) {
    SustainLamps out;
    if (in.eventsPerMinute <= 0.0 || in.barrels <= 0) return out;
    const auto& c = in.cannon;
    const double events = in.eventsPerMinute / 60.0;
    const double shotsPerSecond = events * (in.all ? in.barrels : 1);
    out.barrelRate = shotsPerSecond / in.barrels;
    // ENERGY: what firing at the request and the continuous consumers need, against the input.
    const double firing = shotsPerSecond * (in.shotEnergy + std::max(0.0, c.recoilEnergy) + in.cycleEnergy);
    out.powerNeeded = firing + in.continuousPower;
    out.powerInput = in.rechargePower;
    out.energy = out.powerNeeded > out.powerInput + 1e-9;
    // WEAR: above the rate its wear can sustain.
    out.sustainableRate = c.SustainableBarrelRate();
    out.wear = out.barrelRate > out.sustainableRate + 1e-9;
    // HEAT: a region taking heat faster than it can shed it at its hot limit.
    const double baseSpan = std::max(0.0, c.baseLimits.hot - c.ambient), bodySpan = std::max(0.0, c.bodyLimits.hot - c.ambient);
    const double baseShed = (std::max(0.0, c.basePassiveCooling) + std::max(0.0, c.baseCooling) * std::clamp(in.branchFlowShare, 0.0, 1.0)) *
                            std::max(1.0, c.baseHeatCapacity) * baseSpan;
    const double bodyShed = std::max(0.0, c.bodyCooling) * std::max(1.0, c.bodyHeatCapacity) * bodySpan;
    const double baseIn = out.barrelRate * in.baseHeatPerShot;
    const double bodyIn = out.barrelRate * in.bodyHeatPerShot + std::max(0.0, c.suspensionPower);
    out.heat = baseIn > baseShed + 1e-9 || bodyIn > bodyShed + 1e-9;
    const bool baseWorse = baseIn - baseShed >= bodyIn - bodyShed;
    out.heatIn = baseWorse ? baseIn : bodyIn;
    out.heatShed = baseWorse ? baseShed : bodyShed;
    // COOLING: the heat the loop must carry (barrel rears beyond their passive share, the shared
    // absorber) against what the radiator rejects with the loop half-way between ambient and the
    // rears' hot limit (it must stay cooler than the parts it cools).
    const double passive = std::max(0.0, c.basePassiveCooling) * std::max(1.0, c.baseHeatCapacity) * baseSpan;
    const double toLoop = in.barrels * std::max(0.0, baseIn - passive) + shotsPerSecond * in.absorberHeatPerShot;
    out.loopLoad = toLoop;
    out.loopCapacity = std::max(0.0, in.rejectionConductance) * 0.5 * baseSpan;
    out.cooling = out.loopLoad > out.loopCapacity + 1e-9;
    return out;
}

} // namespace weapons_lab
