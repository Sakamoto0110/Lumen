#pragma once

// A downstream network of distributors, ties and loads. A ship can put a finite
// source on the upstream DC link. Standalone fixtures may drive the network directly.
//
// Nothing here assumes two distributors. Another one is another entry in PowerSetup.
//
// - A distributor heats with the square of its load and trips at a fixed temperature. Up to its rating it
//   never gets there. It can be reset once; tripping again puts it out until it is repaired.
// - A tie on Auto closes when only one of its sides has power, and never onto a short. On Closed it stays
//   closed whatever happens, so a short takes down everything it joins.
// - A load with two feeds draws half from each. When one dies it moves to the other, one load at a time.
// - A load with a local reserve falls back on it, and the reserve recharges at a limited rate.
// - Nothing is ever cut to protect a distributor. That is the operator's choice.

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace titan {

// In the order they run short when a distributor cannot carry them all: the first one goes first.
enum class LoadGroup : std::size_t {
    Injection, HullServices, ReserveCharging, IdleStations, RadarSearch, Cooling, ActiveStation, Essential
};
inline constexpr std::size_t kLoadGroupCount = 8;

struct DistributorSetup {
    std::string name;
    double ratedWatts;
};

struct TieSetup {
    std::size_t first;
    std::size_t second;
};

struct LoadSetup {
    LoadGroup group;
    std::vector<std::size_t> feeds; // distributors, by index
    double reserveJoules = 0.0;
    double rechargeWatts = 0.0;
};

struct PowerSetup {
    std::vector<DistributorSetup> distributors;
    std::vector<TieSetup> ties;
    std::vector<LoadSetup> loads;
};

enum class Breaker { On, Off, Tripped, Locked }; // Locked: tripped again after its reset, out until repaired
enum class TieMode { Open, Auto, Closed };

struct Distributor {
    std::string name;
    double ratedWatts = 0.0;
    Breaker breaker = Breaker::On;
    bool shorted = false;
    bool energised = true;   // its own supply, or another's through a tie
    double loadWatts = 0.0;  // what it carries itself
    double celsius = 25.0;
    int trips = 0;

    double LoadFraction() const { return ratedWatts > 0.0 ? loadWatts / ratedWatts : 0.0; }
    bool Delivering() const { return breaker == Breaker::On && !shorted; }
};

struct Tie {
    std::size_t first = 0;
    std::size_t second = 0;
    TieMode mode = TieMode::Auto;
    bool closed = false;
    double waiting = 0.0; // s since Auto wanted to close
};

struct Load {
    LoadGroup group = LoadGroup::Essential;
    std::vector<std::size_t> feeds;
    double demandWatts = 0.0;
    double suppliedWatts = 0.0;   // what the load got, reserve included
    double reserveJoules = 0.0;   // capacity
    double storedJoules = 0.0;
    double rechargeWatts = 0.0;
    bool moved = false;           // lost a feed, and draws everything from what is left
    double reserveWatts = 0.0;    // of what the load got, the part that came out of its reserve
    double chargeWatts = 0.0;     // what goes into the reserve, on top of what the load got
    std::vector<double> feedWatts; // what comes through each feed, the charge included

    double Fraction() const { return demandWatts > 0.0 ? suppliedWatts / demandWatts : 1.0; }
    double Charge() const { return reserveJoules > 0.0 ? storedJoules / reserveJoules : 0.0; }
};

struct PowerEvent {
    enum class Kind { DistributorTripped, DistributorOn, TieClosed, TieOpened, ReserveEmpty };
    Kind kind;
    std::size_t subject; // distributor, tie or load
};

// A source sees only requests the distributors can physically carry. It returns
// fractions per priority, so separate downstream buses cannot double-spend power.
using PowerBands = std::array<double, kLoadGroupCount>;

class PowerSource {
public:
    virtual ~PowerSource() = default;
    virtual PowerBands Dispatch(const PowerBands& watts, double seconds) = 0;
    virtual bool LinkLive() const = 0;
};

class PowerNetwork {
public:
    static constexpr double kAmbientCelsius = 25.0;
    static constexpr double kRatedCelsius = 90.0;     // where a distributor settles at its rating
    static constexpr double kTripCelsius = 100.0;
    static constexpr double kThermalSeconds = 110.0;  // from half the combat load to all of it, a trip in 60 s
    static constexpr double kCeiling = 1.5;           // the most a distributor delivers, times its rating
    static constexpr double kTieSeconds = 0.5;
    static constexpr double kMoveSeconds = 1.0;       // between two loads moving to their other feed

    void Reset(const PowerSetup& setup);

    // The operator's.
    bool Switch(std::size_t distributor, bool on);
    bool ResetBreaker(std::size_t distributor);
    bool SetTie(std::size_t tie, TieMode mode);
    bool Cut(LoadGroup group, bool cut); // the essential loads cannot be cut

    // Faults, and their repair.
    bool Fail(std::size_t distributor);
    bool Short(std::size_t distributor);
    bool Repair(std::size_t distributor);

    // Takes all of `joules` from a load's reserve, or nothing.
    bool Spend(std::size_t load, double joules);

    void SetGroup(std::size_t load, LoadGroup group) { loads_.at(load).group = group; }
    // What a load's reserve can hold and how fast it may charge. What no longer fits is lost.
    void SetReserve(std::size_t load, double joules, double rechargeWatts);
    // One step: what each load asks for, in watts, in the order of the setup.
    void Step(std::span<const double> demandWatts, double seconds, PowerSource* source = nullptr);
    void SelectFeeds(std::size_t load, std::span<const std::size_t> feeds);

    std::span<const Distributor> Distributors() const { return distributors_; }
    std::span<const Tie> Ties() const { return ties_; }
    const Load& LoadAt(std::size_t index) const { return loads_.at(index); }
    std::size_t LoadCount() const { return loads_.size(); }
    bool IsCut(LoadGroup group) const { return cut_[static_cast<std::size_t>(group)]; }
    // What happened since the last call, the operator's switching included.
    std::vector<PowerEvent> TakeEvents() { return std::exchange(events_, {}); }

private:
    // The bus each distributor belongs to, as the lowest index joined to it. `without` leaves one tie out.
    std::vector<std::size_t> Buses(std::size_t without) const;
    std::vector<bool> Energised(const std::vector<std::size_t>& buses) const;
    void StepTies(double seconds);
    void StepFeeds(double seconds);
    void TurnOn(std::size_t distributor);
    void Trip(std::size_t distributor);

    std::vector<Distributor> distributors_;
    std::vector<Tie> ties_;
    std::vector<Load> loads_;
    std::vector<PowerEvent> events_;
    bool cut_[kLoadGroupCount]{};
    double moving_ = 0.0;
};

} // namespace titan
