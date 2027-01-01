#pragma once

#include "Power.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace titan::electrical {

// Values are for the game's compressed time and power scale. The generator,
// storage ports, trunk, ship distributors and cabin relays are distinct stages.
enum class Circuit : std::size_t { Air, Pumps, Lift, Lights, Garden, Bridge, Count };
inline constexpr std::size_t count = static_cast<std::size_t>(Circuit::Count);
constexpr std::size_t Id(Circuit c) { return static_cast<std::size_t>(c); }
constexpr bool Alternating(Circuit c) { return c == Circuit::Air || c == Circuit::Pumps || c == Circuit::Lift; }

enum class Route { Auto, A, B, Isolated };
enum class BankMode { Auto, Keep, Isolated };
enum class Reactor { Online, Standby, Starting, Stalled, Empty };
enum class Command { None, Standby, Start, TestAC, TestDC };
enum class Rail : std::size_t { AC, DC };
constexpr std::size_t Id(Rail r) { return static_cast<std::size_t>(r); }
constexpr Rail OnRail(Circuit c) { return Alternating(c) ? Rail::AC : Rail::DC; }

struct Policy {
    std::array<BankMode, 2> bank{};
    Route dc = Route::Auto;
    Route ac = Route::Auto;
    std::array<bool, count> open{};  // open local relay = no supply
    int drive = 55;                 // percent of the five-drive group
    int injection = 0;              // extra fuel per second, percent
    Command request = Command::None; // momentary, consumed once by the owner
};

struct Demand {
    // Relative to the nominal wattage of each service, before conversion.
    std::array<double, count> use{1., 0., .08, 1., 1., 1.};
};

struct Bank {
    double capacity = 0.; // stored J
    double energy = 0.;
    double watts = 0.;    // positive to trunk, negative from trunk
    double Fraction() const { return capacity > 0. ? energy / capacity : 0.; }
};

struct Branch {
    double wanted = 0.;    // W at the service terminals, including start and test loads
    double startup = 0.;
    double test = 0.;
    double delivered = 0.;
    double input = 0.;     // DC link W, including conversion
    double fraction = 1.;  // also indicates availability at idle
    bool isolated = false;
    bool limited = false;
};

// Transient model for the fictional crew service boards. Only the measured
// watts enter the energy accounts. The normalized voltage is an indication.
struct Quality {
    double rated = 0.;
    double watts = 0.;
    double voltage = 1.;
    double excursion = 0.;  // signed departure from the settled voltage
    double jump = 0.;       // change in delivered W at this board
    bool live = false;
    Circuit origin = Circuit::Count;
};

struct Feeder {
    bool connected = true;
    double watts = 0.;
    double rated = 0.;
    double temperature = 25.;
    Breaker breaker = Breaker::On;
};

struct Meters {
    bool installed = false;
    double seconds = 0.;   // time since commissioning, independent of any view
    double testCooldown = 0.;
    std::array<Quality, 2> rails{};
    Reactor reactor = Reactor::Online;
    double reference = 0.;
    double capacity = 0.;       // available generation before dispatch
    double generationLimit = 0.; // W after fuel, wear and link limits, before governor lag
    double output = 0.;         // reactor W
    double requested = 0.;      // DC W requested after local distribution limits
    double delivered = 0.;      // DC W sent to drives and distributors
    double distribution = 0.;   // DC W sent to distributors
    double linkLimit = 0.;
    double fuel = 1.;           // remaining tank fraction
    double fuelRate = 0.;       // fraction per second
    double temperature = .22;   // normalized reactor heat
    double wear = 0.;
    double restartSeconds = 0.;
    double driveRequest = 0.;
    double driveWatts = 0.;
    double driveHeat = .23;
    double thrust = 0.;         // useful output relative to nominal
    double conversionLoss = 0.;
    double storageLoss = 0.;
    bool linkLive = false;  // idle does not mean disconnected
    bool tie = false;
    bool shed = false;
    bool curtailed = false;
    std::array<Bank, 2> banks{};
    std::array<Feeder, 2> feeders{};
    std::array<Branch, count> circuits{};
    bool PanelBlackout() const { return installed && (!linkLive || temperature >= .90); }
    double LampGain() const { return PanelBlackout() ? 0. : temperature >= .70 ? .55 : 1.; }
    double Service(Circuit c) const { return circuits[Id(c)].fraction; }
    bool DisplaysOn() const { return !PanelBlackout() && Service(Circuit::Bridge) >= .55; }
    bool TestReady(Rail r) const {
        const auto tap = r == Rail::AC ? Circuit::Air : Circuit::Bridge;
        return installed && seconds > 0. && testCooldown <= 0. && !shed && rails[Id(r)].live &&
               Service(tap) >= .99 && !circuits[Id(tap)].isolated;
    }
    double StorageWatts() const { return banks[0].watts + banks[1].watts; }
    double Reserve() const { return (banks[0].Fraction() + banks[1].Fraction()) * .5; }
};

struct Initial {
    double fuel = 1.;
    std::array<double, 2> charge{.85, .85};
    double heat = .22;
};

// Headless, owned once per ship. No entity, rendering or UI dependencies.
class Engineering final : public PowerSource {
public:
    static constexpr double inverterEfficiency = .94;
    static constexpr double chargeEfficiency = .96;
    static constexpr double dischargeEfficiency = .95;
    static constexpr double restartTime = 8.;
    static constexpr double coolToStart = .55;
    static constexpr double ratedEndurance = 7200.;
    static constexpr double testSeconds = .8;
    static constexpr double testInterval = 4.;
    static double Boost(double extra);
    void Install(PowerSetup& grid, double hotelWatts, Initial initial = {});
    void SetInputs(const Policy& policy, const Demand& demand);
    void Step(PowerNetwork& grid, std::span<const double> shipWatts, double seconds);
    const Meters& Read() const { return m_; }
    bool Installed() const { return m_.installed; }

private:
    PowerBands Dispatch(const PowerBands& watts, double seconds) override;
    bool LinkLive() const override { return m_.linkLive; }
    void Regulate(double seconds);
    void RouteServices(PowerNetwork& grid, double seconds);
    void MeasureBoards(const std::array<Branch, count>& before, double seconds);
    void ReadBack(const PowerNetwork& grid);

    Meters m_;
    Policy policy_;
    Demand demand_;
    std::vector<double> requests_;
    std::size_t first_ = 0;
    double governor_ = 0.;
    double tankSeconds_ = ratedEndurance;
    std::array<double, count> running_{}, starting_{};
    double testRemaining_ = 0.;
    Circuit testTap_ = Circuit::Count;
};

} // namespace titan::electrical
