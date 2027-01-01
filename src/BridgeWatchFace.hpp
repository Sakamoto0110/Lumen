#pragma once

#include "BridgeWatch.hpp"

namespace titan::crew {

// These coordinates are atlas pixels, independent of the window resolution.
// Text columns never borrow space from the adjacent instrument. The four
// small plots deliberately omit axes and supporting rows.
struct BridgeWatchFace {
    using W=BridgeWatch;
    using B=BridgeReports;
    using Color=pxColorRgba;
    static constexpr Color black{7,14,19}, bed{13,25,32}, tile{17,32,40}, raised{28,49,59},
        rim{52,76,86}, faint{32,50,59}, white{238,244,235}, muted{164,187,193},
        mint{116,231,201}, ice{123,202,246}, honey{249,190,109}, coral{255,129,93},
        violet{184,173,249}, leaf{181,218,130};
    static constexpr std::array<Color,W::Pages> colors{
        mint,ice,ice,violet,honey,mint,mint,ice,honey,mint,leaf,violet
    };
    static constexpr std::array<std::string_view,W::Pages> scaleNames{
        "Output / ceiling","Nominal thrust","Fan range","Travel","Core heat","Tank level",
        "DC limit","Room height","Log capacity","Bank capacity","Brightness","All posts"
    };

    static double Fit(std::string_view text,double width,double height) {
        // Inter's tabular digits are 0.64 em. Reserve extra room for capitals.
        double em=.1;
        for (const unsigned char c:text) {
            if ((c&0xc0)==0x80) continue;
            em+=c==' ' || c=='.' || c==':'?.34:c=='W'||c=='M'||c=='%'?1.:c>='0' && c<='9'?.68:.747;
        }
        return std::min(height,width/em);
    }

    template<class P>
    static void Number(const P& p,double x,double y,double width,double font,const W::Reading& r,Color c,
                       bool center=false) {
        const auto measure=[&](std::string_view word,double size) {
            if constexpr (requires { p.Width(word,size); }) return p.Width(word,size);
            else return .64*size*word.size();
        };
        const auto span=[&](double size) {
            return measure(r.value,size)+(r.unit.empty()?0.:measure(r.unit,size*.48)+.11*size);
        };
        const double size=font*std::min(1.,width/std::max(1.,span(font)));
        const double valueWidth=measure(r.value,size);
        const double start=center?x-span(size)*.5:x;
        p.Text(r.value,start,y,size,white);
        if (!r.unit.empty()) p.Text(r.unit,start+valueWidth+size*.11,y+size*.12,size*.48,c);
    }

    template<class P>
    static void Outline(const P& p,const HitBox& box,double thickness,Color c) {
        p.Box(box.x,box.y,box.w,thickness,c);
        p.Box(box.x,box.y+box.h-thickness,box.w,thickness,c);
        p.Box(box.x,box.y,thickness,box.h,c);
        p.Box(box.x+box.w-thickness,box.y,thickness,box.h,c);
    }

    template<class P>
    static void Gauge(const P& p,double x,double y,double radius,double value,Color color) {
        // An open arc keeps the unit and the two secondary readings separate.
        constexpr int steps=52;
        for (int i=0;i<=steps;++i) {
            const double angle=2.55+i*4.325/steps;
            const double u=std::cos(angle),v=std::sin(angle);
            const auto ink=value>0. && i<=value*steps?color:rim;
            const double start=i%13==0?.80:.884;
            p.Line(x+radius*u*start,y+radius*v*start,x+radius*u,y+radius*v,radius*.047,ink);
        }
        const double theta=2.55+std::clamp(value,0.,1.)*4.325;
        p.Dot(x+std::cos(theta)*radius*1.066,y+std::sin(theta)*radius*1.066,radius*.042,white);
    }

    template<class P>
    static void Bars(const P& p,double x,double y,double w,double h,double value,int steps,Color c) {
        const double pitch=w/steps;
        for (int i=0;i<steps;++i)
            p.Box(x+i*pitch,y,pitch*.80,h,i+.5<value*steps?c:rim);
    }

    template<class P>
    static void Plot(const P& p,const W& watch,W::Page page,double x,double y,double w,double h,Color color) {
        const auto sample=[&](int i) { return y+h-h*std::clamp(watch.Ago(page,i),0.,1.); };
        const double dx=w/(W::samples-1);
        const double thickness=h>70.?5.:4.;
        for (int row=0;row<=2;++row) p.Box(x,y+h*row*.5,w,2,faint);
        for (int col=0;col<=6;++col) p.Box(x+w*col/6.,y,2,h,faint);
        for (int i=1;i<watch.Available();++i) {
            const double xx=x+w-i*dx,yy=sample(i);
            if (yy<y+h-.1) p.Box(xx,yy,dx+.1,y+h-yy,raised);
            p.Line(xx,yy,xx+dx,sample(i-1),thickness,color);
        }
        if (watch.Available()) p.Dot(x+w,sample(0),thickness*1.55,white);
    }

    template<class P>
    static void Rows(const P& p,const W::Reading& r,W::Page page,double x,double y,double width,
                     double spacing,double size) {
        for (int i=0;i<2;++i) {
            const auto label=i?W::labels[page].second:W::labels[page].first;
            const double center=y+i*spacing;
            p.Box(x,center-spacing*.5,width,2,faint);
            p.Text(label,x,center,Fit(label,width*.41,size*.89),muted);
            p.Text(r.other[i],x+width,center,Fit(r.other[i],width*.55,size),white,1.);
        }
    }

    template<class P>
    static void Tile(const P& p,const District& d,const W& watch,W::Slot slot) {
        const auto& grid=W::glass[W::Grid];
        const auto& rect=W::tiles[slot];
        const auto x=grid.x+rect.x,y=grid.y+rect.y;
        const auto page=watch.On(slot);
        const auto value=W::Read(page,d);
        const auto accent=value.attention?coral:colors[page];
        const bool hot=watch.Hover().slot==slot;
        const bool focus=watch.Focus()==slot;
        p.Box(x,y,rect.w,rect.h,hot?raised:tile);
        p.Box(x,y,7,rect.h,accent);
        p.Box(x+25,y+21,45,42,focus||hot?accent:rim);
        p.Text(W::names[slot],x+47,y+42,32,focus||hot?black:white,.5);
        p.Text(W::titles[page],x+86,y+41,36,white);
        if (hot) {
            p.Line(x+376,y+32,x+376,y+54,4,white);
            p.Line(x+365,y+43,x+387,y+43,4,white);
        } else if (value.attention) p.Text("!",x+393,y+40,37,coral,.5);
        Number(p,x+25,y+119,rect.w-51,71,value,accent);
        const auto label=W::labels[page].primary;
        p.Text(label,x+27,y+194,Fit(label,172,31),muted);
        Bars(p,x+217,y+185,rect.w-242,19,W::Fraction(page,d),15,accent);
        if (hot) Outline(p,{x,y,rect.w,rect.h},4,white);
    }

    template<class P>
    static void Detail(const P& p,const District& d,const W& watch,W::Slot slot,const HitBox& area) {
        const auto [x,y,w,full]=area;
        const double h=slot==W::Shelf?full*.91:full;
        const auto page=watch.On(slot);
        const auto value=W::Read(page,d);
        const auto color=value.attention?coral:colors[page];
        const bool hot=watch.Hover().slot==slot;
        const bool big=slot<=W::D;
        p.Box(x,y,w,h,bed);
        p.Box(x,y,w,h*.16,tile);
        p.Box(x,y,9,h*.16,color);
        p.Text(W::titles[page],x+w*.04,y+h*.08,h*.093,white);
        if (!big && watch.Focus()==slot) p.Box(x+w*.78,y+h*.017,w*.20,h*.126,raised);
        p.Text(big?"Back to grid":W::names[slot],x+w*.956,y+h*.08,h*.078,hot?white:color,1.);
        const auto label=W::labels[page].primary;
        p.Text(label,x+w*.04,y+h*.255,h*.076,muted);
        Number(p,x+w*.04,y+h*.423,w*.431,h*.172,value,color);
        Rows(p,value,page,x+w*.50,y+h*.287,w*.463,h*.158,h*.077);
        Plot(p,watch,page,x+w*.043,y+h*.595,w*.904,h*.161,color);
        if (big) {
            p.Text(scaleNames[page],x+38,y+449,30,muted);
            p.Text("30 s",x+577,y+449,30,color,1.);
            const auto& b=W::open;
            p.Box(x+b.x,y+b.y,b.w,b.h,watch.Hover().action==W::Inspect?white:color);
            p.Text("Inspect",x+b.x+b.w*.5,y+b.y+b.h*.5,36,black,.5);
        } else {
            p.Text(scaleNames[page],x+w*.043,y+h*.899,h*.078,muted);
            p.Text("30 s",x+w*.954,y+h*.899,h*.078,color,1.);
        }
        if (hot) Outline(p,{x,y,w,h},4,white);
    }

    template<class P>
    static void Dial(const P& p,const District& d,const W& watch) {
        const auto& area=W::glass[W::Meter];
        const auto [x,y,w,h]=area;
        const auto page=watch.On(W::Dial);
        const auto r=W::Read(page,d);
        const auto c=r.attention?coral:colors[page];
        p.Box(x,y,w,h,bed);
        p.Box(x,y,w,69,tile);
        p.Box(x,y,8,69,c);
        p.Text(W::titles[page],x+27,y+36,38,white);
        const bool focus=watch.Focus()==W::Dial;
        p.Box(x+w-67,y+13,45,43,focus?c:rim);
        p.Text("E",x+w-44,y+35,31,focus?black:white,.5);
        Gauge(p,x+252,y+233,135,W::Fraction(page,d),c);
        Number(p,x+252,y+229,211,69,r,c,true);
        p.Text(W::labels[page].primary,x+252,y+306,32,muted,.5);
        Rows(p,r,page,x+28,y+391,w-56,66,34);
        if (watch.Hover().slot==W::Dial) Outline(p,area,4,white);
    }

    template<class P>
    static void Summary(const P& p,const District& d,const W& watch) {
        const auto& area=B::panes[B::Digest];
        const auto [x,y,w,h]=area;
        const auto page=watch.On(W::Summary);
        const auto value=W::Read(page,d);
        const auto c=value.attention?coral:colors[page];
        p.Box(x,y,w,h,bed);
        p.Box(x,y,w,76,tile);
        p.Box(x,y,8,76,c);
        p.Text(W::titles[page],x+23,y+39,43,white);
        const bool focus=watch.Focus()==W::Summary;
        p.Box(x+w-68,y+15,46,46,focus?c:rim);
        p.Text("F",x+w-45,y+38,33,focus?black:white,.5);
        p.Text(W::labels[page].primary,x+25,y+123,Fit(W::labels[page].primary,183,35),muted);
        const auto primary=value.value+std::string(value.unit.empty() || value.unit=="%"?"":" ")+std::string(value.unit);
        p.Text(primary,x+w-25,y+121,Fit(primary,260,46),c,1.);
        Rows(p,value,page,x+25,y+205,w-50,78,42);
        if (watch.Hover().slot==W::Summary) Outline(p,area,4,white);
    }

    template<class P>
    static void Ribbon(const P& p,const District& d,const W& watch) {
        const auto& area=W::glass[W::Ribbon];
        const auto [x,y,w,h]=area;
        const bool alert=B::Notice(d);
        const bool active=d.Log().ActiveCount()>0;
        const bool hot=watch.Hover().action==W::Log;
        const auto state=alert?honey:mint;
        p.Box(x,y,w,h,bed);
        p.Box(x,y,21,h,state);
        p.Text("LUMEN",x+51,y+37,43,white);
        p.Text("05",x+257,y+37,41,muted);
        p.Box(x+346,y+13,3,47,rim);
        p.Dot(x+395,y+37,10,state);
        p.Text(B::Priority(d),x+426,y+37,42,state);
        if (!watch.Notice().empty()) p.Text(watch.Notice(),x+828,y+37,36,white);
        else {
            p.Box(x+797,y+13,3,47,rim);
            p.Text(bridge::Clock(d.Grid().seconds),x+840,y+37,41,muted);
        }
        p.Box(x+w-303,y,303,h,hot?white:active?honey:raised);
        const auto status=active?std::format("LIVE  {:02}",d.Log().ActiveCount()):
                                 std::format("LOG   {:02}",d.Log().Unread());
        p.Text(status,x+w-152,y+37,43,hot||active?black:d.Log().Unread()?ice:white,.5);
    }

    template<class P>
    static void Icon(const P& p,int index,double x,double y,Color c) {
        const auto stroke=[&](double a,double b,double u,double v) {
            p.Line(x+a,y+b,x+u,y+v,5,c);
        };
        switch (index) {
        case 0: // Power
            stroke(6,-24,-17,3); stroke(-17,3,0,3); stroke(0,3,-6,24);
            stroke(-6,24,17,-4); stroke(17,-4,1,-4); stroke(1,-4,6,-24);
            break;
        case 1: // Log
            for (int i:{-16,0,16}) {
                p.Box(x-22,y+i-4,8,8,c);
                p.Box(x-6,y+i-3,i==16?18:29,6,c);
            }
            break;
        case 2: // Habitat
            stroke(-23,-1,0,-21); stroke(0,-21,23,-1);
            stroke(-17,-6,-17,18); stroke(-17,18,17,18); stroke(17,18,17,-6);
            p.Box(x-5,y+4,10,16,c);
            break;
        case 3: // Directory
            for (int u:{-20,4}) for (int v:{-20,4}) Outline(p,{x+u,y+v,16,16},5,c);
            break;
        }
    }

    template<class P>
    static void Buttons(const P& p,const W& watch) {
        const auto& touch=W::glass[W::Touch];
        p.Box(touch.x,touch.y,touch.w,touch.h,black);
        constexpr std::array<Color,4> tint{mint,honey,ice,violet};
        for (int i=0;i<4;++i) {
            const auto& key=W::shortcuts[i];
            const double x=touch.x+key.x,y=touch.y+key.y;
            const auto action=W::links[i];
            const bool hot=watch.Hover().action==action;
            p.Box(x,y,key.w,key.h,hot?white:tile);
            Icon(p,i,x+48,y+key.h*.5,hot?black:tint[i]);
            const auto caption=W::verbs[action];
            p.Text(caption,x+89,y+key.h*.5,Fit(caption,key.w-97,46),hot?black:white);
        }
    }

    template<class P>
    static void Cap(const P& p,const W& watch,W::Face face) {
        const auto& area=W::glass[face];
        const auto [x,y,w,h]=area;
        const auto action=W::caps[face-W::KeyPrev];
        const auto label=face==W::KeyPrev?"Prev":W::verbs[action];
        const bool hot=watch.Hover().action==action;
        const bool disabled=action==W::Undo && !watch.CanUndo();
        const auto accent=action==W::Index?mint:ice;
        p.Box(x,y,w,h,hot?white:disabled?faint:rim);
        p.Box(x+5,y+6,w-10,h-11,hot?white:raised);
        p.Box(x+29,y+9,w-58,6,disabled?rim:accent);
        p.Text(label,x+w*.5,y+43,Fit(label,w-15,34),disabled?muted:hot?black:white,.5);
    }

    template<class P>
    static void Wing(const P& p,const District& d,const W& watch,int i) {
        const auto& key=W::keys[i];
        const auto [x,y,w,h]=W::glass[W::FirstSwitch+i];
        const bool lit=key.Lit(d),hot=watch.Hover().action==W::Setting && watch.Hover().key==i;
        const bool lamp=d.Systems().LampTest();
        const auto accent=i<3?mint:i<7?ice:i<10?violet:i<13?ice:honey;
        const auto bg=hot?white:lit?raised:tile;
        p.Box(x,y,w,h,hot?white:lit?accent:rim);
        p.Box(x+3,y+3,w-6,h-6,bg);
        p.Box(x+9,y+9,w-18,4,hot?rim:lit?accent:raised);
        p.Text(key.group,x+14,y+34,Fit(key.group,w-60,28),hot?black:lit?accent:muted);
        p.Box(x+w-42,y+24,31,18,black);
        p.Box(x+w-39,y+27,25,12,lamp?white:lit?accent:faint);
        p.Text(key.label,x+w*.5,y+72,Fit(key.label,w-18,37),hot?black:white,.5);
    }

    template<class P>
    static void Preset(const P& p,const W& watch,int i) {
        const auto [x,y,w,h]=W::glass[W::FirstPreset+i];
        const bool hot=watch.Hover().action==W::Preset && watch.Hover().key==i;
        const bool lit=i<3?watch.Arrangement()==W::layouts[i]:watch.Saved();
        const auto accent=i==0?mint:i==1?ice:i==2?leaf:honey;
        const auto label=watch.PresetLabel(i);
        p.Box(x,y,w,h,hot?white:lit?accent:rim);
        p.Box(x+4,y+4,w-8,h-8,hot?white:lit?raised:tile);
        p.Box(x+7,y+6,w-14,6,hot?rim:lit?accent:rim);
        for (int k=0;k<4;++k)
            p.Box(x+16+k*19,y+21,13,9,hot?black:k==i?accent:rim);
        p.Box(x+w-59,y+20,42,10,hot?black:lit?accent:black);
        p.Text(label,x+w*.5,y+h*.62,Fit(label,w-22,47),hot?black:lit?accent:white,.5);
        p.Box(x+9,y+h-11,w-18,6,hot?rim:black);
    }

    template<class P>
    static void Routes(const P& p,const District& d,const W& watch) {
        using R=electrical::Route;
        const auto& area=W::glass[W::RoutePanel];
        const auto [x,y,w,h]=area;
        p.Box(x,y,w,h,bed);
        p.Box(x,y,w,65,tile);
        p.Text("Distribution",x+23,y+33,35,white);
        p.Text("05",x+w-23,y+33,31,mint,1.);
        const auto& g=d.Grid();
        for (int i=0;i<2;++i) {
            const auto& q=g.rails[electrical::Id(i==0?electrical::Rail::DC:electrical::Rail::AC)];
            const auto route=i==0?d.GridControls().dc:d.GridControls().ac;
            const auto color=!q.live?coral:i==0?mint:violet;
            const double cy=y+100.+114*i;
            p.Text(i==0?"DC":"AC",x+23,cy,34,color);
            p.Text(route==R::Isolated?"Off":route==R::A?"Feed A":route==R::B?"Feed B":"Auto",x+100,cy,30,muted);
            const auto reading=q.live?B::Watts(q.watts):std::string("Offline");
            p.Text(reading,x+w-22,cy,Fit(reading,244,36),q.live?white:coral,1.);
            Bars(p,x+24,cy+35,w-43,24,q.rated>0.?q.watts/q.rated:0.,24,color);
        }
        if (watch.Hover().action==W::Distribution) Outline(p,area,4,white);
    }

    template<class P>
    static void Levels(const P& p,const District& d,const W& watch) {
        const auto& area=W::glass[W::LevelPanel];
        const auto [x,y,w,h]=area;
        p.Box(x,y,w,h,bed);
        p.Box(x,y,w,65,tile);
        p.Text("Water level",x+23,y+33,35,white);
        p.Text("00",x+w-23,y+33,31,ice,1.);
        constexpr std::array labels{"Mess","Hall","Cabin A","Cabin B"};
        for (int i=0;i<4;++i) {
            const auto value=d.Systems().Level(static_cast<Habitat::Cell>(i));
            const double cy=y+98.+54.*i;
            const auto color=value>1.28?coral:value>.10?honey:ice;
            p.Text(labels[i],x+23,cy,30,muted);
            Bars(p,x+169,cy-11,166,22,value/Habitat::ceiling,12,color);
            p.Text(std::format("{:.2f} m",value),x+w-22,cy,32,color,1.);
        }
        if (watch.Hover().action==W::Levels) Outline(p,area,4,white);
    }

    template<class P>
    static void Picker(const P& p,const District& d,const W& watch) {
        const auto slot=watch.Focus();
        const auto page=watch.On(slot);
        p.Box(17,21,1126,608,black);
        p.Box(17,21,1126,5,colors[page]);
        p.Box(17,26,1126,94,bed);
        p.Text("05   /   BRIDGE",47,55,16,mint);
        p.Text(std::format("Display {}    /    {}",W::names[slot],W::titles[page]),47,88,27,white);
        for (int i=0;i<W::Slots;++i) {
            const auto box=W::Choice(W::firstSlot+i);
            const bool hot=watch.Highlight()==W::firstSlot+i;
            const bool selected=slot==i;
            p.Box(box.x,box.y,box.w,box.h,hot?white:selected?colors[page]:raised);
            p.Text(W::names[i],box.x+box.w*.5,box.y+box.h*.5,19,hot||selected?black:white,.5);
        }
        p.Text("Tab   Change display",48,136,16,muted);
        p.Text("Choose a page for this display",1110,136,16,muted,1.);
        for (int i=0;i<W::Pages;++i) {
            const auto key=W::Choice(i);
            const auto r=W::Read(W::Page(i),d);
            const bool hot=watch.Highlight()==i;
            const auto tint=r.attention?coral:colors[i];
            p.Box(key.x,key.y,key.w,key.h,hot?raised:i==page?tile:bed);
            if (i==page || hot) Outline(p,key,2,hot?white:tint);
            p.Box(key.x+12,key.y+14,4,23,tint);
            p.Text(W::titles[i],key.x+27,key.y+26,21,white);
            int uses=0;
            std::string_view first;
            for (int k=0;k<W::Slots;++k) {
                if (watch.On(W::Slot(k))!=i) continue;
                if (!uses++) first=W::names[k];
            }
            if (uses) {
                const auto flag=uses>1?std::format("{} +{}",first,uses-1):std::string(first);
                p.Box(key.x+173,key.y+9,73,32,i==page?tint:raised);
                p.Text(flag,key.x+209.5,key.y+25,Fit(flag,66,16),i==page?black:muted,.5);
            }
            const auto label=W::labels[i].primary;
            const auto value=r.value+(r.unit.empty() || r.unit=="%"?"":" ")+std::string(r.unit);
            p.Text(label,key.x+16,key.y+65,Fit(label,91,16),muted);
            p.Text(value,key.x+key.w-16,key.y+65,Fit(value,124,21),tint,1.);
        }
        p.Text("All displays",48,495,21,white);
        p.Text("Saved layouts last for this session",1105,495,16,muted,1.);
        const std::array<std::string_view,7> labels{
            W::layoutNames[0],W::layoutNames[1],W::layoutNames[2],watch.Saved()?"Saved":"Save mine",
            "Load mine","Undo","Close"
        };
        for (int i=W::Pages;i<=W::exit;++i) {
            const auto key=W::Choice(i);
            const bool enabled=(i!=W::recall || watch.HasSaved()) && (i!=W::revert || watch.CanUndo());
            const bool hot=enabled && watch.Highlight()==i;
            const bool active=i<W::stored && watch.Arrangement()==W::layouts[i-W::Pages];
            p.Box(key.x,key.y,key.w,key.h,hot?white:active?raised:enabled?tile:bed);
            if (active) p.Box(key.x,key.y+key.h-4,key.w,4,mint);
            p.Text(labels[i-W::Pages],key.x+key.w*.5,key.y+key.h*.5,19,
                   hot?black:active?mint:enabled?white:muted,.5);
        }
    }

    static void Help(pixie::ScreenCanvas& screen,const CdcView& view,const W& watch) {
        const auto size=screen.Size();
        const auto& d=view.District();
        const auto hover=watch.Hover();
        const bool on=d.Displays().Online(bridge::main,d.Grid());
        const bool interactive=on && !view.RailMoving();
        const auto slot=hover.slot<W::Slots?hover.slot:watch.Focus();
        std::string caption;
        if (!on) caption=d.Displays().Awake(bridge::main)?"Display power offline":"Desk asleep";
        else if (view.RailMoving()) caption="Chair in motion";
        else if (hover.slot<W::Slots)
            caption=std::format("{}   /   {}     Click  {}",W::names[slot],W::titles[watch.On(slot)],W::verbs[hover.action]);
        else if (hover.action==W::Index || hover.action==W::Previous || hover.action==W::Next)
            caption=std::format("{}   /   {}    {}",W::names[slot],W::titles[watch.On(slot)],W::verbs[hover.action]);
        else if (hover.action==W::Setting) {
            const auto& key=W::keys.at(hover.key);
            caption=std::format("{}   /   {}     Click  Set",key.group,key.label);
        } else if (hover.action==W::Preset) {
            if (hover.key==3) caption=watch.HasSaved()?"Recall my layout":"Save this layout";
            else caption=std::format("{}    /    All displays",watch.PresetLabel(hover.key));
        } else if (hover.action!=W::None) caption=std::string(W::verbs[hover.action]);
        else caption=std::format("Bridge   /   05     ·     {}   {}",W::names[slot],W::titles[watch.On(slot)]);
        const double font=std::clamp(size.x/96.,12.,17.);
        const pixie::TextStyle accent{"fonts/inter-regular.ttf",font,interactive?mint:honey};
        const pixie::TextStyle normal{"fonts/inter-regular.ttf",font,white};
        double x=16.,y=size.y-14.-font*2.35;
        if (view.Exploring()) {
            const pxPoint center{size.x*.5,size.y*.5};
            screen.Circle(center,4.,black);
            screen.Circle(center,2.,hover.action==W::None?muted:mint);
        }
        screen.Rect({x,y},{size.x-32.,font*2.35},{6,14,21,224});
        x+=14.;
        const auto part=[&](std::string_view word,const pixie::TextStyle& style) {
            const auto extent=screen.MeasureText(word,style);
            if (x+extent.x>size.x-25.) return;
            screen.Text(word,{x,y+(font*2.35-extent.y)*.5},style);
            x+=extent.x+font*1.65;
        };
        part(caption,accent);
        if (interactive) {
            if (hover.action==W::Setting) part("Middle  Power",normal);
            else part(hover.slot<W::Slots?"Wheel  Page":"Q  Next",normal);
        }
        if (interactive) part("Z  Pages",normal);
        part("A / D  Slide",normal);
        part("E  Stand",normal);
        part("X  Classic",normal);
        if (interactive && hover.slot<W::Slots) part("Shift + click  Power",normal);
        part("Enter  Directory",normal);
        if (interactive) part("Ctrl + wheel  Zoom",normal);
        part(view.Exploring()?"F11  Pointer":"RMB  Look",normal);
    }

    template<class P>
    static void Paint(const P& p,const District& d,const W& watch,W::Mask mask) {
        const auto& pad=W::pad;
        p.Box(pad.x,pad.y,pad.w,pad.h,rim);
        p.Box(pad.x+2,pad.y+4,pad.w-4,pad.h-8,black);
        p.Box(1696,2052,10,12,raised);
        p.Box(1696,2072,10,12,rim);
        if (!d.Displays().Online(bridge::main,d.Grid())) {
            // The glass goes dark. Physical switches stay on the housing.
            for (int i=W::KeyPrev;i<W::Faces;++i) {
                if (!mask[i]) continue;
                const auto& r=W::glass[i];
                p.Box(r.x,r.y,r.w,r.h,tile);
                Outline(p,r,4,rim);
            }
            return;
        }
        if (mask[W::Grid]) {
            const auto& r=W::glass[W::Grid];
            if (watch.Enlarged()==W::Slots) {
                p.Box(r.x,r.y,r.w,r.h,black);
                for (int i=0;i<4;++i) Tile(p,d,watch,W::Slot(i));
            } else Detail(p,d,watch,watch.Enlarged(),r);
        }
        if (mask[W::Meter]) Dial(p,d,watch);
        if (mask[W::Ribbon]) Ribbon(p,d,watch);
        if (mask[W::Touch]) Buttons(p,watch);
        if (mask[W::West]) Detail(p,d,watch,W::Left,W::glass[W::West]);
        if (mask[W::East]) Detail(p,d,watch,W::Right,W::glass[W::East]);
        if (mask[W::Tray]) Detail(p,d,watch,W::Shelf,W::glass[W::Tray]);
        if (mask[W::RoutePanel]) Routes(p,d,watch);
        if (mask[W::LevelPanel]) Levels(p,d,watch);
        for (int i=W::KeyPrev;i<W::FirstSwitch;++i) if (mask[i]) Cap(p,watch,W::Face(i));
        for (int i=W::FirstSwitch;i<W::FirstPreset;++i) if (mask[i]) Wing(p,d,watch,i-W::FirstSwitch);
        for (int i=W::FirstPreset;i<W::Faces;++i) if (mask[i]) Preset(p,watch,i-W::FirstPreset);
        if (d.Displays().Identifying(bridge::main,d.Grid().seconds))
            for (int i=0;i<W::Faces;++i) if (mask[i]) Outline(p,W::glass[i],7,honey);
    }
};

} // namespace titan::crew
