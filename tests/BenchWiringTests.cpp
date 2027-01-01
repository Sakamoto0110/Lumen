// Every control, gauge and lamp of the next console, against the ship. No model and no engine: only the names.

#include "BenchWiring.hpp"
#include "TitanAssetData.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using titan::BenchWiring;
using titan::Station;

constexpr double kStep = 1.0 / 60.0;
const titan::WeaponGeometry kStarboard{{1100.0, 0.0, -920.0}, {0.0, 0.0, -1.0}, {0.0, -1.0, 0.0},
                                       titan::Unit({-0.55238, 0.0, -0.833592})};
constexpr titan::BigGunSetup kGun{-30, 30, 2, 40, 5, -5, 50};

void Check(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

class Bench {
public:
    Bench() {
        const titan::AxisSetup traverse{titan_asset::kTraverseMassKg, titan_asset::kTraverseInertia, titan_asset::kTraversePowerWatts,
                                        titan_asset::kTraverseTorque, 188.0, titan_asset::kTurretReduction, 0.8, -180, 180};
        auto elevation = traverse;
        elevation.lowDegrees = -30;
        elevation.highDegrees = 25;
        const titan::MountSetup main{traverse, elevation, {}, {3, 6, 1800}}, front{traverse, elevation, {}, {1, 2, 24}};
        titan::ShipSetup setup{{main, main, front, front}, 0.007};
        titan::AddTwoDistributors(setup);
        const std::vector contacts{titan::ContactTrack{.positionKm = {12'000, 700, 8'000}, .velocityKmPerSecond = {3, 0, 2}}};
        ship.Reset(setup, contacts);
        ship.ConfigureWeapon(Station::MainStarboard, kStarboard);
        for (const auto gun : {Station::RearGun, Station::TopGun}) {
            ship.ConfigureGun(gun, kGun);
            ship.Submit(titan::ToggleGunInstallation{gun});
        }
        Run(kStep);
    }
    void Run(double seconds, const BenchWiring::Hand& hand = {}) {
        for (int step = 0; step < std::max(1L, std::lround(seconds / kStep)); ++step) {
            ship.Step(wiring.Orders(hand, ship), kStep);
            wiring.Watch(ship);
        }
    }
    void Put(std::string_view control, std::string_view position) {
        wiring.Put(control, position, ship);
        Run(kStep);
    }
    void Push(std::string_view control) {
        wiring.Push(control, ship);
        Run(kStep);
    }
    void OpenCovers() {
        for (const auto name : BenchWiring::Switches()) if (name.starts_with("guard_")) Put(name, "open");
    }
    std::string At(std::string_view control) const { return std::string(wiring.Position(control, ship)); }
    std::string Lamp(std::string_view lamp) const { return std::string(wiring.Lamp(lamp, ship)); }

    titan::ShipSimulation ship;
    BenchWiring wiring;
};

void CheckEverySwitchAndDial() {
    for (const auto station : {Station::MainStarboard, Station::FrontPort, Station::TopGun}) {
        Bench bench;
        bench.wiring.Select(station);
        bench.OpenCovers();
        for (const auto name : BenchWiring::Switches()) {
            // These need something from the ship first, and have checks of their own.
            if (name == "station_select" || name == "lock_mode" || name.starts_with("guard_") || name == "secondary_guard") continue;
            if (!bench.wiring.Works(name, bench.ship)) continue;
            for (const auto position : BenchWiring::Positions(name)) {
                // A reset is not a place to stay, and a front gun has one barrel to cool first.
                if (position == "reset" || (station == Station::FrontPort && (position == "barrel_2" || position == "barrel_3"))) continue;
                bench.Put(name, position);
                Check(bench.At(name) == position, std::string(name) + " did not reach " + std::string(position));
            }
            bench.Put(name, BenchWiring::Positions(name).front());
        }
        auto dials = BenchWiring::Dials();
        for (const auto name : BenchWiring::ScreenDials()) dials.push_back(name);
        for (const auto name : dials) {
            if (!bench.wiring.Works(name, bench.ship)) continue;
            for (const double value : {0.0, 0.5, 1.0}) {
                bench.wiring.Turn(name, value, bench.ship);
                bench.Run(kStep);
                const auto got = bench.wiring.Value(name, bench.ship);
                Check(got && std::abs(*got - value) < 1e-6, std::string(name) + " did not turn");
            }
        }
    }
    Bench bench;
    for (const auto* name : {"reload_speed", "return_speed"}) {
        Check(!bench.wiring.Value(name, bench.ship), "The loaders do not start on AUTO");
        bench.wiring.Turn(name, 0.7, bench.ship);
        bench.Run(kStep);
        Check(bench.wiring.Value(name, bench.ship).has_value(), "A loader's dial stayed on AUTO");
        bench.wiring.Turn(name, std::nullopt, bench.ship);
        bench.Run(kStep);
        Check(!bench.wiring.Value(name, bench.ship), "A loader's dial did not go back to AUTO");
    }
    bench.wiring.Turn("cadence", std::nullopt, bench.ship);
    bench.Run(kStep);
    Check(bench.wiring.Value("cadence", bench.ship).has_value(), "The cadence has an AUTO it should not have");
}

void CheckBusDials() {
    using titan::BusPart;
    Check(BenchWiring::ScreenDials().size() == 1 + titan::kBusPartCount, "A part of the bus has no dial");
    for (const double factor : {0.0, 0.5, 1.0, 4.0, 20.0})
        Check(std::abs(BenchWiring::BusFactor(BenchWiring::BusPlace(factor)) - factor) < 1e-9, "The scale of the bus does not read back");

    Bench bench;
    Check(*bench.wiring.Value("bus_release", bench.ship) == 0.0 && !bench.wiring.Value("bus_recoil", bench.ship), "The bus does not start nominal");
    bench.wiring.Turn("bus_release", 1.0, bench.ship);
    bench.Run(kStep);
    Check(bench.ship.Bus().Release() == titan::BusControl::kMaxRelease && BenchWiring::BusFactorOf("bus_recoil", bench.ship) == titan::BusControl::kMaxRelease,
          "The release did not take every part with it");
    bench.wiring.Turn("bus_recoil", BenchWiring::BusPlace(2.0), bench.ship);
    bench.Run(kStep);
    Check(std::abs(bench.ship.Bus().Factor(BusPart::Recoil) - 2.0) < 1e-9 && bench.ship.Bus().Factor(BusPart::Cooling) == titan::BusControl::kMaxRelease,
          "A part was not tuned on its own");
    // The bus is the whole ship's: another station shows the same.
    bench.wiring.Select(Station::TopGun);
    Check(bench.wiring.Works("bus_release", bench.ship) && std::abs(BenchWiring::BusFactorOf("bus_recoil", bench.ship) - 2.0) < 1e-9,
          "The bus changed with the station");
    bench.wiring.Turn("bus_recoil", std::nullopt, bench.ship);
    bench.Run(kStep);
    Check(!bench.wiring.Value("bus_recoil", bench.ship) && bench.ship.Bus().Factor(BusPart::Recoil) == titan::BusControl::kMaxRelease,
          "A part did not go back to following the release");
}

// Faster loaders make the station's maximum go up, so the needle still has room above.
void CheckCadenceNeedle() {
    const auto firing = [](double release) {
        Bench bench;
        bench.OpenCovers();
        bench.Put("master_arm", "armed");
        bench.wiring.Turn("cadence", 1.0, bench.ship);
        bench.wiring.Turn("projectile_speed", 0.0, bench.ship);
        bench.ship.Submit(titan::ReleaseBus{release});
        bench.Run(40.0, {.fire = true});
        return std::pair{bench.ship.MountAt(0).guns.RoundsPerMinute(), *bench.wiring.Reading("gauge_cadence", bench.ship)};
    };
    const auto nominal = firing(1.0), released = firing(8.0);
    Check(released.first > 2.0 * nominal.first && released.second > nominal.second && released.second <= 100.0,
          "The cadence needle does not follow a released bus, or leaves its scale");
}

void CheckCameraMagnification() {
    Bench bench;
    const auto stops = BenchWiring::Positions("camera_mag");
    Check(stops.size() == 31, "Camera MAG needs 1x and all thirty multiples of 10x");
    for (std::size_t index = 0; index < stops.size(); ++index) {
        const int factor = index == 0 ? 1 : static_cast<int>(index) * 10;
        const auto name = "mag_" + std::to_string(factor);
        Check(stops[index] == name && bench.At("camera_mag") == name && bench.wiring.CameraMag() == factor,
              "The camera magnification does not match " + name);
        bench.Put("camera_mag", bench.wiring.Next("camera_mag", bench.ship));
    }
    Check(bench.wiring.CameraMag() == 1, "One click past 300x did not return to 1x");
    bench.Put("camera_mag", "mag_130");
    bench.Put("camera_mag", "mag_135");
    Check(bench.wiring.CameraMag() == 130 && bench.wiring.CameraOffset() == 0,
          "An invalid MAG position changed the setting or selected another camera");
    bench.Push("camera_next");
    Check(bench.wiring.CameraMag() == 130 && bench.wiring.CameraOffset() == 1,
          "Changing the camera changed the MAG selector");
}

void CheckCoversAndService() {
    Bench bench;
    bench.Put("master_arm", "armed");
    Check(bench.At("master_arm") == "safe" && bench.wiring.Covered("master_arm"), "A switch moved under its closed cover");
    bench.Put("guard_master_arm", "open");
    bench.Put("master_arm", "armed");
    Check(bench.At("master_arm") == "armed", "The guns were not armed");
    bench.Put("guard_master_arm", "closed");
    Check(bench.At("master_arm") == "armed", "Closing the cover moved the switch");

    // Each station keeps its own settings, and the panel follows.
    bench.Put("station_select", "main_left");
    Check(bench.wiring.Selected() == Station::MainPort && bench.At("master_arm") == "safe", "The panel did not follow the station");
    bench.Put("station_select", "main_right");
    Check(bench.At("master_arm") == "armed", "A station forgot its settings");

    Check(!bench.wiring.Works("weapon_extend", bench.ship) && !bench.wiring.Works("fire_secondary", bench.ship),
          "Something without a use here is in service");
    bench.Put("station_select", "top");
    Check(bench.wiring.Works("weapon_extend", bench.ship) && !bench.wiring.Works("cadence", bench.ship) &&
          !bench.wiring.Works("overload", bench.ship) && !bench.wiring.Works("repair", bench.ship), "The top gun has a turret's controls");
    bench.Put("weapon_extend", "extend");
    bench.Run(10.0);
    Check(bench.ship.GunAt(Station::TopGun).Extended() && bench.wiring.Reading("gauge_elevation", bench.ship).has_value(),
          "The top gun did not come out");
    // A second control for the same command is the same command.
    bench.Push("stick_page__2");
    Check(bench.wiring.MainPage() == BenchWiring::Page::AuxiliaryCamera, "A second control does not work like the first");
}

void CheckAShotFromTheBench() {
    // From the contact to the result, with nothing but what is on the bench.
    Bench bench;
    bench.Run(14.0);
    bench.wiring.Hat("hat_contact", 0, 1, bench.ship);
    bench.Run(kStep);
    Check(bench.ship.Director().Target().has_value(), "The hat did not pick a contact");
    bench.wiring.Hat("hat_contact", -1, 0, bench.ship);
    bench.Run(4.0);
    Check(bench.At("radar_mode") == "track" && bench.Lamp("lamp_solution_valid") == "on", "There is no solution");
    bench.Push("stick_lock");
    bench.Push("stick_lock");
    Check(bench.At("lock_mode") == "solution", "The stick did not lock the solution");
    bench.Run(90.0);
    bench.Put("guard_master_arm", "open");
    Check(bench.wiring.Limit(bench.ship) == "SAFE", "The line does not say why it is not firing");
    bench.Put("master_arm", "armed");
    bench.Run(1.0);
    Check(bench.Lamp("lamp_barrel_state_1") == "ready", "The barrel is not ready");
    bench.Run(kStep, {.fire = true});
    bench.Run(1.0);
    Check(bench.ship.Director().Rounds().size() == 3 && bench.Lamp("lamp_barrel_state_1") == "reload", "The trigger did not fire");
    bench.Run(40.0);
    Check(bench.ship.Director().LastImpact().has_value(), "The shot had no result");

    // Who it is.
    bench.wiring.Hat("hat_contact", 1, 0, bench.ship);
    bench.wiring.Hat("hat_camera", 0, -1, bench.ship);
    bench.Run(8.0);
    Check(bench.At("camera_target") == "follow" && bench.ship.Contacts().File(1)->read && bench.ship.Contacts().File(1)->seen,
          "The contact was not read and seen from the sticks");
}

void CheckFaults() {
    Bench bench;
    Check(bench.Lamp("master_caution").empty(), "The caution is lit on a sound ship");
    bench.ship.Submit(titan::FailDistributor{0});
    bench.Run(2.0);
    Check(bench.Lamp("lamp_tripped_a") == "on" && bench.Lamp("lamp_tripped_b").empty() && bench.Lamp("lamp_tie_closed") == "on" &&
          bench.Lamp("master_caution") == "on" && bench.At("distributor_a") == "on", "Losing a distributor does not show");
    bench.Push("stick_ack");
    Check(bench.Lamp("master_caution").empty() && bench.Lamp("lamp_tripped_a") == "on", "Acknowledging hid the fault, or did not work");
    // Another fault lights it again.
    bench.Put("guard_coupling", "open");
    bench.Put("coupling", "disconnected");
    Check(bench.Lamp("lamp_brake_dropped") == "on" && bench.Lamp("master_caution") == "on" && bench.wiring.Gear(bench.ship) == "none",
          "A new fault did not light the caution");
    bench.Push("master_caution");
    bench.Put("coupling", "connected");
    bench.Put("coupling", "disconnected");
    Check(bench.Lamp("master_caution") == "on", "A fault that came back is not a new one");

    bench.Put("guard_distributor_a", "open");
    bench.Put("distributor_a", "reset");
    Check(bench.Lamp("lamp_tripped_a").empty() && bench.At("distributor_a") == "on", "The distributor was not reset");
    bench.Put("shed_radar", "cut");
    Check(bench.Lamp("lamp_load_cut") == "on", "A cut load does not show");
    bench.Put("guard_barrel_heat_lock", "open");
    bench.Put("barrel_heat_lock", "unlocked");
    Check(bench.Lamp("lamp_chamber_unstable") == "on", "An unlocked chamber does not read as unstable");
}

void CheckNeedlesAndScreens() {
    Bench bench;
    for (const auto gauge : BenchWiring::Gauges()) {
        const auto value = bench.wiring.Reading(gauge, bench.ship);
        Check(value && std::isfinite(*value), std::string(gauge) + " reads nothing at a main turret");
    }
    bench.Run(12.0, {.traverse = 1});
    Check(*bench.wiring.Reading("gauge_turret_rpm", bench.ship) > 20.0 && *bench.wiring.Reading("gauge_motor_load", bench.ship) > 1.0 &&
          bench.wiring.Gear(bench.ship) != "none", "The needles do not move with the turret");
    bench.wiring.Counter().traverse = 1.0;
    bench.Run(3.0, {.traverse = 1});
    Check(*bench.wiring.Reading("gauge_turret_rpm", bench.ship) == 0.0, "The left stick does not hold the turret");
    // A front gun has one barrel, and the big guns have no gears.
    bench.wiring.Select(Station::FrontPort);
    Check(bench.wiring.Reading("gauge_barrel_temp_1", bench.ship) && !bench.wiring.Reading("gauge_barrel_temp_2", bench.ship) &&
          bench.wiring.Counter().traverse == 0.0, "A front gun reads as if it had three barrels");
    bench.wiring.Select(Station::RearGun);
    Check(!bench.wiring.Reading("gauge_gear_condition_1", bench.ship) && !bench.wiring.Reading("gauge_traverse", bench.ship) &&
          *bench.wiring.Reading("gauge_local_reserve", bench.ship) == 100.0, "A stowed gun shows a turret's readings");

    using Page = BenchWiring::Page;
    bench.Push("display_main_layout");
    Check(bench.wiring.MainIsSplit() && bench.wiring.PageOf(0) == Page::TargetCamera, "The main screen did not split");
    bench.Push("display_main_quarter");
    bench.Put("display_page_main", "log_power");
    Check(bench.wiring.QuarterPage(1) == Page::LogPower && bench.wiring.QuarterPage(0) == Page::TargetCamera &&
          bench.wiring.MainPage() == Page::MainCamera, "The page went to the wrong quarter");
    bench.Push("display_main_layout");
    Check(bench.wiring.PageOf(0) == Page::MainCamera, "Joining the screen lost its page");
}

} // namespace

void CheckBenchWiring() {
    CheckEverySwitchAndDial();
    CheckBusDials();
    CheckCadenceNeedle();
    CheckCameraMagnification();
    CheckCoversAndService();
    CheckAShotFromTheBench();
    CheckFaults();
    CheckNeedlesAndScreens();
}
