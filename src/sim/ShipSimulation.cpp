#include "ShipSimulation.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace titan {

namespace {

template<class... Handlers>
struct Overloaded : Handlers... { using Handlers::operator()...; };

// Shares of the full combat load. Provisional, like every number of the ship's power.
constexpr double kRadarShare = 0.10;
constexpr double kCoolingShare = 0.10;
constexpr double kHullServicesShare = 0.10;
constexpr double kEssentialShare = 0.05;
constexpr double kDistributorShare = 0.70;
constexpr double kIdleDraw = 0.03;           // of a motor's rating, as TurretAxis sets it
constexpr double kMountReserveSeconds = 20.0; // at full effort
constexpr double kMountRechargeShare = 0.10;  // of full effort
constexpr double kEssentialReserveSeconds = 120.0;
constexpr double kCapacitorShare = 4.0;     // a big gun's shot, in seconds of the full combat load
constexpr double kCapacitorSeconds = 300.0; // to charge the bank for it

} // namespace

void AddTwoDistributors(ShipSetup& setup) {
    std::array<double, kMountCount> rated{};
    for (std::size_t index = 0; index < kMountCount; ++index)
        rated[index] = setup.mounts[index].traverse.ratedPower + setup.mounts[index].elevation.ratedPower;
    double motors = *std::ranges::max_element(rated);
    for (const double watts : rated) motors += kIdleDraw * watts;
    const double combat = motors / (1.0 - kRadarShare - kCoolingShare - kHullServicesShare - kEssentialShare);

    setup.fixedLoadWatts = {kRadarShare * combat, kCoolingShare * combat, kHullServicesShare * combat, kEssentialShare * combat};
    setup.power = {};
    setup.power.distributors = {{"A", kDistributorShare * combat}, {"B", kDistributorShare * combat}};
    setup.power.ties = {{0, 1}};
    // Mounts and essential loads draw from both. The rest has one feed each, split between the two sides.
    for (std::size_t index = 0; index < kMountCount; ++index) {
        const double effort = (1.0 + kIdleDraw) * rated[index];
        setup.power.loads.push_back({LoadGroup::IdleStations, {0, 1}, kMountReserveSeconds * effort, kMountRechargeShare * effort});
    }
    setup.power.loads.push_back({LoadGroup::RadarSearch, {0}});
    setup.power.loads.push_back({LoadGroup::Cooling, {0}});
    setup.power.loads.push_back({LoadGroup::Cooling, {1}});
    setup.power.loads.push_back({LoadGroup::HullServices, {1}});
    const double essential = setup.fixedLoadWatts[3];
    setup.power.loads.push_back({LoadGroup::Essential, {0, 1}, kEssentialReserveSeconds * essential, 0.5 * essential});
    for (std::size_t index = 0; index < kMountCount; ++index) setup.power.loads.push_back({LoadGroup::Injection, {0, 1}});
    // Route A charges both banks.
    for (std::size_t index = 0; index < kBigGunCount; ++index)
        setup.power.loads.push_back({LoadGroup::ReserveCharging, {0}, kCapacitorShare * combat, kCapacitorShare * combat / kCapacitorSeconds});
}

void ShipSimulation::Reset(const ShipSetup& setup, std::span<const ContactTrack> contacts) {
    *this = {};
    mounts_.reserve(setup.mounts.size());
    for (const auto& mount : setup.mounts)
        mounts_.push_back({TraverseDrive(mount.traverse, mount.gearbox), TurretAxis(mount.elevation), GunBattery(mount.guns), LockMode::Off});
    pitchAcceleration_ = setup.pitchAcceleration;
    fixedDemand_ = setup.fixedLoadWatts;
    if (setup.electricalPlant) {
        PowerSetup grid = setup.power;
        plant_.Install(grid, fixedDemand_[2]);
        // The remaining fixed part is general hull housekeeping. Cabin
        // appliances now ask individually instead of billing the hotel twice.
        fixedDemand_[2] *= .35;
        power_.Reset(grid);
    } else power_.Reset(setup.power);
    clusters_.fill(kClusters);
    for (std::size_t index = 0; index < kMountCount && index < power_.LoadCount(); ++index) {
        bankJoules_[index] = power_.LoadAt(index).reserveJoules;
        bankWatts_[index] = power_.LoadAt(index).rechargeWatts;
    }
    radar_.Reset(contacts);
    director_.Reset(1);
    traffic_.Reset(radar_, setup.traffic, 2);
}

void ShipSimulation::ConfigureGun(Station station, const BigGunSetup& setup) {
    guns_.at(GunIndex(station)) = BigGun(setup);
}

void ShipSimulation::Step(const ShipOrders& orders, double seconds) {
    if (!std::isfinite(seconds) || seconds <= 0.0) return;
    events_.clear();
    time_ += seconds;
    for (const auto& command : pending_) Apply(command);
    pending_.clear();

    StepShip(orders.pitchRadians, seconds);
    PlanGuns(seconds);
    StepPower(orders, seconds);
    StepSensors(seconds);
    StepTraffic(seconds);
    StepLocks();
    StepMounts(orders, seconds);
    FireGuns(orders, seconds);
    director_.StepRounds(radar_, seconds);
    for (const auto contact : director_.TakeAlerts()) Report(ShipEvent::Kind::TargetAlerted, contact);
    for (const auto& impact : director_.Impacts()) {
        Report(impact.result == Impact::Result::Hit ? ShipEvent::Kind::RoundHit : ShipEvent::Kind::RoundMissed, impact.contact);
    }
    StepGuns(orders, seconds);
    ReportContacts();
}

void ShipSimulation::Apply(const ShipCommand& command) {
    const auto refuse = [this](Station station) {
        Report(ShipEvent::Kind::GunOrderRefused, static_cast<std::size_t>(station));
    };
    const auto unless = [this](bool accepted, std::size_t distributor) {
        if (!accepted) Report(ShipEvent::Kind::DistributorOrderRefused, distributor);
    };
    // Hands an order to the drive of a mount, and reports when there is none or it does not accept.
    const auto drive = [this](Station station, auto&& order) {
        const auto index = static_cast<std::size_t>(station);
        if (index >= mounts_.size() || !order(mounts_[index].traverse)) Report(ShipEvent::Kind::DriveOrderRefused, index);
    };
    const auto gunCount = mounts_.size();
    const auto guns = [this](Station station, auto&& order) {
        const auto index = static_cast<std::size_t>(station);
        if (index >= mounts_.size()) Report(ShipEvent::Kind::GunsOrderRefused, index);
        else order(mounts_[index].guns);
    };
    // The director keeps the target when its echo fades, so a solution outlives the radar.
    const auto follow = [this] {
        const auto* echo = radar_.Selected();
        director_.Aim(echo ? std::optional{echo->id} : std::nullopt);
    };
    const auto sensor = [this](bool accepted) {
        if (!accepted) Report(ShipEvent::Kind::SensorOrderRefused, director_.Target().value_or(0));
    };
    std::visit(Overloaded{
        [&](const SelectContactAt& pick) { radar_.SelectAt(pick.x, pick.y, pick.tolerance); follow(); },
        [&](SelectNextContact) { radar_.SelectNext(); follow(); },
        [&](ClearContact) { radar_.ClearSelection(); follow(); },
        [&](InterrogateContact) {
            radar_.Interrogate();
            if (radar_.Selected()) follow();
        },
        [this](const SetLock& order) {
            const auto index = static_cast<std::size_t>(order.station);
            // A solution can be locked until it expires. The target itself only needs to have been read once.
            const auto state = director_.State();
            const bool possible = order.mode == LockMode::Off ||
                (state != SolutionState::None && (order.mode == LockMode::Target || state != SolutionState::Expired));
            if (index >= mounts_.size() || !weapons_[index] || !possible) return Report(ShipEvent::Kind::LockRefused, index);
            mounts_[index].lock = order.mode;
        },
        [this](const PointTargetCamera& order) { traffic_.PointCamera(order.on); },
        [&](const HailTarget& order) {
            const auto target = director_.Target();
            sensor(target && traffic_.Hail(*target, order.message, radar_));
        },
        [&](const DecideIdentity& order) {
            const auto target = director_.Target();
            sensor(target && traffic_.Decide(*target, order.decision));
        },
        [this](const SetRadarMode& order) { radarMode_ = order.mode; },
        [this](const SetRadarArc& order) { radar_.SetArc(order.arc); },
        [this](const SetRadarSweep& order) { radar_.SetSweepSeconds(order.seconds); },
        [&](const OrderGunExtension& order) {
            if (!guns_.at(GunIndex(order.station)).OrderExtension(order.extended)) refuse(order.station);
        },
        [&](const ToggleGunInstallation& order) {
            auto& gun = guns_.at(GunIndex(order.station));
            if (!gun.ToggleInstallation()) return refuse(order.station);
            Report(gun.Installed() ? ShipEvent::Kind::GunInstalled : ShipEvent::Kind::GunRemoved,
                   static_cast<std::size_t>(order.station));
        },
        [&](const SetMotorPower& order) { drive(order.station, [&](TraverseDrive& d) { d.SetPower(order.fraction); return true; }); },
        [&](const SetRequestedRpm& order) { drive(order.station, [&](TraverseDrive& d) { d.SetRequestedRpm(order.rpm); return true; }); },
        [&](const SetBalanced& order) { drive(order.station, [&](TraverseDrive& d) { d.SetBalanced(order.balanced); return true; }); },
        [&](const SetInjection& order) { drive(order.station, [&](TraverseDrive& d) { d.SetInjection(order.fraction); return true; }); },
        [&](const SetOverload& order) { drive(order.station, [&](TraverseDrive& d) { return d.SetOverload(order.unlocked); }); },
        [&](const SetShiftPolicy& order) { drive(order.station, [&](TraverseDrive& d) { d.SetPolicy(order.policy); return true; }); },
        [&](const EnableGear& order) { drive(order.station, [&](TraverseDrive& d) { return d.EnableGear(order.gear, order.enabled); }); },
        [&](const CoupleGearbox& order) { drive(order.station, [&](TraverseDrive& d) { return d.Couple(order.connected); }); },
        [&](const RepairGearbox& order) { drive(order.station, [&](TraverseDrive& d) { return d.StartRepair(); }); },
        [&](const WearGear& order) { drive(order.station, [&](TraverseDrive& d) { d.WearGear(order.gear, order.health); return true; }); },
        [&](const ArmGuns& order) {
            const auto index = static_cast<std::size_t>(order.station);
            if (index < gunCount) return mounts_[index].guns.Arm(order.armed);
            auto& gun = guns_.at(index - gunCount);
            if (gun.Installed()) gun.Arm(order.armed);
            else Report(ShipEvent::Kind::GunsOrderRefused, index);
        },
        [this](const SetHydraulicPump& order) {
            if (order.pump < 2) hydraulics_.SetPump(order.pump, order.works);
        },
        [&](const SetSalvoMode& order) { guns(order.station, [&](GunBattery& g) { g.SetSalvo(order.mode); }); },
        [&](const SetCadence& order) { guns(order.station, [&](GunBattery& g) { g.SetCadence(order.fraction); }); },
        [&](const SetProjectileSpeed& order) { guns(order.station, [&](GunBattery& g) { g.SetProjectileSpeed(order.factor); }); },
        [&](const SetReloadSpeed& order) { guns(order.station, [&](GunBattery& g) { g.SetReloadSpeed(order.factor); }); },
        [&](const SetReturnSpeed& order) { guns(order.station, [&](GunBattery& g) { g.SetReturnSpeed(order.factor); }); },
        [&](const SetHeatLock& order) {
            guns(order.station, [&](GunBattery& g) {
                if (g.Controls().heatLock == order.engaged) return;
                g.SetHeatLock(order.engaged);
                Report(order.engaged ? ShipEvent::Kind::ChamberStable : ShipEvent::Kind::ChamberUnstable,
                       static_cast<std::size_t>(order.station));
            });
        },
        [this](const SetCoolantForce& order) { cooling_.SetForce(order.fraction); },
        [this](const SetCoolantFirst& order) {
            // Each loop cools a main turret and then a front gun, and has one part to serve first.
            const auto index = static_cast<std::size_t>(order.station);
            if (index >= mounts_.size()) return;
            const auto parts = 3 + static_cast<int>(mounts_[index].guns.Barrels().size());
            const int before = CoolantPartsBefore(index);
            coolantFirst_[index % 2] = order.part < 0 || order.part >= parts ? -1 : before + order.part;
        },
        [this](const JoinCoolantLoops& order) { cooling_.Join(order.joined); },
        [&](const SetFeeders& order) { guns(order.station, [&](GunBattery& g) { g.SetFeeders(order.working); }); },
        [&](const ServiceGuns& order) { guns(order.station, [&](GunBattery& g) { g.Service(); }); },
        [this](const InstallGuns& order) {
            const auto index = static_cast<std::size_t>(order.station);
            if (index >= mounts_.size()) return Report(ShipEvent::Kind::GunsOrderRefused, index);
            auto& mount = mounts_[index];
            const auto before = static_cast<int>(mount.guns.Barrels().size());
            mount.guns.SetBarrels(order.setup.guns.barrels);
            mount.traverse.Carry(order.setup.traverse);
            mount.elevation.Carry(order.setup.elevation);
            const auto now = static_cast<int>(mount.guns.Barrels().size());
            // The coolant's first part is counted over the whole loop: it stays on the same one, unless that barrel is gone.
            auto& first = coolantFirst_[index % 2];
            const int start = CoolantPartsBefore(index) + 3;
            if (first >= start + before) first += now - before;
            else if (first >= start + now) first = -1;
            if (now != before) Report(now > before ? ShipEvent::Kind::GunInstalled : ShipEvent::Kind::GunRemoved, index);
        },
        [this](const SetCoolantPump& order) {
            if (order.loop >= 2 || cooling_.LoopAt(order.loop).pumpWorks == order.works) return;
            cooling_.SetPump(order.loop, order.works);
            Report(order.works ? ShipEvent::Kind::PumpBack : ShipEvent::Kind::PumpLost, order.loop);
        },
        [&](const SwitchDistributor& order) { unless(power_.Switch(order.distributor, order.on), order.distributor); },
        [&](const ResetDistributor& order) { unless(power_.ResetBreaker(order.distributor), order.distributor); },
        [this](const SetTieMode& order) { power_.SetTie(order.tie, order.mode); },
        [this](const CutLoads& order) {
            if (power_.IsCut(order.group) == order.cut || !power_.Cut(order.group, order.cut)) return;
            Report(order.cut ? ShipEvent::Kind::LoadsCut : ShipEvent::Kind::LoadsRestored, static_cast<std::size_t>(order.group));
        },
        [this](const ReleaseBus& order) { bus_.Release(order.factor); },
        [this](const TuneBus& order) { bus_.Tune(order.part, order.factor); },
        [this](const SetClusters& order) {
            const auto index = static_cast<std::size_t>(order.station);
            if (index < mounts_.size()) clusters_[index] = std::clamp(order.working, 0, kClusters);
        },
        [this](const FailDistributor& fault) { power_.Fail(fault.distributor); },
        [this](const ShortDistributor& fault) { power_.Short(fault.distributor); },
        [this](const RepairDistributor& repair) { power_.Repair(repair.distributor); },
    }, command);
}

void ShipSimulation::StepShip(double pitchTarget, double seconds) {
    // The hull follows a rest-to-rest order using the mass study's pitch acceleration.
    const double error = pitchTarget - pitch_;
    const double targetRate = std::copysign(std::sqrt(2.0 * pitchAcceleration_ * std::abs(error)), error);
    const double delta = pitchAcceleration_ * seconds;
    const double nextRate = pitchRate_ + std::clamp(targetRate - pitchRate_, -delta, delta);
    const double next = pitch_ + 0.5 * (pitchRate_ + nextRate) * seconds;
    if ((pitchTarget - next) * error < 0.0) {
        pitch_ = pitchTarget;
        pitchRate_ = 0.0;
    } else {
        pitch_ = next;
        pitchRate_ = nextRate;
    }
}

int ShipSimulation::CoolantPartsBefore(std::size_t mount) const {
    return mount >= 2 ? 3 + static_cast<int>(mounts_[mount - 2].guns.Barrels().size()) : 0;
}

int ShipSimulation::CoolantFirst(Station station) const {
    const auto index = static_cast<std::size_t>(station);
    if (index >= mounts_.size() || coolantFirst_[index % 2] < 0) return -1;
    const int part = coolantFirst_[index % 2] - CoolantPartsBefore(index);
    return part >= 0 && part < 3 + static_cast<int>(mounts_[index].guns.Barrels().size()) ? part : -1;
}

double ShipSimulation::GunScale(std::size_t mount) const {
    return power_.LoadCount() == 0 ? 1.0 : bankJoules_[mount] / GunBattery::kReferenceReserve;
}

Vector3 ShipSimulation::PivotKm(std::size_t station) const {
    const auto turned = Turned(weapons_[station]->pivotMeters, kPitchAxis, pitch_);
    return {turned[0] / 1000.0, turned[1] / 1000.0, turned[2] / 1000.0};
}

double ShipSimulation::SpeedOf(std::size_t station) const {
    return station < mounts_.size() ? mounts_[station].guns.Controls().projectileSpeed : BigGun::kProjectileSpeed;
}

FireLimit ShipSimulation::LimitOf(Station station) const {
    const auto index = static_cast<std::size_t>(station);
    if (index < mounts_.size()) return mounts_[index].guns.Limit();
    const auto& gun = guns_.at(index - mounts_.size());
    if (!gun.Armed()) return FireLimit::Safe;
    if (!gun.Extended()) return FireLimit::NotExtended;
    if (gun.Ready() <= 0) return FireLimit::NoRounds;
    if (!gun.Loaded()) return FireLimit::Cycle;
    return Charge(station) < 1.0 - 1e-9 ? FireLimit::Charging : FireLimit::None;
}

std::optional<Vector3> ShipSimulation::BarrelDirection(Station station) const {
    const auto index = static_cast<std::size_t>(station);
    if (!weapons_.at(index)) return std::nullopt;
    if (index < mounts_.size())
        return weapons_[index]->Direction({mounts_[index].traverse.Angle(), mounts_[index].elevation.Angle()}, pitch_);
    const auto& gun = guns_[index - kMountCount];
    if (!gun.Extended()) return std::nullopt;
    constexpr double radians = std::numbers::pi / 180.0;
    return weapons_[index]->Direction({gun.TraverseDegrees() * radians, gun.RaisedDegrees() * radians}, pitch_);
}

std::optional<WeaponAim> ShipSimulation::AimOf(Station station) const {
    const auto index = static_cast<std::size_t>(station);
    const auto barrel = BarrelDirection(station);
    if (!barrel) return std::nullopt;
    const auto solution = director_.Solve(PivotKm(index), SpeedOf(index));
    if (!solution) return std::nullopt;
    constexpr double degrees = 180.0 / std::numbers::pi;
    const double bearing = std::atan2(-solution->direction[2], -solution->direction[0]) * degrees;
    const auto angles = weapons_[index]->Aim(solution->direction, pitch_);
    const bool inArc = index >= mounts_.size() ||
        (angles.elevation >= mounts_[index].elevation.Low() && angles.elevation <= mounts_[index].elevation.High());
    return WeaponAim{*solution, AngleBetween(*barrel, solution->direction) * degrees, bearing < 0.0 ? bearing + 360.0 : bearing, inArc};
}

void ShipSimulation::StepSensors(double seconds) {
    if (director_.Target()) {
        director_.Track(radarMode_ == RadarMode::Track);
        director_.Stare(radarMode_ == RadarMode::Stare);
    }
    const double share = !RadarOn() ? 0.0 : power_.LoadCount() == 0 ? 1.0 : LoadOf(ShipLoad::Radar).Fraction();
    radar_.SetPowerShare(share);
    const auto* asked = radar_.InterrogateRemaining() > 0.0 ? radar_.Selected() : nullptr;
    const auto id = asked ? asked->id : 0;
    // Under a tenth of its power the transmitter is off.
    const bool powered = share >= 0.1;
    radar_.Step(seconds, powered);
    director_.StepSensors(radar_, powered, seconds);
    if (id != 0 && radar_.InterrogateRemaining() <= 0.0) {
        director_.Pinged(id);
        const auto* answered = radar_.Selected();
        if (answered && answered->id == id && answered->identified) traffic_.TransponderRead(id);
    }
}

void ShipSimulation::StepTraffic(double seconds) {
    std::vector<std::size_t> engaged;
    for (const auto& round : director_.Rounds()) if (round.contact) engaged.push_back(*round.contact);
    traffic_.Step(radar_, director_.Target(), engaged, seconds);
    for (const auto& event : traffic_.TakeEvents()) {
        using From = TrafficEvent::Kind;
        using To = ShipEvent::Kind;
        const auto kind = event.kind == From::Read ? To::TransponderRead :
                          event.kind == From::Seen ? To::ContactSeen :
                          event.kind == From::Conflict ? To::IdentityConflict :
                          event.kind == From::Answered ? To::HailAnswered :
                          event.kind == From::Unanswered ? To::HailUnanswered : To::OurTransponderRead;
        Report(kind, event.contact);
    }
}

std::vector<Sighting> ShipSimulation::InSight() const {
    std::vector<Sighting> seen;
    for (const auto id : radar_.Contacts()) {
        const auto& track = *radar_.Truth(id);
        if (track.RangeKm() <= Traffic::kCameraKm) seen.push_back({id, Unit(FromRadar(track.positionKm)), track.RangeKm()});
    }
    return seen;
}

void ShipSimulation::StepLocks() {
    const auto state = director_.State();
    for (std::size_t index = 0; index < mounts_.size(); ++index) {
        auto& lock = mounts_[index].lock;
        lockAngles_[index].reset();
        if (lock == LockMode::Off) continue;
        const auto solution = director_.Solve(PivotKm(index), SpeedOf(index));
        if (!solution || (lock == LockMode::Solution && state == SolutionState::Expired)) {
            lock = LockMode::Off;
            Report(ShipEvent::Kind::LockLost, index);
            continue;
        }
        lockAngles_[index] = weapons_[index]->Aim(lock == LockMode::Target ? solution->toTarget : solution->direction, pitch_);
    }
}

// A stick that is held wins over the lock for as long as it is held.
TurnOrder ShipSimulation::TurnFor(const ShipOrders& orders, std::size_t mount) const {
    TurnOrder turn{orders.aim[mount].traverse, {}, orders.counter[mount].traverse};
    if (turn.direction == 0 && lockAngles_[mount]) turn.targetRadians = lockAngles_[mount]->traverse;
    return turn;
}

std::optional<double> ShipSimulation::RaiseFor(const ShipOrders& orders, std::size_t mount) const {
    if (orders.aim[mount].elevation != 0 || !lockAngles_[mount]) return std::nullopt;
    return lockAngles_[mount]->elevation;
}

void ShipSimulation::PlanGuns(double seconds) {
    std::array<CoolingPlant::Branches, 2> branches;
    cooling_.SetBoost(bus_.Factor(BusPart::Cooling));
    for (std::size_t index = 0; index < mounts_.size(); ++index) {
        mounts_[index].guns.SetSupply(bus_.Factor(BusPart::Ammunition), bus_.Factor(BusPart::Recoil));
        gunWatts_[index] = mounts_[index].guns.PlanWatts(seconds, GunScale(index));
        mounts_[index].guns.AddCoolantBranches(branches[index % 2]);
    }
    cooling_.Plan(std::move(branches), coolantFirst_);
}

void ShipSimulation::StepPower(const ShipOrders& orders, double seconds) {
    if (power_.LoadCount() == 0) return;
    std::array<double, kShipLoadCount> demand{};
    const bool injected = !power_.IsCut(LoadGroup::Injection);
    for (std::size_t index = 0; index < mounts_.size(); ++index) {
        const auto& traverse = mounts_[index].traverse;
        const auto turn = TurnFor(orders, index);
        const bool pressure = hydraulics_.Releases(index);
        const double plain = traverse.DemandWatts(turn, seconds, false, pressure);
        demand[index] = plain + gunWatts_[index] + mounts_[index].elevation.DemandWatts(
            orders.aim[index].elevation, seconds, orders.counter[index].elevation, RaiseFor(orders, index));
        demand[static_cast<std::size_t>(ShipLoad::Injection) + index] = injected && traverse.Controls().injection > 0.0 ?
            std::max(0.0, traverse.DemandWatts(turn, seconds, true, pressure) - plain) : 0.0;
        const bool active = static_cast<std::size_t>(orders.active) == index;
        power_.SetGroup(index, active ? LoadGroup::ActiveStation : LoadGroup::IdleStations);
        const double working = static_cast<double>(clusters_[index]) / kClusters;
        power_.SetReserve(index, working * bankJoules_[index], working * bankWatts_[index] * bus_.Factor(BusPart::Clusters));
    }
    const auto fixed = [&](ShipLoad load, double watts) { demand[static_cast<std::size_t>(load)] = watts; };
    fixed(ShipLoad::Radar, RadarOn() ? fixedDemand_[0] : 0.0);
    fixed(ShipLoad::CoolingA, 0.5 * fixedDemand_[1] * cooling_.LoopAt(0).share);
    fixed(ShipLoad::CoolingB, 0.5 * fixedDemand_[1] * cooling_.LoopAt(1).share);
    fixed(ShipLoad::HullServices, fixedDemand_[2]);
    fixed(ShipLoad::Essential, fixedDemand_[3]);
    plant_.Step(power_, demand, seconds);
    for (const auto& event : power_.TakeEvents()) {
        using From = PowerEvent::Kind;
        using To = ShipEvent::Kind;
        const auto kind = event.kind == From::DistributorTripped ? To::DistributorTripped :
                          event.kind == From::DistributorOn ? To::DistributorOn :
                          event.kind == From::TieClosed ? To::TieClosed :
                          event.kind == From::TieOpened ? To::TieOpened : To::ReserveEmpty;
        Report(kind, event.subject);
    }
}

// Each mount advances on its own, whether or not a console is looking at it.
void ShipSimulation::StepMounts(const ShipOrders& orders, double seconds) {
    using weapons_lab::GearCondition;
    const auto worst = [](const TraverseDrive& drive) {
        double health = 1.0;
        for (const auto& gear : drive.Gears().gears) health = std::min(health, gear.health);
        return weapons_lab::ConditionOf(weapons_lab::WearConfig{}, health);
    };
    const bool injected = power_.LoadCount() == 0 || !power_.IsCut(LoadGroup::Injection);
    for (std::size_t index = 0; index < mounts_.size(); ++index) {
        auto& [traverse, elevation, guns, lock] = mounts_[index];
        const auto turn = TurnFor(orders, index);
        const int raise = orders.aim[index].elevation;
        const double counter = orders.counter[index].elevation;
        const auto raiseTo = RaiseFor(orders, index);
        const bool pressure = hydraulics_.Releases(index);
        const bool jammed = traverse.Gears().jammed, disconnected = traverse.Gears().disconnected;
        const bool dropped = traverse.BrakeDropped(), repairing = traverse.Gears().repairing;
        const auto condition = worst(traverse);

        double fraction = 1.0;
        if (power_.LoadCount() > 0) {
            const auto& motors = power_.LoadAt(index);
            const auto& extra = power_.LoadAt(static_cast<std::size_t>(ShipLoad::Injection) + index);
            const double asked = motors.demandWatts + extra.demandWatts;
            if (asked > 0.0) fraction = (motors.suppliedWatts + extra.suppliedWatts) / asked;
        }
        if (fraction >= 1.0 - 1e-12) {
            traverse.Step(turn, seconds, weapons_lab::Drivetrain::kNoSupplyCap, injected, pressure);
            elevation.Tick(raise, seconds, weapons_lab::Drivetrain::kNoSupplyCap, counter, raiseTo);
        } else {
            // Both motors of a mount are starved alike.
            traverse.Step(turn, seconds, fraction * traverse.DemandWatts(turn, seconds, injected, pressure), injected, pressure);
            elevation.Tick(raise, seconds, fraction * elevation.DemandWatts(raise, seconds, counter, raiseTo), counter, raiseTo);
        }

        guns.Advance(seconds, fraction);

        using Kind = ShipEvent::Kind;
        const auto& gears = traverse.Gears();
        if (worst(traverse) != condition && worst(traverse) == GearCondition::Degraded) Report(Kind::GearDegraded, index);
        if (gears.jammed && !jammed) Report(Kind::GearJammed, index);
        if (gears.disconnected && !disconnected) Report(Kind::GearboxLetGo, index);
        if (repairing && !gears.repairing) Report(Kind::GearboxRepaired, index);
        if (traverse.BrakeDropped() != dropped) Report(dropped ? Kind::BrakeReleased : Kind::BrakeDropped, index);
    }
}

void ShipSimulation::FireGuns(const ShipOrders& orders, double seconds) {
    const bool powered = power_.LoadCount() > 0;
    const auto supply = [&](ShipLoad load) { return powered ? LoadOf(load).Fraction() : 1.0; };
    cooling_.Step(seconds * weapons_lab::CannonConfig{}.NominalCycleTime() / GunBattery::kBarrelCycleSeconds,
                  {supply(ShipLoad::CoolingA), supply(ShipLoad::CoolingB)});
    shots_.clear();
    const auto count = [](const GunBattery& guns, auto&& test) { return std::ranges::count_if(guns.Barrels(), test); };
    const auto locked = [](const Barrel& barrel) { return barrel.state.locked; };
    const auto worn = [](const Barrel& barrel) { return barrel.state.worn; };
    const auto stalled = [](const Barrel& barrel) { return barrel.stalled; };
    for (std::size_t index = 0; index < mounts_.size(); ++index) {
        auto& guns = mounts_[index].guns;
        const auto wasLocked = count(guns, locked), wasWorn = count(guns, worn), wasStalled = count(guns, stalled);
        const bool hadNone = guns.Limit() == FireLimit::NoRounds;
        const auto fired = guns.Fire(orders.fire[index], seconds, GunScale(index),
                                     [&](double joules) { return !powered || power_.Spend(index, joules); });
        const auto barrel = BarrelDirection(static_cast<Station>(index));
        for (const auto& shot : fired) {
            shots_.push_back({index, shot});
            if (barrel) director_.Launch(index, shot, *barrel, PivotKm(index), shot.speed, radar_);
        }

        using Kind = ShipEvent::Kind;
        if (!fired.empty()) Report(Kind::SalvoFired, index);
        if (count(guns, locked) > wasLocked) Report(Kind::BarrelLocked, index);
        if (count(guns, worn) > wasWorn) Report(Kind::BarrelWorn, index);
        if (count(guns, stalled) > wasStalled) Report(Kind::BarrelStalled, index);
        if (guns.Limit() == FireLimit::NoRounds && !hadNone) Report(Kind::BufferEmpty, index);
    }
}

void ShipSimulation::StepGuns(const ShipOrders& orders, double seconds) {
    const bool powered = power_.LoadCount() > 0;
    const double essential = powered ? LoadOf(ShipLoad::Essential).Fraction() : 1.0;
    // The hoists run on what the hull services get. The brakes and the pumps are essential loads.
    const bool hoists = !powered || LoadOf(ShipLoad::HullServices).Fraction() > 0.5;
    std::array<double, kStationCount> moving{};
    for (std::size_t index = 0; index < guns_.size(); ++index) {
        auto& gun = guns_[index];
        const auto slot = kMountCount + index;
        const auto station = static_cast<Station>(slot);
        const auto before = gun.CurrentPhase();
        gun.Step(orders.aim[slot].traverse, orders.aim[slot].elevation, seconds, hydraulics_.Pressure(slot), orders.counter[slot]);
        gun.StepLoader(seconds, hoists);
        moving[slot] = gun.Moving();
        const auto after = gun.CurrentPhase();
        if (before != after && after == BigGun::Phase::Extended) Report(ShipEvent::Kind::GunExtended, slot);
        if (before != after && after == BigGun::Phase::Stowed) Report(ShipEvent::Kind::GunStowed, slot);

        if (!orders.fire[slot] || LimitOf(station) != FireLimit::None) continue;
        const auto barrel = BarrelDirection(station);
        const auto bank = static_cast<std::size_t>(ShipLoad::Capacitors) + index;
        if (powered && !power_.Spend(bank, power_.LoadAt(bank).storedJoules)) continue;
        gun.Fire();
        const Shot shot{0, BigGun::kProjectileSpeed, 1.0};
        shots_.push_back({slot, shot});
        if (barrel) director_.Launch(slot, shot, *barrel, PivotKm(slot), shot.speed, radar_);
        Report(ShipEvent::Kind::SalvoFired, slot);
    }
    hydraulics_.Step(essential, moving, seconds);
}

void ShipSimulation::ReportContacts() {
    const auto& echoes = radar_.Echoes();
    std::erase_if(known_, [&](const KnownContact& contact) {
        if (std::ranges::find(echoes, contact.id, &RadarEcho::id) != echoes.end()) return false;
        Report(ShipEvent::Kind::ContactLost, contact.id);
        return true;
    });
    for (const auto& echo : echoes) {
        auto contact = std::ranges::find(known_, echo.id, &KnownContact::id);
        if (contact == known_.end()) {
            Report(ShipEvent::Kind::ContactDetected, echo.id);
            contact = known_.insert(known_.end(), {echo.id, false});
        }
        if (echo.identified && !contact->identified) {
            contact->identified = true;
            Report(ShipEvent::Kind::ContactIdentified, echo.id);
        }
    }
}

} // namespace titan
