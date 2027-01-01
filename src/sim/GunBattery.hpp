#pragma once

// The guns of one mount: the barrels' cycle, their wear and heat, the shared recoil absorber, and the rounds.
//
// Inside, everything runs on the 2D version's own models, numbers and units. Two things change on the way out:
// time is stretched, so that a barrel's nominal cycle takes 10 s, and energy is scaled to the mount's reserve.
// That keeps every proportion of the 2D version.
//
// The ship's rules on top of it:
// - The turntable holds a few rounds. A barrel reloads only from there, and the feeders refill it.
// - A barrel that reaches its critical temperature locks until it cools. The operator can take that lock off.
//   The barrel then keeps firing, less and less accurate, shaking and wearing faster, until it stalls. A stalled
//   barrel only comes back with maintenance, and nothing takes that second lock off.
// - The stall leaves room for one more shot below the temperature where the chamber would burst.
// - The recoil is stopped by an electric brake and by friction. Its work grows with the square of the projectile's
//   speed. The brake takes what the bus gives it, and heats the absorber. Friction takes the rest, and wears the barrel.
//   With nothing to run the brake on, a gun still fires, on friction alone.
// - More energy for the ammunition moves the feeders and the loaders faster, and costs far more than it gains. With
//   enough of it, what is left to wait for is the barrel coming back into position, and then the heat.

#include "Cadence.hpp"
#include "Coolant.hpp"
#include "Firing.hpp"
#include "Stabilizer.hpp"
#include "Thermal.hpp"

#include <algorithm>
#include <deque>
#include <functional>
#include <optional>
#include <vector>

namespace titan {

struct GunSetup {
    int barrels = 3;
    int bufferRounds = 6;
    int magazineRounds = 1800;
};

struct GunControls {
    bool armed = false;
    weapons_lab::SalvoMode salvo = weapons_lab::SalvoMode::All;
    double cadence = 1.0 / 3.0;     // of the fastest the loaders can go: a third is the nominal pace
    double projectileSpeed = 1.0;   // times nominal
    bool heatLock = true;
};

struct Barrel {
    weapons_lab::CannonState state;
    bool round = true;    // chambered, or being loaded
    bool stalled = false; // until maintenance
};

// Why the guns are not firing at this moment, whether or not the trigger is held.
enum class FireLimit {
    None, Safe, CadenceZero, Cadence, Cycle, CyclePower, HeatLock, Absorber, Worn, Stalled, NoRounds, Energy,
    NotExtended, Charging // the big guns'
};
const char* FireLimitName(FireLimit limit);

struct Shot {
    int barrel;
    double speed;  // times nominal, after wear
    double spread; // times a sound barrel's
};

class GunBattery {
public:
    static constexpr double kBarrelCycleSeconds = 10.0;
    static constexpr double kReferenceReserve = 3.0e6; // J: the 2D version's reserve
    static constexpr double kStallBase = 215.0, kBurstBase = 245.0; // °C at the breech
    static constexpr double kStallBody = 150.0, kBurstBody = 155.0; // °C along the barrel
    static constexpr double kRateSeconds = 30.0; // what the achieved rate is measured over
    static constexpr double kMinProjectileSpeed = 0.5, kMaxProjectileSpeed = 1.5;
    static constexpr double kBrakeShare = 0.5;   // of a nominal shot's recoil, what the brake stops on its nominal power
    static constexpr double kBoreWear = 0.3;     // of a nominal shot's wear, what is not friction from the recoil
    static constexpr double kFeedJoules = 2000.0; // the 2D version's: to bring one round, beyond the nominal pace

    explicit GunBattery(const GunSetup& setup);

    // The operator's.
    void Arm(bool armed) { controls_.armed = armed; }
    void SetSalvo(weapons_lab::SalvoMode mode) { controls_.salvo = mode; }
    void SetCadence(double fraction) { controls_.cadence = std::clamp(fraction, 0.0, 1.0); }
    void SetProjectileSpeed(double factor) { controls_.projectileSpeed = std::clamp(factor, kMinProjectileSpeed, kMaxProjectileSpeed); }
    void SetReloadSpeed(std::optional<double> factor) { SetDial(cadence_.reload, factor); }
    void SetReturnSpeed(std::optional<double> factor) { SetDial(cadence_.recovery, factor); }
    void SetHeatLock(bool engaged) { controls_.heatLock = engaged; }

    // Maintenance and faults.
    void Service();
    void SetBarrels(int count); // new ones come cold and loaded
    void SetFeeders(int working) { feeders_ = std::clamp(working, 0, 2); }

    // The bus, times nominal: what the feeders and loaders get, and what the recoil brake may take.
    void SetSupply(double ammunition, double brake) {
        ammunition_ = std::max(0.0, ammunition);
        brake_ = std::max(0.0, brake);
    }

    // One step, in this order. `scale` turns the 2D version's joules into the mount's.
    double PlanWatts(double seconds, double scale);           // what cycling and suspending the barrels asks for
    void Advance(double seconds, double supplied);            // `supplied`: the share of it that arrived
    void AddCoolantBranches(std::vector<weapons_lab::CoolantBranch>& branches);
    // Fires if the trigger is held and nothing is in the way. `spend` pays an amount whole, or refuses it. A salvo is
    // paid whole. Its brake is paid with it when there is enough, and otherwise not at all.
    std::vector<Shot> Fire(bool trigger, double seconds, double scale, const std::function<bool(double)>& spend);

    const GunControls& Controls() const { return controls_; }
    const weapons_lab::CadenceController& Cadence() const { return cadence_; }
    const std::vector<Barrel>& Barrels() const { return barrels_; }
    const weapons_lab::CannonConfig& Config() const { return config_; }
    weapons_lab::BarrelPhase Phase(std::size_t barrel) const { return barrels_.at(barrel).state.Phase(CycleConfig()); }
    FireLimit Limit() const { return limit_; }
    int Buffer() const { return buffer_; }
    int BufferCapacity() const { return setup_.bufferRounds; }
    int Magazine() const { return magazine_; }
    double AbsorberCelsius() const { return absorber_; }
    double TurntableCelsius() const { return turntable_; }
    double AnchorCelsius() const { return anchor_; }
    double RoundsPerMinute() const { return static_cast<double>(recent_.size()) * 60.0 / kRateSeconds; } // achieved
    double FastestPerMinute() const; // with the cadence at its most, and the loaders on what the bus gives them now
    // How far past its first threshold a barrel is: 0 at the lock, 1 at the stall.
    double Overheat(std::size_t barrel) const;
    double Spread(std::size_t barrel) const;
    // Of the last salvo's recoil, the part that the electric brake stopped. The rest was friction.
    double ElectricBraking() const { return electric_; }
    double Shake() const { return shake_; } // 0 at rest, about 1 as a barrel near its stall fires
    int Fired() const { return fired_; }

private:
    static void SetDial(weapons_lab::SpeedDial& dial, std::optional<double> factor);
    static double Stretch(); // seconds of the ship for one of the 2D version's
    bool Ready(const Barrel& barrel) const;
    int TakingTurns() const;
    weapons_lab::CannonConfig ShotConfig() const;
    weapons_lab::CannonConfig CycleConfig() const; // with the loaders as fast as the bus lets them be
    double FeedPerSecond() const;
    FireLimit Judge() const;

    GunSetup setup_;
    GunControls controls_;
    weapons_lab::CannonConfig config_;
    weapons_lab::StabilizerConfig stabilizer_;
    weapons_lab::StabilizerState yoke_;
    weapons_lab::TurntableThermalConfig turntableConfig_;
    weapons_lab::AnchorThermalConfig anchorConfig_;
    weapons_lab::CadenceController cadence_;
    weapons_lab::SalvoSelector salvo_;
    std::vector<Barrel> barrels_;
    std::vector<weapons_lab::CannonCycleStep> cycles_;
    double absorber_ = 25.0, turntable_ = 25.0, anchor_ = 25.0;
    double feeding_ = 0.0;
    double supplied_ = 1.0;
    double ammunition_ = 1.0, brake_ = 1.0;
    double electric_ = kBrakeShare;
    double shake_ = 0.0;
    int buffer_;
    int magazine_;
    int feeders_ = 2;
    int fired_ = 0;
    double clock_ = 0.0;
    std::deque<double> recent_; // when each of the last rounds left
    bool refused_ = false; // the last salvo could not be paid
    FireLimit limit_ = FireLimit::Safe;
};

} // namespace titan
