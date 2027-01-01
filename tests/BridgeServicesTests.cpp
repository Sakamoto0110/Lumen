// Public Bridge services and diagnostics. Exercise the project UI and the
// same collision geometry as the character, without opening a graphics device.
#include "CrewTerminal.hpp"
#include "MainSceneFixture.hpp"
#include "EngineeringProof.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace titan;
using namespace titan::crew;
using namespace titan::electrical;
using Key=pixie::Key;
using Console=BridgeConsole;
using Face=Console::Face;
using Book=BridgeReports;
using namespace std::literals;
constexpr double dt=1./60.;

void Check(bool ok,std::string_view reason) {
    if (!ok) throw std::runtime_error(std::string(reason));
}

struct Flight {
    PowerNetwork grid;
    Engineering plant;
    Flight() {
        PowerSetup setup;
        setup.distributors={{"A",900'000.},{"B",900'000.}};
        setup.ties={{0,1}};
        plant.Install(setup,100'000.);
        grid.Reset(setup);
    }
    void Tick(District& d,int n=1) {
        for (int i=0;i<n;++i) {
            plant.SetInputs(d.GridControls(),d.GridDemand());
            d.GridControls().request=Command::None;
            plant.Step(grid,{},dt);
            d.Supply(plant.Read());
        }
    }
};

bool Overlap(HitBox a,HitBox b) {
    return a.x < b.x+b.w && b.x < a.x+a.w && a.y < b.y+b.h && b.y < a.y+a.h;
}

void Layout() {
    using namespace bridge;
    std::vector<HitBox> rects(Book::panes.begin(),Book::panes.end());
    for (const auto& p:glass) {
        Check(p.owner<bridge::size && p.index<std::size_t(glassCounts[p.owner]),"Unbound glass");
        const auto n=glm::normalize(glm::cross(p.right,p.up));
        const auto eye=stations[p.owner].seat+pxVec3(0,1.42,0);
        Check(glm::dot(n,eye-p.center)>.04 && std::abs(glm::dot(p.right,p.up))<.00001,"Inverted glass");
        Check(std::abs(p.w*glm::length(p.up)/(p.h*glm::length(p.right))-1.)<.016,"Stretched glass");
        HitBox r{double(p.x),double(p.y),double(p.w),double(p.h)};
        Check(r.x>=0 && r.y>=0 && r.x+r.w<=Repeaters::atlasWidth-28 &&
              r.y+r.h<=Repeaters::atlasHeight-28,"Texture outside atlas");
        for (const auto& old:rects) Check(!Overlap(old,r),"Overlapping atlas cells");
        rects.push_back(r);
    }
    for (const auto& pane:Book::Glasses(pxMat4(1.))) {
        if (pane.slot==Book::Services || pane.slot==Book::Main) continue;
        const auto n=glm::normalize(glm::cross(pane.right,pane.up));
        Check(Book::Pick(pxMat4(1.),{pane.center+n*.2,-n})==pane.slot,"Desk glass is not clickable");
        Check(Book::Pick(pxMat4(1.),{pane.center-n*.2,n})!=pane.slot,"Touch worked through glass");
    }
    for (const auto pixels:{pxVec2(800,600),pxVec2(1280,720),pxVec2(1920,1080),pxVec2(3440,1440)}) {
        const PanelLayout layout(pixels,1160,650);
        Console controls;
        const auto center=[&](HitBox r) {
            const auto pt=layout.At(r.x+r.w*.5,r.y+r.h*.5);
            Check(pt.x>=0 && pt.y>=0 && pt.x<pixels.x && pt.y<pixels.y,"Off-screen click");
            return layout.Local(pt);
        };
        for (std::size_t i=0;i<bridge::size;++i) {
            controls.Start(Face::Directory,i);
            const auto r=Console::Marker(i);
            Check(controls.Pick(center(r))==Console::Station0+int(i),"Wrong station after scaling");
            for (std::size_t j=0;j<i;++j)
                if (bridge::Deck(i)==bridge::Deck(j)) Check(!Overlap(r,Console::Marker(j)),"Marker occluded");
        }
        for (int i=0;i<Console::Station0;++i) {
            const bool log=(i>=Console::PulseAC && i<=Console::Newer) || i>=Console::Event0;
            controls.Start(log?Face::Diagnostics:Face::Directory);
            Check(controls.Pick(center(Console::buttons[i]))==i,"Incorrect soft-key geometry");
        }
    }
    std::cout<<rects.size()<<" planar instruments, "<<bridge::size<<" directory entries, four viewport sizes.\n";
}

void CheckApproaches(const std::filesystem::path& root,const std::filesystem::path& output) {
    pixie::World world;
    tests::LoadMainScene(world,root);
    pixie::CollisionWorld3D collision;
    District d;
    Check(d.Build(world,collision),"Missing district collision world");
    pixie::CharacterMotor3D motor;
    motor.capsule.radius=.30;
    motor.capsule.halfSegment=.60;
    std::ofstream report;
    if (!output.empty()) {
        report.open(output/"access.csv");
        report<<"station,level,x,y,z,approachMeters\n";
    }
    int missing=0;
    for (std::size_t i=0;i<bridge::size;++i) {
        const auto& s=bridge::stations[i];
        const auto across=glm::cross(s.facing,pxVec3(0,1,0));
        bool seen=false;
        // A gallery is a loop around an open atrium. On its narrow sides
        // walk along the floor, not through a railing from the void.
        for (const auto& [offset,direction]:std::array{
            std::pair{-2.23*s.facing,s.facing},
            std::pair{-1.14*s.facing-1.32*across,across},
            std::pair{-1.14*s.facing+1.32*across,-across},
            std::pair{-2.23*s.facing-1.04*across,s.facing},
            std::pair{-2.23*s.facing+1.04*across,s.facing}}) {
            if (seen) break;
            pixie::CharacterMotion3D motion;
            const auto start=s.seat+offset;
            if (std::abs(start.x)>15.6 || (start.y>2. && std::abs(start.z)<8.35 &&
                std::abs(start.x)<12.35 && i!=bridge::main)) continue;
            motion.position=start+pxVec3(0.,.92,0.);
            for (int tick=0;tick<60;++tick) {
                motion=pixie::MoveCharacter3D(collision,motor,motion,direction*2.,dt);
                const auto floor=motion.position-pxVec3(0.,.90,0.);
                if (!motion.grounded || std::abs(floor.y-s.seat.y)>.15) continue;
                const auto reached=d.BridgePost(floor);
                const double walked=glm::dot(floor-start,direction);
                if (reached!=i || walked<.40) continue;
                if (report) report<<std::format("{},{},{:.3f},{:.3f},{:.3f},{:.3f}\n",s.title,bridge::Deck(i)+1,
                                                floor.x,floor.y,floor.z,walked);
                Check(d.BridgePost(floor+pxVec3(0,4,0))!=i,"Post reached through a deck");
                seen=true;
                break;
            }
        }
        if (!seen) {
            std::cerr<<"No walk-up route at "<<s.title<<'\n';
            ++missing;
        }
    }
    Check(!missing,"Station approach failed");
    std::cout<<"Grounded walk-up access at all directory entries, three distinct floors.\n";
}

void TestDirectory() {
    using namespace bridge;
    Flight f;
    District d;
    f.Tick(d,60);
    Console c;
    auto& net=d.Displays();
    const auto before=d.Grid().circuits[Id(Circuit::Bridge)].delivered;
    for (std::size_t i=0;i<bridge::size;++i) {
        c.Start(Face::Directory,i);
        Check(c.Selected()==i && c.Level()==Deck(i),"Walk-up chose another station");
        c.Press(Console::Find,d);
        Check(net.Identifying(i,d.Grid().seconds)==(glassCounts[i]!=0),"Locator on wrong glass");
        const auto original=net.Feed(i);
        const auto other=static_cast<Channel>((int(original)+1)%int(Channel::Count));
        c.Press(Console::Channel0+int(other),d);
        Check(net.Feed(i)==(Routable(i)?other:original),"Channel routing failed");
        c.Press(Console::Sleep,d);
        if (glassCounts[i]) {
            Check(!net.Online(i,d.Grid()) && !net.Identifying(i,d.Grid().seconds),"Standby panel is lit");
            f.Tick(d,1);
            Check(d.Grid().circuits[Id(Circuit::Bridge)].delivered<before,"Standby has no power effect");
        }
    }
    Check(net.Sleeping()==std::size_t(std::ranges::count_if(glassCounts,[](int n){return n!=0;})),"Missing glass");
    c.Press(Console::WakeAll,d);
    Check(!net.Sleeping(),"Wake all failed");
    f.Tick(d,320);
    c.Start(Face::Directory,1);
    c.Press(Console::Channel2,d);
    Check(c.Press(Console::Primary,d)==Console::Result::Habitat,"Wrong service for habitat");
    c.Press(Console::Channel3,d);
    Check(c.Press(Console::Primary,d)==Console::Result::Power && c.Target()==ElectricalStation::Car,
          "Transit shortcut skipped its circuit");
    c.Press(Console::Channel4,d);
    c.Press(Console::Primary,d);
    Check(c.Current()==Face::Diagnostics,"No route to recorder");
    c.Press(Console::PulseAC,d);
    Check(c.Confirming() && d.GridControls().request==Command::None,"Test ran before confirmation");
    c.Advance(3.1);
    c.Press(Console::PulseAC,d);
    Check(c.Confirming() && d.GridControls().request==Command::None,"Old confirmation armed a test");
    c.Blur();
    c.Press(Console::PulseAC,d);
    Check(c.Confirming() && d.GridControls().request==Command::None,"Focus change kept confirmation");
    c.Press(Console::PulseAC,d);
    f.Tick(d,6);
    Check(d.Log().Active(Rail::AC) && !d.Grid().TestReady(Rail::AC),"No calibration pulse");
    c.Press(Console::Acknowledge,d);
    Check(!d.Log().Unread() && d.Log().ActiveCount(),"Acknowledge cancelled the condition");
    f.Tick(d,180);
    Check(d.Log().Unread()==1 && !d.Log().ActiveCount(),"Missing return edge");
    c.Press(Console::Event1,d);
    Check(c.Press(Console::Power,d)==Console::Result::Power && c.Target()==ElectricalStation::Vent,
          "Inspection jump lost event source");
    c.Press(Console::ReadAll,d);
    Check(!d.Log().Unread(),"Acknowledge all missed a recovered event");
    d.GridControls().dc=Route::Isolated;
    f.Tick(d);
    Check(!d.Grid().DisplaysOn() && Repeaters::Brightness(d)==0.,"Unpowered glass visible");
    Check(Repeaters::Visible(d,{0.,1.,0.},pxMat4(1.),pxMat4(1.)).none(),"Blackout submitted panels");
}

void TestInput(const std::filesystem::path& root) {
    pixie::World world;
    tests::LoadMainScene(world,root);
    auto& spawn=scenes::Find<scenes::BridgeEntry3D>(world,scenes::kBridge,scenes::kEntry).Get<scenes::BridgeEntry3D>();
    spawn.x=-7.28; spawn.y=0.; spawn.z=0.; spawn.yawDegrees=-90.;
    CdcView view;
    view.Build(world,0);
    Check(view.SetActive(true) && view.CharacterActive(),"Walking unavailable");
    view.Frame({1280,720});
    Flight f;
    auto& d=view.District();
    f.Tick(d,10);
    Check(d.BridgePost(view.CharacterFeet())==1,"Approach missed pilot");
    Terminal terminal;
    pixie::Input input;
    auto step=[&](bool focus=true) {
        const auto consumed=terminal.Update(input,view,{1280,720},true,focus,dt);
        input.EndUpdate();
        return consumed;
    };
    const auto key=[&](Key k) {
        input.SetKey(int(k),true);
        input.SetKey(int(k),false);
        return step();
    };
    const auto click=[&](HitBox r) {
        input.SetCursor(PanelLayout({1280,720},1160,650).At(r.x+r.w*.5,r.y+r.h*.5));
        input.SetMouseButton(int(pixie::MouseButton::Left),true);
        input.SetMouseButton(int(pixie::MouseButton::Left),false);
        return step();
    };
    Check(!key(Key::F3) && key(Key::E) && terminal.Name()=="Bridge","Local activation or reserved key");
    Check(key(Key::Enter) && terminal.Name()=="Electrical","Pilot failed to launch drives");
    Check(click(ElectricalStation::history) && terminal.Name()=="Diagnostics","Mouse missed log");
    Check(key(Key::F3) && terminal.Name()=="Diagnostics","Engine key left diagnostics");
    Check(key(Key::Num2) && step(false) && key(Key::Num2) && d.GridControls().request==Command::None,"Focus leak");
    Check(click(Console::buttons[Console::PulseDC]) && d.GridControls().request==Command::TestDC,"Confirm click");
    f.Tick(d,12);
    Check(key(Key::Escape) && !terminal.Open(),"Closing leaked");
    f.Tick(d,150);
    Check(d.Log().Unread()==2,"Closing the panel paused the flight recorder");
    Check(key(Key::Enter) && key(Key::D) && key(Key::A) && d.Log().Unread()==1,"Keyboard recovery");
    Check(key(Key::G) && terminal.Name()=="Electrical","Inspection did not open distribution");
    Check(key(Key::B) && click(Console::buttons[Console::Level2]) && click(Console::Marker(11)),
          "Directory navigation failed");
    Check(key(Key::Num2) && d.Displays().Feed(11)==bridge::Channel::Drive,"Click changed another station");
    Check(key(Key::Space) && !d.Displays().Awake(11),"Panel standby");
    Check(key(Key::E) && !terminal.Open(),"Use key did not close");
    Check(key(Key::F5) && key(Key::D) && key(Key::Tab) && terminal.Name()=="Rack","Cross-panel navigation");
    Check(key(Key::Escape) && !terminal.Open(),"Could not resume");
}

void Proofs(const std::filesystem::path& folder) {
    if (folder.empty()) return;
    District d;
    Flight f;
    Console c;
    f.Tick(d,132);
    const auto save=[&](std::string_view name) {
        tests::Proof image;
        c.Paint(image,d);
        image.Save(folder/std::format("bridge-{}.svg",name));
    };
    c.Start(Face::Diagnostics);
    save("idle");
    d.GridControls().request=Command::TestAC;
    f.Tick(d,285);
    d.GridControls().request=Command::TestDC;
    f.Tick(d,134);
    save("pulses");
    d.GridControls().open[Id(Circuit::Garden)]=true;
    f.Tick(d,33);
    save("open");
    c.Press(Console::Event1,d);
    save("history");
    c.Press(Console::ReadAll,d);
    c.Press(Console::Latest,d);
    d.GridControls().open[Id(Circuit::Garden)]=false;
    f.Tick(d,101);
    d.FanSetting(2);
    f.Tick(d,6);
    save("start");
    c.Start(Face::Directory,1);
    save("flight");
    c.Press(Console::Level1,d);
    save("gallery");
    c.Press(Console::Level2,d);
    c.Press(Console::Station0+10,d);
    c.Press(Console::Sleep,d);
    save("hangar");
    f.Tick(d,60);
    tests::Proof tiles;
    bridge::Repeaters::Mask all;
    all.set();
    bridge::Repeaters::Paint(tiles,d,Book::Page::Supply,all);
    tiles.Save(folder/"bridge-atlas.svg",bridge::Repeaters::atlasWidth-28,bridge::Repeaters::atlasHeight-28);
    std::ofstream csv(folder/"service-planes.csv");
    csv<<"post,x,y,z,rightX,rightY,rightZ,upX,upY,upZ,u,v,w,h\n";
    for (const auto& g:bridge::glass) {
        csv<<bridge::stations[g.owner].code;
        for (const auto& v:{g.center,g.right,g.up}) csv<<','<<v.x<<','<<v.y<<','<<v.z;
        csv<<','<<g.x<<','<<g.y<<','<<g.w<<','<<g.h<<'\n';
    }
    d.GridControls().dc=Route::Isolated;
    f.Tick(d);
    c.Start(Face::Diagnostics);
    save("dark");
}
} // namespace

int main(int argc,char** argv) try {
    const std::filesystem::path output=argc>2?argv[2]:"";
    Proofs(output);
    Layout();
    TestDirectory();
    if (argc>1) {
        CheckApproaches(argv[1],output);
        TestInput(argv[1]);
    }
    std::cout<<"Bridge service navigation, lamp circuit, history, calibration and desk touch passed.\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
