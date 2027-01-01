#pragma once

#include "CdcView.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string_view>

namespace titan::crew {

// A small typesetting grid shared by the deck plan and the systems display.
// It scales from the output framebuffer independently of 3D render scale.
class PanelLayout {
public:
    const double scale;
    const pxPoint origin;

    PanelLayout(pxVec2 size,double width,double height)
        : scale(std::max(.001,std::min({size.x/(width+28),size.y/(height+28),1.75}))),
          origin{std::round((size.x-width*scale)*.5),std::round((size.y-height*scale)*.5)} {}
    pxPoint At(double x,double y) const {
        return {origin.x+std::round(x*scale),origin.y+std::round(y*scale)};
    }
    pxPoint Local(pxPoint p) const { return {(p.x-origin.x)/scale,(p.y-origin.y)/scale}; }
};

class Panel : public PanelLayout {
public:
    pixie::ScreenCanvas& canvas;

    static constexpr pxColorRgba ink{10,19,31}, paper{235,243,248}, muted{165,187,205};
    static constexpr pxColorRgba line{49,76,96}, well{21,37,53}, mint{106,230,203};
    static constexpr pxColorRgba cyan{114,204,241}, amber{252,189,107}, coral{245,104,105};
    Panel(pixie::ScreenCanvas& s, double width, double height)
        : PanelLayout(s.Size(),width,height),canvas(s) {}
    void Line(double x0,double y0,double x1,double y1,double width,pxColorRgba color) const {
        const std::array points{At(x0,y0),At(x1,y1)};
        canvas.Path(points,std::max(1.,width*scale),color);
    }
    void Box(double x,double y,double w,double h,pxColorRgba c) const {
        auto p=At(x,y);
        const auto end=At(x+w,y+h);
        canvas.Rect(p,{std::max(1.,end.x-p.x),std::max(1.,end.y-p.y)},c);
    }
    void Dot(double x,double y,double size,pxColorRgba c) const {
        canvas.Circle(At(x,y),size*scale,c);
    }
    double Width(std::string_view value,double size) const {
        const pixie::TextStyle style{"fonts/inter-regular.ttf",std::max(1.,scale*size),paper};
        return canvas.MeasureText(value,style).x/scale;
    }
    void Text(std::string_view value,double x,double y,double size,pxColorRgba c=paper,double align=0) const {
        const pixie::TextStyle style{"fonts/inter-regular.ttf",std::max(1.,scale*size),c};
        const auto ext=canvas.MeasureText(value,style);
        auto p=At(x,y);
        p.x-=std::round(ext.x*align);
        p.y-=std::round(.5*ext.y);
        canvas.Text(value,p,style);
    }
};

class Hud {
public:
    void Update(const pixie::Input& input,bool active) {
        if (!active) { map_=false; return; }
        if (input.WasPressed(pixie::Key::F1)) { map_=!map_; hidden_=false; floorOffset_=0; }
        if (map_) {
            if (input.WasPressed(pixie::Key::Up)) floorOffset_=(floorOffset_+1)%3;
            if (input.WasPressed(pixie::Key::Down)) floorOffset_=(floorOffset_+2)%3;
        }
        if (input.WasPressed(pixie::Key::F2)) { hidden_=!hidden_; map_=false; }
    }
    bool Hidden() const { return hidden_; }
    bool Map() const { return map_; }
    void Draw(pixie::ScreenCanvas& screen,const CdcView& view,std::string_view action={}) const {
        if (hidden_) return;
        const auto& district=view.District();
        const auto place=district.Locate(view.CharacterEye());
        if (map_) {
            const auto& state=view.CharacterState();
            const auto size=screen.Size();
            screen.Rect({0,0},size,{5,13,21,150});
            Panel p(screen,1120,654);
            p.Box(0,0,1120,654,Panel::ink);
            p.Box(0,0,1120,4,Panel::mint);
            p.Text("L3    /    CREW DISTRICT",30,36,22);
            p.Text(std::format("Currently at    /    {}",district.Title(place)),606,36,16,Panel::paper,.5);
            p.Text("F1    Close",1090,36,15,Panel::mint,1);
            p.Box(30,66,1060,1,Panel::line);
            Plan(p,district,place,view.CharacterFeet(),state.viewYaw,floorOffset_);
            p.Box(30,478,1060,1,Panel::line);
            p.Text("W A S D    Move        Shift    Run        E    Use        Alt    Free look        X    Perspective        L    Wave",32,509,16);
            p.Text("Z    Recenter       Wheel    Distance       Middle    Shoulder       PgUp / PgDn    Bob       Esc    Graphics",32,543,16);
            p.Text("V    Space       F10    Observer       F11    Crosshair       F12    Free camera       F2    Hide HUD",32,577,16);
            p.Text("Enter   Bridge      F7   Habitat      F5   Power      Ctrl   Dive      Space   Surface      1 / 2 / 3   Lift",32,621,15,Panel::mint);
            if (district.UniformAvailable()) p.Text("F6    Outfit",1088,621,15,Panel::mint,1);
            return;
        }
        const auto size=screen.Size();
        const auto title=std::string(district.Title(place));
        const double unit=std::clamp(size.y/900.,.92,1.65);
        const pixie::TextStyle face{"fonts/inter-regular.ttf",15*unit,Panel::paper};
        const pixie::TextStyle small{"fonts/inter-regular.ttf",13*unit,Panel::mint};
        const double width=screen.MeasureText(title,face).x;
        const double x=18*unit,y=17*unit;
        screen.Rect({x,y},{width+120*unit,36*unit},{9,21,33,215});
        screen.Rect({x,y},{3*unit,36*unit},place==Location::Bridge ? Panel::coral : Panel::mint);
        screen.Text(title,{x+14*unit,y+8*unit},face);
        screen.Text("F1   Map",{x+width+40*unit,y+9*unit},small);
        const auto& log=district.Log();
        const auto* latest=log.Latest();
        if (latest && ((log.Unread() && log.Now()-latest->start<6.) || log.ActiveCount())) {
            const auto n=log.ActiveCount();
            const auto label=n?std::format("Grid   /   {} active     F5",n):
                               std::format("Grid   /   {} new     F5",log.Unread());
            const auto w=screen.MeasureText(label,small).x+26*unit;
            const auto at=pxPoint{x,y+42*unit};
            screen.Rect(at,{w,31*unit},{9,21,33,215});
            screen.Rect(at,{3*unit,31*unit},n?Panel::amber:Panel::mint);
            screen.Text(label,{at.x+12*unit,at.y+7*unit},small);
        }
        auto hint=district.Prompt(view.CharacterFeet());
        if (view.CanSit()) hint="E    Sit at console     /     Enter    Bridge services";
        if (view.Lounge().Active()) {
            if (view.Lounge().Seated()) hint="E    Stand up     ·     X    Perspective     ·     F7    Panorama";
            else hint=view.Lounge().Aligning()?"E    Cancel seat":"Standing up";
        } else if (place==Location::Commons && view.District().Console(view.CharacterFeet())==District::Station::None &&
                   view.District().Depth(view.CharacterFeet())<=.105 && Lounge::Nearest(view.CharacterFeet()))
            hint="E    Sit down     ·     F7    Panorama";
        if (view.Swimming()) hint=view.Submerged()?
            "Swimming    /    Space   Surface     ·     F7   Habitat":
            "Swimming    /    Ctrl   Dive under doors     ·     Space   Surface";
        if (!action.empty()) hint=action;
        if (hint.empty()) return;
        const double w=screen.MeasureText(hint,face).x;
        const double left=std::max(8.,(size.x-w)*.5);
        screen.Rect({left-15*unit,size.y-67*unit},{w+30*unit,38*unit},{9,21,33,225});
        screen.Rect({left-15*unit,size.y-67*unit},{3*unit,38*unit},Panel::mint);
        screen.Text(hint,{left,size.y-58*unit},face);
    }
private:
    static void Plan(const Panel& p,const District& district,Location place,pxVec3 feet,double yaw,int offset) {
        using enum Location;
        const int active=feet.y< -6.?0:feet.y<12.?1:2;
        const int floor=(active+offset)%3;
        constexpr std::array decks{"00","05","09"};
        constexpr std::array levels{-16.,4.,20.};
        constexpr std::array labels{"Residential","Operations","Life support"};
        constexpr std::array colors{Panel::mint,Panel::coral,Panel::cyan};
        const auto accent=colors[floor];
        p.Text(std::format("PLAN   {}    /    UP  DOWN",decks[floor]),31,99,13,Panel::muted);
        for (int i=0;i<3;++i) {
            const double y=135+59.*(2-i);
            const bool current=i==floor;
            p.Box(30,y-22,193,51,current?Panel::line:Panel::well);
            p.Box(30,y-22,4,51,current?colors[i]:Panel::line);
            p.Text(decks[i],43,y+3,22,current?Panel::paper:Panel::muted);
            p.Text(labels[i],88,y+3,15,current?Panel::paper:Panel::muted);
            if (i==active) p.Box(207,y,7,7,Panel::amber);
        }
        p.Text("PLAN KEY",30,315,12,Panel::muted);
        p.Box(30,339,11,11,Panel::amber);
        p.Text("You are here",54,344,14);
        p.Box(30,367,11,11,Panel::paper);
        p.Text("Closed door",54,372,14);
        p.Box(30,395,11,11,Panel::mint);
        p.Text("Open passage",54,400,14);
        const auto control=[&](double x,double y) {
            p.Box(x-8,y-6,16,10,Panel::cyan);
            p.Box(x-6,y-4,12,6,Panel::ink);
            p.Box(x-4,y+5,8,2,Panel::cyan);
        };
        control(35,427);
        p.Text("E    Console",54,427,14);
        const auto locker=[&](double x,double y) {
            constexpr pxColorRgba pink{235,176,228};
            p.Box(x-6,y-8,12,16,pink);
            p.Box(x-4,y-6,8,12,Panel::ink);
            p.Box(x-3,y-4,6,2,pink);
            p.Box(x+1,y,2,3,pink);
        };
        if (district.UniformAvailable()) {
            locker(35,453);
            p.Text("E    Locker",54,453,14);
        }
        p.Text("PORT   UP    /    BOW   RIGHT",1116,452,12,Panel::muted,1.);
        p.Box(239,88,1,367,Panel::line);
        const double sx=std::array{16.45,12.05,13.36}[floor], sy=std::array{15.,8.69,11.6}[floor];
        const double origin=std::array{435.,503.,397.}[floor],base=std::array{268.,338.,278.}[floor];
        const double xHere=std::clamp(origin+feet.x*sx,252.,1090.),yHere=base+feet.z*sy;
        auto box=[&](double x,double z,double w,double d,Location id,std::string_view name) {
            const bool here=floor==active && id==place;
            const double cx=origin+x*sx,cy=base+z*sy;
            const auto edge=here?accent:Panel::line;
            p.Box(cx-w*sx*.5,cy-d*sy*.5,w*sx,d*sy,edge);
            p.Box(cx-w*sx*.5+2,cy-d*sy*.5+2,w*sx-4,d*sy-4,here?pxColorRgba{35,78,90}:Panel::well);
            if (!name.empty()) {
                double size=std::clamp((w*sx-8)/(.69*name.size()),11.,15.);
                double tx=cx,ty=cy+((id==WaterWorks || id==Commons)?-23.:id==Engineering?20.:id==Mechanical?-16.:0.);
                // Prefer clear space inside this room. Very small rooms have
                // their full name in the current-location header as well.
                if (here && std::abs(yHere-ty)<23 && std::abs(xHere-tx)<.38*size*name.size()+20) {
                    if (d*sy>67.) ty=cy+(yHere<cy ? 1. : -1.)*std::min(d*sy*.34,29.);
                    else {
                        const double labelEdge=cx+(xHere<=cx ? 1. : -1.)*(w*sx*.5-8.);
                        const double gap=std::abs(labelEdge-xHere)-20.;
                        size=std::min(size,gap/(.735*name.size()));
                        tx=labelEdge+(xHere<=cx ? -.5 : .5)*gap;
                    }
                }
                if (size>=10.5) p.Text(name,tx,ty,size,here?Panel::paper:Panel::muted,.5);
            }
            for (const auto& station:District::stations)
                if (station.place==id) control(origin+sx*station.x,base+sy*station.z);
            if (district.UniformAvailable()) for (const auto& bank:District::lockers)
                if (bank.place==id) locker(origin+sx*bank.x,base+sy*bank.z);
        };
        if (floor==2) {
            box(19.8,0,33.6,5.4,Avenue,"AVENUE");
            box(-3.32,0,12,12,CabinC,"QUARTERS C");
            box(9.18,-8.22,10.4,10.4,Equipment,"EQUIPMENT");
            box(20.44,-9.02,10.76,12,Infirmary,"INFIRMARY");
            box(31.3,-8.02,10,10,AirPlant,"AIR PLANT");
            box(42.92,0,12,13.6,WaterWorks,"WATER");
            box(10.74,8.32,14.76,10.6,Garden,"GREENHOUSE");
        } else if (floor==1) {
            box(0,0,32,23.8,Bridge,"BRIDGE");
            box(38.52,0,16,16,Engineering,"ENGINEERING");
            box(24,-21.24,11.7,11,Workshop,"WORKSHOP");
            box(24,-9.22,5,12.4,Service,"SERVICE");
            box(18.7,-9.14,4.96,11.8,Electrical,"ELEC.");
            box(33.14,-11.88,12.64,7,Mechanical,"MECHANICAL");
            box(23.2,0,14,5.4,Concourse,"CONCOURSE");
        } else {
            box(2.88,0,24,21,Commons,"COMMONS");
            box(33.32,0,8,8,CabinA,"CABIN A");
            box(24,-7.02,8,8,CabinB,"CABIN B");
            box(22.1,0,13.8,5.4,Promenade,"PROMENADE");
        }
        box(21,5.1,4.11,4.15,Lift,district.LiftPowered()?"LIFT":"OFF");
        box(26.42,7.1,4.9,8.16,Stairs,"STAIRS");
        for (std::size_t i=0;i<kPortals.size();++i) {
            const auto& gate=kPortals[i];
            if (gate.y!=levels[floor]) continue;
            const double w=gate.alongX?7:gate.width*sx;
            const double h=gate.alongX?gate.width*sy:6;
            p.Box(origin+sx*gate.x-w*.5,base+sy*gate.z-h*.5,w,h,
                  gate.lift && !district.LiftPowered()?Panel::coral:district.Open(i)>0?Panel::mint:Panel::paper);
        }
        p.Box(origin+24.24*sx,base+2.86*sy-3,4.36*sx,6,Panel::mint);
        if (floor!=active) return;
        p.canvas.FlushLayer();
        p.Dot(xHere,yHere,10,Panel::ink);
        p.Dot(xHere,yHere,7,Panel::amber);
        const double dx=std::sin(yaw),dy=-std::cos(yaw);
        const std::array arrow{p.At(xHere+11*dx-4*dy,yHere+11*dy+4*dx),
                               p.At(xHere+17*dx,yHere+17*dy),
                               p.At(xHere+11*dx+4*dy,yHere+11*dy-4*dx)};
        p.canvas.Path(arrow,3*p.scale,Panel::amber);
    }
    int floorOffset_=0;
    bool map_=false,hidden_=false;
};

} // namespace titan::crew
