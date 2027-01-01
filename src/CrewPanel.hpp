#pragma once

#include "CrewHud.hpp"

#include <array>
#include <string>
#include <string_view>

namespace titan::crew {

struct HitBox {
    double x,y,w,h;
    bool Contains(pxPoint p) const { return p.x>=x && p.x<x+w && p.y>=y && p.y<y+h; }
};

// Both instrument layouts operate the same plant. Hit boxes, shortcut hints,
// states and simulated lamp-test output have a single owner per instrument.
class Switchboard {
public:
    enum Action : int {
        None=-1, Rack, Flow, Cameras, Plant, Exit, Panorama, Hide, Previous, Next,
        Bright, Dim, Reserve, Power, Stairs, Lamps, Inlet, Fill, Link, Drain, Recover, Ack,
        Ceiling, Release, Crew, Lounge, Hall, Single, Double, AllRooms,
        FanSlow, FanNormal, FanFast, PumpLow, PumpNormal, PumpHigh, Night, Cycle, Day,
        SeeAir, SeeWater, SeeGarden, Lens0, End=Lens0+static_cast<int>(kLenses.size()), Grid
    };
    static constexpr int count=12;
    static constexpr double width=1160, height=650;

    void Start(District& d,bool resume);
    void Visit(District& d,District::Station station);
    void Stop(District& d);
    Action Pick(pxPoint p) const;
    Action Shortcut(pixie::Key key) const;
    void Use(Action selected,District& district,pxVec3 feet);
    // The physical board exposes all direct actions together. It has no
    // page changes between selecting a target and confirming a fill.
    void Direct(Action selected,District& d,pxVec3 feet);
    std::string_view Notice(const District& d) const {
        return d.Systems().Time()<expires_?std::string_view(notice_):std::string_view{};
    }
    void Draw(const Panel& p,const District& d) const;
    void Hover(Action action) { hover_=action; }
    std::string_view Name() const { return page_==Rack?"Rack":page_==Flow?"Flow":page_==Plant?"Plant":"Views"; }
    bool Watching() const { return page_==Cameras; }
    bool Residential() const { return Watching() && kLenses[lens_].title.starts_with("00"); }
private:
    struct State {
        std::string_view hint;
        std::string title, readout;
        pxColorRgba ink;
        bool on=false, disabled=false;
    };
    static HitBox Area(Action id, Action page);
    static State Explain(Action id,const District& d);
    static bool Shown(Action id,Action page);
    void Change(Action page,District& district);
    void Apply(Action id,District& d,pxVec3 feet);
    void Message(std::string text,const District& d);
    void Keycap(const Panel& p,const District& d,Action id) const;
    void DrawRack(const Panel& p,const District& d) const;
    void DrawFlow(const Panel& p,const District& d) const;
    void DrawPlant(const Panel& p,const District& d) const;
    void DrawViews(const Panel& p,const District& d) const;
    void DrawStatus(const Panel& p,const District& d) const;

    std::string notice_;
    double expires_=0,pressed_=0;
    Action page_=Rack, hover_=None, touch_=None;
    int lens_=4;
};

} // namespace titan::crew
