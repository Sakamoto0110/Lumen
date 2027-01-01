#pragma once

// The ship's simulation. Plain C++: no engine, model or drawing types, so it runs in a test on its own.
// Every console reads the same state and sends the same commands; none of them owns a rule.
//
// Each step runs in one fixed order: commands, ship, power, sensors, traffic, locks, mounts, cooling, guns, rounds,
// events. Damage goes after the rounds, when it arrives.

#include "BigGun.hpp"
#include "Bus.hpp"
#include "CoolingPlant.hpp"
#include "FireDirector.hpp"
#include "GunBattery.hpp"
#include "Hydraulics.hpp"
#include "Power.hpp"
#include "Engineering.hpp"
#include "RadarSimulation.hpp"
#include "Traffic.hpp"
#include "TraverseDrive.hpp"
#include "TurretAxis.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <variant>
#include <vector>

namespace titan {

enum class Station : std::size_t { MainStarboard, MainPort, FrontStarboard, FrontPort, RearGun, TopGun };
inline constexpr std::size_t kMountCount = 4;
inline constexpr std::size_t kBigGunCount = 2;
inline constexpr std::size_t kStationCount = kMountCount + kBigGunCount;

// One switch, as on the console. It stays where it is put, so a new target is tracked or stared at as soon as it is
// picked. Standby and stare send nothing out: the ship is silent, and its scope goes dark.
enum class RadarMode { Standby, Search, Track, Stare };

struct MountSetup {
    AxisSetup traverse;
    AxisSetup elevation;
    GearboxPart gearbox;
    GunSetup guns;
};

struct ShipSetup {
    std::array<MountSetup, kMountCount> mounts;
    double pitchAcceleration; // rad/s²
    PowerSetup power;         // its loads in the order of ShipLoad
    std::array<double, 4> fixedLoadWatts{}; // radar, cooling, hull services, essential
    std::optional<TrafficSetup> traffic;    // none: only the first contacts
    bool electricalPlant = false;           // the playable Titan commissions the finite DC link
};

// The mounts come first, in the order of Station. What their injection adds is a load of its own, after the rest,
// and the capacitor banks of the rear gun and the top gun are the last two.
enum class ShipLoad : std::size_t {
    Radar = kMountCount, CoolingA, CoolingB, HullServices, Essential, Injection, Capacitors = Injection + kMountCount
};
inline constexpr std::size_t kShipLoadCount = static_cast<std::size_t>(ShipLoad::Capacitors) + kBigGunCount;

// Two distributors sized for the mounts they feed. In a fight, one mount at full effort draws most of the
// load, and the rest of the ship the remainder. One distributor alone is rated for 70% of it.
void AddTwoDistributors(ShipSetup& setup);

// What the operator holds: read again on every step.
struct AimOrder {
    int traverse = 0;  // -1, 0 or +1
    int elevation = 0;
};

struct ShipOrders {
    std::array<AimOrder, kStationCount> aim{};
    std::array<bool, kStationCount> fire{};      // the trigger
    std::array<Counterweight, kStationCount> counter{}; // the left stick
    Station active = Station::MainStarboard; // the station in use: its motors run short last
    double pitchRadians = 0.0;
};

// What the operator does once. Commands act at the start of the next step, in the order they arrived.
struct SelectContactAt { double x, y, tolerance; }; // on the radar's unit disc
struct SelectNextContact {};
struct ClearContact {};
struct InterrogateContact {};
struct OrderGunExtension { Station station; bool extended; };
struct ToggleGunInstallation { Station station; };
// The drive that turns a mount. The big guns have none of these.
struct SetMotorPower { Station station; double fraction; };
struct SetRequestedRpm { Station station; double rpm; };
struct SetBalanced { Station station; bool balanced; };
struct SetInjection { Station station; double fraction; };
struct SetOverload { Station station; bool unlocked; };
struct SetShiftPolicy { Station station; weapons_lab::ShiftPolicy policy; };
struct EnableGear { Station station; std::size_t gear; bool enabled; };
struct CoupleGearbox { Station station; bool connected; };
struct RepairGearbox { Station station; };
// The guns of a mount. The big guns have none of these yet.
struct ArmGuns { Station station; bool armed; };
struct SetSalvoMode { Station station; weapons_lab::SalvoMode mode; };
struct SetCadence { Station station; double fraction; };
struct SetProjectileSpeed { Station station; double factor; };
struct SetReloadSpeed { Station station; std::optional<double> factor; }; // nothing: automatic
struct SetReturnSpeed { Station station; std::optional<double> factor; };
struct SetHeatLock { Station station; bool engaged; };
struct SetCoolantForce { double fraction; };
struct SetCoolantFirst { Station station; int part; }; // -1 the hottest, 0 absorber, 1 turntable, 2 anchor, 3 on: barrels
struct JoinCoolantLoops { bool joined; };
// The sensors on the target, and the locks of a mount. The big guns take no lock: they are aimed by hand.
struct SetLock { Station station; LockMode mode; };
struct SetRadarMode { RadarMode mode; };
struct SetRadarArc { RadarSimulation::Arc arc; };
struct SetRadarSweep { double seconds; };
// Who the target is.
struct PointTargetCamera { bool on; };
struct HailTarget { weapons_lab::HailMessage message; };
struct DecideIdentity { weapons_lab::Decision decision; }; // when the camera and the transponder disagree
struct SwitchDistributor { std::size_t distributor; bool on; };
struct ResetDistributor { std::size_t distributor; };
struct SetTieMode { std::size_t tie; TieMode mode; };
struct CutLoads { LoadGroup group; bool cut; };
// More energy for the guns, for every part at once, or for one of them. Nothing: that part follows the rest again.
struct ReleaseBus { double factor; };
struct TuneBus { BusPart part; std::optional<double> factor; };
// Faults and repairs, for tests and developer keys.
struct FailDistributor { std::size_t distributor; };
struct ShortDistributor { std::size_t distributor; };
struct RepairDistributor { std::size_t distributor; };
struct WearGear { Station station; std::size_t gear; double health; };
struct SetFeeders { Station station; int working; };
struct SetClusters { Station station; int working; }; // of a mount's capacitor clusters
struct SetCoolantPump { std::size_t loop; bool works; };
struct SetHydraulicPump { std::size_t pump; bool works; };
struct ServiceGuns { Station station; };
struct InstallGuns { Station station; MountSetup setup; }; // how many a mount carries, and what it weighs with them
using ShipCommand = std::variant<SelectContactAt, SelectNextContact, ClearContact, InterrogateContact,
                                 OrderGunExtension, ToggleGunInstallation, SetMotorPower, SetRequestedRpm, SetBalanced,
                                 SetInjection, SetOverload, SetShiftPolicy, EnableGear, CoupleGearbox, RepairGearbox,
                                 SwitchDistributor, ResetDistributor, SetTieMode, CutLoads,
                                 FailDistributor, ShortDistributor, RepairDistributor, WearGear,
                                 ArmGuns, SetSalvoMode, SetCadence, SetProjectileSpeed, SetReloadSpeed, SetReturnSpeed,
                                 SetHeatLock, SetCoolantForce, SetCoolantFirst, JoinCoolantLoops,
                                 SetFeeders, SetCoolantPump, ServiceGuns,
                                 SetLock, SetRadarMode, SetRadarArc, SetRadarSweep, SetHydraulicPump,
                                 PointTargetCamera, HailTarget, DecideIdentity, ReleaseBus, TuneBus, SetClusters, InstallGuns>;

// What happened during the last step.
struct ShipEvent {
    enum class Kind {
        ContactDetected, ContactLost, ContactIdentified, // subject: contact id
        GunInstalled, GunRemoved, GunExtended, GunStowed, GunOrderRefused, // subject: station
        // Subject: station. LetGo is the gearbox disconnecting by itself.
        GearDegraded, GearJammed, GearboxLetGo, GearboxRepaired, BrakeDropped, BrakeReleased, DriveOrderRefused,
        TargetAlerted, RoundHit, RoundMissed, // subject: contact
        TransponderRead, ContactSeen, IdentityConflict, HailAnswered, HailUnanswered, OurTransponderRead, // subject: contact
        SensorOrderRefused, // subject: contact, or 0 with none selected
        LockLost, LockRefused, // subject: station
        SalvoFired, BarrelLocked, BarrelWorn, BarrelStalled, ChamberUnstable, ChamberStable, BufferEmpty, GunsOrderRefused,
        PumpLost, PumpBack, // subject: coolant loop
        DistributorTripped, DistributorOn, DistributorOrderRefused, // subject: distributor
        TieClosed, TieOpened, // subject: tie
        LoadsCut, LoadsRestored, // subject: load group
        ReserveEmpty, // subject: load
    };
    Kind kind;
    std::size_t subject;
    double time;
    bool operator==(const ShipEvent&) const = default;
};

struct Mount {
    TraverseDrive traverse;
    TurretAxis elevation;
    GunBattery guns;
    LockMode lock = LockMode::Off;
};

// How a weapon stands against the solution, for its gauges and its mark on the screen.
struct WeaponAim {
    AimSolution solution;
    double errorDegrees;
    double bearingDegrees; // of the solution, from the bow
    bool inArc;            // whether the weapon can point there at all
};

struct FiredShot {
    std::size_t station;
    Shot shot;
};

// A contact close enough for a camera to show.
struct Sighting {
    std::size_t contact;
    Vector3 direction; // from the ship, in the hull's axes at rest
    double rangeKm;
};

class ShipSimulation {
public:
    // A mount's guns fire from clusters of capacitor banks. Millions of cells, so only the clusters are simulated.
    static constexpr int kClusters = 12;

    void Reset(const ShipSetup& setup, std::span<const ContactTrack> contacts);
    // A big gun exists only once its geometry is known.
    void ConfigureGun(Station station, const BigGunSetup& setup);
    // A weapon can be locked, and its rounds can hit, only once its place on the hull is known.
    void ConfigureWeapon(Station station, const WeaponGeometry& geometry) { weapons_.at(static_cast<std::size_t>(station)) = geometry; }

    void Submit(const ShipCommand& command) { pending_.push_back(command); }
    void Step(const ShipOrders& orders, double seconds);

    double Time() const { return time_; }
    double PitchRadians() const { return pitch_; }
    const Mount& MountAt(std::size_t index) const { return mounts_.at(index); }
    const BigGun& GunAt(Station station) const { return guns_.at(GunIndex(station)); }
    const RadarSimulation& Radar() const { return radar_; }
    const PowerNetwork& Power() const { return power_; }
    const electrical::Meters& EngineeringMeters() const { return plant_.Read(); }
    void ElectricalInputs(const electrical::Policy& controls, const electrical::Demand& demand) {
        plant_.SetInputs(controls, demand);
    }
    const BusControl& Bus() const { return bus_; }
    int Clusters(Station station) const { return clusters_.at(static_cast<std::size_t>(station)); } // that still work
    const CoolingPlant& Cooling() const { return cooling_; }
    // The part of a mount that its loop serves first, as SetCoolantFirst takes it. -1 also when it is another mount's.
    int CoolantFirst(Station station) const;
    const Hydraulics<kStationCount>& Pressure() const { return hydraulics_; }
    // Of a big gun's capacitor bank, from 0 to 1.
    double Charge(Station station) const {
        return power_.LoadCount() == 0 ? 1.0 : power_.LoadAt(static_cast<std::size_t>(ShipLoad::Capacitors) + GunIndex(station)).Charge();
    }
    // Why a station is not firing at this moment.
    FireLimit LimitOf(Station station) const;
    std::span<const FiredShot> Shots() const { return shots_; } // of the last step
    const FireDirector& Director() const { return director_; }
    const Traffic& Contacts() const { return traffic_; }
    std::vector<Sighting> InSight() const;
    RadarMode CurrentRadarMode() const { return radarMode_; }
    bool RadarOn() const { return radarMode_ == RadarMode::Search || radarMode_ == RadarMode::Track; }
    const std::optional<WeaponGeometry>& WeaponAt(Station station) const { return weapons_.at(static_cast<std::size_t>(station)); }
    std::optional<Vector3> BarrelDirection(Station station) const;
    std::optional<WeaponAim> AimOf(Station station) const;
    const Load& LoadOf(ShipLoad load) const { return power_.LoadAt(static_cast<std::size_t>(load)); }
    std::span<const ShipEvent> Events() const { return events_; }

private:
    struct KnownContact {
        std::size_t id;
        bool identified;
    };

    int CoolantPartsBefore(std::size_t mount) const; // in its loop, those of the mount that comes first
    static std::size_t GunIndex(Station station) { return static_cast<std::size_t>(station) - kMountCount; }
    void Apply(const ShipCommand& command);
    void StepShip(double pitchTarget, double seconds);
    void StepPower(const ShipOrders& orders, double seconds);
    void StepSensors(double seconds);
    void StepTraffic(double seconds);
    void StepLocks();
    TurnOrder TurnFor(const ShipOrders& orders, std::size_t mount) const;
    std::optional<double> RaiseFor(const ShipOrders& orders, std::size_t mount) const;
    Vector3 PivotKm(std::size_t station) const;
    double SpeedOf(std::size_t station) const;
    void PlanGuns(double seconds);
    void StepMounts(const ShipOrders& orders, double seconds);
    void FireGuns(const ShipOrders& orders, double seconds);
    // Turns the 2D version's joules into this mount's.
    double GunScale(std::size_t mount) const;
    void StepGuns(const ShipOrders& orders, double seconds);
    void ReportContacts();
    void Report(ShipEvent::Kind kind, std::size_t subject) { events_.push_back({kind, subject, time_}); }

    std::vector<Mount> mounts_;
    std::array<BigGun, kBigGunCount> guns_;
    RadarSimulation radar_;
    PowerNetwork power_;
    electrical::Engineering plant_;
    std::array<double, 4> fixedDemand_{}; // W, in the order of ShipLoad
    std::vector<ShipCommand> pending_;
    std::vector<ShipEvent> events_;
    std::vector<KnownContact> known_;
    std::array<double, kMountCount> gunWatts_{}; // what each mount's guns ask for this step
    BusControl bus_;
    std::array<int, kMountCount> clusters_{};
    std::array<double, kMountCount> bankJoules_{}, bankWatts_{}; // with every cluster, on nominal power
    CoolingPlant cooling_;
    Hydraulics<kStationCount> hydraulics_;
    std::array<int, 2> coolantFirst_{-1, -1};
    std::vector<FiredShot> shots_;
    FireDirector director_;
    Traffic traffic_;
    std::array<std::optional<WeaponGeometry>, kStationCount> weapons_;
    std::array<std::optional<WeaponGeometry::Angles>, kMountCount> lockAngles_;
    RadarMode radarMode_ = RadarMode::Search;
    double pitchAcceleration_ = 0.0;
    double pitch_ = 0.0;
    double pitchRate_ = 0.0;
    double time_ = 0.0;
};

} // namespace titan
