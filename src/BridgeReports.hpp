#pragma once

#include "CrewElectrical.hpp"

#include <array>
#include <cmath>
#include <format>
#include <string>
#include <string_view>

namespace titan::crew {

// Small, read-only repeaters at the straight station. The general engineering
// post receives two larger views of the same data. Values are sampled only
// while the corresponding surfaces can be seen.
struct BridgeReports {
    using Color = pxColorRgba;
    using Meter = electrical::Meters;
    using Circuit = electrical::Circuit;
    using Reactor = electrical::Reactor;
    enum class Page { Overview, Supply, Drives, Habitat, Count };
    static constexpr int pages = static_cast<int>(Page::Count);
    static constexpr std::array<std::string_view, pages> titles{"Ship", "Power", "Drives", "Habitat"};
    static constexpr Color ink{10,18,23}, slate{29,44,52}, rim{61,78,85}, dim{148,168,174};
    static constexpr Color white{222,229,220}, clear{117,208,186}, cold{130,192,215}, warm{240,185,106}, alarm{249,118,89};
    // Atlas coordinates are also the physical glass aspect ratios. The panel
    // margin is applied by the same shader as the crew desk.
    enum Slot { Storage, Digest, Output, Heat, Port, Starboard, Main, Services, PlantLamps, CrewLamps, Count };
    static constexpr std::array<HitBox, Count> panes{{
        {0,0,266,352}, {280,0,528,352}, {828,0,714,190}, {828,206,714,190},
        {1556,0,448,181}, {1556,202,448,181}, {0,414,962,319}, {980,414,1024,254},
        {980,694,500,75}, {1504,694,500,75}
    }};

    struct Glass { pxVec3 center, right, up; Slot slot; };
    static std::array<Glass, Count> Glasses(const pxMat4& transform) {
        const auto local=[&](Slot slot, pxVec3 origin,pxVec3 up,double x,double y,double offset,double w,double h) {
            const auto along=glm::normalize(up);
            const auto outward=glm::cross(pxVec3(1,0,0),along);
            const auto center=origin+along*y+pxVec3(x,0,0)+outward*offset;
            return Glass{pxVec3(transform*pxVec4(center,1)),pxVec3(transform*pxVec4(w*.5,0,0,0)),
                         pxVec3(transform*pxVec4(along*(h*.5),0)),slot};
        };
        const auto upright=[&](Slot slot,double x,double y,double depth,double w,double h) {
            return local(slot,{0,1.04,-.42},{0,.74,-.16},x,y,depth,w,h);
        };
        const auto ledge=[&](Slot slot,double x) {
            return local(slot,{0,.80,-.22},{0,.24,-.20},x,.155,.025,.566,.149);
        };
        // The two wall rectangles follow the slant of the actual bridge glass.
        return {{
            upright(Storage,-1.151,.359,.037,.260,.346),
            upright(Digest,1.019,.359,.037,.522,.346),
            ledge(Output,-.826),ledge(Heat,.826),
            upright(Port,-1.889,.398,.032,.660,.265),
            upright(Starboard,1.889,.398,.032,.660,.265),
            {{-15.122,1.972,.70},{0,0,-1.086},{-.0387,.356,0},Main},
            {{-15.041,1.222,.70},{0,0,-1.086},{-.0289,.266,0},Services},
            upright(PlantLamps,-1.118,.665,.023,.405,.061),
            upright(CrewLamps,1.118,.665,.023,.405,.061)
        }};
    }
    static bool Visible(const Glass& pane,const pxVec3& eye,const pxMat4& clip) {
        const auto delta=eye-pane.center;
        if (glm::dot(delta,delta)>144. || glm::dot(delta,glm::cross(pane.right,pane.up))<=0.) return false;
        const auto center=clip*pxVec4(pane.center,1);
        const auto x=clip*pxVec4(pane.right,0), y=clip*pxVec4(pane.up,0);
        for (int j=0;j<3;++j) for (double sign:{-1.,1.}) {
            if (sign*center[j]-center.w>std::abs(sign*x[j]-x.w)+std::abs(sign*y[j]-y.w)) return false;
        }
        return true;
    }

    // Only the independent public readouts at the straight desk are touch
    // surfaces. Clip to the glass itself so the gaps belong to the furniture.
    static Slot Pick(const pxMat4& transform, const pixie::Ray3D& ray) {
        Slot best = Count;
        double depth = 4.;
        for (const auto& pane : Glasses(transform)) {
            if (pane.slot == Main || pane.slot == Services) continue;
            const auto normal = glm::cross(pane.right, pane.up);
            const double side = glm::dot(normal, ray.direction);
            if (side >= -1.e-8) continue;
            const double t = glm::dot(normal, pane.center-ray.origin)/side;
            if (t <= .01 || t >= depth) continue;
            const auto offset = ray.origin + t*ray.direction - pane.center;
            const auto within = [&](pxVec3 v) { return std::abs(glm::dot(v,offset)) < glm::dot(v,v); };
            if (within(pane.right) && within(pane.up)) { best=pane.slot; depth=t; }
        }
        return best;
    }

    static std::string Watts(double watts) {
        const double value=std::abs(watts);
        if (value>=999'500'000'000.) return std::format("{:.2f} TW",value/1.e12);
        if (value>=999'500'000.) return std::format("{:.2f} GW",value/1.e9);
        if (value>=999'500.) return std::format("{:.2f} MW",value/1.e6);
        if (value>=999.5) return std::format("{:.0f} kW",value/1.e3);
        return std::format("{:.0f} W",value);
    }
    static std::string Percent(double fraction) { return std::format("{:.0f}%",fraction*100); }
    static std::string_view State(const Meter& g) {
        switch (g.reactor) {
        case Reactor::Empty: return "No fuel";
        case Reactor::Stalled: return "Stalled";
        case Reactor::Standby: return "Standby";
        case Reactor::Starting: return "Starting";
        default: return "Online";
        }
    }
    struct Item {
        std::string_view label;
        std::string value;
        Color color;
    };
    using Items = std::array<Item,3>;

    // A new department only needs to publish three short readings here.
    static Items DigestOf(Page page,const District& d) {
        const auto& g=d.Grid();
        const auto& h=d.Systems();
        const auto bankInk=g.Reserve()<.15?warm:white;
        const auto coreInk=g.temperature>=.70?alarm:white;
        const auto shortage=g.curtailed?warm:white;
        switch (page) {
        case Page::Supply:
            return {{{"Fusion",Watts(g.output),clear},{"DC link",Watts(g.delivered),shortage},
                     {"AC loss",Watts(g.conversionLoss),white}}};
        case Page::Drives:
            return {{{"Order",std::format("{}%",d.GridControls().drive),white},{"Thrust",Percent(g.thrust),shortage},
                     {"Heat",Percent(g.driveHeat),g.driveHeat>=.68?warm:cold}}};
        case Page::Habitat:
            return {{{"Air",std::format("{:.0f} rpm",d.FanSpeed()),g.Service(Circuit::Air)<.99?warm:white},
                     {"Lift",d.Busy()?"Moving":d.LiftPowered()?"Ready":"Offline",d.LiftPowered()?white:warm},
                     {"Water",std::format("{:.2f} m",h.Peak()),h.Peak()>.1?warm:cold}}};
        default:
            return {{{"Fuel",Percent(g.fuel),g.fuel<.1?warm:clear},{"Core heat",Percent(g.temperature),coreInk},
                     {"Reserve",Percent(g.Reserve()),bankInk}}};
        }
    }
    static std::string_view Priority(const District& d) {
        const auto& m=d.Grid();
        if (m.reactor!=Reactor::Online) return State(m);
        if (m.shed) return "Heat cut";
        if (m.temperature>=.7) return "Core hot";
        if (m.curtailed) return "DC limit";
        if (const auto* last = d.Log().Latest(); last && last->active && last->Transient())
            return last->kind == electrical::PowerRecorder::Kind::Surge ? "Surge" : "Swell";
        if (m.Service(Circuit::Air)<.98) return "Air low";
        if (d.Systems().Pumping() && m.Service(Circuit::Pumps)<.98) return "Pump low";
        if (d.Systems().Peak()>1.28) return "Flood";
        if (m.fuel<.10) return "Low fuel";
        if (m.driveHeat>=.68) return "Derating";
        if (ElectricalStation::Warning(m)) return "Check";
        if (m.StorageWatts()>.001*m.reference) return "Support";
        if (m.StorageWatts()<-.001*m.reference) return "Charging";
        return "Nominal";
    }
    static bool Notice(const District& d) {
        return ElectricalStation::Warning(d.Grid()) || d.Systems().Peak()>1.28 || d.Log().ActiveCount()!=0;
    }

    // Labels remain readable on the housing when the lamp supply drops.
    static Color Backlight(Color c,const Meter& m) {
        const double gain=m.LampGain();
        return {static_cast<unsigned char>(c.r*gain),static_cast<unsigned char>(c.g*gain),
                static_cast<unsigned char>(c.b*gain)};
    }

    template<class Surface>
    static void Paint(const Surface& p, const District& d, Page page, bool modular=false) {
        const auto& g=d.Grid();
        const auto& h=d.Systems();
        auto bar=[&](double x,double y,double w,double height,double value,Color c) {
            p.Box(x,y,w,height,slate);
            if (value>.001) p.Box(x,y,std::min(1.,value)*w,height,c);
            for (int k=1;k<10;++k) p.Box(x+w*k/10.,y,2,height,ink);
        };
        for (auto r:panes) p.Box(r.x,r.y,r.w,r.h,ink);
        const Color state=Notice(d)?warm:clear;
        const auto indicator=[&](Slot slot,int side,std::string_view name,bool issue,Color tint) {
            const auto& r=panes[slot];
            const double x=r.x+side*250.+4;
            const Color glow=Backlight(issue?tint:clear,g);
            const bool dark=g.PanelBlackout();
            p.Box(x,r.y+3,242,69,issue && !dark?glow:slate);
            p.Box(x+10,r.y+15,11,45,issue && !dark?ink:glow);
            p.Text(name,x+131,r.y+37,36,issue && !dark?ink:dim,.5);
        };
        indicator(PlantLamps,0,"POWER",g.curtailed || g.reactor!=Reactor::Online || g.Reserve()<.15,warm);
        indicator(PlantLamps,1,"HEAT",g.temperature>=.70 || g.driveHeat>=.68,alarm);
        indicator(CrewLamps,0,"AIR",g.Service(Circuit::Air)<.99,warm);
        indicator(CrewLamps,1,"WATER",h.Peak()>1.28 || (h.Pumping() && h.PumpSupply()<.99),alarm);

        const auto& banks=panes[Storage];
        p.Text("BANKS",banks.x+19,banks.y+35,31,dim);
        p.Box(19,65,226,2,rim);
        for (int k=0;k<2;++k) {
            const auto& b=g.banks[k];
            const Color c=d.GridControls().bank[k]==electrical::BankMode::Isolated ? dim :
                b.Fraction()<.15 ? warm : clear;
            const double y=123.+136*k;
            p.Text(k==0?"A":"B",20,y,39,c);
            p.Text(Percent(b.Fraction()),244,y,53,white,1.);
            bar(21,y+43,223,19,b.Fraction(),c);
        }

        if (!modular) {
            const auto& pane=panes[Digest];
            const double left=pane.x+24,right=pane.x+pane.w-24;
            p.Text(titles[static_cast<int>(page)],left,42,43,white);
            p.Text(Priority(d),right,43,34,state,1.);
            p.Box(left,82,right-left,2,rim);
            const auto rows=DigestOf(page,d);
            for (int i=0;i<3;++i) {
                const auto& row=rows[i];
                p.Text(row.label,left,123+i*68,34,dim);
                p.Text(row.value,right,122+i*68,44,row.color,1.);
            }
            p.Text("Bridge services",left,314,25,dim);
            for (int i=0;i<pages;++i)
                p.Box(right-39*(pages-i),310,29,8,i==int(page)?white:rim);
        }

        const auto strip=[&](Slot slot,std::string_view title,const std::string& value,
                             std::string_view detail,double load,Color tint) {
            const auto& r=panes[slot];
            p.Text(title,r.x+24,r.y+42,36,dim);
            p.Text(value,r.x+r.w-24,r.y+43,52,tint,1.);
            bar(r.x+24,r.y+92,r.w-48,16,load,tint);
            p.Text(detail,r.x+24,r.y+146,33,white);
        };
        strip(Output,"DC LINK",Watts(g.delivered),
              modular?std::format("Services    {}",Watts(g.distribution)):std::format("Generation    {}",Watts(g.output)),
              g.linkLimit>0?g.delivered/g.linkLimit:0., g.curtailed?warm:clear);
        if (modular)
            strip(Heat,"DRIVE HEAT",Percent(g.driveHeat),std::format("Draw    {}",Watts(g.driveWatts)),
                  g.driveHeat,g.driveHeat>=.68?warm:cold);
        else
            strip(Heat,"CORE HEAT",Percent(g.temperature),
                  std::format("Drive group    {}",Percent(g.driveHeat)),g.temperature,
                  g.temperature>=.70?warm:cold);
        for (int i=0;i<2;++i) {
            const auto& r=panes[i==0?Port:Starboard];
            const auto& f=g.feeders[i];
            const auto tint=!f.connected || f.temperature>90.?warm:cold;
            p.Text(i==0?"FEED  A":"FEED  B",r.x+19,r.y+36,33,dim);
            p.Text(std::format("{:.0f} C",f.temperature),r.x+r.w-20,r.y+36,32,tint,1.);
            p.Text(f.connected?Watts(f.watts):"Offline",r.x+19,r.y+100,46,white);
            bar(r.x+19,r.y+148,r.w-38,12,f.rated>0?f.watts/f.rated:0.,tint);
        }

        // The wall in general engineering has a dedicated, wider pair.
        const auto& r=panes[Main];
        p.Text("GENERAL ENGINEERING",24,r.y+43,36,white);
        p.Text(Priority(d),r.w-24,r.y+43,33,state,1.);
        p.Box(24,r.y+81,r.w-48,2,rim);
        const std::array lines{std::string_view{"Output"},std::string_view{"Core heat"},std::string_view{"Stored"}};
        const std::array values{Watts(g.output),Percent(g.temperature),Percent(g.Reserve())};
        for (int j=0;j<3;++j) {
            const auto x=25.+309*j;
            p.Text(lines[j],x,r.y+127,30,dim);
            p.Text(values[j],x,r.y+179,43,j==1 && g.temperature>=.7?warm:white);
        }
        bar(25,r.y+227,r.w-50,15,g.linkLimit>0.?g.delivered/g.linkLimit:0.,state);
        if (d.Log().Unread()) p.Text(std::format("D    Log     /     {} unread",d.Log().Unread()),24,r.y+280,29,warm);
        else p.Text("E     Distribution",24,r.y+280,29,state);
        p.Text(std::format("Fuel    {}",Percent(g.fuel)),r.w-24,r.y+280,29,white,1.);
        const auto& s=panes[Services];
        p.Text("HABITAT",s.x+22,s.y+43,34,white);
        p.Text(h.Pumping()?(h.PumpSupply()>.01?"Draining":"Pump offline"):"Services",s.x+s.w-22,s.y+43,31,
               h.Pumping() && h.PumpSupply()<.01?warm:dim,1.);
        p.Box(s.x+22,s.y+82,s.w-44,2,rim);
        const auto habitat=DigestOf(Page::Habitat,d);
        for (int j=0;j<3;++j) {
            const auto x=s.x+24+j*333.;
            p.Text(habitat[j].label,x,s.y+128,30,dim);
            p.Text(habitat[j].value,x,s.y+190,46,habitat[j].color);
        }
    }
};

} // namespace titan::crew
