// Exercise the straight bench through the same screen rays and input dispatch
// used by a seated player. No renderer or desktop input is required.
#include "CrewTerminal.hpp"
#include "MainSceneFixture.hpp"
#include "EngineeringProof.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace {
using namespace titan;
using namespace titan::crew;
using namespace titan::electrical;
using W=BridgeWatch;
using Key=pixie::Key;
using Mouse=pixie::MouseButton;
constexpr double dt=1./60.;

void Check(bool ok,const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}
pxPoint Mid(HitBox box) { return {box.x+box.w*.5,box.y+box.h*.5}; }

void HistoryAndLayout() {
    W watch;
    District district;
    Meters m;
    m.installed=true;
    m.generationLimit=2.e13;
    m.capacity=1.e13;
    for (int i=0;i<=80;++i) {
        m.seconds=.5*i;
        m.output=1.e11*i;
        district.Supply(m);
        watch.Sample(district);
        watch.Sample(district);
    }
    Check(watch.Available()==61 && std::abs(watch.Ago(W::Fusion,60)-.1)<1.e-6 &&
          std::abs(watch.Ago(W::Fusion,0)-.4)<1.e-6,"Bad 30 second sample window");
    m.seconds=2.;
    district.Supply(m);
    watch.Sample(district);
    Check(watch.Available()==1,"Clock reset spliced two histories");
    const auto initial=watch.Arrangement();
    Check(!watch.Choose(W::recall) && !watch.Choose(W::revert),"Empty save or undo consumed");
    for (int i=0;i<W::Slots;++i)
        for (int j=0;j<i;++j) Check(watch.On(W::Slot(i))!=watch.On(W::Slot(j)),"Duplicate default");
    const W::Hit over{W::Expand,W::A};
    watch.Scroll(over,-.5);
    Check(!watch.CanUndo(),"Half notch changed a page");
    watch.Scroll(over,-.5);
    Check(watch.On(W::A)==watch.On(W::B),"Could not deliberately duplicate a display");
    watch.Press({W::Expand,W::A});
    watch.Cycle(W::A,1);
    Check(watch.Enlarged()==W::A && watch.On(W::A)!=watch.On(W::B) && watch.On(W::B)==W::Drives,
          "Expanded edit leaked to the second display");
    watch.Press({W::Home,W::A});
    watch.Press({W::Undo});
    watch.Press({W::Undo});
    Check(watch.Arrangement()==initial && !watch.CanUndo(),"Undo failed to restore the original assignments");
    watch.Cycle(W::Summary,-1);
    const auto custom=watch.Arrangement();
    Check(watch.Choose(W::stored) && watch.Saved(),"Could not store layout");
    Check(watch.Choose(W::Pages+1) && watch.Arrangement()==W::layouts[1],"Preset failed");
    Check(watch.Choose(W::recall) && watch.Arrangement()==custom,"Lost operator layout");
    Check(watch.Choose(W::revert) && watch.Arrangement()==W::layouts[1],"Bulk edit required multiple undo operations");
    for (int i=0;i<40;++i) watch.Cycle(W::C,1);
    int steps=0;
    while (watch.CanUndo() && steps<100) { watch.Press({W::Undo}); ++steps; }
    Check(steps==16,"Unbounded or broken undo history");
    watch.Toggle(); watch.Toggle();
    Check(watch.Active() && watch.Choose(W::recall) && watch.Arrangement()==custom,"Changing modes lost the layout");
}

void EventAttention() {
    District d;
    Meters m;
    m.installed=m.linkLive=true;
    m.banks={{Bank{100,80},Bank{100,60}}};
    m.seconds=12.;
    for (auto& rail:m.rails) { rail.rated=100.; rail.live=true; }
    auto& ac=m.rails[Id(Rail::AC)];
    ac.jump=24.;
    ac.excursion=.1;
    ac.origin=Circuit::Air;
    d.Supply(m);
    W watch;
    tests::Proof live;
    BridgeWatchFace::Ribbon(live,d,watch);
    Check(W::Read(W::Alerts,d).attention && live.labels.str().find("LIVE  01")!=std::string::npos,
          "No attention cue on a live event");
    ac.jump=ac.excursion=0.;
    m.seconds+=.5;
    d.Supply(m);
    tests::Proof settled;
    BridgeWatchFace::Ribbon(settled,d,watch);
    Check(d.Log().Unread()==1 && !W::Read(W::Alerts,d).attention && !BridgeReports::Notice(d) &&
          !bridge::Read(bridge::Channel::Log,d)[1].warning && settled.labels.str().find("LOG   01")!=std::string::npos,
          "A settled transient must remain in the log without a warning color");
}

void CheckAtlas() {
    using namespace bridge;
    std::vector<HitBox> boxes(BridgeReports::panes.begin(),BridgeReports::panes.end());
    for (const auto& p:bridge::glass) boxes.push_back({double(p.x),double(p.y),double(p.w),double(p.h)});
    boxes.push_back(W::pad);
    for (const auto& r:W::glass) {
        Check(r.x>=0. && r.y>=0. && r.x+r.w<=Repeaters::atlasWidth-28 && r.y+r.h<=Repeaters::atlasHeight-28,
              "Instrument extends beyond atlas");
        for (const auto& p:boxes)
            Check(r.x>=p.x+p.w || r.x+r.w<=p.x || r.y>=p.y+p.h || r.y+r.h<=p.y,"Shared pixels between instruments");
        boxes.push_back(r);
    }
    for (int i=0;i<W::choices;++i) {
        const auto button=W::Choice(i);
        Check(W::OptionAt(Mid(button))==i,"Unreachable page key");
        Check(button.x>=0. && button.y>=0. && button.x+button.w<=1160. && button.y+button.h<=650.,
              "Picker overflow");
    }
    Check(bridge::glassCounts[bridge::main]==8+W::KeyPrev,"Display power estimate does not match the housing");
}

// Store proof sheets only on explicit request. Exercise every combination even
// when running as a read-only CTest against a packaged game.
void Views(const std::filesystem::path& output) {
    using Painter=BridgeWatchFace;
    W watch;
    W::Mask all;
    all.set();
    District d;
    Meters m;
    m.installed=true;
    m.linkLive=true;
    m.capacity=1.64e13;
    m.generationLimit=1.72e13;
    m.linkLimit=1.80e13;
    m.fuelRate=1./61235.;
    m.banks={{Bank{1000,930},Bank{1000,620}}};
    for (int n=0;n<W::samples;++n) {
        m.seconds=.5*n;
        m.output=m.capacity*(.65+.08*std::cos(.25*n));
        m.delivered=m.output*.89;
        m.temperature=.44+n*.005;
        m.thrust=.6;
        d.Supply(m);
        watch.Sample(d);
    }
    const auto save=[&](std::string_view tag) {
        tests::Proof proof;
        Painter::Paint(proof,d,watch,all);
        if (d.Displays().Online(bridge::main,d.Grid())) Painter::Summary(proof,d,watch);
        if (!output.empty()) proof.Save(output/std::format("watch-{}.svg",tag),
                                        bridge::Repeaters::atlasWidth-28,bridge::Repeaters::atlasHeight-28);
        return proof.labels.str();
    };
    for (int i=0;i<W::Pages;++i) {
        for (int j=0;j<W::Slots;++j) {
            const auto slot=W::Slot(j);
            watch.Press({W::Index,slot});
            Check(watch.Choose(i) && watch.On(slot)==i,"Assignment failed");
        }
        const auto reading=W::Read(W::Page(i),d);
        Check(!reading.value.empty() && !reading.other[0].empty() && !reading.other[1].empty() &&
              std::isfinite(W::Fraction(W::Page(i),d)),"Incomplete display data");
        auto labels=save(W::titles[i]);
        Check(labels.find(W::titles[i])!=std::string::npos && labels.find(reading.value)!=std::string::npos,
              "Missing instrument label or reading");
        watch.Press({W::Expand,W::A});
        labels=save(std::format("detail-{}",W::titles[i]));
        Check(labels.find("Inspect")!=std::string::npos && labels.find("Back to grid")!=std::string::npos,
              "Expanded page did not expose its controls");
        Check(watch.Press({W::Inspect,W::A}).where==W::Source(W::Page(i)).where,"Missing page shortcut");
        watch.Press({W::Home,W::A});
        tests::Proof dialog;
        Painter::Picker(dialog,d,watch);
        if (!output.empty()) dialog.Save(output/std::format("selector-{}.svg",W::titles[i]));
    }
    d.Displays().Toggle(bridge::main);
    Check(save("dark").empty(),"Dark glass retained live data");
}

struct Seat {
    pixie::World world;
    CdcView view;
    Terminal terminal;
    pixie::Input input;
    pixie::FramebufferSize size;
    const W& watch;
    District& d;
    W::Planes planes{};
    explicit Seat(const std::filesystem::path& root,pixie::FramebufferSize viewport)
      :size(viewport),watch(terminal.Watch()),d(view.District()) {
        tests::LoadMainScene(world,root);
        view.Build(world,0);
        Check(view.SetActive(true),"Bridge unavailable");
        view.AddSeat({{0.,5.2,-8.71},glm::angleAxis(std::numbers::pi,pxVec3{0,1,0}),{-.84,4.,-9.34},60.},nullptr,{});
        Check(view.SwitchSeat() && view.SwitchSeat() && !view.AtSecondSeat(),"First seat missing");
        view.Frame(size);
        Meters m;
        m.installed=true;
        m.seconds=2.;
        m.linkLive=true;
        m.banks={{Bank{1000.,1000.},Bank{1000.,720.}}};
        d.Supply(m);
        planes=W::Geometry(view.ConsoleTransform(),view.Screens());
        Check(terminal.Modular(view),"Missing Bridge station");
        Step();
    }
    bool Step(bool focused=true) {
        const bool result=terminal.Update(input,view,size,view.Seated() && !view.FreeCameraActive(),focused,dt);
        input.EndUpdate();
        return result;
    }
    bool Tap(Key key) {
        input.SetKey(int(key),true);
        input.SetKey(int(key),false);
        return Step();
    }
    bool Click(pxPoint where,Mouse key=Mouse::Left) {
        input.SetCursor(where);
        input.SetMouseButton(int(key),true);
        input.SetMouseButton(int(key),false);
        return Step();
    }
    pxPoint Pixel(W::Face face,pxPoint pos={.5,.5}) {
        const auto& g=planes[face];
        const auto point=g.center+g.right*(2.*pos.x-1.)+g.up*(1.-2.*pos.y);
        const auto p=view.Frame(size).view.ViewProjection()*pxVec4(point,1.);
        const pxPoint xy{(p.x/p.w+1.)*size.width*.5,(1.-p.y/p.w)*size.height*.5};
        Check(p.w>0. && xy.x>=0. && xy.x<size.width && xy.y>=0. && xy.y<size.height,
              std::format("Off-screen {} at {:.1f},{:.1f} on {}x{}",int(face),xy.x,xy.y,size.width,size.height));
        return xy;
    }
    void Slide(int direction) {
        view.RequestRailStop(direction);
        Check(view.RailMoving(),"Failed to leave rail stop");
        input.SetCursor({100.,100.});
        input.AddScroll({0.,1.});
        Check(!Step() && watch.Hover().action==W::None,"Active buttons while chair in motion");
        for (int i=0;i<150;++i) view.TickRail(dt);
        view.Frame(size);
        Check(!view.RailMoving(),"Slide did not settle");
        Step();
    }
    void Corners(W::Face face) {
        for (const double x:{.01,.99}) for (const double y:{.01,.99}) Pixel(face,{x,y});
    }
};

void Exercise(Seat& s) {
    const auto& w=s.watch;
    const auto& d=s.d;
    const auto policies=d.GridControls();
    const auto original=w.Arrangement();
    const auto selected=s.Pixel(W::Grid,{.75,.25});
    s.input.SetCursor(selected);
    s.input.AddScroll({0.,-1.});
    Check(s.Step() && w.On(W::B)==W::Air && w.On(W::C)==W::Air && w.On(W::A)==W::Fusion,"Wheel missed its tile");
    const auto duplicated=w.Arrangement();
    s.input.AddScroll({0.,1.},pixie::InputModifiers::Control);
    Check(!s.Step() && w.Arrangement()==duplicated,"Ctrl+wheel changed pages");
    s.input.SetCursor({5.,5.},pixie::InputModifiers::None);
    s.input.AddScroll({0.,1.},pixie::InputModifiers::None);
    Check(s.Step() && w.Arrangement()==duplicated,"Crossing a gap leaked a scroll to the camera");
    Check(s.Click(selected) && w.Enlarged()==W::B,"Expansion missed");
    Check(s.Click(s.Pixel(W::Grid)) && w.Enlarged()==W::Slots && w.Arrangement()==duplicated,"Click did not restore grid");
    Check(s.Click(s.Pixel(W::KeyUndo)) && w.Arrangement()==original,"Undo key missed");
    Check(s.Click(s.Pixel(W::KeyNext)) && w.On(W::B)==W::Air,"Next key missed");
    Check(s.Click(s.Pixel(W::KeyPrev)) && w.Arrangement()==original,"Previous key missed");
    Check(s.Click(s.Pixel(W::KeyIndex)) && s.terminal.Name()=="Pages","Pages key missed");
    const auto choice=Mid(W::Choice(W::Water));
    const PanelLayout layout({double(s.size.width),double(s.size.height)},1160,650);
    Check(s.Click(layout.At(choice.x,choice.y)) && w.On(W::B)==W::Water && !s.terminal.Open(),"Picker missed");
    Check(s.Click(s.Pixel(W::Meter),Mouse::Middle) && w.Focus()==W::Dial,"Middle button missed");
    Check(s.Tap(Key::Escape) && !s.terminal.Open(),"Picker leaked Escape");
    Check(s.Tap(Key::Z) && s.Tap(Key::Left) && s.Tap(Key::Enter) && w.On(W::Dial)==W::Transit,"Keyboard picker failed");
    Check(s.Tap(Key::Z) && s.Tap(Key::Tab) && w.Focus()==W::Summary,"Failed to change display by keyboard");
    for (int slot=0;slot<W::Slots;++slot) {
        const auto control=Mid(W::Choice(W::firstSlot+slot));
        Check(s.Click(layout.At(control.x,control.y)) && w.Focus()==slot &&
              s.terminal.Name()=="Pages" && w.Highlight()==w.On(w.Focus()),"Display tabs");
    }
    Check(s.Click(layout.At(choice.x,choice.y)) && w.On(W::Shelf)==W::Water && !s.terminal.Open(),
          "Could not assign an end display from the center");
    const auto saved=w.Arrangement();
    const auto mine=W::Face(W::FirstPreset+3);
    Check(s.Click(s.Pixel(mine)) && w.HasSaved() && w.Saved(),"One-touch save");
    for (int i=0;i<3;++i) {
        const auto button=W::Face(W::FirstPreset+i);
        s.Corners(button);
        Check(s.Click(s.Pixel(button)) && w.HeldPreset()==i && w.Arrangement()==W::layouts[i],"One-touch preset");
    }
    Check(s.Click(s.Pixel(mine)) && w.Saved() && w.Arrangement()==saved,"Recall after presets");
    for (int i=0;i<W::Pages;++i) {
        Check(s.Click(s.Pixel(W::Meter),Mouse::Middle) && s.terminal.Name()=="Pages","No dial picker");
        const auto box=Mid(W::Choice(i));
        Check(s.Click(layout.At(box.x,box.y)) && w.On(W::Dial)==i && !s.terminal.Open(),"Could not assign to dial");
        s.input.SetKey(int(Key::LeftShift),true);
        Check(s.Click(s.Pixel(W::Meter)) && s.terminal.Name()=="Electrical","Shift-click did not open supply");
        s.input.SetKey(int(Key::LeftShift),false);
        s.Tap(Key::Escape);
        constexpr std::array<std::string_view,W::Pages> names{
            "Electrical","Electrical","Plant","Electrical","Electrical","Electrical","Electrical","Flow",
            "Diagnostics","Electrical","Plant","Bridge"
        };
        Check(s.Click(s.Pixel(W::Meter)) && s.terminal.Name()==names[i],
              std::format("Wrong detail page for {}: {}",W::titles[i],s.terminal.Name()));
        Check(s.Tap(Key::Escape) && !s.terminal.Open(),"Could not return to desk from a detail page");
    }
    Check(s.Click(s.Pixel(mine)) && w.Arrangement()==saved,"Recovery after detail inspection");
    Check(!s.Tap(Key::F3),"Reserved engine key consumed");
    const auto before=w.Arrangement();
    s.view.Zoom(2.,selected);
    for (int i=0;i<120;++i) s.view.TickZoom(dt);
    Check(s.Click(selected) && w.Enlarged()==W::B && s.Tap(Key::Escape),"Picking moved after zoom");
    s.view.Zoom(-2.,selected);
    for (int i=0;i<120;++i) s.view.TickZoom(dt);
    Check(w.Arrangement()==before && s.view.ToggleSeat() && !s.Step() && s.view.ToggleSeat() && !s.Step() &&
          w.Arrangement()==before,"Standing up lost a page");
    Check(s.view.ToggleFreeCamera() && !s.Tap(Key::Q) && s.view.ToggleFreeCamera() && w.Arrangement()==before,
          "Free camera changed pages");
    Check(s.view.SwitchSeat() && !s.Step() && !s.Tap(Key::Q) && s.view.SwitchSeat() && w.Arrangement()==before,
          "Second seat received first seat controls");
    Check(s.Tap(Key::X) && !w.Active() && s.Tap(Key::X) && w.Active() && w.Arrangement()==before,"Classic mode");
    Check(!s.Step(false) && w.Hover().action==W::None,"Focus lost with a stale highlight");
    constexpr std::array<std::string_view,4> names{"Electrical","Diagnostics","Rack","Bridge"};
    for (int i=0;i<4;++i) {
        Check(s.Click(s.Pixel(W::Touch,{i%2?.75:.25,i>1?.75:.25})) && s.terminal.Name()==names[i],"Quick link missed");
        Check(s.Tap(Key::Escape) && !s.terminal.Open(),"Panel stayed open");
    }
    Check(w.Arrangement()==before && d.GridControls().drive==policies.drive && d.GridControls().ac==policies.ac &&
          d.GridControls().dc==policies.dc && d.GridControls().bank==policies.bank &&
          d.GridControls().request==Command::None,"Navigation changed the power policy");
    for (const int direction:{-1,1}) {
        s.Slide(direction);
        Check(w.Focus()==(direction<0?W::Left:W::Right),"Chair moved, keyboard focus stayed behind");
        const int lo=direction<0?0:10,hi=direction<0?10:16;
        for (int i=lo;i<hi;++i) {
            s.Corners(W::Face(W::FirstSwitch+i));
            const auto xy=s.Pixel(W::Face(W::FirstSwitch+i));
            Check(s.Click(xy,Mouse::Middle) && s.terminal.Name()=="Electrical" && s.Tap(Key::Escape),
                  "Missing wing key power shortcut");
            Check(s.Click(xy) && w.HeldKey()==i && W::keys[i].Lit(d),std::format("Inactive wing switch {}",i));
        }
        const auto outer=direction<0?W::RoutePanel:W::LevelPanel;
        Check(s.Click(s.Pixel(outer)) && s.terminal.Name()==(direction<0?"Electrical":"Flow"),"End display missed");
        s.Tap(Key::Escape);
        s.Slide(-direction);
    }
    s.d.GridControls().dc=Route::Auto;
    s.d.FanSetting(0);
    Check(W::keys[0].Lit(d) && !W::keys[2].Lit(d) && W::keys[10].Lit(d) && !W::keys[12].Lit(d),
          "Buttons did not follow a remote change");
    s.d.Displays().Toggle(bridge::main);
    const auto visible=bridge::Repeaters::Visible(d,s.view.CameraEye(),s.view.Frame(s.size).view.ViewProjection(),
                                                 s.view.ConsoleTransform());
    Check(!visible[BridgeReports::Digest] && !visible[BridgeReports::Heat] && !visible[BridgeReports::Storage],
          "Sleeping desk still requests cabinet readouts");
    Check(!s.Click(selected) && !s.Tap(Key::Q) && w.Arrangement()==before,"Sleeping post accepted input");
    s.d.Displays().Wake();
    auto m=d.Grid();
    m.linkLive=false;
    s.d.Supply(m);
    Check(!s.Click(selected) && !s.Tap(Key::Z) && w.Arrangement()==before,"Dark screen accepted input");
}
} // namespace

int main(int argc,char** argv) try {
    Check(argc>=2,"Expected project root");
    HistoryAndLayout();
    EventAttention();
    CheckAtlas();
    Views(argc>2?argv[2]:"");
    for (const pixie::FramebufferSize viewport:std::array<pixie::FramebufferSize,6>{{
        {1280,720},{1920,1080},{2560,1032},{3440,1440},{1440,900},{1024,768}}}) {
        Seat s(argv[1],viewport);
        Exercise(s);
        std::cout<<"Verified both wings and central glass at "<<viewport.width<<" x "<<viewport.height<<'\n';
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
