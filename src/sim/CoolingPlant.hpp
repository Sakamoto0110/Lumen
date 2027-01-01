#pragma once

// The two coolant loops that serve the guns, on the 2D version's circuit model.
//
// Apart, each loop cools its own mounts. Joined, whatever pumps still run serve everything, so losing one
// leaves half the flow for each part.
//
// The bus can give the pumps more than their nominal power. Flow grows with its cube root, as in any pump.

#include "Coolant.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <vector>

namespace titan {

struct CoolantLoop {
    weapons_lab::CoolantCircuit circuit;
    bool pumpWorks = true;
    double share = 0.0; // of the pump's nominal power, asked for this step: over 1 when the bus gives it more
    double Flow() const { return circuit.totalFlow / weapons_lab::CoolantConfig{}.maxFlow; } // of one pump's
};

class CoolingPlant {
public:
    static constexpr double kAmbient = 25.0;

    CoolingPlant() {
        for (auto& loop : loops_) loop.circuit.Reset(config_, kAmbient);
    }

    // Times the pumps' nominal power, from the next plan on.
    void SetBoost(double boost) { boost_ = std::max(0.0, boost); }
    void SetForce(double force) { force_ = std::clamp(force, 0.0, 1.0); }
    void Join(bool joined) { joined_ = joined; }
    void SetPump(std::size_t loop, bool works) { loops_.at(loop).pumpWorks = works; }

    // Which part each loop's coolant reaches first: an index into its branches, or -1 for the hottest.
    using Branches = std::vector<weapons_lab::CoolantBranch>;
    void Plan(std::array<Branches, 2> branches, std::array<int, 2> first) {
        branches_ = std::move(branches);
        const weapons_lab::CoolantConfig nominal;
        const double flow = std::cbrt(boost_);
        config_ = nominal;
        config_.maxFlow *= flow;
        config_.pumpPower *= boost_;
        config_.rejectionConductance *= flow;
        const auto full = [&nominal](const Branches& all) {
            double watts = nominal.pumpPower;
            for (const auto& branch : all) watts += branch.equipmentPower;
            return watts;
        };
        merged_ = joined_;
        if (merged_) {
            const auto offset = static_cast<int>(branches_[0].size());
            const int preferred = first[0] >= 0 ? first[0] : first[1] >= 0 ? offset + first[1] : -1;
            branches_[0].insert(branches_[0].end(), branches_[1].begin(), branches_[1].end());
            branches_[1].clear();
            const double mixed = 0.5 * (loops_[0].circuit.temperature + loops_[1].circuit.temperature);
            for (auto& loop : loops_) loop.circuit.temperature = mixed;
            const int pumps = Pumps();
            common_ = config_;
            common_.maxFlow *= pumps;
            common_.pumpPower *= pumps;
            common_.rejectionConductance *= pumps;
            shared_ = loops_[0].circuit;
            shared_.inventory = loops_[0].circuit.inventory + loops_[1].circuit.inventory;
            plans_[0] = pumps > 0 ? shared_.Plan(common_, branches_[0], kAmbient, preferred, force_) : Still(branches_[0]);
            for (auto& loop : loops_)
                loop.share = loop.pumpWorks && pumps > 0 ? plans_[0].Demand() / pumps / (full(branches_[0]) / 2.0) : 0.0;
        } else {
            for (std::size_t index = 0; index < loops_.size(); ++index) {
                auto& loop = loops_[index];
                plans_[index] = loop.pumpWorks ? loop.circuit.Plan(config_, branches_[index], kAmbient, first[index], force_)
                                               : Still(branches_[index]);
                loop.share = plans_[index].Demand() / full(branches_[index]);
            }
        }
        for (auto& loop : loops_) loop.share = std::clamp(loop.share, 0.0, std::max(1.0, boost_));
    }

    // `supplied`: the share of its power each pump received. `seconds` in the 2D version's time.
    void Step(double seconds, std::array<double, 2> supplied) {
        if (merged_) {
            double power = 0.0;
            for (std::size_t index = 0; index < loops_.size(); ++index) if (loops_[index].pumpWorks) power += supplied[index];
            const int pumps = Pumps();
            shared_.Step(common_, branches_[0], plans_[0], kAmbient, pumps > 0 ? power / pumps : 0.0, seconds);
            for (auto& loop : loops_) {
                loop.circuit.temperature = shared_.temperature;
                loop.circuit.totalFlow = loop.pumpWorks && pumps > 0 ? shared_.totalFlow / pumps : 0.0;
            }
        } else {
            for (std::size_t index = 0; index < loops_.size(); ++index)
                loops_[index].circuit.Step(config_, branches_[index], plans_[index], kAmbient, supplied[index], seconds);
        }
    }

    double Force() const { return force_; }
    bool Joined() const { return joined_; }
    const CoolantLoop& LoopAt(std::size_t index) const { return loops_.at(index); }

private:
    int Pumps() const { return static_cast<int>(std::ranges::count(loops_, true, &CoolantLoop::pumpWorks)); }
    static weapons_lab::CoolantPlan Still(const Branches& branches) {
        weapons_lab::CoolantPlan plan;
        plan.flow.resize(branches.size());
        return plan;
    }

    weapons_lab::CoolantConfig config_, common_;
    std::array<CoolantLoop, 2> loops_;
    std::array<Branches, 2> branches_;
    std::array<weapons_lab::CoolantPlan, 2> plans_;
    weapons_lab::CoolantCircuit shared_;
    double force_ = 1.0;
    double boost_ = 1.0;
    bool joined_ = false;
    bool merged_ = false;
};

} // namespace titan
