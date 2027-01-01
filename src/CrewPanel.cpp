#include "CrewPanel.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <utility>

namespace titan::crew {
namespace {
using P=Panel;
using H=Habitat;
using Key=pixie::Key;
using Color=pxColorRgba;
using A=Switchboard::Action;

constexpr Color backing{10,19,29}, bezel{43,57,70}, dark{6,14,21}, face{30,46,59};
constexpr Color subtle{124,150,167}, pale{209,220,223}, brass{240,194,123};
constexpr Color green{111,235,191}, blue{109,204,247}, alert{255,134,104};
constexpr std::array<Key,12> keys{Key::B,Key::N,Key::U,Key::L,Key::J,Key::T,
                                  Key::I,Key::F,Key::V,Key::P,Key::R,Key::A};

constexpr std::array<HitBox,6> top{{
    {365,13,121,42},{492,13,121,42},{619,13,121,42},{746,13,99,42},{1000,13,139,42},{851,13,143,42}
}};
constexpr std::array plantKeys{Key::A,Key::S,Key::D, Key::J,Key::K,Key::L, Key::Z,Key::X,Key::C};

void Recess(const P& p,HitBox r,Color fill) {
    p.Box(r.x,r.y,r.w,r.h,bezel);
    p.Box(r.x,r.y,r.w,r.h-2,dark);
    p.Box(r.x+2,r.y+3,r.w-4,r.h-6,fill);
}

void Lamp(const P& p,double x,double y,Color color,bool on) {
    // Rectangular diffusers remain legible at low output resolutions.
    p.Box(x-3,y-3,21,14,dark);
    if(on) {
        p.Box(x-2,y-2,19,12,{color.r,color.g,color.b,75});
        p.Box(x,y,15,8,color);
        p.Box(x+2,y+1,11,2,{255,251,237,152});
    } else p.Box(x,y,15,8,bezel);
}

void FlatKey(const P& p,HitBox r,std::string_view text,Color ink,bool active,bool hover,double font=16) {
    p.Box(r.x,r.y,r.w,r.h,hover?P::paper:active?ink:P::line);
    p.Box(r.x+1,r.y+1,r.w-2,r.h-2,active?Color{28,64,73}:face);
    p.Text(text,r.x+r.w*.5,r.y+r.h*.5,font,active || hover?ink:pale,.5);
}

double Fraction(const District& d,H::Cell c) {
    return std::clamp(d.Systems().Level(c)/((c==H::Single || c==H::Double)?H::ceiling:H::maxLevel),0.,1.);
}
bool Lit(const H& h) { return !h.Unread(true) || std::fmod(h.Time(),1.55)<1.02; }
std::string LevelText(double depth) { return std::format("{:.2f} m",depth); }
} // namespace

void Switchboard::Start(District& district,bool resume) {
    notice_.clear();
    expires_=pressed_=0;
    Change(resume?page_:Rack,district);
}

void Switchboard::Visit(District& d,District::Station station) {
    using enum District::Station;
    switch (station) {
    case Air: case Mechanical: case Garden: Change(Plant,d); break;
    case Equipment: Change(Cameras,d); break;
    case Water: Change(Flow,d); break;
    default: break;
    }
}

void Switchboard::Stop(District& district) {
    district.Watch(-1);
    district.Systems().CancelArm();
    hover_=touch_=None;
}

void Switchboard::Change(Action page,District& d) {
    if (page_!=page) d.Systems().CancelArm();
    page_=page;
    d.Watch(Watching()?lens_:-1);
    hover_=touch_=None;
}

bool Switchboard::Shown(Action id,Action page) {
    if (id==None || id>=End) return false;
    if (id<=Panorama) return true;
    if (page==Cameras) return id<=Next || id>=Lens0 || id==Release;
    if (page==Plant) return id>=FanSlow && id<Lens0;
    if (id<Bright) return false;
    if (page==Rack) return id<=Ack;
    return id>=Inlet && id<=AllRooms;
}

HitBox Switchboard::Area(Action id,Action page) {
    if (id==Grid) return {200,13,143,42};
    if (id>=Rack && id<=Panorama) return top[id];
    if (id==Hide) return {240,13,108,42};
    if (id==Previous) return {19,611,76,32};
    if (id==Next) return {1066,611,76,32};
    if (id>=Lens0+10) return {101.+(id-Lens0-10)*120.,611.,115.,32.};
    if (id>=Lens0) return {19.+(id-Lens0)*112.7,574.,108.,32.};
    if (id>=SeeAir) return {952,165.+(id-SeeAir)*161.,154.,52.};
    if (id>=FanSlow) {
        const int k=id-FanSlow;
        return {478.+(k%3)*148.,165.+(k/3)*161.,141.,52.};
    }
    if (id==Release && page==Cameras) return {864,520,278,38};
    if (id>=Ceiling && id<=Crew) return {847,240.+(id-Ceiling)*51.,262,43};
    if (id>=Lounge) {
        constexpr std::array<HitBox,5> cells{{
            {46,180,198,195},{323,180,198,195},{614,129,180,124},
            {614,305,180,124},{46,393,198,39}
        }};
        return cells[id-Lounge];
    }
    if (page==Flow) return {28.+(id-Inlet)*185.,476,177,88};
    const int k=id-Bright;
    return {30.+(k/3)*279.,278.+(k%3)*97.,263,89};
}

Switchboard::Action Switchboard::Pick(pxPoint p) const {
    if (!Watching() && Area(Grid,page_).Contains(p)) return Grid;
    for (int i=Rack; i<End; ++i) {
        const auto id=static_cast<Action>(i);
        if (Watching() && id==Release && !Residential()) continue;
        if (Shown(id,page_) && Area(id,page_).Contains(p)) return id;
    }
    return None;
}

Switchboard::Action Switchboard::Shortcut(Key key) const {
    if (key==Key::Num1) return Rack;
    if (key==Key::Num2) return Flow;
    if (key==Key::Num3) return Cameras;
    if (key==Key::Num4) return Plant;
    if (key==Key::Tab) return Panorama;
    if (key==Key::O && (Residential() || page_==Flow)) return Release;
    if (key==Key::H && page_==Flow) return Ceiling;
    if (key==Key::K && page_==Flow) return Crew;
    if (page_==Plant) {
        for (int i=FanSlow;i<=Day;++i)
            if (key==plantKeys[i-FanSlow]) return static_cast<Action>(i);
        return None;
    }
    if (Watching()) {
        if (key==Key::Left) return Previous;
        if (key==Key::Right) return Next;
        if (key==Key::F2) return Hide;
        return None;
    }
    for (int i=0;i<count;++i) {
        const auto id=static_cast<Action>(Bright+i);
        if (keys[i]==key && Shown(id,page_)) return id;
    }
    return None;
}

void Switchboard::Message(std::string text,const District& d) {
    notice_=std::move(text);
    expires_=d.Systems().Time()+2.05;
}

void Switchboard::Use(Action id,District& d,pxVec3 feet) {
    if (!Shown(id,page_) || (id==Release && Watching() && !Residential())) return;
    Apply(id,d,feet);
}

void Switchboard::Direct(Action id,District& d,pxVec3 feet) {
    if (id>=Bright && id<SeeAir) Apply(id,d,feet);
}

void Switchboard::Apply(Action id,District& d,pxVec3 feet) {
    auto& h=d.Systems();
    touch_=id;
    pressed_=h.Time()+.145;
    expires_=0;
    if (id<=Plant) { Change(id,d); return; }
    if (id>=SeeAir && id<Lens0) {
        lens_=std::array{15,14,17}[id-SeeAir];
        Change(Cameras,d);
        return;
    }
    if (id>=FanSlow && id<=Day) {
        if (id<=FanFast) d.FanSetting(id-FanSlow);
        else if (id<=PumpHigh) h.PumpSetting(id-PumpLow);
        else d.GardenSetting(id-Night);
        return;
    }
    if (id>=Lens0 || id==Previous || id==Next) {
        const int n=static_cast<int>(kLenses.size());
        lens_=id>=Lens0?id-Lens0:(lens_+(id==Next?1:n-1))%n;
        d.Watch(lens_);
        return;
    }
    if (id>=Lounge && id<=AllRooms) {
        const auto cell=static_cast<H::Cell>(id-Lounge);
        if (!h.Choose(cell)) Message("Stop the inlet or let recovery finish first",d);
        return;
    }
    if (id>=Bright && id<=Ack && Explain(id,d).disabled) {
        Message(h.Recovery()?"Recovery is draining all rooms":"Stop the inlet to change rooms",d);
        return;
    }
    switch (id) {
    case Ceiling:
        if (!h.SetCeiling(!h.ToCeiling())) Message(h.CabinSelected()?
            "Stop the inlet to change the fill height":"Ceiling fill is available in Cabin A or B",d);
        break;
    case Crew:
        if (!d.StationCrew(feet)) Message("Select a room and clear the dry promenade first",d);
        else h.CancelArm();
        break;
    case Release:
        if (h.Recovery()) Message("Wait for recovery to finish",d);
        else if (!h.HoldDoor(h.Inlet(),!h.Held(h.Inlet())))
            Message(page_==Cameras?"Choose one door":"Select a cabin or Commons",d);
        break;
    case Bright: h.SetLight(LightingMode::Normal); break;
    case Dim: h.SetLight(LightingMode::Quiet); break;
    case Reserve: h.SetLight(LightingMode::Emergency); break;
    case Power:
        d.PowerLift(!d.LiftCommanded());
        if (!h.ShaftDry() && d.SupplyOn()) Message("Lift isolated until the promenade drains",d);
        else if (d.Busy()) Message("Lift will finish the current trip",d);
        break;
    case Stairs:
        if (d.Locate(feet)==Location::Stairs)
            Message("Leave Stair A before changing the route",d);
        else d.CompactStairs(h.FullStairs());
        break;
    case Lamps: h.Lamps(); break;
    case Inlet: h.NextInlet(); break;
    case Fill:
        if(h.Armed()<=0. || h.Armed()<H::confirmation-.24) h.Fill();
        break;
    case Link: h.Connect(); break;
    case Drain: h.Pump(); break;
    case Recover: h.Restore(); break;
    case Ack: h.Acknowledge(d.SupplyOn()); break;
    default: break;
    }
}

Switchboard::State Switchboard::Explain(Action id,const District& d) {
    const auto& h=d.Systems();
    const bool busy=h.Recovery();
    const auto mode=h.Lighting();
    const auto lighting=[&](std::string_view key,const char* title,LightingMode code,Color color) {
        return State{key,title,code==mode?"Selected":"Standby",color,code==mode};
    };
    switch (id) {
    case Bright: return lighting("B","Work lights",LightingMode::Normal,P::paper);
    case Dim: return lighting("N","Quiet hours",LightingMode::Quiet,blue);
    case Reserve: return lighting("U","Emergency",LightingMode::Emergency,alert);
    case Power: return {"L","Lift A",!d.LiftCommanded()?"Power off":!h.ShaftDry()?"Isolated":d.Busy()?"In transit":!d.SupplyOn()?"Check AC":"Powered",
                        d.LiftPowered()?green:alert,d.SupplyOn()};
    case Stairs: return {"J","Stair A",h.FullStairs()?"Full  10 + 8":"Short  4 + 4",blue,h.FullStairs()};
    case Lamps: return {"T","Lamp check",h.LampTest()?std::format("{:.1f} s",h.TestLeft()):"Test 3 s",brass,h.LampTest()};
    case Inlet: return {"I","Feed to",std::string(H::names[h.Inlet()]),blue,true,busy||h.Filling()};
    case Fill: return {"F",h.Armed()>0?"Confirm fill":h.Filling()?"Stop fill":"Fill",
                       h.Armed()>0?std::format("{:.1f} s",h.Armed()):h.Filling()?"Flowing":h.TargetReached()?"At target":h.Confirmed()?"Resume":h.Active()?"New target":"Start drill",
                       h.Filling()||h.Armed()>0?alert:brass,h.Filling() || h.Armed()>0,busy};
    case Link: return {"V","Link rooms",h.Linked()?"Link on":"Link off",blue,h.Linked(),busy};
    case Drain: return {"P","Drain",h.Pumping()?(h.PumpSupply()<.01?"Check AC":"Pumping"):"Standby",h.Pumping() && h.PumpSupply()<.01?alert:green,h.Pumping(),busy};
    case Recover: return {"R","End drill",busy?"Draining":"Rapid drain",green,busy,busy};
    case Ack: return {"A","Mark read",h.Unread(d.SupplyOn())?"New alerts":h.Warnings(d.SupplyOn())?"Reviewed":"Clear",
                      h.Unread(d.SupplyOn())?brass:green,h.Unread(d.SupplyOn())};
    default: return {};
    }
}


void Switchboard::Keycap(const Panel& p,const District& d,Action id) const {
    const auto& h=d.Systems();
    const auto region=Area(id,page_);
    const auto state=Explain(id,d);
    const bool down=id==touch_ && h.Time()<pressed_, highlight=hover_==id && !state.disabled;
    const bool armed=id==Fill && h.Armed()>0;
    const bool light=h.LampTest() || (state.on && !armed) || (armed && std::fmod(h.Time(),.82)<.56);
    const auto edge=highlight?P::paper:armed?alert:state.disabled?bezel:Color{71,93,107};
    const double x=region.x,y=region.y+(down?4:0),w=region.w,ht=region.h-(down?4:0);
    const Color base=state.disabled?P::well:armed?Color{92,50,37}:state.on?Color{47,69,78}:Color{41,54,66};
    p.Box(x,region.y,w,region.h,dark);
    p.Box(x+2,y+1,w-4,ht-1,down?dark:Color{18,26,36});
    p.Box(x+2,y+1,w-4,ht-6,edge);
    p.Box(x+3,y+3,w-6,ht-9,base);
    if (highlight) p.Box(x+3,y+3,w-6,ht-9,{226,243,247,17});
    const auto ink=state.disabled?subtle:P::paper;
    if (page_==Rack) {
        p.Box(x+15,y+14,37,51,dark);
        p.Box(x+16,y+15,35,49,Color{24,36,48});
        p.Text(state.hint,x+33.5,y+39,21,pale,.5);
        p.Text(state.title,x+67,y+28,19,ink);
        p.Text(state.readout,x+67,y+55,15,state.disabled?subtle:state.ink);
        Lamp(p,x+w-35,y+36,h.LampTest()?brass:state.ink,light);
    } else {
        p.Text(state.hint,x+15,y+24,15,subtle);
        p.Text(state.title,x+41,y+24,16,ink);
        p.Text(state.readout,x+15,y+55,15,state.disabled?subtle:state.ink);
        Lamp(p,x+w-33,y+51,state.ink,light);
    }
}

void Switchboard::DrawRack(const Panel& p,const District& d) const {
    const auto& h=d.Systems();
    Recess(p,{29,79,1100,144},dark);
    const double reserve=h.ReserveVolume()/H::capacity;
    const auto speed=h.Rate();
    p.Text("WATER RESERVE",52,105,14,subtle);
    p.Text(std::format("{:.0f}",h.ReserveVolume()),50,150,42,P::paper);
    p.Text("m³",211,152,20,pale);
    for (int i=0;i<29;++i)
        p.Box(52.+i*8,187,5.5,12,i+.5<=reserve*29?blue:bezel);
    p.Box(317,98,1,105,bezel);
    p.Text("NET INFLOW",347,105,14,subtle);
    p.Text(std::format("{:+.1f}",std::abs(speed)<.001?0:speed),345,150,40,
           speed>.02?brass:speed<-.02?green:pale);
    p.Text("m³/s",509,152,17,subtle);
    p.Text(h.Filling()?"Inlet open":h.Pumping()?(h.PumpSupply()<.01?"Pumps unpowered":"Pumps running"):"Standby",348,193,16,pale);
    p.Box(579,98,1,105,bezel);
    p.Text("LEVELS    /    DECK 00",609,105,14,subtle);
    for (auto c:{H::Commons,H::Passage,H::Single,H::Double}) {
        const auto fill=Fraction(d,c);
        const double x=610.+c*126;
        const auto color=h.Level(c)>1.28?brass:blue;
        p.Text(H::names[c],x,136,15,pale);
        p.Text(LevelText(h.Level(c)),x,165,20,fill>0?color:P::paper);
        p.Box(x,188,106,8,bezel);
        if (fill>0) p.Box(x,188,106*fill,8,color);
    }
    constexpr std::array<std::string_view,4> labels{"ILLUMINATION","CIRCULATION","WATER EXERCISE","RECOVERY"};
    for (int i=0;i<4;++i) {
        const double x=30.+i*279;
        p.Box(x+1,246,3,14,i<2?blue:i==2?brass:green);
        p.Text(labels[i],x+15,253,14,pale);
    }
    for (int i=Bright;i<=Ack;++i) Keycap(p,d,static_cast<Action>(i));
}

void Switchboard::DrawFlow(const Panel& p,const District& d) const {
    const auto& h=d.Systems();
    Recess(p,{29,79,783,372},backing);
    Recess(p,{828,79,301,372},dark);
    const auto inlet=h.Inlet();
    const bool door=inlet!=H::Passage && inlet!=H::All;
    const bool lock=h.Filling() || h.Recovery();
    p.Text(h.Filling()?"00    /    Stop fill before changing rooms":h.Recovery()?
        "00    /    Draining all rooms":h.TargetReached() && door?"00    /    At target     3 Cameras    >    Drill    >    O   Open door":
        "00    /    Select a room to route the inlet",48,108,16,lock?brass:P::paper);
    p.Text("WATER EXERCISE",851,106,14,blue);
    p.Text(std::format("{:.1f} m³",h.Volume()),850,142,26,P::paper);
    const auto rateText=[](double rate) {
        return std::abs(rate)<.05?std::string("0.0 m³/s"):std::format("{:+.1f} m³/s",rate);
    };
    p.Text("Net  "+rateText(h.Rate()),1105,142,14,pale,1);
    p.Box(850,166,257,1,bezel);
    p.Text(H::names[inlet],851,192,18,P::paper);
    p.Text(door?std::format("{:.1f} kPa",h.Pressure(inlet)):"",1105,192,17,blue,1);
    const bool direct=door && d.Open(inlet==H::Commons?5:inlet==H::Single?6:7)>.015;
    p.Text(!door?"No single door":!h.Linked()?"Door flow":direct?"Door + link":"Link flow",852,216,14,subtle);
    p.Text(door?rateText(h.Transfer(inlet)):"",1105,216,14,subtle,1);
    FlatKey(p,Area(Ceiling,page_),!h.CabinSelected()?"H    Cabin fill only":
            h.ToCeiling()?"H    100%   /   3.81 m":"H    Normal   /   2.87 m",
            h.ToCeiling()?brass:blue,h.ToCeiling(),!lock && hover_==Ceiling);
    FlatKey(p,Area(Release,page_),!door?"O    Choose one door":
            h.Held(inlet)?"O    Resume automatic":"O    Hold door open",brass,h.Held(inlet),door && hover_==Release);
    FlatKey(p,Area(Crew,page_),d.Crew().Active()?"K    Recall Iris":"K    Station Iris",green,d.Crew().Active(),hover_==Crew);
    p.Text(d.Crew().Active()?std::format("Iris   /   {:.1f} m",d.Crew().Travel()):"Iris",851,417,16,subtle);
    p.Text(d.Crew().Title(),1106,417,16,d.Crew().Active()?green:pale,1);
    for (auto c:{H::Commons,H::Passage,H::Single,H::Double}) {
        const auto id=static_cast<Action>(Lounge+static_cast<int>(c));
        const bool chosen=h.Inlet()==c || h.Inlet()==H::All;
        const auto r=Area(id,page_);
        const auto color=chosen?blue:subtle;
        const auto frac=Fraction(d,c);
        p.Box(r.x,r.y,r.w,r.h,hover_==id?P::paper:chosen?blue:bezel);
        p.Box(r.x+2,r.y+2,r.w-4,r.h-4,chosen?Color{24,48,63}:P::well);
        if (frac>.0001) {
            const double topY=r.y+r.h-3-(r.h-6)*frac;
            p.Box(r.x+3,topY,r.w-6,(r.h-6)*frac,{27,84,114});
            p.Box(r.x+r.w-28,topY,25,2,blue);
        }
        p.Text(H::names[c],r.x+15,r.y+23,16,chosen?P::paper:pale);
        p.Text(LevelText(h.Level(c)),r.x+15,r.y+r.h*.49,26,P::paper);
        const bool wet=h.Level(c)>H::wetThreshold;
        p.Text(!wet?"DRY":h.Level(c)>1.28?"DEEP":"WET",r.x+15,r.y+r.h-21,13,wet?brass:pale);
        if(chosen) p.Text("FEED",r.x+r.w-15,r.y+r.h-21,13,color,1);
        Lamp(p,r.x+r.w-35,r.y+19,chosen?blue:green,h.LampTest() || chosen);
    }
    // Signed flow is measured after each integration step, not inferred from
    // a button position. A common duct can bypass a shut physical door.
    const auto edge=[&](H::Cell c,std::size_t gate,double x1,double x2,double y) {
        const double opening=d.Open(gate);
        const double rate=h.Transfer(c);
        const bool open=h.Linked() || opening>.015;
        const double x=(x2+x1)*.5;
        p.Box(x1,y-4,x2-x1,8,bezel);
        if(open) {
            p.Box(x1,y-1.5,x2-x1,3,blue);
            if(std::abs(rate)>.01) {
                const double t=std::fmod(h.Time()*.98,1.);
                const bool right=(c==H::Commons)==(rate>0);
                const double dot=std::lerp(x1+6,x2-6,right?t:1-t);
                p.Box(dot-4,y-4,8,8,P::paper);
            }
        }
        const auto state=opening>.015?"Open":h.Linked()?"Link":"Shut";
        p.Text(state,x,y-21,14,open?green:subtle,.5);
        if (std::abs(rate)>.05) p.Text(std::format("{:.1f}",std::abs(rate)),x,y+21,13,blue,.5);
    };
    edge(H::Commons,5,244,323,273);
    edge(H::Single,6,521,614,214);
    edge(H::Double,7,521,614,337);
    FlatKey(p,Area(AllRooms,page_),"All rooms",blue,h.Inlet()==H::All,hover_==AllRooms);
    p.Text("Open doors transfer water",312,403,14,subtle);
    p.Text("even with the link off.",312,424,14,subtle);
    for (int i=Inlet;i<=Ack;++i) Keycap(p,d,static_cast<Action>(i));
}


void Switchboard::DrawPlant(const Panel& p,const District& d) const {
    const auto& h=d.Systems();
    constexpr std::array titles{"Ventilation","Water return","Greenhouse"};
    constexpr std::array captions{
        "A   Quiet","S   Nominal","D   Boost",
        "J   40%","K   100%","L   150%",
        "Z   Night","X   Follow day","C   Day"};
    constexpr std::array live{"Air camera","Tank camera","Greenhouse"};
    constexpr std::array colors{blue,brass,green};
    const std::array values{d.FanSetting(),h.PumpSetting(),d.GardenSetting()};
    const std::array readings{
        std::format("{:.1f} rpm    /    two fans",d.FanSpeed()),
        std::format("{:.0f}  /  {:.0f} m³ in reserve",h.ReserveVolume(),H::capacity),
        std::format("{:.0f}% daylight    /    {:02}:{:02}",100*d.Sun(),static_cast<int>(d.GardenHour()),
                    static_cast<int>(d.GardenHour()*60)%60)};
    const std::array<std::string_view,3> notes{
        "Shared speed with gradual changes",
        h.Recovery()?"Recovery overrides pump speed":h.Pumping()?"Draining the residential deck":"2 Flow then P to start the pump",
        d.GardenSetting()==1?"Following the panorama clock":"Manual lighting override"};
    p.Text("LIFE SUPPORT",31,99,14,green);
    p.Text("SET POINT",479,99,14,subtle);
    p.Text("LIVE VIEW",953,99,14,subtle);
    for (int i=0;i<3;++i) {
        const auto color=colors[i];
        const double y=191.+161.*i;
        Recess(p,{29.,y-68.,1100.,136.},backing);
        p.Box(31,y-65,4,128,color);
        p.Text(titles[i],166,y-34,21,P::paper);

        p.Text(readings[i],166,y,17,color);
        p.Text(notes[i],166,y+32,14,subtle);
        for (int j=0;j<3;++j) {
            const auto id=static_cast<Action>(FanSlow+i*3+j);
            FlatKey(p,Area(id,page_),captions[i*3+j],color,values[i]==j,hover_==id,15);
        }
        const auto id=static_cast<Action>(SeeAir+i);
        FlatKey(p,Area(id,page_),live[i],color,false,hover_==id,15);
    }
    // Make each dial a direct view of the same values used by the 3D props.
    const double reserve=h.ReserveVolume()/H::capacity;
    for (int side=0;side<2;++side) {
        const double x=70+side*34.,depth=76.*(side?1.-reserve:reserve);
        p.Box(x,313,30,80,bezel);
        p.Box(x+2,315,26,76,dark);
        if (depth>.5) p.Box(x+2,391-depth,26,depth,side?green:blue);
        for (int j=1;j<4;++j) p.Box(x+2,315+j*19.,7,2,backing);
    }
    p.canvas.FlushLayer();
    p.Dot(102,191,44,bezel);
    p.Dot(102,191,40,dark);
    p.Dot(102,513,44,bezel);
    p.Dot(102,513,40,dark);
    p.canvas.FlushLayer();
    for (int i=0;i<8;++i) {
        const double a=(d.FanRotation()+i*45.)*std::numbers::pi/180;
        const double r=i*std::numbers::pi/4;
        p.Line(102+11*std::sin(a),191+11*std::cos(a),
               102+33*std::sin(a+.41),191+33*std::cos(a+.41),6,blue);
        p.Line(102+23*std::sin(r),513+23*std::cos(r),
               102+33*std::sin(r),513+33*std::cos(r),2.5,d.Sun()>.3?brass:bezel);
    }
    p.Dot(102,191,7,blue);
    p.Dot(102,513,17,d.Sun()>.3?brass:blue);
    if (d.Sun()<=.3) {
        p.canvas.FlushLayer();
        p.Dot(110,506,15,dark);
    }
}

void Switchboard::DrawViews(const Panel& p,const District& d) const {
    const auto& h=d.Systems();
    const auto title=kLenses[lens_].title;
    p.Text(std::format("CAM {:02}     /     DECK {}",lens_+1,title.substr(0,2)),48,20,13,green);
    p.Text(title.substr(6),48,44,18);
    FlatKey(p,Area(Hide,page_),"F2   Hide",green,false,hover_==Hide);
    p.Box(0,566,width,84,{7,17,29,234});
    p.Box(0,566,width,2,green);
    for (int i=0;i<static_cast<int>(kLenses.size());++i) {
        const auto id=static_cast<Action>(Lens0+i);
        FlatKey(p,Area(id,page_),kLenses[i].title.substr(6),blue,i==lens_,id==hover_,13.5);
    }
    FlatKey(p,Area(Previous,page_),"<",green,false,hover_==Previous,20);
    FlatKey(p,Area(Next,page_),">",green,false,hover_==Next,20);
    if (!Residential()) return;

    // Keep the room action within the views of the deck it can affect.
    const bool door=h.DoorSelected() && !h.Recovery();
    FlatKey(p,Area(Release,page_),!door?(h.Recovery()?"Draining deck 00":"2 Flow   /   Select door on 00"):
        std::format("O    00   /   {}    {}",H::names[h.Inlet()],h.Held(h.Inlet())?"Set auto":"Open"),
        door?brass:subtle,h.Held(h.Inlet()),door && hover_==Release,15);
    if (h.Time()<expires_ || h.Active() || d.Crew().Active()) {
        const auto info=h.Time()<expires_?notice_:d.Crew().Active()?std::format("Iris    /    {}",d.Crew().Title()):
            std::format("Drill   /   {:.1f} m³",h.Volume());
        p.Box(18,520,320,38,{7,17,29,228});
        Lamp(p,30,535,brass,true);
        p.Text(info,56,539,14,brass);
    }
}

void Switchboard::DrawStatus(const Panel& p,const District& d) const {
    const auto& h=d.Systems();
    const bool unread=h.Unread(d.SupplyOn()), test=h.LampTest();
    const bool prompt=h.Armed()>0;
    p.Box(29,584,1100,48,prompt?Color{74,39,32}:dark);
    Lamp(p,47,604,unread||prompt?alert:test?brass:green,test || !unread || Lit(h));
    std::string status;
    if(prompt) status=std::format("Confirm with F to fill {} to {:.2f} m    /    {:.1f} seconds",
                                H::names[h.Inlet()],h.Target(h.Inlet()),h.Armed());
    else if(h.Time()<expires_) status=notice_;
    else if(h.Pumping() && h.PumpSupply()<.01) status="No pump power    /    F5   Check the AC feed and drainage relay";
    else if(h.Recovery()) status="Returning water to the tank";
    else if(!h.ShaftDry()) status="Lift isolated    /    Take Stair A or drain the promenade";
    else if(h.Filling()) status=std::format("Filling {}    /    {}F to stop",H::names[h.Inlet()],
                                           page_==Plant?"2 Flow then ":"");
    else if(!d.SupplyOn()) status="Lift off    /    Take Stair A";
    else if(!h.Active() && d.Crew().Active() && d.Crew().Travel()>.25)
        status=page_==Flow?"K to recall Iris    /    K again to return her to the selected door":
                           "2 Flow then K to recall Iris";
    else if(h.Peak()>H::wetThreshold) {
        H::Cell room=H::Commons;
        for (auto c:{H::Passage,H::Single,H::Double}) if(h.Level(c)>h.Level(room)) room=c;
        status=std::format("{}    /    {}    /    {}    /    {}R to end drill",H::names[room],LevelText(h.Level(room)),
                           h.Pumping()?"Draining":h.Peak()>1.28?"Deep water":"Standing water",page_==Plant?"2 Flow then ":"");
    }
    else if(h.Lighting()==LightingMode::Emergency) status="Emergency lights active";
    else status="All systems nominal";
    p.Text(status,80,608,16,(unread||prompt)?brass:pale);
    p.Text(test?"LAMP CHECK":h.Active()?"WATER EXERCISE":"L3    /    CREW DISTRICT",1107,608,14,h.Active()||test?brass:subtle,1);
}

void Switchboard::Draw(const Panel& p,const District& d) const {
    if (Watching()) {
        p.Box(0,0,width,68,{9,19,32,235});
        DrawViews(p,d);
    } else {
        p.canvas.Rect({0,0},p.canvas.Size(),{4,9,15,114});
        p.Box(0,0,width,height,Color{21,35,48});
        p.Box(0,0,width,68,backing);
        if(page_==Rack) DrawRack(p,d);
        else if(page_==Plant) DrawPlant(p,d);
        else DrawFlow(p,d);
        DrawStatus(p,d);
    }
    p.Box(0,66,width,2,bezel);
    p.Box(30,18,4,31,green);
    if (!Watching()) {
        p.Text("HABITAT",48,34,23,P::paper);
        FlatKey(p,Area(Grid,page_),"F5    Power",green,false,hover_==Grid);
    }
    constexpr std::array<std::string_view,6> labels{
        "1    Deck","2    Flow","3    Cameras","4    Plant","Esc    Return","Tab    Panorama"};
    for (int i=Rack;i<=Panorama;++i) {
        const auto id=static_cast<Action>(i);
        FlatKey(p,Area(id,page_),labels[id],green,page_==id,hover_==id);
    }
}

} // namespace titan::crew
