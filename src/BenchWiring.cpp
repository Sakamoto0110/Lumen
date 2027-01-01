#include "BenchWiring.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>

namespace titan {

namespace {

using Names = std::vector<std::string_view>;
using weapons_lab::HailMessage;
using weapons_lab::SalvoMode;
using weapons_lab::ShiftPolicy;

constexpr std::array<std::string_view, kStationCount> kStations{"main_right", "main_left", "front_right", "front_left", "rear", "top"};
const Names kPages{"main_camera", "auxiliary_camera", "target_camera", "target_data", "firing_data", "gear_setup",
                   "log_weapons", "log_power", "log_cooling", "log_hull"};
const Names kCover{"closed", "open"};

// What each cover protects.
constexpr std::array<std::pair<std::string_view, std::string_view>, 7> kCovers{{
    {"guard_master_arm", "master_arm"}, {"guard_barrel_heat_lock", "barrel_heat_lock"}, {"guard_overload", "overload"},
    {"guard_coupling", "coupling"}, {"guard_distributor_a", "distributor_a"}, {"guard_distributor_b", "distributor_b"},
    {"secondary_guard", "fire_secondary"}}};

bool IsCover(std::string_view control) { return std::ranges::find(kCovers, control, &std::pair<std::string_view, std::string_view>::first) != kCovers.end(); }

std::size_t IndexOf(std::span<const std::string_view> names, std::string_view name) {
    return static_cast<std::size_t>(std::ranges::find(names, name) - names.begin());
}

double Share(double value, double low, double high) { return std::clamp((value - low) / (high - low), 0.0, 1.0); }

constexpr double kSlowest = weapons_lab::kMinCycleSpeed, kFastest = weapons_lab::kMaxCycleSpeed;

constexpr std::array<std::pair<std::string_view, BusPart>, kBusPartCount> kBusParts{{
    {"bus_clusters", BusPart::Clusters}, {"bus_ammunition", BusPart::Ammunition}, {"bus_recoil", BusPart::Recoil}, {"bus_cooling", BusPart::Cooling}}};

} // namespace

// `read` gives the index of the position the ship is in, and `put` moves the ship to one. `turrets` and `bigGuns` say
// at which stations it does anything.
struct BenchWiring::Switch {
    Names positions;
    std::function<std::size_t(const BenchWiring&, const ShipSimulation&)> read;
    std::function<void(BenchWiring&, ShipSimulation&, std::size_t)> put;
    bool turrets = true;
    bool bigGuns = true;
};

struct BenchWiring::Dial {
    std::function<std::optional<double>(const BenchWiring&, const ShipSimulation&)> read;
    std::function<void(BenchWiring&, ShipSimulation&, std::optional<double>)> turn;
    bool bigGuns = false;
    bool automatic = false; // whether it has an AUTO position
    bool onScreen = false;  // whether it is on a page, and not on the model
};

const std::map<std::string_view, BenchWiring::Switch>& BenchWiring::SwitchTable() {
    using Bench = const BenchWiring&;
    using Ship = const ShipSimulation&;
    static const auto table = [] {
        std::map<std::string_view, Switch> all;
        const auto guns = [](Bench bench, Ship ship) -> const GunBattery& { return ship.MountAt(bench.Index()).guns; };
        const auto drive = [](Bench bench, Ship ship) -> const TraverseDrive& { return ship.MountAt(bench.Index()).traverse; };

        all["station_select"] = {Names(kStations.begin(), kStations.end()), [](Bench bench, Ship) { return bench.Index(); },
                                 [](BenchWiring& bench, ShipSimulation&, std::size_t to) { bench.station_ = static_cast<Station>(to); }};
        all["weapon_extend"] = {{"stow", "extend"},
                                [](Bench bench, Ship ship) { return std::size_t{ship.GunAt(bench.station_).ExtensionOrdered()}; },
                                [](BenchWiring& bench, ShipSimulation& ship, std::size_t to) { ship.Submit(OrderGunExtension{bench.station_, to == 1}); },
                                false, true};
        all["lock_mode"] = {{"off", "target", "solution"},
                            [](Bench bench, Ship ship) { return static_cast<std::size_t>(ship.MountAt(bench.Index()).lock); },
                            [](BenchWiring& bench, ShipSimulation& ship, std::size_t to) { ship.Submit(SetLock{bench.station_, static_cast<LockMode>(to)}); },
                            true, false};
        all["master_arm"] = {{"safe", "armed"},
                             [guns](Bench bench, Ship ship) {
                                 return std::size_t{bench.Turret() ? guns(bench, ship).Controls().armed : ship.GunAt(bench.station_).Armed()};
                             },
                             [](BenchWiring& bench, ShipSimulation& ship, std::size_t to) { ship.Submit(ArmGuns{bench.station_, to == 1}); }};
        all["salvo_mode"] = {{"all", "alternate"},
                             [guns](Bench bench, Ship ship) { return std::size_t{guns(bench, ship).Controls().salvo == SalvoMode::Alt}; },
                             [](BenchWiring& bench, ShipSimulation& ship, std::size_t to) {
                                 ship.Submit(SetSalvoMode{bench.station_, to == 1 ? SalvoMode::Alt : SalvoMode::All});
                             }, true, false};
        all["barrel_heat_lock"] = {{"locked", "unlocked"},
                                   [guns](Bench bench, Ship ship) { return std::size_t{!guns(bench, ship).Controls().heatLock}; },
                                   [](BenchWiring& bench, ShipSimulation& ship, std::size_t to) { ship.Submit(SetHeatLock{bench.station_, to == 0}); },
                                   true, false};
        all["auto_fire"] = {{"off", "visible", "visible_radar"},
                            [](Bench bench, Ship) { return static_cast<std::size_t>(bench.automatic_.Of(bench.station_)); },
                            [](BenchWiring& bench, ShipSimulation&, std::size_t to) { bench.automatic_.Set(bench.station_, static_cast<AutoFire::Mode>(to)); }};
        all["regulation"] = {{"off", "balance"},
                             [drive](Bench bench, Ship ship) { return std::size_t{drive(bench, ship).Controls().balanced}; },
                             [](BenchWiring& bench, ShipSimulation& ship, std::size_t to) { ship.Submit(SetBalanced{bench.station_, to == 1}); },
                             true, false};
        all["overload"] = {{"locked", "unlocked"},
                           [drive](Bench bench, Ship ship) { return std::size_t{drive(bench, ship).Controls().overload}; },
                           [](BenchWiring& bench, ShipSimulation& ship, std::size_t to) { ship.Submit(SetOverload{bench.station_, to == 1}); },
                           true, false};
        all["shift_policy"] = {{"economy", "responsive", "preserve"},
                               [drive](Bench bench, Ship ship) { return static_cast<std::size_t>(drive(bench, ship).Controls().policy); },
                               [](BenchWiring& bench, ShipSimulation& ship, std::size_t to) {
                                   ship.Submit(SetShiftPolicy{bench.station_, static_cast<ShiftPolicy>(to)});
                               }, true, false};
        all["coupling"] = {{"disconnected", "connected"},
                           [drive](Bench bench, Ship ship) { return std::size_t{!drive(bench, ship).Gears().disconnected}; },
                           [](BenchWiring& bench, ShipSimulation& ship, std::size_t to) { ship.Submit(CoupleGearbox{bench.station_, to == 1}); },
                           true, false};
        constexpr std::array<std::string_view, kGearCount> gears{"gear_enable_1", "gear_enable_2", "gear_enable_3", "gear_enable_4"};
        for (std::size_t gear = 0; gear < gears.size(); ++gear) {
            all[gears[gear]] = {{"off", "on"},
                                [drive, gear](Bench bench, Ship ship) { return std::size_t{drive(bench, ship).Gears().gears.at(gear).enabled}; },
                                [gear](BenchWiring& bench, ShipSimulation& ship, std::size_t to) { ship.Submit(EnableGear{bench.station_, gear, to == 1}); },
                                true, false};
        }
        all["coolant_first"] = {{"auto", "absorber", "turntable", "anchor", "barrel_1", "barrel_2", "barrel_3"},
                                [](Bench bench, Ship ship) { return static_cast<std::size_t>(ship.CoolantFirst(bench.station_) + 1); },
                                [](BenchWiring& bench, ShipSimulation& ship, std::size_t to) {
                                    ship.Submit(SetCoolantFirst{bench.station_, static_cast<int>(to) - 1});
                                }, true, false};
        all["coolant_cross"] = {{"apart", "joined"}, [](Bench, Ship ship) { return std::size_t{ship.Cooling().Joined()}; },
                                [](BenchWiring&, ShipSimulation& ship, std::size_t to) { ship.Submit(JoinCoolantLoops{to == 1}); }};
        all["bus_tie"] = {{"open", "auto", "closed"},
                          [](Bench, Ship ship) { return static_cast<std::size_t>(ship.Power().Ties()[0].mode); },
                          [](BenchWiring&, ShipSimulation& ship, std::size_t to) { ship.Submit(SetTieMode{0, static_cast<TieMode>(to)}); }};
        constexpr std::array<std::string_view, 2> distributors{"distributor_a", "distributor_b"};
        for (std::size_t index = 0; index < distributors.size(); ++index) {
            // A trip does not move the lever. It stays on, and the lamp tells.
            all[distributors[index]] = {{"off", "on", "reset"},
                                        [index](Bench, Ship ship) { return std::size_t{ship.Power().Distributors()[index].breaker != Breaker::Off}; },
                                        [index](BenchWiring&, ShipSimulation& ship, std::size_t to) {
                                            if (to == 2) ship.Submit(ResetDistributor{index});
                                            else ship.Submit(SwitchDistributor{index, to == 1});
                                        }};
        }
        constexpr std::array<std::pair<std::string_view, LoadGroup>, 7> loads{{
            {"shed_injection", LoadGroup::Injection}, {"shed_hull_services", LoadGroup::HullServices},
            {"shed_reserve_charging", LoadGroup::ReserveCharging}, {"shed_idle_stations", LoadGroup::IdleStations},
            {"shed_radar", LoadGroup::RadarSearch}, {"shed_cooling", LoadGroup::Cooling}, {"shed_active_station", LoadGroup::ActiveStation}}};
        for (const auto& [name, group] : loads) {
            all[name] = {{"keep", "cut"}, [group](Bench, Ship ship) { return std::size_t{ship.Power().IsCut(group)}; },
                         [group](BenchWiring&, ShipSimulation& ship, std::size_t to) { ship.Submit(CutLoads{group, to == 1}); }};
        }
        all["radar_mode"] = {{"standby", "search", "track", "stare"},
                             [](Bench, Ship ship) { return static_cast<std::size_t>(ship.CurrentRadarMode()); },
                             [](BenchWiring&, ShipSimulation& ship, std::size_t to) { ship.Submit(SetRadarMode{static_cast<RadarMode>(to)}); }};
        all["radar_arc"] = {{"full", "left", "right"}, [](Bench, Ship ship) { return static_cast<std::size_t>(ship.Radar().CurrentArc()); },
                            [](BenchWiring&, ShipSimulation& ship, std::size_t to) { ship.Submit(SetRadarArc{static_cast<RadarSimulation::Arc>(to)}); }};
        all["radar_scale"] = {{"scale_1", "scale_2", "scale_3", "scale_4", "scale_5", "scale_6", "scale_7", "scale_8", "scale_9"},
                              [](Bench bench, Ship) { return static_cast<std::size_t>(bench.scale_); },
                              [](BenchWiring& bench, ShipSimulation&, std::size_t to) { bench.scale_ = static_cast<int>(to); }};
        all["keep_expired"] = {{"hide", "keep"}, [](Bench bench, Ship) { return std::size_t{bench.keepExpired_}; },
                               [](BenchWiring& bench, ShipSimulation&, std::size_t to) { bench.keepExpired_ = to == 1; }};
        all["camera_target"] = {{"off", "follow"}, [](Bench, Ship ship) { return std::size_t{ship.Contacts().CameraOn()}; },
                                [](BenchWiring&, ShipSimulation& ship, std::size_t to) { ship.Submit(PointTargetCamera{to == 1}); }};
        all["camera_mag"] = {{"mag_1", "mag_10", "mag_20", "mag_30", "mag_40", "mag_50", "mag_60", "mag_70",
                              "mag_80", "mag_90", "mag_100", "mag_110", "mag_120", "mag_130", "mag_140", "mag_150",
                              "mag_160", "mag_170", "mag_180", "mag_190", "mag_200", "mag_210", "mag_220", "mag_230",
                              "mag_240", "mag_250", "mag_260", "mag_270", "mag_280", "mag_290", "mag_300"},
                             [](Bench bench, Ship) { return bench.cameraMagStop_; },
                             [](BenchWiring& bench, ShipSimulation&, std::size_t to) { bench.cameraMagStop_ = to; }};
        constexpr std::array<std::string_view, 6> screens{"display_page_main", "display_page_1", "display_page_2",
                                                          "display_page_3", "display_page_4", "display_page_5"};
        for (std::size_t screen = 0; screen < screens.size(); ++screen) {
            all[screens[screen]] = {kPages, [screen](Bench bench, Ship) { return static_cast<std::size_t>(bench.PageOf(screen)); },
                                    [screen](BenchWiring& bench, ShipSimulation&, std::size_t to) {
                                        auto& page = screen == 0 && bench.split_ ? bench.quarters_[bench.quarter_] : bench.pages_[screen];
                                        page = static_cast<Page>(to);
                                    }};
        }
        return all;
    }();
    return table;
}

const std::map<std::string_view, BenchWiring::Dial>& BenchWiring::DialTable() {
    using Bench = const BenchWiring&;
    using Ship = const ShipSimulation&;
    using Value = std::optional<double>;
    static const auto table = [] {
        std::map<std::string_view, Dial> all;
        const auto guns = [](Bench bench, Ship ship) -> const GunBattery& { return ship.MountAt(bench.Index()).guns; };
        const auto drive = [](Bench bench, Ship ship) -> const DriveControls& { return ship.MountAt(bench.Index()).traverse.Controls(); };
        const auto speed = [](const weapons_lab::SpeedDial& dial) -> Value {
            return dial.automatic ? Value{} : Value{Share(dial.custom, kSlowest, kFastest)};
        };
        const auto factor = [](Value value) { return value ? Value{std::lerp(kSlowest, kFastest, *value)} : Value{}; };

        all["cadence"] = {[guns](Bench bench, Ship ship) { return Value{guns(bench, ship).Controls().cadence}; },
                          [](BenchWiring& bench, ShipSimulation& ship, Value to) { ship.Submit(SetCadence{bench.station_, *to}); }};
        all["projectile_speed"] = {
            [guns](Bench bench, Ship ship) {
                return Value{Share(guns(bench, ship).Controls().projectileSpeed, GunBattery::kMinProjectileSpeed, GunBattery::kMaxProjectileSpeed)};
            },
            [](BenchWiring& bench, ShipSimulation& ship, Value to) {
                ship.Submit(SetProjectileSpeed{bench.station_, std::lerp(GunBattery::kMinProjectileSpeed, GunBattery::kMaxProjectileSpeed, *to)});
            }};
        all["reload_speed"] = {[guns, speed](Bench bench, Ship ship) { return speed(guns(bench, ship).Cadence().reload); },
                               [factor](BenchWiring& bench, ShipSimulation& ship, Value to) { ship.Submit(SetReloadSpeed{bench.station_, factor(to)}); },
                               false, true};
        all["return_speed"] = {[guns, speed](Bench bench, Ship ship) { return speed(guns(bench, ship).Cadence().recovery); },
                               [factor](BenchWiring& bench, ShipSimulation& ship, Value to) { ship.Submit(SetReturnSpeed{bench.station_, factor(to)}); },
                               false, true};
        all["motor_power"] = {[drive](Bench bench, Ship ship) { return Value{Share(drive(bench, ship).power, TraverseDrive::kMinPower, 1.0)}; },
                              [](BenchWiring& bench, ShipSimulation& ship, Value to) {
                                  ship.Submit(SetMotorPower{bench.station_, std::lerp(TraverseDrive::kMinPower, 1.0, *to)});
                              }};
        all["requested_rpm"] = {[drive](Bench bench, Ship ship) { return Value{Share(drive(bench, ship).requestedRpm, 0.0, TraverseDrive::kMaxRpm)}; },
                                [](BenchWiring& bench, ShipSimulation& ship, Value to) {
                                    ship.Submit(SetRequestedRpm{bench.station_, *to * TraverseDrive::kMaxRpm});
                                }};
        all["injection"] = {[drive](Bench bench, Ship ship) { return Value{drive(bench, ship).injection}; },
                            [](BenchWiring& bench, ShipSimulation& ship, Value to) { ship.Submit(SetInjection{bench.station_, *to}); }};
        all["coolant_force"] = {[](Bench, Ship ship) { return Value{ship.Cooling().Force()}; },
                                [](BenchWiring&, ShipSimulation& ship, Value to) { ship.Submit(SetCoolantForce{*to}); }, true};
        all["radar_sweep"] = {
            [](Bench, Ship ship) { return Value{Share(ship.Radar().SweepSeconds(), RadarSimulation::kMinSweepSeconds, RadarSimulation::kMaxSweepSeconds)}; },
            [](BenchWiring&, ShipSimulation& ship, Value to) {
                ship.Submit(SetRadarSweep{std::lerp(RadarSimulation::kMinSweepSeconds, RadarSimulation::kMaxSweepSeconds, *to)});
            }, true};
        // The bus. The release starts at the nominal share, and a part on AUTO follows it.
        all["bus_release"] = {[](Bench, Ship ship) { return Value{Share(BusPlace(ship.Bus().Release()), BusPlace(1.0), 1.0)}; },
                              [](BenchWiring&, ShipSimulation& ship, Value to) { ship.Submit(ReleaseBus{BusFactor(std::lerp(BusPlace(1.0), 1.0, *to))}); },
                              true, false, true};
        for (const auto& [name, part] : kBusParts) {
            all[name] = {[part](Bench, Ship ship) {
                             const auto own = ship.Bus().Tuned(part);
                             return own ? Value{BusPlace(*own)} : Value{};
                         },
                         [part](BenchWiring&, ShipSimulation& ship, Value to) {
                             ship.Submit(TuneBus{part, to ? std::optional{BusFactor(*to)} : std::nullopt});
                         }, true, true, true};
        }
        // On the sticks, the same settings under a finger.
        all["roller_cadence"] = all["cadence"];
        all["roller_injection"] = all["injection"];
        return all;
    }();
    return table;
}

const std::map<std::string_view, void (*)(BenchWiring&, ShipSimulation&)>& BenchWiring::PushTable() {
    using Bench = BenchWiring&;
    using Ship = ShipSimulation&;
    static const std::map<std::string_view, void (*)(Bench, Ship)> table{
        {"repair", [](Bench bench, Ship ship) { ship.Submit(RepairGearbox{bench.station_}); }},
        {"contact_next", [](Bench, Ship ship) { ship.Submit(SelectNextContact{}); }},
        {"contact_clear", [](Bench, Ship ship) { ship.Submit(ClearContact{}); }},
        {"interrogate", [](Bench, Ship ship) { ship.Submit(InterrogateContact{}); }},
        {"ask_intent", [](Bench, Ship ship) { ship.Submit(HailTarget{HailMessage::AskIntent}); }},
        {"warn_zone", [](Bench, Ship ship) { ship.Submit(HailTarget{HailMessage::WarnZone}); }},
        {"confirm_sighting", [](Bench, Ship ship) { ship.Submit(DecideIdentity{weapons_lab::Decision::Confirmed}); }},
        {"accept_claim", [](Bench, Ship ship) { ship.Submit(DecideIdentity{weapons_lab::Decision::ClaimAccepted}); }},
        {"camera_next", [](Bench bench, Ship) { ++bench.camera_; }},
        {"camera_previous", [](Bench bench, Ship) { --bench.camera_; }},
        {"camera_main", [](Bench bench, Ship) { bench.camera_ = 0; }},
        {"master_caution", [](Bench bench, Ship) { bench.acknowledged_ = bench.faults_; }},
        {"stick_ack", [](Bench bench, Ship) { bench.acknowledged_ = bench.faults_; }},
        {"display_main_layout", [](Bench bench, Ship) { bench.split_ = !bench.split_; }},
        {"display_main_quarter", [](Bench bench, Ship) { bench.quarter_ = (bench.quarter_ + 1) % bench.quarters_.size(); }},
        {"stick_page", [](Bench bench, Ship) {
             auto& page = bench.split_ ? bench.quarters_[bench.quarter_] : bench.pages_[0];
             page = static_cast<Page>((static_cast<std::size_t>(page) + 1) % kPageCount);
         }},
        {"stick_lock", [](Bench bench, Ship ship) {
             ship.Submit(SetLock{bench.station_, static_cast<LockMode>((static_cast<int>(ship.MountAt(bench.Index()).lock) + 1) % 3)});
         }},
        {"fire_secondary", nullptr}, // there is nothing to launch yet
    };
    return table;
}

const char* BenchWiring::PageName(Page page) {
    constexpr std::array names{"MAIN CAM", "AUX CAM", "TARGET CAM", "TARGET DATA", "FIRING DATA", "GEAR SETUP",
                               "BUS CONTROL", "POWER FLOW", "FLUID FLOW", "TURNING MOTOR"}; // the last four for now: see EnergyScreens.hpp
    return names[static_cast<std::size_t>(page)];
}

bool BenchWiring::Works(std::string_view control, const ShipSimulation& ship) const {
    control = Plain(control);
    if (const auto found = SwitchTable().find(control); found != SwitchTable().end()) {
        if (Turret() ? !found->second.turrets : !found->second.bigGuns) return false;
        // A slot without a gun has nothing to extend.
        return control != "weapon_extend" || ship.GunAt(station_).Installed();
    }
    if (const auto found = DialTable().find(control); found != DialTable().end()) return Turret() || found->second.bigGuns;
    if (control == "repair" || control == "stick_lock") return Turret();
    if (const auto found = PushTable().find(control); found != PushTable().end()) return found->second != nullptr;
    return IsCover(control) || control == "aim" || control == "aim_counter" || control == "fire" || control.starts_with("hat_");
}

bool BenchWiring::Covered(std::string_view control) const {
    const auto cover = std::ranges::find(kCovers, Plain(control), &std::pair<std::string_view, std::string_view>::second);
    return cover != kCovers.end() && !open_.contains(cover->first);
}

double BenchWiring::BusPlace(double factor) { return std::sqrt(std::clamp(factor / BusControl::kMaxRelease, 0.0, 1.0)); }

double BenchWiring::BusFactor(double place) {
    place = std::clamp(place, 0.0, 1.0);
    return BusControl::kMaxRelease * place * place;
}

double BenchWiring::BusFactorOf(std::string_view control, const ShipSimulation& ship) {
    const auto found = std::ranges::find(kBusParts, control, &std::pair<std::string_view, BusPart>::first);
    return found == kBusParts.end() ? ship.Bus().Release() : ship.Bus().Factor(found->second);
}

std::optional<std::size_t> BenchWiring::ScreenNumber(std::string_view face) {
    if (face == "display_main") return 0;
    if (face.size() == 9 && face.starts_with("display_")) return static_cast<std::size_t>(face.back() - '0');
    return std::nullopt;
}

std::span<const std::string_view> BenchWiring::Positions(std::string_view control) {
    control = Plain(control);
    if (IsCover(control)) return kCover;
    const auto found = SwitchTable().find(control);
    return found == SwitchTable().end() ? std::span<const std::string_view>{} : found->second.positions;
}

std::string_view BenchWiring::Position(std::string_view control, const ShipSimulation& ship) const {
    control = Plain(control);
    if (IsCover(control)) return kCover[open_.contains(control)];
    const auto found = SwitchTable().find(control);
    if (found == SwitchTable().end()) return {};
    return found->second.positions[Works(control, ship) ? found->second.read(*this, ship) : 0];
}

void BenchWiring::Put(std::string_view control, std::string_view position, ShipSimulation& ship) {
    control = Plain(control);
    const auto positions = Positions(control);
    const auto to = IndexOf(positions, position);
    if (to >= positions.size()) return;
    if (IsCover(control)) {
        if (to == 1) open_.emplace(control);
        else if (const auto open = open_.find(control); open != open_.end()) open_.erase(open);
        return;
    }
    if (Works(control, ship) && !Covered(control)) SwitchTable().at(control).put(*this, ship, to);
}

std::string_view BenchWiring::Next(std::string_view control, const ShipSimulation& ship) const {
    control = Plain(control);
    const auto positions = Positions(control);
    if (positions.empty()) return {};
    // A distributor that tripped is reset first. Otherwise its lever only goes on and off.
    if (control == "distributor_a" || control == "distributor_b") {
        const auto breaker = ship.Power().Distributors()[control == "distributor_a" ? 0 : 1].breaker;
        return breaker == Breaker::Tripped ? "reset" : breaker == Breaker::Off ? "on" : "off";
    }
    return positions[(IndexOf(positions, Position(control, ship)) + 1) % positions.size()];
}

std::optional<double> BenchWiring::Value(std::string_view control, const ShipSimulation& ship) const {
    const auto found = DialTable().find(Plain(control));
    if (found == DialTable().end() || !Works(control, ship)) return 0.0;
    return found->second.read(*this, ship);
}

void BenchWiring::Turn(std::string_view control, std::optional<double> value, ShipSimulation& ship) {
    const auto found = DialTable().find(Plain(control));
    if (found == DialTable().end() || !Works(control, ship) || (!value && !found->second.automatic)) return;
    if (value) value = std::clamp(*value, 0.0, 1.0);
    found->second.turn(*this, ship, value);
}

void BenchWiring::Push(std::string_view control, ShipSimulation& ship) {
    const auto found = PushTable().find(Plain(control));
    if (found != PushTable().end() && Works(control, ship) && !Covered(control)) found->second(*this, ship);
}

void BenchWiring::Hat(std::string_view control, int across, int up, ShipSimulation& ship) {
    const auto next = [&](std::string_view name, std::string_view one, std::string_view other) {
        Put(name, Position(name, ship) == one ? other : one, ship);
    };
    if (control == "hat_contact") {
        if (up > 0) Push("contact_next", ship);
        else if (up < 0) Push("contact_clear", ship);
        else if (across < 0) next("radar_mode", "track", "search");
        else if (across > 0) Push("interrogate", ship);
    } else if (control == "hat_camera") {
        if (up > 0) Push("camera_main", ship);
        else if (up < 0) next("camera_target", "follow", "off");
        else if (across != 0) Push(across > 0 ? "camera_next" : "camera_previous", ship);
    }
}

ShipOrders BenchWiring::Orders(const Hand& hand, const ShipSimulation& ship) const {
    ShipOrders orders{.active = station_};
    orders.aim[Index()] = {hand.traverse, hand.elevation};
    orders.fire[Index()] = hand.fire;
    orders.counter = counter_;
    automatic_.Hold(ship, orders);
    return orders;
}

std::set<std::string> BenchWiring::Faults(const ShipSimulation& ship) {
    std::set<std::string> now;
    for (const auto& distributor : ship.Power().Distributors()) {
        if (distributor.breaker == Breaker::Tripped || distributor.breaker == Breaker::Locked) now.insert("tripped " + distributor.name);
    }
    for (std::size_t loop = 0; loop < 2; ++loop) if (!ship.Cooling().LoopAt(loop).pumpWorks) now.insert("coolant pump " + std::to_string(loop));
    for (std::size_t index = 0; index < kMountCount; ++index) {
        const auto& mount = ship.MountAt(index);
        const auto of = [index](const char* what) { return what + (" " + std::to_string(index)); };
        if (mount.traverse.Gears().jammed) now.insert(of("jam"));
        if (mount.traverse.BrakeDropped()) now.insert(of("brake"));
        if (!mount.guns.Controls().heatLock) now.insert(of("unstable"));
        for (std::size_t barrel = 0; barrel < mount.guns.Barrels().size(); ++barrel) {
            if (mount.guns.Barrels()[barrel].stalled) now.insert(of("stall") + " " + std::to_string(barrel));
        }
    }
    return now;
}

void BenchWiring::Watch(const ShipSimulation& ship) {
    faults_ = Faults(ship);
    // A fault that went away and comes back is a new one.
    std::erase_if(acknowledged_, [this](const std::string& fault) { return !faults_.contains(fault); });
}

namespace {

// "gauge_barrel_temp_2" with "gauge_barrel_temp_" gives 1: the second of its kind.
std::optional<std::size_t> Numbered(std::string_view name, std::string_view prefix) {
    if (!name.starts_with(prefix) || name.size() != prefix.size() + 1) return std::nullopt;
    const char digit = name.back();
    return digit >= '1' && digit <= '9' ? std::optional{static_cast<std::size_t>(digit - '1')} : std::nullopt;
}

} // namespace

std::optional<double> BenchWiring::Reading(std::string_view gauge, const ShipSimulation& ship) const {
    constexpr double degrees = 180.0 / std::numbers::pi;
    const auto& power = ship.Power();
    for (std::size_t index = 0; index < std::min<std::size_t>(2, power.Distributors().size()); ++index) {
        const std::string name = index == 0 ? "gauge_distributor_a" : "gauge_distributor_b";
        if (gauge == name) return 100.0 * power.Distributors()[index].LoadFraction();
        if (gauge == name + "_temp") return power.Distributors()[index].celsius;
    }
    const auto& loop = ship.Cooling().LoopAt(Index() % 2);
    if (gauge == "gauge_coolant_temp") return loop.circuit.temperature;
    if (gauge == "gauge_coolant_flow") return 100.0 * loop.Flow();
    if (gauge == "gauge_hydraulic_pressure") return 100.0 * ship.Pressure().Pressure(Index());

    if (!Turret()) {
        const auto& gun = ship.GunAt(station_);
        if (gauge == "gauge_local_reserve") return 100.0 * ship.Charge(station_);
        if (!gun.Extended()) return std::nullopt;
        if (gauge == "gauge_traverse") return gun.TraverseDegrees();
        if (gauge == "gauge_elevation") return gun.ElevationDegrees();
        return std::nullopt;
    }

    const auto& mount = ship.MountAt(Index());
    if (gauge == "gauge_traverse") return mount.traverse.Angle() * degrees;
    if (gauge == "gauge_elevation") return mount.elevation.Angle() * degrees + restElevation_[Index()];
    if (gauge == "gauge_turret_rpm") return 100.0 * std::abs(mount.traverse.Rpm()) / TraverseDrive::kMaxRpm;
    if (gauge == "gauge_motor_temp_traverse") return mount.traverse.MotorTemperature().celsius;
    if (gauge == "gauge_motor_temp_elevation") return mount.elevation.MotorTemperature().celsius;
    if (gauge == "gauge_gearbox_temp_traverse") return mount.traverse.TransmissionTemperature().celsius;
    if (gauge == "gauge_gearbox_temp_elevation") return mount.elevation.TransmissionTemperature().celsius;
    if (gauge == "gauge_motor_load") return 100.0 * mount.traverse.Telemetry().motorDraw / mount.traverse.RatedWatts();
    if (gauge == "gauge_local_reserve") return 100.0 * power.LoadAt(Index()).Charge();
    const auto& barrels = mount.guns.Barrels();
    if (gauge == "gauge_cadence") return 100.0 * mount.guns.RoundsPerMinute() / mount.guns.FastestPerMinute();
    if (const auto gear = Numbered(gauge, "gauge_gear_condition_"))
        return *gear < kGearCount ? std::optional{100.0 * mount.traverse.Gears().gears.at(*gear).health} : std::nullopt;
    if (const auto barrel = Numbered(gauge, "gauge_barrel_temp_"))
        return *barrel < barrels.size() ? std::optional{barrels[*barrel].state.baseTemp} : std::nullopt;
    if (const auto barrel = Numbered(gauge, "gauge_barrel_condition_"))
        return *barrel < barrels.size() ? std::optional{100.0 * (1.0 - barrels[*barrel].state.wear)} : std::nullopt;
    return std::nullopt;
}

std::string_view BenchWiring::Lamp(std::string_view lamp, const ShipSimulation& ship) const {
    const auto lit = [](bool on) -> std::string_view { return on ? "on" : ""; };
    lamp = Plain(lamp);
    if (lamp == "master_caution") return lit(acknowledged_.size() < faults_.size());
    const auto tripped = [&](std::size_t index) {
        const auto breaker = ship.Power().Distributors()[index].breaker;
        return lit(breaker == Breaker::Tripped || breaker == Breaker::Locked);
    };
    if (lamp == "lamp_tripped_a") return tripped(0);
    if (lamp == "lamp_tripped_b") return tripped(1);
    if (lamp == "lamp_tie_closed") return lit(std::ranges::any_of(ship.Power().Ties(), &Tie::closed));
    if (lamp == "lamp_load_cut") {
        for (std::size_t group = 0; group < kLoadGroupCount; ++group) if (ship.Power().IsCut(static_cast<LoadGroup>(group))) return "on";
        return {};
    }
    const auto state = ship.Director().State();
    if (lamp == "lamp_solution_valid") return lit(state != SolutionState::None && state != SolutionState::Expired);
    if (lamp == "lamp_solution_expired") return lit(state == SolutionState::Expired);
    if (!Turret()) {
        // A big gun has one barrel, or two that fire as one.
        const auto& gun = ship.GunAt(station_);
        if (lamp != "lamp_barrel_state_1" || !gun.Installed()) return {};
        return gun.Loaded() ? "ready" : "reload";
    }
    const auto& mount = ship.MountAt(Index());
    if (lamp == "lamp_chamber_unstable") return lit(!mount.guns.Controls().heatLock);
    if (lamp == "lamp_gear_jammed") return lit(mount.traverse.Gears().jammed);
    if (lamp == "lamp_brake_dropped") return lit(mount.traverse.BrakeDropped());
    const auto& barrels = mount.guns.Barrels();
    if (const auto index = Numbered(lamp, "lamp_barrel_locked_"))
        return lit(*index < barrels.size() && barrels[*index].state.locked && mount.guns.Controls().heatLock);
    if (const auto index = Numbered(lamp, "lamp_barrel_stalled_")) return lit(*index < barrels.size() && barrels[*index].stalled);
    if (const auto index = Numbered(lamp, "lamp_barrel_state_")) {
        if (*index >= barrels.size() || barrels[*index].stalled || barrels[*index].state.worn) return {};
        return mount.guns.Phase(*index) == weapons_lab::BarrelPhase::Loaded && barrels[*index].round ? "ready" : "reload";
    }
    return {};
}

std::string_view BenchWiring::Gear(const ShipSimulation& ship) const {
    constexpr std::array<std::string_view, 5> names{"none", "1", "2", "3", "4"};
    if (!Turret()) return names[0];
    const auto& gears = ship.MountAt(Index()).traverse.Gears();
    return gears.disconnected || gears.jammed || gears.active < 0 ? names[0] : names.at(static_cast<std::size_t>(gears.active) + 1);
}

std::string_view BenchWiring::Limit(const ShipSimulation& ship) const { return FireLimitName(ship.LimitOf(station_)); }

std::vector<std::string_view> BenchWiring::Switches() {
    Names names;
    for (const auto& [name, wire] : SwitchTable()) names.push_back(name);
    for (const auto& [cover, control] : kCovers) names.push_back(cover);
    return names;
}

std::vector<std::string_view> BenchWiring::Dials() {
    Names names;
    for (const auto& [name, wire] : DialTable()) if (!wire.onScreen) names.push_back(name);
    return names;
}

std::vector<std::string_view> BenchWiring::ScreenDials() {
    Names names;
    for (const auto& [name, wire] : DialTable()) if (wire.onScreen) names.push_back(name);
    return names;
}

std::vector<std::string_view> BenchWiring::Pushes() {
    Names names;
    for (const auto& [name, wire] : PushTable()) names.push_back(name);
    return names;
}

std::vector<std::string_view> BenchWiring::Gauges() {
    return {"gauge_traverse", "gauge_elevation", "gauge_turret_rpm", "gauge_motor_temp_traverse", "gauge_motor_temp_elevation",
            "gauge_gearbox_temp_traverse", "gauge_gearbox_temp_elevation", "gauge_gear_condition_1", "gauge_gear_condition_2",
            "gauge_gear_condition_3", "gauge_gear_condition_4", "gauge_motor_load", "gauge_distributor_a", "gauge_distributor_b",
            "gauge_distributor_a_temp", "gauge_distributor_b_temp", "gauge_local_reserve", "gauge_hydraulic_pressure",
            "gauge_barrel_temp_1", "gauge_barrel_temp_2", "gauge_barrel_temp_3", "gauge_barrel_condition_1",
            "gauge_barrel_condition_2", "gauge_barrel_condition_3", "gauge_cadence", "gauge_coolant_temp", "gauge_coolant_flow"};
}

std::vector<std::string_view> BenchWiring::Lamps() {
    return {"lamp_chamber_unstable", "lamp_tie_closed", "lamp_gear_jammed", "lamp_brake_dropped", "lamp_load_cut", "lamp_solution_valid",
            "lamp_solution_expired", "lamp_tripped_a", "lamp_tripped_b", "lamp_barrel_locked_1", "lamp_barrel_locked_2",
            "lamp_barrel_locked_3", "lamp_barrel_stalled_1", "lamp_barrel_stalled_2", "lamp_barrel_stalled_3",
            "lamp_barrel_state_1", "lamp_barrel_state_2", "lamp_barrel_state_3", "master_caution"};
}

} // namespace titan
