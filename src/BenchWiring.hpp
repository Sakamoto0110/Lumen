#pragma once

// What every control, gauge and lamp of the next console means, by the names of its contract
// (assets/cdc_console_v3/REQUIREMENTS.md). It knows the ship and nothing of the model or the engine, so a test can
// go through all of it.
//
// A control always shows what the ship is set to. When the station changes, or a stick changes the same setting, the
// control on the panel moves by itself. What belongs to the console alone, such as the page of a screen or an open
// cover, stays here.

#include "sim/AutoFire.hpp"
#include "sim/ShipSimulation.hpp"

#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace titan {

class BenchWiring {
public:
    enum class Page {
        MainCamera, AuxiliaryCamera, TargetCamera, TargetData, FiringData, GearSetup, LogWeapons, LogPower, LogCooling, LogHull
    };
    static constexpr std::size_t kPageCount = 10;
    static const char* PageName(Page page);

    Station Selected() const { return station_; }
    void Select(Station station) { station_ = station; }
    // Gauges give a weapon's elevation from the ship's level, and the simulation counts it from its rest.
    void SetRestElevation(Station station, double degrees) { restElevation_.at(static_cast<std::size_t>(station)) = degrees; }

    // A control that does nothing at this station, or not yet, is out of service.
    bool Works(std::string_view control, const ShipSimulation& ship) const;
    // Under a closed cover, a control cannot be touched. Covers are switches too: "closed" and "open".
    bool Covered(std::string_view control) const;

    // The scale of the bus's dials, from 0 to 1. It is wider near the nominal share, where a small change matters more.
    static double BusPlace(double factor);
    static double BusFactor(double place);
    // How much energy one of those dials gives now, times nominal, whether or not it follows the release.
    static double BusFactorOf(std::string_view control, const ShipSimulation& ship);

    std::string_view Position(std::string_view control, const ShipSimulation& ship) const; // a switch's, or a cover's
    void Put(std::string_view control, std::string_view position, ShipSimulation& ship);
    // Where one click takes a switch: the next position, and back to the first after the last.
    std::string_view Next(std::string_view control, const ShipSimulation& ship) const;
    // Where a dial stands, from 0 to 1. Nothing: on AUTO.
    std::optional<double> Value(std::string_view control, const ShipSimulation& ship) const;
    void Turn(std::string_view control, std::optional<double> value, ShipSimulation& ship);
    void Push(std::string_view control, ShipSimulation& ship);
    void Hat(std::string_view control, int across, int up, ShipSimulation& ship);

    // The sticks. The right one springs back, so it is given every step. The left one stays where it is put.
    struct Hand {
        int traverse = 0;
        int elevation = 0;
        bool fire = false;
    };
    Counterweight& Counter() { return counter_[static_cast<std::size_t>(station_)]; }
    const std::array<Counterweight, kStationCount>& Counters() const { return counter_; }
    const Counterweight& CounterOf(Station station) const { return counter_.at(static_cast<std::size_t>(station)); }
    AutoFire& Automatic() { return automatic_; }
    const AutoFire& Automatic() const { return automatic_; }
    ShipOrders Orders(const Hand& hand, const ShipSimulation& ship) const;

    // After every step of the ship: what is wrong now, for the master caution.
    void Watch(const ShipSimulation& ship);

    // What a needle shows, in the units of its scale. Nothing: it rests below its scale.
    std::optional<double> Reading(std::string_view gauge, const ShipSimulation& ship) const;
    // How a lamp is lit: "on", "ready", "reload", or nothing for off.
    std::string_view Lamp(std::string_view lamp, const ShipSimulation& ship) const;
    std::string_view Gear(const ShipSimulation& ship) const; // "none", or "1" to "4"
    std::string_view Limit(const ShipSimulation& ship) const; // why the weapon is not firing

    // The screens. `screen`: 0 for the main one, and 1 to 5.
    static std::optional<std::size_t> ScreenNumber(std::string_view face); // nothing for a screen that keeps its job
    bool MainIsSplit() const { return split_; }
    std::size_t Quarter() const { return quarter_; }
    Page MainPage() const { return pages_[0]; }
    Page QuarterPage(std::size_t quarter) const { return quarters_.at(quarter); }
    Page PageOf(std::size_t screen) const { return screen == 0 && split_ ? quarters_[quarter_] : pages_.at(screen); }
    int CameraOffset() const { return camera_; }
    int CameraMag() const { return cameraMagStop_ == 0 ? 1 : static_cast<int>(cameraMagStop_) * 10; }
    int RadarScale() const { return scale_; }
    bool KeepsExpired() const { return keepExpired_; }

    // Every name it answers to, for a model to be checked against.
    static std::vector<std::string_view> Switches();
    static std::vector<std::string_view> Dials();
    static std::vector<std::string_view> ScreenDials(); // on a page of a screen, and not on the model
    static std::vector<std::string_view> Pushes();
    static std::vector<std::string_view> Gauges();
    static std::vector<std::string_view> Lamps();
    static std::span<const std::string_view> Positions(std::string_view control); // of a switch or a cover

private:
    struct Switch;
    struct Dial;
    static const std::map<std::string_view, Switch>& SwitchTable();
    static const std::map<std::string_view, Dial>& DialTable();
    static const std::map<std::string_view, void (*)(BenchWiring&, ShipSimulation&)>& PushTable();
    static std::string_view Plain(std::string_view control) { return control.substr(0, control.find("__")); }
    std::size_t Index() const { return static_cast<std::size_t>(station_); }
    bool Turret() const { return Index() < kMountCount; }
    static std::set<std::string> Faults(const ShipSimulation& ship);

    Station station_ = Station::MainStarboard;
    std::array<double, kStationCount> restElevation_{};
    std::array<Counterweight, kStationCount> counter_{};
    AutoFire automatic_;
    std::set<std::string, std::less<>> open_; // covers
    std::array<Page, 6> pages_{Page::MainCamera, Page::TargetData, Page::LogWeapons, Page::LogHull, Page::LogPower, Page::LogCooling};
    std::array<Page, 4> quarters_{Page::TargetCamera, Page::MainCamera, Page::TargetData, Page::FiringData};
    bool split_ = false;
    std::size_t quarter_ = 0;
    int camera_ = 0;
    std::size_t cameraMagStop_ = 0;
    int scale_ = 8;
    bool keepExpired_ = true;
    std::set<std::string> faults_;       // now
    std::set<std::string> acknowledged_; // of those
};

} // namespace titan
