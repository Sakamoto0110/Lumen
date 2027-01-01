#pragma once

#include "BridgeReports.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <string>

namespace titan::crew {

namespace instrumentInk {
using Ink = pxColorRgba;
constexpr Ink black{7,12,16}, seam{15,22,27}, casing{42,51,57}, lip{78,88,92}, silver{148,157,155};
constexpr Ink recess{12,22,28}, layer{22,35,42}, edge{54,74,82}, legend{163,183,189};
constexpr Ink typeInk{228,234,226}, green{121,217,189}, blue{129,193,222}, amber{243,189,104}, red{243,127,99};
constexpr Ink active{35,53,58}, keytop{55,67,74}, brass{187,144,82};

inline std::string_view Path(electrical::Route route) {
    switch (route) {
    case electrical::Route::A: return "Feed A";
    case electrical::Route::B: return "Feed B";
    case electrical::Route::Isolated: return "Isolated";
    default: return "Auto";
    }
}
inline std::string_view BankLabel(electrical::BankMode mode,const electrical::Bank& b) {
    if (mode==electrical::BankMode::Isolated) return "Isolated";
    if (b.watts<-.1) return "Charging";
    if (mode==electrical::BankMode::Keep) return "Protected";
    if (b.watts>.1) return "Supplying";
    if (b.Fraction()<.001) return "Empty";
    return "Ready";
}

template<class Surface>
void Meter(const Surface& p,double x,double y,double w,double h,double amount,Ink color) {
    p.Box(x,y,w,h,edge);
    const double lit=std::clamp(amount,0.,1.)*w;
    if (lit>0.) p.Box(x,y,lit,h,color);
    for (int i=1;i<10;++i) p.Box(x+i*w/10.,y,1,h,recess);
}

// An instrument with a real scale, value, tick subdivisions and reference mark.
// Use one arc for the selected module. Do not animate decorative pointers.
template<class Surface>
void Dial(const Surface& p,double value,double limit,double warning,Ink tint,std::string_view label) {
    constexpr double cx=958.,cy=241.;
    constexpr double start=3.50,span=2.425;
    const auto tick=[&](double ratio,double r,double end,double width,Ink ink) {
        const double a=start+span*ratio, x=std::cos(a), y=std::sin(a);
        p.Line(cx+r*x,cy+r*y,cx+end*x,cy+end*y,width,ink);
    };
    const double fraction=std::clamp(value/limit,0.,1.);
    for (int i=0;i<=48;++i) {
        const double x=i/48.;
        tick(x,i%6==0?90.:97.,104.,i%6==0?2.:1.,x>=warning?red:x<=fraction?tint:edge);
    }
    tick(fraction,76,111,3,typeInk);
    p.Text("0",cx-110,cy-19,12,legend,.5);
    p.Text(std::format("{:.0f}",100*limit),cx+110,cy-19,12,legend,.5);
    p.Text(label,cx,cy-57,13,legend,.5);
    p.Text(BridgeReports::Percent(value),cx,cy-21,34,tint,.5);
}
} // namespace instrumentInk

template<class Surface>
void ElectricalStation::Paint(const Surface& p,const electrical::Meters& g,const electrical::Policy& policy) const {
    using namespace instrumentInk;
    using namespace electrical;
    using Book=BridgeReports;
    const auto pct=Book::Percent;
    const auto watts=Book::Watts;
    const auto thermal=g.temperature>=.70?red:g.temperature>=.60?amber:green;
    const bool reserve=g.StorageWatts()>.001*g.reference;
    const bool warning=Warning(g);
    const auto tint=warning?amber:green;
    // A folded aluminium frame, two recessed panes and a physical key rail.
    p.Box(0,0,1160,650,black);
    p.Box(2,2,1156,645,lip);
    p.Box(3,4,1154,640,casing);
    p.Box(8,9,1144,631,seam);
    p.Box(9,10,1142,628,casing);
    p.Box(18,15,1124,55,seam);
    p.Box(19,16,1122,53,{32,42,48});
    for (int x:{11,1149}) for(int y:{12,320,636}) {
        p.Dot(x,y,4.3,black);p.Dot(x,y,3.,silver);
        p.Box(x-2,y,4,1,black);
    }
    for(int j=0;j<3;++j) p.Line(36+j*10,54,45+j*10,30,6,j==0?brass:amber);
    p.Text("LUMEN",82,33,15,typeInk);
    p.Text("L3   /   05",82,53,12,silver);
    p.Box(157,27,1,32,lip);
    p.Text("Power distribution",176,42,23,typeInk);

    const auto lamp=[&](int x,std::string_view text,bool lit,Ink color) {
        p.Box(x,26,102,33,black);
        p.Box(x+2,28,98,29,lit?layer:seam);
        p.Box(x+9,35,6,15,lit?color:lip);
        p.Text(text,x+58,42,12,lit?color:silver,.5);
    };
    lamp(411,"DC BUS",g.linkLive,green);
    lamp(520,"RESERVE",reserve,blue);
    lamp(629,"LIMIT",g.curtailed||g.driveHeat>=.68,amber);
    lamp(738,"HEAT",g.temperature>=.60,thermal);

    auto cap=[&](HitBox r,std::string_view text,int id,bool on=false,bool blocked=false) {
        const bool over=(keyboard_?id==First+cursor_:hover_==id) && !blocked;
        const bool pushed=pressed_==id;
        const bool armed=confirm_==id;
        const auto c=blocked?lip:armed?amber:on?green:typeInk;
        p.Box(r.x,r.y,r.w,r.h,black);
        p.Box(r.x+1,r.y+1,r.w-2,r.h-4,over?amber:armed?brass:lip);
        p.Box(r.x+2,r.y+(pushed?4:2),r.w-4,r.h-6,blocked?seam:over?lip:pushed?layer:on?active:keytop);
        if (on || armed) p.Box(r.x+9,r.y+r.h-9,r.w-18,3,c);
        p.Text(text,r.x+r.w*.5,r.y+r.h*.5+(pushed?1:-2),r.w<87?13:15,c,.5);
    };
    cap(habitat,"Tab   Habitat",HabitatPage);
    cap(exit,"Esc   Close",Exit);
    for (const auto r:std::array<HitBox,2>{{{21,80,745,474},{778,80,360,474}}}) {
        p.Box(r.x,r.y,r.w,r.h,lip);
        p.Box(r.x,r.y,r.w,r.h-2,black);
        p.Box(r.x+4,r.y+5,r.w-8,r.h-12,recess);
        p.Box(r.x+4,r.y+5,r.w-8,39,layer);
    }
    p.Text("01    SINGLE LINE",46,104,14,typeInk);
    p.Text("DC LINK",378,104,13,legend);
    p.Text(std::format("{}   /   {}",watts(g.delivered),watts(g.linkLimit)),739,104,15,typeInk,1.);
    p.Text("02",800,104,13,amber);
    p.Text(names[selected_],833,104,18,typeInk);
    p.Text(std::format("{:02} / {:02}",int(selected_)+1,int(PartCount)),1115,104,13,legend,1.);
    const auto node=[&](Part id,bool live=true) {
        const auto r=parts[id];
        const bool select=id==selected_;
        p.Box(r.x,r.y,r.w,r.h,select?amber:hover_==id?typeInk:live?edge:lip);
        p.Box(r.x+1,r.y+1,r.w-2,r.h-2,select?active:live?layer:seam);
        if (select) p.Box(r.x,r.y,4,r.h,amber);
    };
    const auto route=[&](double x1,double x2,double y,bool live,Ink color,bool back=false) {
        const double mid=(x1+x2)/2.;
        p.Box(x1,y-1,x2-x1,2,live?color:edge);
        if (live) {
            const int sign=back?-1:1;
            p.Line(mid-sign*3,y-4,mid+sign*2,y,1.5,color);
            p.Line(mid-sign*3,y+4,mid+sign*2,y,1.5,color);
        } else {
            p.Box(mid-6,y-3,12,6,recess);
            p.Line(mid-6,y,mid+5,y-6,1.5,legend);
        }
    };

    const auto bus=g.linkLive?green:edge;
    p.Text("DC",269,151,13,bus,.5);
    p.Box(266,171,6,269,bus);
    p.Box(268,171,2,269,recess);
    node(Core,g.output>0.);
    p.Text("FUSION",60,161,13,legend);
    p.Dot(201,161,4,g.output>0.?green:amber);
    p.Text(watts(g.output),60,194,23,typeInk);
    p.Text("Fuel",60,224,14,legend);
    p.Text(pct(g.fuel),205,224,15,g.fuel<.1?amber:typeInk,1.);
    Meter(p,60,241,145,7,g.fuel,g.fuel<.1?amber:green);
    route(220,266,195,g.output>0.,green);
    for (int i=0;i<2;++i) {
        const auto id=i==0?StorageA:StorageB;
        const auto& b=g.banks[i];
        const auto r=parts[id];
        const bool connected=policy.bank[i]!=BankMode::Isolated;
        const auto c=connected?(b.Fraction()<.15?amber:blue):legend;
        node(id,connected);
        p.Text(i?"BANK B":"BANK A",60,r.y+20,14,legend);
        p.Text(pct(b.Fraction()),205,r.y+20,17,typeInk,1.);
        Meter(p,60,r.y+37,145,8,b.Fraction(),c);
        p.Text(BankLabel(policy.bank[i],b),60,r.y+62,14,c);
        if (std::abs(b.watts)>.1) route(220,266,r.y+41,true,c,b.watts<0.);
        else if (connected) p.Box(220,r.y+40,46,2,edge);
        else route(220,266,r.y+41,false,c);
    }

    node(Drives);
    route(272,319,181,g.driveWatts>.01,green);
    p.Text("DRIVES    /    5",334,163,13,legend);
    p.Text(watts(g.driveWatts),334,193,19,typeInk);
    p.Text("Order",512,163,13,legend);
    p.Text(std::format("{}%",policy.drive),512,193,18,typeInk);
    p.Text("Thrust",602,163,13,legend);
    p.Text(pct(g.thrust),602,193,18,g.driveHeat>.68?amber:green);
    for (int i=0;i<5;++i) {
        p.Box(675+i*11,156,7,47,edge);
        const double fill=std::clamp(g.thrust/1.30,0.,1.)*47.;
        if (fill>0.) p.Box(675+i*11,203-fill,7,fill,g.driveHeat>.68?amber:blue);
    }

    for (int side=0;side<2;++side) {
        const bool ac=side==0;
        const auto id=ac?Inverter:Direct;
        const auto r=parts[id];
        const auto mode=ac?policy.ac:policy.dc;
        const auto y=r.y+r.h*.5;
        double incoming=0.;
        for (std::size_t i=0;i<count;++i)
            if (Alternating(static_cast<Circuit>(i))==ac) incoming+=g.circuits[i].input;
        const bool live=mode!=Route::Isolated && !g.shed && incoming>.01;
        node(id,live);
        route(272,319,y,live,ac?blue:green);
        p.Text(ac?"INVERTER":"DC DISTR.",334,r.y+18,13,legend);
        p.Text(Path(mode),334,r.y+44,18,live?typeInk:amber);
        p.Text(watts(incoming),334,r.y+66,14,legend);
        if (ac) p.Text(std::format("Efficiency   {}",pct(Engineering::inverterEfficiency)),334,r.y+94,13,live?blue:legend);
        p.Box(469,y-1,22,2,live?ac?blue:green:edge);
        const auto top=parts[ac?Vent:Cabin];
        const auto bottom=parts[ac?Car:Display];
        p.Box(490,top.y+top.h*.5,2,bottom.y-top.y,live?ac?blue:green:edge);
    }
    for (std::size_t i=0;i<count;++i) {
        const auto id=static_cast<Part>(int(Vent)+int(i));
        const auto r=parts[id];
        const auto& b=g.circuits[i];
        const auto c=Alternating(static_cast<Circuit>(i))?blue:green;
        const bool live=b.fraction>=.99;
        node(id,b.fraction>.001);
        const double y=r.y+.5*r.h;
        p.Box(492,y-1,21,2,live?c:edge);
        p.Dot(491,y,3,live?c:edge);
        p.Dot(529,y,3.4,live?(b.wanted<.1?legend:c):amber);
        p.Text(names[id],541,y,15,typeInk);
        std::string feedback=g.shed?"Cut":policy.open[i]?"Open":b.isolated?"Off":!live?pct(b.fraction):b.wanted<.1?"Idle":watts(b.delivered);
        p.Text(feedback,728,y,14,live?legend:amber,1.);
    }

    p.Box(46,485,695,1,edge);
    for (int i=0;i<2;++i) {
        const auto& feed=g.feeders[i];
        const double x=46.+i*372;
        const double use=feed.rated>0.?feed.watts/feed.rated:0.;
        const auto c=!feed.connected||use>1.?amber:blue;
        p.Text(i?"FEED B":"FEED A",x,506,13,legend);
        p.Text(feed.connected?std::format("{}   /   {:.0f} C",pct(use),feed.temperature):"Offline",x+323,506,14,c,1.);
        Meter(p,x,522,323,7,use,c);
    }
    p.Text(g.tie?"TIE":" / ",394,515,12,g.tie?amber:edge,.5);

    const auto line=[&](int number,std::string_view key,std::string_view value,Ink c=typeInk) {
        const double y=274.+number*32;
        p.Text(key,802,y,14,legend);
        p.Text(value,1113,y,16,c,1.);
    };
    std::string_view help;
    if (selected_==Core) {
        Dial(p,g.temperature,1.,.60,thermal,"CORE HEAT");
        line(0,"Reactor",Book::State(g),g.reactor==Reactor::Online?green:amber);
        line(1,"Extra fuel",std::format("+{}%",policy.injection));
        line(2,"Generation gain",std::format("{:.2f}x",Engineering::Boost(policy.injection*.01)));
        if (g.reactor==Reactor::Starting) line(3,"Start in",std::format("{:.1f} s",g.restartSeconds),amber);
        else if (g.fuelRate>0.) line(3,"Fuel at this rate",std::format("{:.0f} min",g.fuel/g.fuelRate/60.));
        else line(3,"Fuel left",pct(g.fuel));
        help=g.reactor!=Reactor::Online?"Start needs fuel and a cool core.":
            "Extra fuel raises the cap and adds heat.";
    } else if (selected_==Drives) {
        Dial(p,g.driveHeat,1.,.68,g.driveHeat>=.68?amber:blue,"DRIVE HEAT");
        line(0,"Drive order",std::format("{}%",policy.drive));
        line(1,"Useful thrust",pct(g.thrust));
        line(2,"Draw",watts(g.driveWatts));
        line(3,"Requested",watts(g.driveRequest));
        help="Heat reduces thrust before it cuts draw.";
    } else if (selected_==StorageA || selected_==StorageB) {
        const int i=selected_-StorageA;
        const auto& b=g.banks[i];
        Dial(p,b.Fraction(),1.,2.,b.Fraction()<.15?amber:blue,"CHARGE");
        line(0,"Port",BankLabel(policy.bank[i],b));
        line(1,b.watts<0.?"From DC link":"To DC link",watts(b.watts));
        line(2,"Stored",std::format("{:.1f} kWh",b.energy/3.6e6));
        line(3,"Capacity",std::format("{:.1f} kWh",b.capacity/3.6e6));
        help="Hold allows charging but keeps reserve.";
    } else if (selected_==Inverter || selected_==Direct) {
        const bool ac=selected_==Inverter;
        double in=0.,out=0.,want=0.;
        for (std::size_t i=0;i<count;++i) if (Alternating(static_cast<Circuit>(i))==ac) {
            in+=g.circuits[i].input;
            out+=g.circuits[i].delivered;
            want+=g.circuits[i].wanted;
        }
        Dial(p,want>0.?out/want:0.,1.,2.,out+.1<want?amber:green,"SUPPLIED");
        line(0,"Source",Path(ac?policy.ac:policy.dc));
        line(1,"Input",watts(in));
        line(2,"Delivery",watts(out));
        line(3,ac?"Conversion loss":"Demand",watts(ac?in-out:want));
        help="Auto shares the load across both feeds.";
    } else {
        const auto i=selected_-Vent;
        const auto& b=g.circuits[i];
        const bool ac=Alternating(static_cast<Circuit>(i));
        Dial(p,b.fraction,1.,2.,b.fraction<.99?amber:green,"SUPPLIED");
        line(0,ac?"AC branch":"DC branch",Path(ac?policy.ac:policy.dc));
        line(1,"Local relay",policy.open[i]?"Isolated":"Connected");
        line(2,"Demand",watts(b.wanted));
        line(3,"Delivered",watts(b.delivered));
        help=b.limited?"Shared capacity is limiting this service.":
             b.isolated && !policy.open[i]?"The upstream supply is disconnected.":
             "This switch affects only this service.";
    }
    p.Box(802,248,312,1,edge);
    p.Box(802,390,312,1,edge);
    p.Text(Pending()?(selected_==Core?"Standby puts the ship on storage.":"This will interrupt the entire branch."):help,
           958,420,14,Pending()?amber:legend,.5);
    const auto controls=Controls(g,policy);
    for (int i=0;i<controls.count;++i) {
        const auto& c=controls.keys[i];
        cap(Key(i,controls.count),c.legend,First+i,c.selected,c.blocked);
    }
    p.Text(Pending()?"Press Confirm within 3 seconds":"Left / right   Select key      Enter   Apply",958,524,13,Pending()?amber:legend,.5);

    p.Box(21,566,1117,63,black);
    p.Box(23,568,1113,58,layer);
    p.Box(34,579,4,35,tint);
    p.Text(Status(g,policy),51,585,16,warning?tint:typeInk);
    p.Text("Up / down   Inspect circuit       B   Bridge services",51,609,13,legend);
    p.Text(std::format("Wear   {:.1f}%",100.*g.wear),932,609,13,legend,1.);
    cap(reset,"R   Restore auto",Reset);
    cap(history,"D   Diagnostics",Record);
}

} // namespace titan::crew
