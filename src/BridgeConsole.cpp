#include "BridgeConsole.hpp"

#include <algorithm>
#include <cmath>
#include <variant>

namespace titan::crew {

void BridgeConsole::Start(Face face, std::size_t origin) {
    origin_ = origin;
    if (origin < bridge::size) station_ = origin;
    selectedId_ = 0;
    Show(face);
}

void BridgeConsole::Show(Face face) {
    face_ = face;
    message_ = {};
    expires_ = 0.;
    Blur();
}

void BridgeConsole::Blur() {
    hover_ = confirm_ = None;
    confirmSeconds_ = 0.;
}

void BridgeConsole::Advance(double seconds) {
    if (!std::isfinite(seconds) || seconds <= 0.) return;
    if ((confirmSeconds_ = std::max(0., confirmSeconds_-seconds)) == 0.) confirm_ = None;
    if ((expires_ = std::max(0., expires_-seconds)) == 0.) message_ = {};
}

HitBox BridgeConsole::Marker(std::size_t i) {
    const auto& station = bridge::stations.at(i);
    const auto& pos = station.seat;
    const double x = 362. + pos.x * 19.45;
    double y = 348. + 15.75 * pos.z;
    if (station.kind == bridge::Kind::Repeater && pos.y == 8.) y += std::copysign(7., pos.z);
    const double w = station.kind == bridge::Kind::Pod ? 36. : 56.;
    return {x-w*.5, y-15., w, 30.};
}

void BridgeConsole::Select(std::size_t i) {
    if (i >= bridge::size) return;
    station_ = i;
    message_ = {};
}

void BridgeConsole::MoveStation(int direction) {
    const auto count = int(bridge::size);
    for (int j=1; j<=count; ++j) {
        const auto i = std::size_t((int(station_)+direction*j+count)%count);
        if (bridge::Deck(i) == Level()) { Select(i); break; }
    }
}

std::size_t BridgeConsole::Row(const Recorder::Index& list) const {
    if (!selectedId_) return 0;
    const auto i = list.Find(selectedId_);
    return i < list.size ? i : 0;
}

void BridgeConsole::ChangeEvent(int offset, const Recorder::Index& list) {
    if (list.size == 0) return;
    const auto i = std::clamp(int(Row(list))+offset, 0, int(list.size)-1);
    selectedId_ = list.At(i)->id;
}

int BridgeConsole::Pick(pxPoint point) const {
    for (int k=Directory; k<=Close; ++k)
        if (buttons[k].Contains(point)) return k;
    if (face_ == Face::Directory) {
        for (int k=Sleep; k<=Channel4; ++k)
            if (buttons[k].Contains(point)) return k;
        for (std::size_t i=0; i<bridge::size; ++i)
            if (Level() == bridge::Deck(i) && Marker(i).Contains(point)) return Station0+int(i);
    } else {
        for (int k=PulseAC; k<=Newer; ++k)
            if (buttons[k].Contains(point)) return k;
        for (int k=Event0; k<=Event5; ++k)
            if (buttons[k].Contains(point)) return k;
    }
    return None;
}

BridgeConsole::Result BridgeConsole::Press(int action, District& d) {
    using namespace electrical;
    const bool armed = confirm_ == action && confirmSeconds_ > 0.;
    confirm_ = None;
    if (action == Directory || action == Diagnostics) {
        Show(action == Directory ? Face::Directory : Face::Diagnostics);
        return Result::Stay;
    }
    if (action == Close) return Result::Close;
    if (action == Habitat) return Result::Habitat;
    auto& net = d.Displays();
    auto& log = d.Log();
    const auto& g = d.Grid();
    if (face_ == Face::Diagnostics) {
        const auto list = log.Entries();
        const auto row = Row(list);
        const auto* event = list.At(row);
        if (action == Power) {
            target_ = event ? bridge::Inspect(*event) : ElectricalStation::Core;
            return Result::Power;
        }
        if (action == PulseAC || action == PulseDC) {
            const bool ac = action == PulseAC;
            if (!g.TestReady(ac ? Rail::AC : Rail::DC) || d.GridControls().request != Command::None) {
                Notice("Test circuit unavailable");
            } else if (!armed) {
                confirm_ = action;
                confirmSeconds_ = 3.;
                message_ = {};
            } else {
                d.GridControls().request = ac ? Command::TestAC : Command::TestDC;
                selectedId_ = 0;
                Notice(ac ? "AC test requested" : "DC test requested");
            }
        } else if (action == Acknowledge && event) log.Acknowledge(event->id);
        else if (action == ReadAll) log.AcknowledgeThrough(log.Serial());
        else if (action == Latest) selectedId_ = 0;
        else if (action == Newer || action == Older) ChangeEvent(action == Older ? pageSize : -pageSize, list);
        else if (action >= Event0 && action <= Event5) {
            if (auto* hit = list.At(row/pageSize*pageSize + action-Event0)) selectedId_=hit->id;
        }
        return Result::Stay;
    }
    if (action >= Station0 && action < End) Select(std::size_t(action-Station0));
    else if (action >= Level0 && action <= Level2 && action-Level0 != Level()) {
        const int level = action-Level0;
        for (std::size_t i=0; i<bridge::size; ++i)
            if (bridge::Deck(i)==level) { Select(i); break; }
    } else if (action >= Channel0 && action <= Channel4 && bridge::Routable(station_)) {
        net.Route(station_, static_cast<bridge::Channel>(action-Channel0));
        Notice(net.Awake(station_) ? "Data source assigned" : "Saved for wake");
    } else if (action == Sleep) net.Toggle(station_);
    else if (action == Find && net.Online(station_,g) && bridge::glassCounts[station_]) {
        net.Identify(station_,g.seconds);
        Notice("Locator on for 5 s");
    } else if (action == WakeAll) net.Wake();
    else if (action == Recall) {
        if (!d.LiftPowered()) Notice("Lift offline");
        else if (d.Busy()) Notice("Lift in transit");
        else Notice(d.CallBridgeLift() ? "Car called to 05" : "Car at deck 05");
    } else if (action == Power || action == Primary) {
        target_ = ElectricalStation::Core;
        if (action == Primary) {
            switch (net.Feed(station_)) {
            case bridge::Channel::Drive: target_=ElectricalStation::Drives; break;
            case bridge::Channel::Habitat: return Result::Habitat;
            case bridge::Channel::Transit: target_=ElectricalStation::Car; break;
            case bridge::Channel::Log: Show(Face::Diagnostics); return Result::Stay;
            default: break;
            }
        }
        return Result::Power;
    }
    return Result::Stay;
}

int BridgeConsole::Shortcut(pixie::Key key, District& d) {
    using K = pixie::Key;
    switch (key) {
    case K::Escape: return Close;
    case K::B: return Directory;
    case K::D: return Diagnostics;
    case K::H: return Habitat;
    case K::G: return Power;
    case K::Enter: case K::KeypadEnter: return face_==Face::Directory ? Primary : Power;
    default: break;
    }
    if (face_ == Face::Diagnostics) {
        switch (key) {
        case K::A: return Acknowledge;
        case K::Num1: return PulseAC;
        case K::Num2: return PulseDC;
        case K::Home: return Latest;
        case K::PageUp: return Newer;
        case K::PageDown: return Older;
        case K::Up: case K::Down: ChangeEvent(key==K::Up?-1:1,d.Log().Entries()); break;
        default: break;
        }
    } else {
        switch (key) {
        case K::Left: case K::Right: MoveStation(key==K::Left?-1:1); break;
        case K::Up: return Level0+(Level()+1)%3;
        case K::Down: return Level0+(Level()+2)%3;
        case K::Space: return Sleep;
        case K::L: return Find;
        case K::C: return Recall;
        case K::Num1: return Channel0;
        case K::Num2: return Channel1;
        case K::Num3: return Channel2;
        case K::Num4: return Channel3;
        case K::Num5: return Channel4;
        default: break;
        }
    }
    return None;
}

BridgeConsole::Result BridgeConsole::Read(const pixie::Input& input, const PanelLayout& layout, District& d) {
    for (const auto& event : input.Events()) {
        if (const auto* move=std::get_if<pixie::MouseMoveEvent>(&event)) {
            hover_ = Pick(layout.Local(move->position));
        } else if (const auto* button=std::get_if<pixie::MouseButtonEvent>(&event);
                   button && button->button==pixie::MouseButton::Left && button->Pressed()) {
            return Press(hover_ = Pick(layout.Local(button->position)),d);
        } else if (const auto* key=std::get_if<pixie::KeyEvent>(&event); key && key->Pressed()) {
            hover_ = None;
            return Press(Shortcut(key->key,d),d);
        }
    }
    return Result::Stay;
}

} // namespace titan::crew
