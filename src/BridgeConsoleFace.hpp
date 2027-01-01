#pragma once

#include "BridgeConsole.hpp"
#include "ElectricalFace.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace titan::crew {

namespace bridgeInk {
using namespace instrumentInk;
constexpr Ink field{9,19,24}, grid{37,58,67}, selection{39,66,69}, white{235,239,226};
constexpr std::array<std::string_view,3> floors{"01    Flight deck","02    Gallery","03    Hangar link"};

template<class Surface>
void Frame(const Surface& p,int x,int y,int w,int h) {
    p.Box(x,y,w,h,lip);
    p.Box(x,y,w,h-2,black);
    p.Box(x+3,y+4,w-6,h-10,recess);
}
template<class Surface>
void Legend(const Surface& p,int x,int y,std::string_view title,std::string_view value,Ink color=white) {
    p.Text(title,x,y,12,legend);
    p.Text(value,x,y+22,18,color);
}
inline std::string Effect(const electrical::PowerRecorder::Event& e) {
    if (!e.affected) return "No service loss recorded";
    constexpr std::array<std::string_view,electrical::count> names{"Air","Pumps","Lift","Cabin","Garden","Bridge"};
    std::string out;
    for (std::size_t i=0;i<names.size();++i)
        if (e.Affects(static_cast<electrical::Circuit>(i))) {
            if (!out.empty()) out+=" / ";
            out+=names[i];
        }
    return out;
}

template<class Surface>
void Scope(const Surface& p,const District& d,int index) {
    using namespace electrical;
    const auto& q=d.Grid().rails[index];
    const auto& log=d.Log();
    const int x=26+index*564;
    const auto tint=index?green:blue;
    Frame(p,x,80,544,229);
    p.Text(index?"DC    /    Distribution":"AC    /    Inverter",x+19,108,18,tint);
    const auto state=q.live?std::format("{:.1f}% V",100.*q.voltage):"Offline";
    p.Text(state,x+519,108,21,q.live && std::abs(q.voltage-1.)<.06?tint:amber,1.);
    constexpr double upper=135., lower=231., span=lower-upper;
    const double left=x+63., w=452.;
    p.Box(left-1,upper-3,w+2,span+5,field);
    for (int n=0;n<=4;++n) p.Box(left+w*n/4.,upper,1,span,grid);
    for (int n=0;n<=2;++n) {
        p.Box(left,upper+n*span*.5,w,1,n==1?lip:grid);
        p.Text(std::format("{}%",130-n*30),left-7,upper+n*span*.5,11,n==1?white:legend,1.);
    }
    // Min/max envelopes keep a spike shorter than one chart pixel visible.
    // The thin bars are power as a fraction of local board capacity.
    const auto y=[](double v){ return 135.+std::clamp((1.3-v)/.6,0.,1.)*96.; };
    const auto dx=w/(PowerRecorder::points-1.);
    double last=0.;
    bool joined=false;
    for (std::size_t i=0;i<PowerRecorder::points;++i) {
        const auto& sample=log.Ago(PowerRecorder::points-1-i);
        if (!sample.Valid()) { joined=false; continue; }
        const auto& band=sample.boards[index];
        const auto x0=left+i*dx;
        const auto bottom=y(band.low),top=y(band.high);
        const double h=std::min(1.,band.peak)*span;
        if (h>0.) p.Box(x0-1,lower-h,2,h,index?Ink{26,57,55}:Ink{24,47,64});
        const auto c=band.low<.70?red:bottom>y(.94)||top<y(1.06)?amber:tint;
        if (joined) p.Line(x0-dx,last,x0,(top+bottom)*.5,1.7,c);
        if (bottom-top>.1) p.Box(x0-1,top,2,bottom-top,c);
        joined=true;
        last=(top+bottom)*.5;
    }
    p.Text("-15 s",left,244,11,legend);
    p.Text("Now",left+w,244,11,legend,1.);
    p.Text("Load",x+23,273,13,legend);
    p.Text(BridgeReports::Watts(q.watts),x+70,273,17,white);
    p.Text("Rated",x+209,273,13,legend);
    p.Text(BridgeReports::Watts(q.rated),x+262,273,17,white);
}
} // namespace bridgeInk

template<class Surface>
void BridgeConsole::Button(const Surface& p,int action,std::string_view text,bool on,bool enabled) const {
    using namespace bridgeInk;
    const auto& r=buttons[action];
    const bool over=hover_==action && enabled;
    const bool armed=confirm_==action;
    const auto c=!enabled?lip:armed?amber:on?green:over?white:typeInk;
    p.Box(r.x,r.y,r.w,r.h,black);
    p.Box(r.x+1,r.y+1,r.w-2,r.h-4,over?white:armed?brass:on?green:enabled?lip:edge);
    p.Box(r.x+2,r.y+2,r.w-4,r.h-7,!enabled?seam:over?lip:on?selection:keytop);
    if (on || armed) p.Box(r.x+8,r.y+r.h-9,r.w-16,2,c);
    p.Text(text,r.x+r.w*.5,r.y+r.h*.5-1.5,r.w<90?13:r.w<146?14:15,c,.5);
}

template<class Surface>
void BridgeConsole::Paint(const Surface& p,const District& d) const {
    using namespace bridgeInk;
    const auto& log=d.Log();
    p.Box(0,0,1160,650,black);
    p.Box(2,2,1156,645,lip);
    p.Box(3,4,1154,640,casing);
    p.Box(8,9,1144,631,seam);
    p.Box(9,10,1142,628,casing);
    p.Box(18,15,1124,55,seam);
    p.Box(19,16,1122,53,{32,42,48});
    for (int x:{11,1149}) for (int y:{12,320,636}) {
        p.Dot(x,y,4.3,black); p.Dot(x,y,3.,silver);
        p.Box(x-2,y,4,1,black);
    }
    for (int j=0;j<3;++j) p.Line(36+j*10,54,45+j*10,30,6,j==0?brass:amber);
    p.Text("LUMEN",82,33,15,typeInk);
    p.Text("L3   /   05",82,53,12,silver);
    p.Box(154,27,1,32,lip);
    const bool history=face_==Face::Diagnostics;
    p.Text(history?"Power quality":"Bridge services",174,42,22,typeInk);
    p.Text(bridge::Clock(log.Now()),358,42,15,legend);
    const auto status=log.Unread()?std::format("{} new",log.Unread()):std::string("Seen");
    p.Dot(461,42,4,log.ActiveCount()?red:log.Unread()?amber:green);
    p.Text(status,474,42,14,log.Unread()?amber:legend);
    Button(p,Directory,"B   Stations",!history);
    Button(p,Diagnostics,"D   Diagnostics",history);
    Button(p,Power,"G  Grid");
    Button(p,Habitat,"H  Habitat");
    Button(p,Close,"Esc");
    if (history) DrawLog(p,d);
    else DrawDirectory(p,d);
}

template<class Surface>
void BridgeConsole::DrawLog(const Surface& p,const District& d) const {
    using namespace bridgeInk;
    using namespace electrical;
    const auto& log=d.Log();
    const auto& g=d.Grid();
    for (int i=0;i<2;++i) {
        Scope(p,d,i);
        const auto rail=i?Rail::DC:Rail::AC;
        const bool ready=g.TestReady(rail);
        const bool fired=confirm_==(i?PulseDC:PulseAC);
        const auto title=g.testCooldown>0.?std::format("Wait   {:.1f} s",g.testCooldown):
                         !ready?std::string("Unavailable"):fired?std::string("Confirm   0.8 s"):
                         std::string(i?"2   DC test":"1   AC test");
        Button(p,i?PulseDC:PulseAC,title,false,ready);
    }
    const auto list=log.Entries();
    const auto row=Row(list);
    const auto first=row/pageSize*pageSize;
    const auto* current=list.At(row);
    Frame(p,26,317,661,313);
    Frame(p,698,317,436,313);
    p.Box(33,325,647,32,layer);
    p.Text("TIME",72,341,12,legend);
    p.Text("BOARD",175,341,12,legend);
    p.Text("EVENT",247,341,12,legend);
    p.Text("DURATION",524,341,12,legend,1.);
    p.Text("STATE",648,341,12,legend,1.);
    if (!current) {
        p.Text("No events recorded",356,435,21,white,.5);
        p.Text("Start a load test to check the response.",356,470,15,legend,.5);
    }
    for (int i=0;i<pageSize;++i) {
        const auto* e=list.At(first+i);
        if (!e) break;
        const auto& r=buttons[Event0+i];
        const bool selected=e==current;
        const auto c=e->active?(e->Transient()?amber:red):e->acknowledged?legend:green;
        const double y=r.y+r.h*.5;
        p.Box(r.x,r.y,r.w,r.h,selected?selection:hover_==Event0+i?grid:i%2?field:recess);
        if (selected) p.Box(r.x,r.y,3,r.h,green);
        if (!e->acknowledged) p.Dot(60,y,3.,amber);
        p.Text(bridge::Clock(e->start),72,y,14,selected?white:legend);
        p.Text(bridge::Side(*e),175,y,14,e->rail==Rail::AC?blue:green);
        p.Text(Recorder::Label(e->kind),247,y,15,white);
        if (e->test) p.Text("TEST",382,y,11,blue);
        const auto seconds=e->Duration(log.Now());
        p.Text(seconds<60.?std::format("{:.2f} s",seconds):bridge::Clock(seconds),524,y,14,typeInk,1.);
        p.Text(e->active?"Active":"Recovered",648,y,14,c,1.);
    }
    Button(p,Latest,"Home   Live",!selectedId_);
    Button(p,Newer,"PgUp   Newer",false,first>0);
    Button(p,Older,"PgDn   Older",false,first+pageSize<list.size);
    p.Text(std::format("{:02} / {:02}      {} active",list.size?first/pageSize+1:0,(list.size+pageSize-1)/pageSize,
                       log.ActiveCount()),294,596,14,log.ActiveCount()?amber:legend,.5);
    p.Box(705,325,422,32,layer);
    p.Text(current?std::format("EVENT   #{:04}",current->id):"RECORDER",719,341,13,white);
    p.Text(confirm_!=None?"Repeat to confirm":!message_.empty()?message_:
           std::string_view(current?(current->acknowledged?"Seen":"Unread"):"15 seconds"),1114,341,14,
           confirm_!=None?amber:legend,1.);
    if (!current) {
        p.Text("Reading the plots",719,394,19,white);
        p.Text("Line    Voltage relative to nominal",719,434,15,green);
        p.Text("Bars    Load relative to board rating",719,463,15,blue);
        p.Text("A test draws power for 0.8 seconds.",719,505,15,typeInk);
        p.Text("Press the test button twice to run it.",719,532,15,legend);
    } else {
        const auto& e=*current;
        const auto part=bridge::Inspect(e);
        const auto source=e.source==Circuit::Count ? Recorder::Label(e.kind) : ElectricalStation::names[part];
        p.Text(source,719,383,20,white);
        p.Text(e.test?"Load test":e.active?"Active":"Recovered",1113,383,15,e.active?amber:green,1.);
        p.Box(719,405,395,1,edge);
        const auto watts=BridgeReports::Watts;
        if (e.Transient()) {
            Legend(p,719,425,"STEP",std::format("{}{}",e.delta>0.?"+":"-",watts(std::abs(e.delta))),amber);
        } else Legend(p,719,425,"LOWEST SUPPLY",BridgeReports::Percent(e.worst),e.affected?amber:white);
        Legend(p,868,425,"PEAK LOAD",watts(e.peak));
        if (e.Local()) Legend(p,1005,425,"VOLTAGE",std::format("{:.0f}–{:.0f}%",100*e.low,100*e.high),blue);
        else Legend(p,1005,425,"SCOPE","Ship",blue);
        p.Text("AFFECTED SERVICES",719,481,12,legend);
        p.Text(Effect(e),719,505,15,e.affected?amber:green);
        p.Box(719,524,395,1,edge);
        p.Text(std::format("G    Inspect {}",ElectricalStation::names[part]),719,546,15,white);
        p.Text(e.active?"Live":bridge::Clock(e.end),1114,546,14,legend,1.);
    }
    Button(p,Acknowledge,"A   Acknowledge",false,current && !current->acknowledged);
    Button(p,ReadAll,"Mark all seen",false,log.Unread()>0);
}

template<class Surface>
void BridgeConsole::DrawDirectory(const Surface& p,const District& d) const {
    using namespace bridgeInk;
    const auto& net=d.Displays();
    const auto& g=d.Grid();
    const auto& s=bridge::stations[station_];
    const auto page=net.Feed(station_);
    const auto rows=bridge::Read(page,d);
    const bool lit=net.Online(station_,g);
    const bool route=bridge::Routable(station_);
    const bool glass=bridge::glassCounts[station_]>0;
    Frame(p,26,80,673,550);
    Frame(p,710,80,424,550);
    for (int i=0;i<3;++i) Button(p,Level0+i,floors[i],Level()==i);
    // The projection is fixed in room coordinates. A selected station never
    // moves under the mouse when the operator changes floors.
    p.Box(47,157,630,391,field);
    for (int j=-3;j<=3;++j) p.Box(362+j*78,158,1,389,grid);
    for (int j=-2;j<=2;++j) p.Box(48,348+j*63,628,1,grid);
    p.Box(360,158,3,389,edge); p.Box(48,347,628,3,edge);
    p.Box(71,163,582,2,lip); p.Box(71,533,582,2,lip);
    p.Box(51,183,2,331,lip); p.Box(671,183,2,331,lip);
    p.Line(52,184,72,164,2,lip); p.Line(652,164,672,184,2,lip);
    p.Line(52,514,72,534,2,lip); p.Line(652,534,672,514,2,lip);
    p.Box(180,236,114,25,layer);
    p.Text("PORT",237,248,12,legend,.5);
    p.Box(180,435,114,25,layer);
    p.Text("STARBOARD",237,447,12,legend,.5);
    if (Level()==1) {
        p.Box(280,176,164,32,layer);
        p.Box(280,488,164,32,layer);
        p.Text("Gallery",362,504,13,legend,.5);
        p.Text("Exit",622,348,13,legend,.5);
    }
    std::size_t online=0,visible=0;
    for (std::size_t i=0;i<bridge::size;++i) {
        if (bridge::Deck(i)!=Level()) continue;
        ++visible;
        const auto r=Marker(i);
        const bool powered=net.Online(i,g);
        const bool locator=powered && net.Identifying(i,g.seconds);
        if (powered) ++online;
        const bool over=hover_==Station0+int(i);
        const bool selected=i==station_;
        const auto tint=locator?amber:selected?green:powered?blue:lip;
        p.Box(r.x,r.y,r.w,r.h,over?white:tint);
        p.Box(r.x+1,r.y+1,r.w-2,r.h-2,selected?selection:over?lip:field);
        p.Text(bridge::stations[i].code,r.x+r.w*.5,r.y+14,13,selected?white:tint,.5);
        if (i==origin_) p.Box(r.x+6,r.y+r.h+2,r.w-12,3,amber);
    }
    p.Text(std::format("{} of {} online",online,visible),48,573,16,online==visible?green:amber);
    if (origin_!=bridge::none) {
        p.Box(362,571,12,3,amber);
        p.Text(std::format("Here    /    {}",bridge::stations[origin_].title),384,573,14,legend);
    }
    p.Text("Up / down    Floor        Left / right    Station        Enter    Open service",48,602,14,legend);

    p.Box(718,89,408,55,layer);
    p.Text(s.title,736,116,20,white);
    const auto link=!g.DisplaysOn()?"Grid offline":!lit?"Asleep":net.Identifying(station_,g.seconds)?"Locating":"Online";
    p.Text(link,1108,116,15,lit?green:amber,1.);
    const auto label=bridge::channels[static_cast<int>(page)];
    p.Text(label,737,163,15,blue);
    p.Text(!glass?"Local access":std::format("{} displays",bridge::glassCounts[station_]),1107,163,13,legend,1.);
    for (int j=0;j<4;++j) {
        const auto& r=rows[j];
        const double y=191.+j*35.;
        p.Text(r.label,737,y,15,legend);
        Meter(p,832,y-3,109,7,r.fraction,r.warning?amber:blue);
        p.Text(r.value,1107,y,16,r.warning?amber:white,1.);
    }
    p.Box(737,318,370,1,edge);
    p.Text(route?"DISPLAY SOURCE":"DEDICATED VIEW",737,339,12,legend);
    if (message_.empty()) p.Text(route?"Select to assign":"Fixed layout",1107,339,13,legend,1.);
    else p.Text(message_,1107,339,13,amber,1.);
    for (int j=0;j<5;++j) Button(p,Channel0+j,bridge::channels[j],int(page)==j,route);
    constexpr std::array<std::string_view,5> links{
        "Power distribution","Drive group","Habitat systems","Lift circuit","Power diagnostics"};
    Button(p,Primary,std::format("Enter    /    {}",links[int(page)]),true);
    Button(p,Sleep,net.Awake(station_)?"Space   Sleep":"Space   Wake",!net.Awake(station_),glass);
    Button(p,Find,"L   Locate",net.Identifying(station_,g.seconds),glass && lit);
    Button(p,Recall,"C   Call lift",d.Busy(),d.LiftPowered() && !d.Busy());
    Button(p,WakeAll,"Wake all",false,net.Sleeping()>0);
    p.Text(g.DisplaysOn()?"DC link":"Portable access",736,608,13,g.DisplaysOn()?legend:amber);
    p.Text(BridgeReports::Watts(g.circuits[electrical::Id(electrical::Circuit::Bridge)].delivered),1108,608,13,white,1.);
}

} // namespace titan::crew
