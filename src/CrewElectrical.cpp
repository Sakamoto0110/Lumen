#include "CrewElectrical.hpp"

#include <algorithm>
#include <cmath>
#include <variant>

namespace titan::crew {
using namespace electrical;

HitBox ElectricalStation::Key(int index, int nkeys) {
    const double width = (315. - (nkeys - 1) * 7.) / nkeys;
    return {801. + index * (width + 7.), 454, width, 49};
}

bool ElectricalStation::Warning(const Meters& g) {
    if (!g.installed) return false;
    return g.reactor != Reactor::Online || g.curtailed || g.shed || g.temperature >= .70 ||
        g.driveHeat >= .68 || g.fuel < .10 || g.Reserve() < .15 ||
        std::ranges::any_of(g.circuits, [](const auto& b) { return b.isolated || b.fraction < .99; }) ||
        std::ranges::any_of(g.feeders, [](const auto& f) { return f.breaker != Breaker::On || f.temperature > 90.; });
}

std::string_view ElectricalStation::Status(const Meters& g, const Policy& order) {
    if (!g.installed) return "Waiting for the ship power link.";
    if (g.reactor == Reactor::Empty) return "Fuel depleted. Only connected banks can supply the link.";
    if (g.reactor == Reactor::Starting) return "Starting on dedicated cells. Keep at least one bank online.";
    if (g.reactor == Reactor::Stalled || g.reactor == Reactor::Standby) {
        if (g.temperature > Engineering::coolToStart) return "Core cooling. Restart is available below 55% heat.";
        if (g.reactor == Reactor::Stalled) return "Thermal stop. Select the reactor to start it again.";
        if (!g.linkLive) return "Bus dark. Reconnect a bank or select the reactor and start.";
        return "Running on stored energy. Select the reactor to restart.";
    }
    if (g.shed) return "Thermal cut. Reduce injection to restore services below 78%.";
    if (g.temperature >= .70) return "Core hot. Reduce injection and watch the heat gauge.";
    if (order.ac == Route::Isolated) return "AC isolated. Select the inverter to restore air, pumps and lift.";
    if (order.dc == Route::Isolated) return "DC isolated. Lighting and bridge displays are offline.";
    if (g.curtailed) return "Power shortfall. Reduce drive demand or release a reserve.";
    if (g.circuits[Id(Circuit::Pumps)].isolated) return "Drain relay open. Select drainage to reconnect.";
    if (g.circuits[Id(Circuit::Bridge)].isolated) return "Display relay open. The portable panel remains available.";
    if (g.circuits[Id(Circuit::Lights)].limited || g.circuits[Id(Circuit::Garden)].limited ||
        g.circuits[Id(Circuit::Bridge)].limited)
        return "DC distributor at capacity. Check cabin and garden demand.";
    if (std::ranges::any_of(g.circuits, [](const auto& b) { return b.limited; }))
        return "Inverter at capacity. Reduce fan or pump speed in Habitat.";
    if (std::ranges::any_of(g.circuits, [](const auto& b) { return b.isolated; }))
        return "A local relay is open. Select the marked service to reconnect.";
    if (std::ranges::any_of(g.circuits, [](const auto& b) { return b.fraction < .99; }))
        return "Service limited. Check the selected feed or restore Auto.";
    if (g.driveHeat >= .68) return "Drives are hot. Lower the order to recover efficiency.";
    if (g.fuel < .10) return "Fuel below 10%. Cruise reduces consumption.";
    if (g.Reserve() < .15) return "Reserve low. Allow banks to recharge before standby.";
    if (g.feeders[0].breaker != Breaker::On || g.feeders[1].breaker != Breaker::On)
        return "One distributor unavailable. Check the transfer path.";
    if (g.feeders[0].temperature > 90. || g.feeders[1].temperature > 90.)
        return "High distributor temperature. Spread services over both feeds.";
    if (order.bank[0] != BankMode::Auto && order.bank[1] != BankMode::Auto)
        return "No automatic reserve. Set one storage bank to Auto.";
    if (g.StorageWatts() > .001 * g.reference) return "Storage is covering the gap as generation ramps up.";
    if (g.StorageWatts() < -.001 * g.reference) return "Surplus generation is recharging the connected banks.";
    return "Demand met. The governor is following the load.";
}

void ElectricalStation::Start() {
    *this = {};
}

void ElectricalStation::Blur() {
    hover_ = confirm_ = pressed_ = Empty;
    keyboard_ = false;
    hold_ = fade_ = 0.;
}

void ElectricalStation::Advance(double seconds) {
    if (!std::isfinite(seconds) || seconds <= 0.) return;
    if ((hold_ = std::max(0., hold_ - seconds)) == 0.) confirm_ = Empty;
    if ((fade_ = std::max(0., fade_ - seconds)) == 0.) pressed_ = Empty;
}

ElectricalStation::Caps ElectricalStation::Controls(const Meters& g, const Policy& policy) const {
    Caps caps;
    const auto add = [&](std::string_view text, bool active = false, bool blocked = false) {
        caps.keys[caps.count++] = {text, active, blocked};
    };
    switch (selected_) {
    case Core: {
        const bool running = g.reactor == Reactor::Online;
        add("-5%", false, policy.injection <= 0 || !running);
        add("+5%", false, policy.injection >= 60 || !running);
        add("Auto", !policy.injection);
        if (running) add(confirm_ == Fourth ? "Confirm" : "Standby");
        else add(g.reactor == Reactor::Starting ? "Starting" : "Start", false,
                 g.reactor == Reactor::Empty || g.reactor == Reactor::Starting || g.temperature > Engineering::coolToStart);
        break;
    }
    case Drives:
        add("-5%", false, policy.drive <= 0);
        add("+5%", false, policy.drive >= 130);
        add("Cruise", policy.drive == Policy{}.drive);
        add("Idle", policy.drive == 0);
        break;
    case StorageA: case StorageB: {
        const auto mode = policy.bank[selected_ - StorageA];
        add("Auto", mode == BankMode::Auto);
        add("Hold", mode == BankMode::Keep);
        add("Isolate", mode == BankMode::Isolated);
        break;
    }
    case Inverter: case Direct: {
        const auto mode = selected_ == Inverter ? policy.ac : policy.dc;
        add("Auto", mode == Route::Auto);
        add("Feed A", mode == Route::A);
        add("Feed B", mode == Route::B);
        add(confirm_ == Fourth ? "Confirm" : "Isolate", mode == Route::Isolated);
        break;
    }
    default: {
        const bool isolated = policy.open[selected_ - Vent];
        add("Connect", !isolated);
        add("Isolate", isolated);
        break;
    }
    }
    return caps;
}

int ElectricalStation::Pick(pxPoint point, const Caps& caps) const {
    for (int i = 0; i < PartCount; ++i) if (parts[i].Contains(point)) return i;
    for (int i = 0; i < caps.count; ++i) if (Key(i, caps.count).Contains(point)) return First + i;
    if (reset.Contains(point)) return Reset;
    if (history.Contains(point)) return Record;
    if (habitat.Contains(point)) return HabitatPage;
    if (exit.Contains(point)) return Exit;
    return Empty;
}

ElectricalStation::Result ElectricalStation::Press(int action, const Meters& g, Policy& policy) {
    if (action == Exit) return Result::Close;
    if (action == Record) return Result::History;
    if (action == HabitatPage) return Result::Habitat;
    const bool armed = Pending() && action == confirm_;
    confirm_ = Empty;
    if (action >= 0 && action < PartCount) {
        selected_ = static_cast<Part>(action);
        cursor_ = 0;
        pressed_ = Empty;
        return Result::Stay;
    }
    if (action == Reset) {
        // Restore the standard policy, never the state of the ship.
        policy = {};
        fade_ = .18;
        pressed_ = action;
        return Result::Stay;
    }
    const auto controls = Controls(g,policy);
    const int i = action - First;
    if (i < 0 || i >= controls.count || controls.keys[i].blocked) return Result::Stay;
    pressed_ = action;
    fade_ = .16;
    cursor_ = i;
    const bool interrupts = action == Fourth &&
        ((selected_ == Core && g.reactor == Reactor::Online) ||
         (selected_ == Inverter && policy.ac != Route::Isolated) ||
         (selected_ == Direct && policy.dc != Route::Isolated));
    if (interrupts && !armed) {
        confirm_ = action;
        hold_ = 3.;
        return Result::Stay;
    }
    switch (selected_) {
    case Core:
        if (i == 3) policy.request = g.reactor == Reactor::Online ? Command::Standby : Command::Start;
        else policy.injection = i == 2 ? 0 : std::clamp(policy.injection + (i == 0 ? -5 : 5),0,60);
        break;
    case StorageA: case StorageB:
        policy.bank[selected_ - StorageA] = std::array{BankMode::Auto,BankMode::Keep,BankMode::Isolated}[i];
        break;
    case Drives:
        policy.drive = i == 3 ? 0 : i == 2 ? Policy{}.drive : std::clamp(policy.drive + (i == 0 ? -5 : 5),0,130);
        break;
    case Inverter: case Direct:
        (selected_ == Inverter ? policy.ac : policy.dc) =
            std::array{Route::Auto,Route::A,Route::B,Route::Isolated}[i];
        break;
    default:
        policy.open[selected_ - Vent] = i == 1;
        break;
    }
    return Result::Stay;
}

ElectricalStation::Result ElectricalStation::Read(const pixie::Input& input, const PanelLayout& layout, District& district) {
    using K = pixie::Key;
    auto& policy = district.GridControls();
    const auto& grid = district.Grid();
    for (const auto& event : input.Events()) {
        int action = Empty;
        const auto keys = Controls(grid,policy);
        if (const auto* move = std::get_if<pixie::MouseMoveEvent>(&event)) {
            keyboard_ = false;
            hover_ = Pick(layout.Local(move->position),keys);
        } else if (const auto* button = std::get_if<pixie::MouseButtonEvent>(&event);
                   button && button->button == pixie::MouseButton::Left && button->Pressed()) {
            keyboard_ = false;
            action = hover_ = Pick(layout.Local(button->position),keys);
            if (action == Empty) confirm_ = Empty;
        } else if (const auto* key = std::get_if<pixie::KeyEvent>(&event); key && key->Pressed()) {
            keyboard_ = true;
            hover_ = Empty;
            switch (key->key) {
            case K::Up: action = (int(selected_) + PartCount - 1) % PartCount; break;
            case K::Down: action = (int(selected_) + 1) % PartCount; break;
            case K::Left: case K::Right:
                cursor_ = (cursor_ + keys.count + (key->key == K::Left ? -1 : 1)) % keys.count;
                confirm_ = Empty;
                break;
            case K::Enter: case K::KeypadEnter: action = First + cursor_; break;
            case K::R: action = Reset; break;
            case K::D: action = Record; break;
            default: break;
            }
        }
        if (action == Empty) continue;
        const auto result = Press(action,grid,policy);
        if (result != Result::Stay) return result;
        // A double click reported in one fixed update cannot confirm a shutdown.
        if (Pending() || policy.request != Command::None) break;
    }
    return Result::Stay;
}

} // namespace titan::crew
