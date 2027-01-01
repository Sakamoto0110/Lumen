#pragma once

#include "BridgeReports.hpp"

namespace titan::crew::bridge {

struct Reading {
    std::string_view label;
    std::string value;
    double fraction;
    bool warning = false;
};

using Readings = std::array<Reading, 4>;

inline std::string Clock(double seconds) {
    const auto n = static_cast<long long>(std::max(0., seconds));
    return std::format("{:02}:{:02}:{:02}",n/3600,n/60%60,n%60);
}

inline Readings Read(Channel channel, const District& d) {
    using namespace electrical;
    const auto& g = d.Grid();
    const auto& h = d.Systems();
    const auto pct = BridgeReports::Percent;
    const auto watts = BridgeReports::Watts;
    const auto load = [&](std::size_t board) {
        const auto& q = g.rails[board];
        return q.rated > 0. ? q.watts / q.rated : 0.;
    };
    const auto& log = d.Log();
    const auto* event = log.Latest();
    const auto wet = h.Peak();
    switch (channel) {
    case Channel::Supply:
        return {{{"Reserve",pct(g.Reserve()),g.Reserve(),g.Reserve()<.15},
                 {"AC load",watts(g.rails[0].watts),load(0),!g.rails[0].live || load(0)>.95},
                 {"DC load",watts(g.rails[1].watts),load(1),!g.rails[1].live || load(1)>.95},
                 {"Output",watts(g.output),g.generationLimit>0. ? g.output/g.generationLimit : 0.,g.curtailed}}};
    case Channel::Drive:
        return {{{"Thrust",pct(g.thrust),g.thrust,g.driveHeat>.68},
                 {"Drive heat",pct(g.driveHeat),g.driveHeat,g.driveHeat>.68},
                 {"Fuel",pct(g.fuel),g.fuel,g.fuel<.1},
                 {"Drive load",watts(g.driveWatts),g.reference>0. ? g.driveWatts/(1.8*g.reference) : 0.,g.curtailed}}};
    case Channel::Habitat:
        return {{{"Air",std::format("{:.0f} rpm",d.FanSpeed()),d.FanSpeed()/37.,g.Service(Circuit::Air)<.99},
                 {"Water",std::format("{:.2f} m",wet),wet/Habitat::ceiling,wet>.1},
                 {"Pumps",!h.Pumping()?"Idle":h.PumpSupply()>.01?"Active":"Offline",h.Pumping()?h.PumpSupply():0.,
                   h.Pumping() && h.PumpSupply()<.99},
                 {"Garden",pct(d.Sun()),d.Sun(),g.Service(Circuit::Garden)<.99}}};
    case Channel::Transit:
        return {{{"Lift A",!d.LiftPowered()?"Offline":d.Busy()?"Moving":"Ready",d.LiftPowered()?1.:0.,!d.LiftPowered()},
                 {"Level",std::format("{:+.1f} m",d.Elevation()),(d.Elevation()+16.)/36.},
                 {"Shaft",h.ShaftDry()?"Clear":"Isolated",h.ShaftDry()?1.:0.,!h.ShaftDry()},
                 {"Stairs",h.FullStairs()?"Full":"Short",1.}}};
    default:
        return {{{"Active",std::to_string(log.ActiveCount()),double(log.ActiveCount())/4.,log.ActiveCount()>0},
                 {"Unread",std::to_string(log.Unread()),double(log.Unread())/PowerRecorder::retained},
                 {"Last",event?std::string(PowerRecorder::Label(event->kind)):"Clear",event?1.:0.,event && event->active},
                 {"Display",pct(g.Service(Circuit::Bridge)),g.Service(Circuit::Bridge),!g.DisplaysOn()}}};
    }
}

// One source for the side label, event description and diagram jump.
inline std::string_view Side(const electrical::PowerRecorder::Event& e) {
    return !e.Local() ? "Link" : e.rail == electrical::Rail::AC ? "AC" : "DC";
}

inline ElectricalStation::Part Inspect(const electrical::PowerRecorder::Event& e) {
    using S = ElectricalStation;
    if (e.source != electrical::Circuit::Count) return static_cast<S::Part>(int(S::Vent)+int(e.source));
    if (e.Local()) return e.rail == electrical::Rail::AC ? S::Inverter : S::Direct;
    return S::Core;
}
} // namespace titan::crew::bridge
