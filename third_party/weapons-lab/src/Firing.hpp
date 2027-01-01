#pragma once

// One firing event as a transaction: the salvo selector proposes which cannons fire, then the
// event is checked whole against the energy reserve and the projectile cap before anything happens.
// Plain game code, so model tests can exercise it without a World.
//
// Prototype defaults:
// - All checks the combined cost of every participating ready cannon; if the whole group is
//   unaffordable, the event waits (it does not fire a subset).
// - Alt checks the next participating ready cannon.
// - Projectile slots are reserved for the whole event before it is committed.
// - A rejected event changes nothing: no energy, projectile, recoil, shot heat, cooldown or salvo
//   advancement.

#include "Cannons.hpp"
#include "Energy.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace weapons_lab {

enum class FireOutcome { Nothing, Fired, WaitingEnergy, WaitingSlots };

inline const char* FireOutcomeName(FireOutcome o) {
    switch (o) {
    case FireOutcome::Nothing: return "";
    case FireOutcome::Fired: return "FIRED";
    case FireOutcome::WaitingEnergy: return "WAITING FOR ENERGY";
    case FireOutcome::WaitingSlots: return "PROJECTILE CAP";
    }
    return "";
}

struct FireDecision {
    FireOutcome outcome = FireOutcome::Nothing;
    SalvoPlan plan;
    double cost = 0.0;  // J the whole event needs
    int slots = 0;      // projectiles the whole event creates
};

// Decides one event without changing anything. `shotCost` is propulsion per shot (J).
// Recoil costs are indexed in the same cannon order as readiness.
// `activeProjectiles` counts those alive plus those already reserved this step.
inline FireDecision DecideFiring(const SalvoSelector& salvo, SalvoMode mode, const CannonConfig& config,
                                 const std::vector<bool>& ready, double shotCost, const EnergyReserve& reserve,
                                 int activeProjectiles, int maxProjectiles, std::span<const double> recoilCosts) {
    FireDecision d;
    d.plan = salvo.Plan(mode, config, ready);
    if (d.plan.fire.empty()) return d;
    d.slots = static_cast<int>(d.plan.fire.size());
    d.cost = static_cast<double>(d.slots) * std::max(0.0, shotCost);
    for (const int index : d.plan.fire) d.cost += std::max(0.0, recoilCosts[static_cast<std::size_t>(index)]);
    if (activeProjectiles + d.slots > std::max(0, maxProjectiles)) d.outcome = FireOutcome::WaitingSlots;
    else if (!reserve.CanSpend(d.cost)) d.outcome = FireOutcome::WaitingEnergy;
    else d.outcome = FireOutcome::Fired;
    return d;
}

// Commits a decided event that may fire: pays its energy and advances the cadence. The caller then
// fires each planned cannon (recoil, shot heat, reload, projectile). Returns false, changing
// nothing, for an event that must wait.
inline bool CommitFiring(const FireDecision& d, SalvoSelector& salvo, EnergyReserve& reserve) {
    if (d.outcome != FireOutcome::Fired) return false;
    if (!reserve.Spend(d.cost)) return false;
    salvo.Commit(d.plan);
    return true;
}

} // namespace weapons_lab
