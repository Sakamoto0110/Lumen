#pragma once
#include "../Cannons.hpp"
#include "../Drivetrain.hpp"

namespace pixie { class ComponentTypes; }

// Settings [SUBCOMPONENT]: the cannon's own geometry and its firing and cooling tuning.
struct CannonSettings {
    double length = 1.6;             // m
    double thickness = 0.10;         // m, visible half-width (legacy saved key: thickness)
    double density = 7800.0;         // kg/m³, material mass coefficient
    double reloadTime = 0.6;         // s before this cannon can fire again
    double recoilDistance = 0.35;    // m per shot
    double recoilRecovery = 0.9;     // m/s
    double recoilLoad = weapons_lab::kDefaultRecoilLoad;      // J of shared mechanical load per shot
    double recoilEnergy = weapons_lab::kDefaultRecoilEnergy;  // J of absorber electrical work per shot
    weapons_lab::ThermalMaterial thermalMaterial;
    double baseHeatCapacity = weapons_lab::kDefaultBaseHeatCapacity; // J/K
    double bodyHeatCapacity = weapons_lab::kDefaultBodyHeatCapacity; // J/K
    double baseCoolingRate = 0.30;   // 1/s at rated rear branch flow
    double bodyCoolingRate = 0.02;   // 1/s, passive (body region)
    double coolingPower = 250.0;     // W the base/rear active cooling draws at full effect
    double coolantFlow = 14.0;       // rear branch rating, fluid units/s
    double suspensionPower = 300.0;  // W the body's magnetic suspension draws (and dissipates)
};

// One cannon: an authored child of the Turntable. It owns its settings and its game state (reload,
// recoil, regional temperatures, thermal lockout, shot count: RuntimeState, shown read-only). The
// cannons are laid out by their number (see TurntableProperties' layout) and drawn by their own
// Shape, sized from these settings. The TurretController decides when to step and fire them, so
// every cannon advances in the same order as the shared salvo cadence.
struct Cannon {
    CannonSettings settings;
    weapons_lab::CannonState runtimeState;

    static void Describe(pixie::ComponentTypes& types);

    // This cannon's geometry at its mount: `forward` ahead of the axis, `side` to the right, metres.
    weapons_lab::CannonGeometry Geometry(double forward, double side) const;
    // The shared cannon constants (thermal limits, energies, salvo cadence) with this cannon's
    // own tuning applied.
    weapons_lab::CannonConfig Config(const weapons_lab::CannonConfig& shared) const;
    void Reset(const weapons_lab::CannonConfig& shared) { runtimeState.Reset(Config(shared)); }

};
