#include "GunBattery.hpp"

#include <cmath>

namespace titan {

namespace {

constexpr double kAmbient = 25.0;
constexpr double kAbsorberShare = 0.15; // of a shot's heat, as in the 2D version
constexpr double kRecoilLoad = weapons_lab::kDefaultRecoilLoad;
constexpr double kFeedMargin = 1.2;     // both feeders together, over the nominal pace
constexpr double kShakeSeconds = 1.5;
constexpr double kSlowestLoader = 0.1; // of nominal, with nothing left for the ammunition
constexpr double kBrakeHeat = 0.5;     // of the absorber's share of a nominal shot's heat, what its brake makes

} // namespace

const char* FireLimitName(FireLimit limit) {
    switch (limit) {
        case FireLimit::None: return "READY";
        case FireLimit::Safe: return "SAFE";
        case FireLimit::CadenceZero: return "CADENCE ZERO";
        case FireLimit::Cadence: return "CADENCE";
        case FireLimit::Cycle: return "BARREL CYCLE";
        case FireLimit::CyclePower: return "CYCLE POWER";
        case FireLimit::HeatLock: return "HEAT LOCK";
        case FireLimit::Absorber: return "ABSORBER HEAT";
        case FireLimit::Worn: return "BARREL WORN";
        case FireLimit::Stalled: return "BARREL STALLED";
        case FireLimit::NoRounds: return "NO ROUNDS";
        case FireLimit::Energy: return "SHOT ENERGY";
        case FireLimit::NotExtended: return "NOT EXTENDED";
        case FireLimit::Charging: return "CAPACITORS CHARGING";
    }
    return "";
}

double GunBattery::Stretch() {
    static const double stretch = kBarrelCycleSeconds / weapons_lab::CannonConfig{}.NominalCycleTime();
    return stretch;
}

GunBattery::GunBattery(const GunSetup& setup)
    : setup_(setup), barrels_(static_cast<std::size_t>(std::max(1, setup.barrels))),
      buffer_(setup.bufferRounds), magazine_(setup.magazineRounds) {
    // The cadence alone spaces the salvos. The barrels' own cycle is what cannot be hurried past its limits.
    config_.allInterval = config_.altInterval = 0.0;
    for (auto& barrel : barrels_) barrel.state.Reset(config_);
}

void GunBattery::SetDial(weapons_lab::SpeedDial& dial, std::optional<double> factor) {
    dial.automatic = !factor;
    if (factor) dial.custom = std::clamp(*factor, weapons_lab::kMinCycleSpeed, weapons_lab::kMaxCycleSpeed);
}

void GunBattery::Service() {
    for (auto& barrel : barrels_) {
        barrel.state.Reset(config_);
        barrel.stalled = false;
        barrel.round = true;
    }
    absorber_ = turntable_ = anchor_ = kAmbient;
}

void GunBattery::SetBarrels(int count) {
    const auto before = barrels_.size();
    setup_.barrels = std::max(1, count);
    barrels_.resize(static_cast<std::size_t>(setup_.barrels));
    for (auto index = before; index < barrels_.size(); ++index) barrels_[index].state.Reset(config_);
    cycles_.assign(barrels_.size(), {});
    salvo_ = {};
}

int GunBattery::TakingTurns() const {
    return controls_.salvo == weapons_lab::SalvoMode::All ? 1 : static_cast<int>(barrels_.size());
}

double GunBattery::Overheat(std::size_t index) const {
    const auto& state = barrels_.at(index).state;
    const auto past = [](double value, double lock, double stall) { return (value - lock) / (stall - lock); };
    return std::clamp(std::max(past(state.baseTemp, config_.baseLimits.critical, kStallBase),
                               past(state.bodyTemp, config_.bodyLimits.critical, kStallBody)), 0.0, 1.0);
}

double GunBattery::Spread(std::size_t index) const {
    // A hot barrel throws its own rounds wide, and shakes the others by half as much.
    double worst = 0.0;
    for (std::size_t other = 0; other < barrels_.size(); ++other) {
        const double overheat = Overheat(other);
        worst = std::max(worst, other == index ? overheat : 0.5 * overheat);
    }
    return 1.0 + 9.0 * worst * worst;
}

bool GunBattery::Ready(const Barrel& barrel) const {
    const auto& state = barrel.state;
    return barrel.round && !barrel.stalled && !state.Cycling() && !state.jammed && !state.worn &&
           !(controls_.heatLock && state.locked);
}

weapons_lab::CannonConfig GunBattery::CycleConfig() const {
    auto config = config_;
    config.reloadTime /= std::max(kSlowestLoader, ammunition_);
    return config;
}

double GunBattery::FastestPerMinute() const {
    return 60.0 * weapons_lab::kMaxCycleSpeed * CycleConfig().NominalBarrelRate() * static_cast<double>(barrels_.size()) / Stretch();
}

double GunBattery::FeedPerSecond() const {
    return ammunition_ * kFeedMargin * static_cast<double>(barrels_.size()) / kBarrelCycleSeconds * 0.5 * feeders_;
}

double GunBattery::PlanWatts(double seconds, double scale) {
    const double dt = seconds / Stretch();
    const auto config = CycleConfig();
    // A full cadence is what the loaders do at their fastest, three times nominal.
    const double perBarrel = controls_.cadence * weapons_lab::kMaxCycleSpeed * config.NominalBarrelRate();
    // Not through SetRequest: fast loaders go past the 2D version's dial.
    cadence_.requested = std::max(0.0, 60.0 * perBarrel * TakingTurns());

    // At the nominal pace the feeders run on the hull services. What makes them faster comes out of the mount.
    double feeding = 0.0;
    if (buffer_ < setup_.bufferRounds && magazine_ > 0) {
        feeding = FeedPerSecond() * kFeedJoules * std::max(0.0, ammunition_ * ammunition_ - 1.0) * scale;
        feeding_ += FeedPerSecond() * seconds;
        while (feeding_ >= 1.0 && buffer_ < setup_.bufferRounds && magazine_ > 0) {
            feeding_ -= 1.0;
            ++buffer_;
            --magazine_;
        }
    } else {
        feeding_ = 0.0;
    }

    double watts = 0.0;
    cycles_.assign(barrels_.size(), {});
    for (std::size_t index = 0; index < barrels_.size(); ++index) {
        auto& barrel = barrels_[index];
        if (!barrel.round && barrel.state.recoil <= 1e-6 && buffer_ > 0) {
            barrel.round = true;
            --buffer_;
        }
        auto& cycle = cycles_[index];
        cycle = barrel.state.PlanCycle(config, dt, cadence_.ReloadSpeed(config, TakingTurns()),
                                       cadence_.RecoverySpeed(config, TakingTurns()));
        if (!barrel.round && cycle.loadProgress > 0.0) {
            cycle.loadProgress = 0.0;
            if (cycle.returnProgress <= 0.0) cycle.power = 0.0;
        }
        // A load costs its nominal energy times its speed squared, whether the speed is the dial's or the bus's.
        const double pace = config_.reloadTime / config.reloadTime;
        const double loading = config.ActionEnergy(cycle.loadProgress, cycle.reloadSpeed) / dt;
        watts += cycle.power + loading * (pace * pace * pace - 1.0) + config_.suspensionPower;
    }
    return watts * scale / Stretch() + feeding;
}

void GunBattery::Advance(double seconds, double supplied) {
    const double dt = seconds / Stretch();
    supplied_ = std::clamp(supplied, 0.0, 1.0);
    for (std::size_t index = 0; index < barrels_.size(); ++index) barrels_[index].state.Step(config_, dt, supplied_, cycles_[index]);
    weapons_lab::RecoverStabilizer(yoke_, stabilizer_, dt * supplied_);
    const double limit = weapons_lab::RecoilTravelLimit(stabilizer_, yoke_);
    for (auto& barrel : barrels_) barrel.state.ConstrainRecoil(limit);
    salvo_.Step(dt);
    weapons_lab::AbsorberThermalStep(absorber_, turntable_, anchor_, stabilizer_.heatCapacity, stabilizer_.cooling,
                                     stabilizer_.conductance, stabilizer_.turntableShare, turntableConfig_, anchorConfig_,
                                     0.0, kAmbient, dt);
    shake_ *= std::exp(-seconds / kShakeSeconds);
}

void GunBattery::AddCoolantBranches(std::vector<weapons_lab::CoolantBranch>& branches) {
    const weapons_lab::CoolantConfig rated;
    branches.push_back({&absorber_, stabilizer_.heatCapacity, 240.0, rated.absorberFlow, 0.0, stabilizer_.hot, false});
    branches.push_back({&turntable_, turntableConfig_.heatCapacity, 160.0, rated.tableFlow, 0.0, turntableConfig_.hot, false});
    branches.push_back({&anchor_, anchorConfig_.heatCapacity, 260.0, rated.anchorFlow, 0.0, anchorConfig_.hot, false});
    for (auto& barrel : barrels_) {
        branches.push_back({&barrel.state.baseTemp, config_.baseHeatCapacity, config_.baseCooling * config_.baseHeatCapacity, 14.0,
                            config_.coolingPower, config_.baseLimits.hot, barrel.state.Cycling()});
    }
}

weapons_lab::CannonConfig GunBattery::ShotConfig() const {
    auto config = config_;
    const weapons_lab::ShotEnergyModel ammunition;
    const double speed = ammunition.referenceSpeed * controls_.projectileSpeed;
    config.shotEnergy = ammunition.Cost(speed, ammunition.referenceRadius);
    config.shotHeat = config_.shotHeat * controls_.projectileSpeed;
    return config;
}

FireLimit GunBattery::Judge() const {
    if (!controls_.armed) return FireLimit::Safe;
    if (cadence_.absorberLocked) return FireLimit::Absorber;
    if (std::ranges::any_of(barrels_, [this](const Barrel& barrel) { return Ready(barrel); })) {
        if (controls_.cadence <= 0.0) return FireLimit::CadenceZero;
        if (!cadence_.RequestReady()) return FireLimit::Cadence;
        return refused_ ? FireLimit::Energy : FireLimit::None;
    }
    // None is ready: what the one that would be ready first is waiting for.
    const auto any = [this](auto&& test) { return std::ranges::any_of(barrels_, test); };
    const auto sound = [this](const Barrel& b) {
        return !b.stalled && !b.state.worn && !b.state.jammed && !(controls_.heatLock && b.state.locked);
    };
    if (any([&](const Barrel& b) { return sound(b) && b.round; })) return supplied_ < 1.0 - 1e-9 ? FireLimit::CyclePower : FireLimit::Cycle;
    // Still sliding back, or about to take a round from the turntable.
    if (any([&](const Barrel& b) { return sound(b) && (b.state.recoil > 1e-6 || buffer_ > 0); })) return FireLimit::Cycle;
    if (any(sound)) return FireLimit::NoRounds;
    if (any([this](const Barrel& b) { return !b.stalled && controls_.heatLock && b.state.locked; })) return FireLimit::HeatLock;
    if (any([](const Barrel& b) { return !b.stalled && b.state.worn; })) return FireLimit::Worn;
    return FireLimit::Stalled;
}

std::vector<Shot> GunBattery::Fire(bool trigger, double seconds, double scale, const std::function<bool(double)>& spend) {
    using namespace weapons_lab;
    const double dt = seconds / Stretch();
    clock_ += seconds;
    while (!recent_.empty() && recent_.front() <= clock_ - kRateSeconds) recent_.pop_front();
    for (auto& barrel : barrels_) barrel.state.UpdateLock(config_);
    cadence_.Step(dt, absorber_, stabilizer_.hot, stabilizer_.critical);

    std::vector<Shot> shots;
    if (trigger && controls_.armed && !cadence_.absorberLocked && controls_.cadence > 0.0 && cadence_.RequestReady()) {
        std::vector<bool> ready;
        for (const auto& barrel : barrels_) ready.push_back(Ready(barrel));
        const auto plan = salvo_.Plan(controls_.salvo, config_, ready);
        auto config = ShotConfig();
        config.reloadTime = CycleConfig().reloadTime;
        // In nominal recoils: what one barrel's shot leaves to stop, and how much of it the brake takes.
        const auto count = static_cast<double>(plan.fire.size());
        const double recoil = controls_.projectileSpeed * controls_.projectileSpeed;
        double braked = std::min(recoil, kBrakeShare * brake_);
        const double propulsion = count * config.shotEnergy * scale;
        const double brake = count * config.recoilEnergy * braked / kBrakeShare * scale;
        refused_ = false;
        if (!plan.fire.empty() && !spend(propulsion + brake)) {
            braked = 0.0;
            refused_ = !spend(propulsion);
        }
        if (!plan.fire.empty() && !refused_) {
            salvo_.Commit(plan);
            electric_ = braked / recoil;
            const double friction = (recoil - braked) / (1.0 - kBrakeShare);
            const double wear = kBoreWear + (1.0 - kBoreWear) * friction;
            const double brakeHeat = config_.shotHeat * kAbsorberShare * kBrakeHeat * (braked / kBrakeShare - 1.0);
            const double load = count * kRecoilLoad * recoil;
            const double wanted = AbsorbRecoil(yoke_, stabilizer_, load);
            const ShotHeatShares shares{config.baseHeatShare, config.bodyHeatShare, kAbsorberShare};
            const double budget = config.shotHeat * shares.absorber * static_cast<double>(plan.fire.size());
            const auto damped = shares.WithDamping(budget > 0.0 ? yoke_.lastDampingWork * stabilizer_.dampingHeatFraction / budget : 0.0);
            const auto contact = damped.AtRecoilLine(stabilizer_.lineHeatRedirect);
            for (const int index : plan.fire) {
                auto& barrel = barrels_[static_cast<std::size_t>(index)];
                const double overheat = Overheat(static_cast<std::size_t>(index));
                shots.push_back({index, controls_.projectileSpeed * WearSpeedFactor(config_, barrel.state.wear),
                                 Spread(static_cast<std::size_t>(index))});
                const bool line = ReachesRecoilLine(stabilizer_, barrel.state.RecoilAfterShot(config), wanted);
                const auto& heat = line ? contact : damped;
                auto fired = config;
                fired.baseHeatShare = heat.base;
                fired.bodyHeatShare = heat.body;
                fired.wearPerShot *= (1.0 + 2.0 * overheat) * wear;
                barrel.state.Fire(fired, line);
                barrel.round = false;
                absorber_ += std::max(0.0, config.shotHeat * heat.absorber + brakeHeat) / stabilizer_.heatCapacity;
                shake_ = std::max(shake_, overheat);
                if (barrel.state.baseTemp >= kStallBase || barrel.state.bodyTemp >= kStallBody) barrel.stalled = true;
                ++fired_;
                recent_.push_back(clock_);
            }
            const double limit = RecoilTravelLimit(stabilizer_, yoke_);
            for (auto& barrel : barrels_) barrel.state.ConstrainRecoil(limit);
            cadence_.UpdateAbsorberProtection(absorber_, stabilizer_.hot, stabilizer_.critical);
            cadence_.RecordEvent();
        }
    }
    limit_ = Judge();
    return shots;
}

} // namespace titan
