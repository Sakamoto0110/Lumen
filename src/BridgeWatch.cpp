#include "BridgeWatch.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace titan::crew {
namespace {
using Watch=BridgeWatch;
using Book=BridgeReports;
using namespace electrical;

double Ratio(double n,double scale) { return scale>0.?n/scale:0.; }

Watch::Reading Output(double watts,std::array<std::string,2> other,bool warning) {
    const auto power=Book::Watts(watts);
    const auto length=power.find(' ');
    const auto unit=power.ends_with("TW")?"TW":power.ends_with("GW")?"GW":
                    power.ends_with("MW")?"MW":power.ends_with("kW")?"kW":"W";
    return {power.substr(0,length),unit,std::move(other),warning};
}

std::optional<pxPoint> Intersect(const Book::Glass& plane,const pixie::Ray3D& ray,double& depth) {
    const auto normal=glm::cross(plane.right,plane.up);
    const double side=glm::dot(normal,ray.direction);
    if (side>=-1.e-8) return {};
    const double t=glm::dot(normal,plane.center-ray.origin)/side;
    if (t<=.01 || t>=depth) return {};
    const auto delta=ray.origin+t*ray.direction-plane.center;
    const double x=glm::dot(delta,plane.right)/glm::dot(plane.right,plane.right);
    const double y=glm::dot(delta,plane.up)/glm::dot(plane.up,plane.up);
    if (std::abs(x)>=1. || std::abs(y)>=1.) return {};
    depth=t;
    return pxPoint{(1.+x)*.5,(1.-y)*.5};
}
} // namespace

BridgeWatch::Planes BridgeWatch::Geometry(const pxMat4& mount,std::span<const CdcScreenBinding> faces) {
    Planes out{};
    for (const auto& face:faces) {
        const auto it=std::ranges::find(ids,face.node.id);
        if (it==ids.end()) continue;
        const auto& r=face.right;
        const auto& u=face.up;
        const auto m=mount*face.node.modelTransform;
        const auto right=pxVec3(m*pxVec4(r[0],r[1],r[2],0.))*(face.widthMeters*.5);
        const auto up=pxVec3(m*pxVec4(u[0],u[1],u[2],0.))*(face.heightMeters*.5);
        const auto normal=glm::normalize(glm::cross(right,up));
        out[it-ids.begin()]={pxVec3(m[3])+normal*.005,right,up,Book::Count};
    }
    const pxVec3 up=glm::normalize(pxVec3(0,.24,-.20)),right{1,0,0};
    const auto normal=glm::cross(right,up);
    const auto wall=glm::normalize(pxVec3(0,.74,-.16));
    for (const int hand:{-1,1}) {
        const auto center=pxVec3(hand*3.694,1.04,-.42)+wall*.433+glm::cross(right,wall)*.059;
        out[hand<0?RoutePanel:LevelPanel]={pxVec3(mount*pxVec4(center,1.)),
            pxVec3(mount*pxVec4(right*.326,0.)),pxVec3(mount*pxVec4(wall*.191,0.)),Book::Count};
    }
    for (int i=0;i<4;++i) {
        const auto center=pxVec3(0,.80,-.22)+(i<2?-.368:.368)*right+
                          (i%2==0?.252:.160)*up+.049*normal;
        out[KeyPrev+i]={pxVec3(mount*pxVec4(center,1.)),pxVec3(mount*pxVec4(right*.069,0.)),
                         pxVec3(mount*pxVec4(up*.0385,0.)),Book::Count};
    }
    for (int i=0;i<int(keys.size());++i) {
        const auto center=pxVec3(keys[i].x,.80,-.22)+up*.154+.058*normal;
        const double half=i>=3 && i<7?.083:.103;
        out[FirstSwitch+i]={pxVec3(mount*pxVec4(center,1.)),pxVec3(mount*pxVec4(right*half,0.)),
                             pxVec3(mount*pxVec4(up*.058,0.)),Book::Count};
    }
    const auto slope=glm::normalize(pxVec3(0.,.38,-1.));
    for (int i=0;i<4;++i) {
        const auto center=pxVec3(-.462+pitch*i,.822,-.059);
        out[FirstPreset+i]={pxVec3(mount*pxVec4(center,1.)),pxVec3(mount*pxVec4(right*.090,0.)),
                            pxVec3(mount*pxVec4(slope*.052,0.)),Book::Count};
    }
    return out;
}

BridgeWatch::Hit BridgeWatch::HitAt(Face face,pxPoint local) const {
    if (face==Grid) {
        if (enlarged_!=Slots) return {open.Contains(local)?Inspect:Home,enlarged_};
        for (int i=0;i<4;++i)
            if (tiles[i].Contains(local)) return {Expand,Slot(i)};
    } else if (face==Touch) {
        for (int i=0;i<4;++i)
            if (shortcuts[i].Contains(local)) return {links[i]};
    } else if (face>=FirstPreset && face<Faces) return {Preset,Slots,face-FirstPreset};
    else if (face>=FirstSwitch && face<FirstPreset) return {Setting,Slots,face-FirstSwitch};
    else if (face>=KeyPrev && face<FirstSwitch) return {caps[face-KeyPrev]};
    else if (face==RoutePanel) return {Distribution};
    else if (face==LevelPanel) return {Levels};
    else if (face==Ribbon) return {Log};
    else if (face==Meter) return {Inspect,Dial};
    else if (face==West) return {Inspect,Left};
    else if (face==East) return {Inspect,Right};
    else if (face==Tray) return {Inspect,Shelf};
    return {};
}

BridgeWatch::Hit BridgeWatch::Pick(const Planes& planes,const pxMat4& mount,const pixie::Ray3D& ray) const {
    double nearest=4.;
    Hit found{};
    for (int i=0;i<Faces;++i) {
        if (const auto uv=Intersect(planes[i],ray,nearest))
            found=HitAt(Face(i),{uv->x*glass[i].w,uv->y*glass[i].h});
    }
    for (const auto& p:Book::Glasses(mount)) {
        if (p.slot==Book::Main || p.slot==Book::Services) continue;
        const auto uv=Intersect(p,ray,nearest);
        if (!uv) continue;
        switch (p.slot) {
        case Book::Storage: found={uv->y<.55?BankA:BankB}; break;
        case Book::Digest: found={Inspect,Summary}; break;
        case Book::Output: found={Distribution}; break;
        case Book::Heat: found={Cooling}; break;
        case Book::PlantLamps: found={uv->x<.5?Distribution:CoreHeat}; break;
        case Book::CrewLamps: found={uv->x<.5?Ventilation:Levels}; break;
        default: found={Log}; break;
        }
    }
    return found;
}

bool BridgeWatch::WingKey::Lit(const District& d) const {
    if (local==Switchboard::Lamps) return d.Systems().LampTest();
    if (local==Switchboard::Bright) return d.Systems().Lighting()==LightingMode::Normal;
    if (local==Switchboard::Dim) return d.Systems().Lighting()==LightingMode::Quiet;
    if (local!=Switchboard::None) return d.FanSetting()==choice;
    const auto& policy=d.GridControls();
    if (part==ElectricalStation::Direct) return int(policy.dc)==choice;
    if (part==ElectricalStation::Inverter) return int(policy.ac)==choice;
    return int(policy.bank[part-ElectricalStation::StorageA])==choice;
}

void BridgeWatch::WingKey::Use(District& d,Switchboard& board,pxVec3 feet) const {
    if (!d.Displays().Online(bridge::main,d.Grid())) return;
    if (local!=Switchboard::None) { board.Direct(local,d,feet); return; }
    // Use the distribution panel's own choices. Never offer an isolate or
    // a shutdown on a wing switch. Do not disturb the full panel's focus.
    ElectricalStation selector;
    selector.Press(part,d.Grid(),d.GridControls());
    selector.Press(ElectricalStation::First+choice,d.Grid(),d.GridControls());
}

BridgeWatch::Reading BridgeWatch::Read(Page page,const District& d) {
    using namespace electrical;
    const auto& g=d.Grid();
    const auto& h=d.Systems();
    const auto& log=d.Log();
    const auto percent=Book::Percent;
    const auto watts=Book::Watts;
    const auto pct=[](double value){return std::format("{:.0f}",value*100.);};
    switch (page) {
    case Fusion:
        return Output(g.output,{watts(g.generationLimit),percent(g.fuel)},g.reactor!=Reactor::Online || g.curtailed);
    case Drives:
        return {pct(g.thrust),"%",{std::format("{}%",d.GridControls().drive),percent(g.driveHeat)},
                g.driveHeat>=.68 || g.curtailed};
    case Air:
        return {std::format("{:.0f}",d.FanSpeed()),"rpm",
                {percent(g.Service(Circuit::Air)),watts(g.circuits[Id(Circuit::Air)].delivered)},g.Service(Circuit::Air)<.99};
    case Transit:
        return {std::format("{:+.1f}",d.Elevation()),"m",
                {!d.LiftPowered()?"Offline":d.Busy()?"Moving":"Ready",h.ShaftDry()?"Dry":"Isolated"},!d.LiftPowered()};
    case Heat:
        return {pct(g.temperature),"%",{percent(g.wear),std::string(Book::State(g))},g.temperature>=.70};
    case Ship: {
        const double time=Ratio(g.fuel,g.fuelRate);
        const auto estimate=g.fuelRate<=0.?"—":time>359999.?">99 h":bridge::Clock(time);
        return {pct(g.fuel),"%",{estimate,percent(g.Reserve())},g.fuel<.10 || g.Reserve()<.15};
    }
    case Power:
        return Output(g.delivered,{watts(g.rails[Id(Rail::AC)].watts),watts(g.rails[Id(Rail::DC)].watts)},
                      g.curtailed || !g.linkLive);
    case Water:
        return {std::format("{:.2f}",h.Peak()),"m",
                {!h.Pumping()?"Idle":h.PumpSupply()>.01?"Active":"Offline",std::format("{:.0f} m³",h.ReserveVolume())},
                h.Peak()>1.28 || (h.Pumping() && h.PumpSupply()<.99)};
    case Alerts: {
        const auto* last=log.Latest();
        return {std::to_string(log.Unread()),"",{std::to_string(log.ActiveCount()),
                last?std::string(PowerRecorder::Label(last->kind)):"Clear"},log.ActiveCount()>0};
    }
    case Storage:
        return {pct(g.Reserve()),"%",{percent(g.banks[0].Fraction()),percent(g.banks[1].Fraction())},g.Reserve()<.15};
    case Garden: {
        const int minute=int(60.*d.GardenHour())%1440;
        return {pct(d.Sun()),"%",{percent(g.Service(Circuit::Garden)),std::format("{:02}:{:02}",minute/60,minute%60)},
                g.Service(Circuit::Garden)<.99};
    }
    case Screens: {
        const auto off=d.Displays().Sleeping();
        return {std::to_string(g.DisplaysOn()?bridge::size-off:0),"",{std::to_string(off),
                percent(g.Service(Circuit::Bridge))},g.Service(Circuit::Bridge)<.99};
    }
    default: return {};
    }
}

double BridgeWatch::Fraction(Page page,const District& d) {
    const auto& g=d.Grid();
    switch (page) {
    case Fusion: return Ratio(g.output,g.generationLimit);
    case Drives: return g.thrust;
    case Air: return d.FanSpeed()/37.;
    case Transit: return (d.Elevation()+16.)/36.;
    case Heat: return g.temperature;
    case Ship: return g.fuel;
    case Power: return Ratio(g.delivered,g.linkLimit);
    case Water: return d.Systems().Peak()/Habitat::ceiling;
    case Alerts: return double(d.Log().Unread())/electrical::PowerRecorder::retained;
    case Storage: return g.Reserve();
    case Garden: return d.Sun();
    case Screens: return g.DisplaysOn()?1.-double(d.Displays().Sleeping())/bridge::size:0.;
    default: return 0.;
    }
}

BridgeWatch::Details BridgeWatch::Source(Page page) {
    using E=ElectricalStation;
    using enum Destination;
    switch (page) {
    case Drives: return {Electrical,E::Drives};
    case Transit: return {Electrical,E::Car};
    case Air: return {Destination::Habitat,E::Vent,Switchboard::Plant};
    case Garden: return {Destination::Habitat,E::Grow,Switchboard::Plant};
    case Water: return {Destination::Habitat,E::Drain,Switchboard::Flow};
    case Alerts: return {Diagnostics,E::Display};
    case Screens: return {Destination::Directory,E::Display};
    case Storage: return {Electrical,E::StorageA};
    case Power: return {Electrical,E::Direct};
    default: return {Electrical,E::Core};
    }
}

void BridgeWatch::Sample(const District& d) {
    if (!d.Grid().installed) { count_=0; sampledAt_=-1.; return; }
    const double now=d.Grid().seconds;
    if (now<sampledAt_ || now-sampledAt_>=2.*secondsPerSample) count_=0;
    if (count_ && now-sampledAt_+1.e-7<secondsPerSample) return;
    latest_=(latest_+1)%samples;
    for (int i=0;i<Pages;++i) history_[latest_][i]=Fraction(Page(i),d);
    count_=std::min(count_+1,samples);
    sampledAt_=now;
}

double BridgeWatch::Ago(Page page,int i) const {
    return i>=0 && i<count_?history_[(latest_+samples-i)%samples][page]:0.;
}

void BridgeWatch::Advance(double seconds) {
    if (!(seconds>0.) || !std::isfinite(seconds)) return;
    if (pressTime_>0. && (pressTime_-=seconds)<=0.) ++revision_;
    if (!note_.empty() && (noteTime_-=seconds)<=0.) { note_={}; ++revision_; }
}

void BridgeWatch::Blur() {
    HoverAt({});
    wheel_=0.;
    wheelSlot_=Slots;
    highlight_=-1;
    if (pressTime_>0.) { pressTime_=0.; ++revision_; }
}

void BridgeWatch::Toggle() {
    Blur();
    active_=!active_;
    ++revision_;
}

void BridgeWatch::AtBay(int bay) {
    if (bay==bay_) return;
    if (bay_==1 && focus_<=Summary) centerFocus_=focus_;
    bay_=bay;
    focus_=bay==0?Left:bay==2?Right:enlarged_!=Slots?enlarged_:centerFocus_;
    Blur();
    ++revision_;
}

void BridgeWatch::CaptionFor(std::string_view note) {
    note_=note;
    noteTime_=1.6;
    ++revision_;
}

void BridgeWatch::HoverAt(Hit hit) {
    if (hit==hover_) return;
    hover_=hit;
    if (hit.slot!=wheelSlot_) { wheelSlot_=Slots; wheel_=0.; }
    ++revision_;
}

void BridgeWatch::Change(const Layout& next) {
    if (next==current_) return;
    undo_[head_]=current_;
    head_=(head_+1)%depth;
    used_=std::min(depth,used_+1);
    current_=next;
    note_={};
    ++revision_;
}

void BridgeWatch::Assign(Slot slot,Page page) {
    auto next=current_;
    next.assignment.at(slot)=page;
    focus_=slot;
    Change(next);
}

void BridgeWatch::Restore() {
    if (!used_) { CaptionFor("No changes yet"); return; }
    head_=(head_+depth-1)%depth;
    current_=undo_[head_];
    --used_;
    CaptionFor("Layout restored");
}

void BridgeWatch::Cycle(Slot slot,int delta) {
    if (slot>=Slots || !delta) return;
    Assign(slot,Page((int(On(slot))+Pages+delta%Pages)%Pages));
}

bool BridgeWatch::Scroll(Hit hit,double delta) {
    if (hit.slot==Slots || !std::isfinite(delta) || delta==0.) return false;
    if (wheelSlot_!=hit.slot) { wheel_=0.; wheelSlot_=hit.slot; }
    wheel_=std::clamp(wheel_-delta,-double(Pages-1),double(Pages-1));
    const auto steps=int(wheel_);
    wheel_-=steps;
    if (steps) Cycle(hit.slot,steps);
    return true;
}

BridgeWatch::Details BridgeWatch::Press(Hit hit) {
    if (hit.action==None) return {};
    pressed_=hit.action;
    pressedKey_=hit.key;
    pressTime_=.14;
    if (hit.slot<Slots) focus_=hit.slot;
    ++revision_;
    switch (hit.action) {
    case Expand: if (hit.slot<=D) enlarged_=hit.slot; break;
    case Home: enlarged_=Slots; break;
    case Inspect: return Source(On(focus_));
    case Index: highlight_=int(On(focus_)); return {Destination::Picker};
    case Previous: case Next: Cycle(focus_,hit.action==Next?1:-1); break;
    case Undo: Restore(); break;
    case Preset:
        if (hit.key>=0 && hit.key<4)
            Choose(hit.key==3?(HasSaved()?recall:stored):Pages+hit.key);
        break;
    case Habitat: return {Destination::Habitat};
    case Log: return {Destination::Diagnostics};
    case Directory: return {Destination::Directory};
    case BankA: return {Destination::Electrical,ElectricalStation::StorageA};
    case BankB: return {Destination::Electrical,ElectricalStation::StorageB};
    case Cooling: return {Destination::Electrical,ElectricalStation::Drives};
    case Distribution: return Source(Power);
    case Ventilation: return Source(Air);
    case Levels: return Source(Water);
    case CoreHeat: return Source(Heat);
    default: break;
    }
    return {};
}

int BridgeWatch::OptionAt(pxPoint cursor) {
    for (int i=0;i<choices;++i) if (Choice(i).Contains(cursor)) return i;
    return -1;
}

bool BridgeWatch::Choose(int i) {
    if (i<0 || i>=choices) return false;
    if (i>=firstSlot) {
        focus_=Slot(i-firstSlot);
        if (focus_<=D && enlarged_!=Slots) enlarged_=focus_;
        highlight_=On(focus_);
        ++revision_;
        return false;
    }
    if (i<Pages) Assign(focus_,Page(i));
    else if (i<stored) { Change(layouts[i-Pages]); enlarged_=Slots; CaptionFor(layoutNames[i-Pages]); }
    else if (i==stored) { saved_=current_; CaptionFor("Layout saved"); }
    else if (i==recall) {
        if (!saved_) return false;
        Change(*saved_);
        enlarged_=Slots;
        CaptionFor("Layout recalled");
    } else if (i==revert) {
        if (!CanUndo()) return false;
        Restore();
    }
    return true;
}
} // namespace titan::crew
