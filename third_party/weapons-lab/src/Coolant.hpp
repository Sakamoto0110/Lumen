#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <vector>

namespace weapons_lab {

struct CoolantConfig {
    double inventory = 60.0;           // fluid units at Play start
    double specificCapacity = 450.0;   // J/(fluid unit K)
    double maxFlow = 24.0;             // fluid units/s
    double pumpPower = 350.0;          // W at maximum circulation
    double rejectionConductance = 2200.0; // W/K to ambient at maximum circulation
    double absorberFlow = 12.0, tableFlow = 8.0, anchorFlow = 10.0; // branch ratings, fluid units/s
};

struct CoolantBranch {
    double* temperature = nullptr;
    double capacity = 1.0;        // J/K
    double conductance = 0.0;     // W/K at rated branch flow
    double maxFlow = 0.0;         // fluid units/s
    double equipmentPower = 0.0;  // W at rated branch flow
    double hot = 120.0;           // °C: normalizing temperature for automatic priority
    bool active = false;
};

struct CoolantPlan {
    std::vector<double> flow;
    double totalFlow = 0.0;
    double pumpDemand = 0.0;
    double equipmentDemand = 0.0;
    double Demand() const { return pumpDemand + equipmentDemand; }
};

struct CoolantCircuit {
    double inventory = 0.0;
    double temperature = 25.0;  // mixed return from the radiator, also the next inlet
    double totalFlow = 0.0;
    double pumpDraw = 0.0;
    double equipmentDraw = 0.0;
    double heatPickedUp = 0.0;   // J this step
    double heatRejected = 0.0;   // J this step
    std::vector<double> branchFlow;

    void Reset(const CoolantConfig& config, double ambient) {
        *this = {};
        inventory = std::max(0.0, config.inventory);
        temperature = ambient;
    }

    // `force` (COOLING FORCE, 0..1) is the share of the pump's flow limit the loop may use; the pump's
    // power and the radiator's rejection follow the flow that results.
    CoolantPlan Plan(const CoolantConfig& config, std::span<const CoolantBranch> branches,
                     double ambient, int preferredBranch = -1, double force = 1.0) const {
        CoolantPlan plan;
        plan.flow.resize(branches.size());
        const double limit = std::max(0.0, config.maxFlow) * std::clamp(force, 0.0, 1.0);
        double remaining = limit;
        if (inventory <= 0.0 || config.specificCapacity <= 0.0 || remaining <= 0.0) return plan;
        std::vector<double> score(branches.size());
        const bool manual = preferredBranch >= 0 && static_cast<std::size_t>(preferredBranch) < branches.size();
        for (std::size_t i = 0; i < branches.size(); ++i) {
            const auto& branch = branches[i];
            if (!branch.temperature || branch.maxFlow <= 0.0 || branch.conductance <= 0.0) continue;
            if (manual && i == static_cast<std::size_t>(preferredBranch)) {
                plan.flow[i] = std::min(branch.maxFlow, remaining);
                remaining -= plan.flow[i];
                continue;
            }
            const double headroom = *branch.temperature - temperature;
            if (headroom <= 0.0) continue;
            score[i] = std::min(2.0, headroom / std::max(1.0, branch.hot - ambient));
            if (branch.active) score[i] *= 1.25;
        }
        // Weighted sharing with redistribution of each branch's excess. Each
        // extra pass saturates at least one branch or spends the remaining flow.
        while (remaining > 1e-9) {
            double weight = 0.0;
            for (double value : score) weight += value;
            if (weight <= 0.0) break;
            const double budget = remaining;
            for (std::size_t i = 0; i < branches.size(); ++i) {
                if (score[i] <= 0.0) continue;
                const double room = branches[i].maxFlow - plan.flow[i];
                const double added = std::min(room, budget * score[i] / weight);
                plan.flow[i] += added;
                remaining -= added;
                if (added >= room) score[i] = 0.0;
            }
        }
        // A hot loop can keep circulating through its radiator even when every
        // branch is colder than the inlet.
        const double branchTotal = std::max(0.0, limit - remaining);
        plan.totalFlow = temperature > ambient + 0.01 && branchTotal <= 1e-9 ? limit : branchTotal;
        plan.pumpDemand = std::max(0.0, config.pumpPower) * plan.totalFlow / config.maxFlow;
        for (std::size_t i = 0; i < branches.size(); ++i) {
            if (plan.flow[i] > 0.0)
                plan.equipmentDemand += std::max(0.0, branches[i].equipmentPower) * plan.flow[i] / branches[i].maxFlow;
        }
        return plan;
    }

    void Step(const CoolantConfig& config, std::span<const CoolantBranch> branches, const CoolantPlan& plan,
              double ambient, double supply, double dt) {
        const double share = std::clamp(supply, 0.0, 1.0);
        totalFlow = plan.totalFlow * share;
        pumpDraw = plan.pumpDemand * share;
        equipmentDraw = plan.equipmentDemand * share;
        heatPickedUp = heatRejected = 0.0;
        branchFlow = plan.flow;
        for (double& flow : branchFlow) flow *= share;

        const double fluidCapacity = inventory * config.specificCapacity;
        if (totalFlow <= 0.0 || fluidCapacity <= 0.0 || dt <= 0.0) return;
        // The parallel branches draw from one mixed inlet. Scale parcels to at
        // most one inventory per substep, including unusually large steps.
        const int steps = static_cast<int>(std::clamp(std::ceil(dt * totalFlow / inventory), 1.0, 256.0));
        const double period = dt / steps;
        const double parcelTime = std::min(period, inventory / totalFlow);
        const double radiator = std::max(0.0, config.rejectionConductance) * totalFlow / config.maxFlow;
        for (int step = 0; step < steps; ++step) {
            double pickedUp = 0.0;
            for (std::size_t i = 0; i < branches.size(); ++i) {
                const auto& branch = branches[i];
                const double flow = branchFlow[i];
                if (flow <= 0.0 || *branch.temperature <= temperature) continue;
                const double parcelCapacity = flow * parcelTime * config.specificCapacity;
                const double capacity = std::max(1.0, branch.capacity);
                const double combined = 1.0 / (1.0 / parcelCapacity + 1.0 / capacity);
                const double conductance = branch.conductance * flow / branch.maxFlow;
                const double transfer = combined * (*branch.temperature - temperature) *
                    -std::expm1(-conductance * period / combined);
                *branch.temperature -= transfer / capacity;
                pickedUp += transfer;
            }
            temperature += pickedUp / fluidCapacity;
            const double rejected = fluidCapacity * std::max(0.0, temperature - ambient) *
                -std::expm1(-radiator * period / fluidCapacity);
            temperature -= rejected / fluidCapacity;
            heatPickedUp += pickedUp;
            heatRejected += rejected;
        }
    }
};

} // namespace weapons_lab
