#pragma once

#include "ServiceReadings.hpp"

#include <array>
#include <bitset>
#include <optional>
#include <span>
#include <string>

namespace titan::crew {

// One operator, one session. Nothing in this object can issue orders to a
// subsystem. All panels observe the same district, including intentional copies.
class BridgeWatch {
public:
    enum Page : int {
        Fusion, Drives, Air, Transit, Heat, Ship, Power, Water, Alerts, Storage, Garden, Screens, Pages
    };
    enum Slot : int { A, B, C, D, Dial, Summary, Left, Right, Shelf, Slots };
    enum class Destination { Stay, Directory, Electrical, Habitat, Diagnostics, Picker };
    enum Action : int {
        None=-1, Expand, Inspect, Index, Previous, Next, Undo, Distribution, Habitat, Log,
        Directory, BankA, BankB, Cooling, Home, Setting, Preset, Ventilation, Levels, CoreHeat, ActionCount
    };
    struct Hit {
        Action action=None;
        Slot slot=Slots;
        int key=-1;
        bool operator==(const Hit&) const=default;
    };
    struct Details {
        Destination where=Destination::Stay;
        ElectricalStation::Part part=ElectricalStation::Core;
        Switchboard::Action page=Switchboard::Rack;
    };
    struct Layout {
        std::array<Page,Slots> assignment;
        bool operator==(const Layout&) const=default;
    };
    static constexpr std::array<Layout,3> layouts{{
        {{Fusion, Drives, Air, Transit, Heat, Ship, Power, Water, Alerts}},
        {{Power, Storage, Fusion, Heat, Drives, Alerts, Screens, Air, Ship}},
        {{Air, Water, Transit, Garden, Storage, Screens, Alerts, Heat, Power}}
    }};
    static constexpr std::array<std::string_view,3> layoutNames{"Bridge","Plant","Habitat"};
    static constexpr std::array<std::string_view,Slots> names{
        "A","B","C","D","E","F","Left","Right","Shelf"
    };
    static constexpr std::array<std::string_view,Pages> titles{
        "Fusion","Drives","Air","Lift","Heat","Ship","Power","Water","Alerts","Storage","Garden","Displays"
    };
    static constexpr std::array<std::string_view,ActionCount> verbs{
        "Expand","Inspect","Pages","Previous","Next","Undo","Power","Habitat","Log",
        "Directory","Storage A","Storage B","Thermal","Return","Set","Layout","Air plant","Water flow","Core heat"
    };

    // The first seven rectangles are backed by authored model nodes. The
    // station case carries the two end panels and the physical keycaps.
    enum Face : int { Grid, Meter, West, East, Tray, Ribbon, Touch, RoutePanel, LevelPanel,
                      KeyPrev, KeyNext, KeyIndex, KeyUndo, FirstSwitch, FirstPreset=FirstSwitch+16,
                      Faces=FirstPreset+4 };
    static constexpr std::array<std::string_view,RoutePanel> ids{
        "camera_main","radar","camera_aux_left","camera_aux_right","thermal_metrics","status","systems"
    };
    static constexpr std::array<HitBox,Faces> glass=[] {
        std::array<HitBox,Faces> result{{
            {0,1520,896,504},{904,1520,504,504},{0,2032,576,324},{584,2032,576,324},
            {1168,2032,520,280},{0,2364,1664,73},{1416,1520,600,300},
            {0,2450,520,304},{528,2450,520,304},
            {1416,1828,136,76},{1560,1828,136,76},{1704,1828,136,76},{1848,1828,136,76}
        }};
        for (int i=0;i<16;++i)
            result[FirstSwitch+i]={1056.+240.*(i%4),2450.+108.*(i/4),i>=3 && i<7?145.:183.,101.};
        for (int i=0;i<4;++i) result[FirstPreset+i]={i*258.,2764.,246.,120.};
        return result;
    }();
    using Mask=std::bitset<Faces>;
    using Glass=BridgeReports::Glass;
    using Planes=std::array<Glass,Faces>;
    static Planes Geometry(const pxMat4& mount,std::span<const CdcScreenBinding> faces);
    static constexpr std::array<HitBox,4> tiles{{
        {6,6,438,242},{452,6,438,242},{6,256,438,242},{452,256,438,242}
    }};
    static constexpr std::array<HitBox,4> shortcuts{{
        {8,8,288,138},{304,8,288,138},{8,154,288,138},{304,154,288,138}
    }};
    static constexpr std::array<Action,4> links{Distribution,Log,Habitat,Directory};
    static constexpr std::array<Action,4> caps{Previous,Next,Index,Undo};
    static constexpr HitBox pad{1720,2070,287,95};
    static constexpr double pitch=.193;
    struct WingKey {
        std::string_view group,label;
        double x;
        ElectricalStation::Part part;
        int choice;
        Switchboard::Action local=Switchboard::None;
        bool Lit(const District& d) const;
        void Use(District& d,Switchboard& board,pxVec3 feet) const;
    };
    static constexpr std::array<WingKey,FirstPreset-FirstSwitch> keys{{
        {"DC","Auto",-3.935,ElectricalStation::Direct,0},
        {"DC","Feed A",-3.683,ElectricalStation::Direct,1},
        {"DC","Feed B",-3.431,ElectricalStation::Direct,2},
        {"Bank A","Auto",-3.147,ElectricalStation::StorageA,0},
        {"Bank A","Hold",-2.957,ElectricalStation::StorageA,1},
        {"Bank B","Auto",-2.743,ElectricalStation::StorageB,0},
        {"Bank B","Hold",-2.553,ElectricalStation::StorageB,1},
        {"AC","Auto",-2.169,ElectricalStation::Inverter,0},
        {"AC","Feed A",-1.917,ElectricalStation::Inverter,1},
        {"AC","Feed B",-1.665,ElectricalStation::Inverter,2},
        {"Air","Low",1.665,ElectricalStation::Vent,0,Switchboard::FanSlow},
        {"Air","Normal",1.917,ElectricalStation::Vent,1,Switchboard::FanNormal},
        {"Air","High",2.169,ElectricalStation::Vent,2,Switchboard::FanFast},
        {"Light","Work",2.495,ElectricalStation::Cabin,0,Switchboard::Bright},
        {"Light","Quiet",2.725,ElectricalStation::Cabin,1,Switchboard::Dim},
        {"Lamps","Test",3.911,ElectricalStation::Display,0,Switchboard::Lamps}
    }};
    static constexpr HitBox open{631,403,242,78};
    static constexpr int stored=Pages+3, recall=stored+1, revert=recall+1, exit=revert+1;
    static constexpr int firstSlot=exit+1, choices=firstSlot+Slots;
    static constexpr HitBox Choice(int i) {
        if (i>=firstSlot) {
            const int slot=i-firstSlot;
            if (slot<=Summary) return {370.+slot*55.,47,48,47};
            return {700.+(slot-Left)*89.,47,82,47};
        }
        if (i==exit) return {997,47,113,45};
        if (i>=Pages) return {48.+(i-Pages)*178.,522,168,66};
        return {48.+(i%4)*268.,156.+(i/4)*104.,257,94};
    }

    // A compact tile holds one headline with a unit. A full page has space
    // for the two companion values and a history in the same unit.
    struct Reading {
        std::string value;
        std::string_view unit;
        std::array<std::string,2> other;
        bool attention=false;
    };
    struct Caption {
        std::string_view primary, first, second;
    };
    static constexpr std::array<Caption,Pages> labels{{
        {"Output","Ceiling","Fuel left"},{"Thrust","Order","Heat"},{"Fan","Supply","Draw"},
        {"Car height","Lift A","Shaft"},{"Core heat","Wear","Reactor"},{"Fuel left","At this rate","Reserve"},
        {"DC link","AC load","DC load"},{"High water","Pump","Reserve"},{"Unread","Active","Latest"},
        {"Stored","Bank A","Bank B"},{"Grow light","Supply","Local time"},{"Online","Sleeping","Supply"}
    }};
    static Reading Read(Page page,const District& d);
    static double Fraction(Page page,const District& d);
    static Details Source(Page page);

    static constexpr int samples=61;
    static constexpr double secondsPerSample=.5;
    void Sample(const District& d);
    int Available() const { return count_; }
    double Ago(Page page,int i) const;
    bool Active() const { return active_; }
    void Toggle();
    Page On(Slot slot) const { return current_.assignment.at(slot); }
    const Layout& Arrangement() const { return current_; }
    Slot Focus() const { return focus_; }
    Slot Enlarged() const { return enlarged_; }
    Hit Hover() const { return hover_; }
    Action Held() const { return pressTime_>0.?pressed_:None; }
    int HeldKey() const { return Held()==Setting?pressedKey_:-1; }
    int HeldPreset() const { return Held()==Preset?pressedKey_:-1; }
    std::string_view PresetLabel(int i) const {
        return i<3?layoutNames.at(i):HasSaved()?"Mine":"Save";
    }
    int Highlight() const { return highlight_; }
    bool CanUndo() const { return used_>0; }
    bool HasSaved() const { return saved_.has_value(); }
    bool Saved() const { return saved_ && current_==*saved_; }
    std::uint64_t Revision() const { return revision_; }
    std::string_view Notice() const { return note_; }
    void Advance(double seconds);
    void Blur();
    void AtBay(int bay);
    void HoverAt(Hit target);
    Hit HitAt(Face face,pxPoint local) const;
    Hit Pick(const Planes& planes,const pxMat4& mount,const pixie::Ray3D& ray) const;
    void Cycle(Slot slot,int delta);
    bool Scroll(Hit target,double delta);
    Details Press(Hit hit);
    void Highlight(int i) { highlight_=i; }
    static int OptionAt(pxPoint cursor);
    bool Choose(int i);

private:
    void Change(const Layout& next);
    void CaptionFor(std::string_view note);
    void Assign(Slot slot,Page page);
    void Restore();
    static constexpr int depth=16;
    std::array<Layout,depth> undo_{};
    int head_=0,used_=0;
    Layout current_=layouts[0];
    std::optional<Layout> saved_;
    Slot focus_=Summary, enlarged_=Slots, wheelSlot_=Slots;
    Slot centerFocus_=Summary;
    int bay_=1;
    Hit hover_{};
    Action pressed_=None;
    double pressTime_=0.,wheel_=0.,noteTime_=0.;
    int highlight_=-1,pressedKey_=-1;
    bool active_=true;
    std::string_view note_{};
    std::uint64_t revision_=0;
    std::array<std::array<double,Pages>,samples> history_{};
    int latest_=0,count_=0;
    double sampledAt_=-1.;
};

} // namespace titan::crew
