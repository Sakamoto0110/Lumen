#include "MainSceneFixture.hpp"
#include "CdcView.hpp"
#include "GraphicsMenu.hpp"
#include "PanelProjection.hpp"
#include "CharacterVisibility.hpp"
#include "CrewFraming.hpp"
#include "CrewDesk.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using titan::crew::Location;
using titan::CharacterCommand;
constexpr double dt=1./60;

void Check(bool ok, std::string_view reason) {
    if (!ok) throw std::runtime_error(std::string(reason));
}

struct Walk {
    pixie::World world;
    titan::CdcView view;
    int ticks=0, moving=0, cuts=0;
    double worstSeam=0, worstStep=0;
    bool fast=false;
    explicit Walk(const std::filesystem::path& root, bool compact=true) {
        titan::tests::LoadMainScene(world,root);
        view.Build(world,0);
        Check(view.District().Enabled() && view.WalkAvailable(), "District or character unavailable");
        Check(view.SetActive(true) && view.CharacterActive(),"Expected on-foot start");
        view.District().CompactStairs(compact);
        view.SetSteppedTurning(true);
        view.Frame({1600,900});
        Idle(6);
    }
    pxVec3 P() const { return view.CharacterFeet(); }
    void At(Location expected) const {
        const auto& d=view.District();
        const auto actual=d.Locate(view.CharacterEye());
        if (expected!=actual) throw std::runtime_error(std::format("Expected {}, got {}", d.Title(expected),d.Title(actual)));
        Check(d.Visible(titan::crew::District::Scope(expected),view.CameraEye()),
            std::format("Camera lost the occupied scope at {}",d.Title(expected)));
        if (expected==Location::Commons || expected==Location::CabinA || expected==Location::CabinB)
            Check(!view.SeeBridge(),"Bridge passes left running in the residential district");
    }
    void Tick(const CharacterCommand& cmd={}) {
        ++ticks;
        const auto start=P();
        const auto before=view.CameraEye();
        const auto oldRay=before-view.CharacterEye();
        const auto oldYaw=view.CharacterState().viewYaw;
        view.District().Advance(dt);
        view.DriveCharacter(cmd,dt);
        auto delta=P()-start;
        Check(pixie::IsFinite3D(P()) && pixie::IsFinite3D(view.CameraEye()),"Non-finite pose");
        if (std::abs(delta.y)>1) {
            ++cuts;
            Check(std::abs(std::abs(delta.y)-(P().y>5.?8.:12.))<.003 && P().z>3.01 && P().z<5.47,"Unexpected vertical discontinuity");
            auto error=(view.CameraEye()-before)-pxVec3(0,delta.y,0);
            if (cmd.look.freeLook) {
                // A deliberate pan moves the lens even in an empty corridor.
                // Compare two boom vectors in the same heading and eye frame.
                const double angle=view.CharacterState().viewYaw-oldYaw;
                const double c=std::cos(angle),s=std::sin(angle);
                const pxVec3 expected{oldRay.x*c-oldRay.z*s,oldRay.y,oldRay.x*s+oldRay.z*c};
                error=view.CameraEye()-view.CharacterEye()-expected;
                std::cout<<std::format("Turning seam: raw {:.4f}, residual {:.4f} m\n",
                    glm::length((view.CameraEye()-before)-pxVec3(0,delta.y,0)),glm::length(error));
            }
            worstSeam=std::max(worstSeam,glm::length(error));
            Check(glm::length(error)<.145,std::format("Camera jumped {:.3f} m at stair transition {:.2f} -> {:.2f}",
                  glm::length(error),start.y,P().y));
        } else {
            worstStep=std::max(worstStep,std::abs(delta.y));
            Check(std::abs(delta.y)<.187,"A step fell off the path");
        }
        Check(std::hypot(delta.x,delta.z)<.079,"Nonphysical horizontal motion");
    }
    void Idle(int n) { while (n-->0) Tick(); }
    void Look(double yaw,double pitch=-.09) {
        CharacterCommand c;
        c.look.yawDelta=std::remainder(yaw-view.CharacterState().viewYaw,2*std::numbers::pi);
        c.look.pitchDelta=pitch-view.CharacterState().viewPitch;
        Tick(c);
        Idle(38);
    }
    void To(double x,double z) {
        for (int attempt=0;attempt<4;++attempt) {
            const double dx=x-P().x,dz=z-P().z;
            const double d=std::hypot(dx,dz);
            if (d<.116) return;
            Look(std::atan2(dx,-dz));
            CharacterCommand c;
            c.movement={0,1};
            c.run=fast;
            const int count=std::max(1,int(std::lround(d/(dt*(fast?4.:1.6)))));
            for (int i=0;i<count || (view.Swimming() && i<2*count);++i) {
                if(i>0 && std::hypot(x-P().x,z-P().z)<.03) break;
                Tick(c);
                ++moving;
            }
            Idle(3);
        }
        if (std::hypot(x-P().x,z-P().z)>.116)
            throw std::runtime_error(std::format("Blocked en route to {:.2f}/{:.2f} at {:.3f}/{:.3f}/{:.3f}",
                                               x,z,P().x,P().y,P().z));
    }
    void Deck(double height) const {
        Check(std::abs(P().y-height)<.07,std::format("Wrong landing: {:.3f} (expected {:.3f})",P().y,height));
    }
    void Hold(std::size_t i) {
        const auto& portal=titan::crew::kPortals[i];
        To(portal.x,portal.z);
        for(int n=0;n<180;++n) {
            Tick();
            Check(view.District().Open(i)>.97,"Door closed on an occupied sill");
        }
    }
    void Lift(bool up) {
        To(21,0);
        To(21,1.99);
        Idle(332); // An empty lift may have to answer a call from the other deck.
        To(21,5.12);
        At(Location::Lift);
        const auto start=P();
        Tick({.interact=true});
        for(int n=0;n<336;++n) {
            const auto& lift=view.District();
            if (lift.Elevation() < 3.99 && lift.Elevation()>-15.99) {
                Check(lift.Open(3)==0 && lift.Open(4)==0,"Open lift door between decks");
                Check(std::abs(P().y-lift.Elevation())<.012,"Passenger lost the moving floor");
                Check(std::hypot(P().x-start.x,P().z-start.z)<.002,"Passenger slid out of car");
            }
            CharacterCommand c;
            if (n>=58 && n<220) c.movement={1,1};
            Tick(c);
        }
        Deck(up?4:-16);
        Check(!view.District().Riding(),"Passenger retained after docking");
        To(21,0);
        At(up?Location::Concourse:Location::Promenade);
    }
    void Transfer(int destination) {
        auto& lift=view.District();
        Check(!lift.Busy(),"Attempted a second trip before docking");
        To(21,0);
        To(21,1.92);
        Idle(492);
        To(21,5.12);
        At(Location::Lift);
        Tick({.liftStop=destination});
        Check(lift.Riding(),"Direct lift selection ignored");
        for(int n=0;n<500 && lift.Busy();++n) {
            if (std::abs(lift.Elevation()-P().y)>.016)
                throw std::runtime_error("Lift detached from passenger");
            if (std::abs(lift.Elevation()-4.)>.1 && lift.Elevation()>-15.9 && lift.Elevation()<19.9)
                for (int i:{3,4,8}) Check(lift.Open(i)==0,"Landing open during direct trip");
            CharacterCommand c;
            if (n==114) c.liftStop=(destination+1)%3;
            Tick(c);
        }
        Check(!lift.Busy() && !lift.Riding(),"Lift never docked");
        Deck(std::array{-16.,4.,20.}.at(destination));
        Idle(31);
        To(21,0);
        At(std::array{Location::Promenade,Location::Concourse,Location::Avenue}.at(destination));
    }
    void Stairs(bool up,bool compact,bool upper=false) {
        const int total=upper?4:5;
        const int flights=compact?2:total;
        const double top=upper?20.:4.,bottom=upper?4.:-16.;
        const double first=up?27.64:25.18, other=up?25.18:27.64;
        To(first,0);
        const int start=moving;
        To(first,4.2);
        At(Location::Stairs);
        for (int j=0;j<flights;++j) {
            const double expected=(up?bottom:top)+(up?4.:-4.)*(compact && j==1?total-1:j);
            Deck(expected);
            To(first,9.921);
            Deck(expected+(up?2:-2));
            To(other,9.921);
            To(other,4.2);
            Deck(expected+(up?4:-4));
            if(j+1!=flights) To(first,4.2);
        }
        To(other,0);
        Deck(up?top:bottom);
        if (upper) At(up?Location::Avenue:Location::Concourse);
        else At(up?Location::Concourse:Location::Promenade);
        std::cout<<std::format("{} flights {} at {:.1f} m/s: {:.2f} moving seconds (excluding stationary looks), worst seam {:.4f} m\n",
                flights*2,up?"up":"down",fast?4.:1.6,(moving-start)*dt,worstSeam);
    }
};

void CheckRoute(const std::filesystem::path& root,bool fast,bool compact) {
    Walk w(root,compact);
    w.fast=fast;
    if(fast) {
        CharacterCommand c;
        c.look.switchPerspective=true;
        w.Tick(c);
        w.Idle(30);
        Check(w.view.CharacterState().firstPerson,"First-person transition failed");
    }
    w.At(Location::Bridge);
    w.Hold(0);
    w.To(19.8,0);
    w.At(Location::Concourse);
    if (compact) {
        w.Hold(1);
        w.To(33.69,0);
        w.At(Location::Engineering);
        w.To(38,3.8);
        w.To(43.81,3.8);
        w.To(44.76,0);
        w.To(43.81,-3.88);
        w.To(33.15,-3.88);
        w.To(33.15,0);
        w.To(24,0);
        w.Hold(2);
        w.To(24,-5.22);
        w.At(Location::Service);
        w.To(24,-9.14);
        w.Hold(17);
        w.To(19.12,-9.14);
        w.At(Location::Electrical);
        w.To(24,-9.14);
        w.To(24,-11.88);
        w.Hold(16);
        w.To(29.97,-11.88);
        w.At(Location::Mechanical);
        w.To(24,-11.88);
        w.Hold(15);
        w.To(24,-18.39);
        w.At(Location::Workshop);
        w.To(24,0);
    }
    w.view.District().PowerLift(false);
    w.To(21,0);
    w.Look(std::numbers::pi);
    for (int i=0;i<170;++i) w.Tick({.movement={0,1},.run=true});
    Check(w.P().z<2.6 && w.view.District().Open(3)==0,"Closed shaft not protected");
    w.To(21,0);
    w.Stairs(false,compact);
    if(compact) {
        w.To(20.82,0);
        w.Hold(5);
        w.To(11.28,0);
        w.At(Location::Commons);
        w.To(9.98,2.03);
        w.To(11.28,0);
        w.To(22.12,0);
        w.Hold(6);
        w.To(33.32,0);
        w.At(Location::CabinA);
        w.To(34.01,1.64);
        w.To(32.33,0);
        w.To(24,0);
        w.Hold(7);
        w.To(24,-6.72);
        w.At(Location::CabinB);
        w.To(24,0);
    }
    w.Stairs(true,compact);
    w.Stairs(true,compact,true);
    if (compact) {
        for (auto [gate,loc] : {std::pair{9,Location::WaterWorks},{10,Location::AirPlant},
                {11,Location::Infirmary},{12,Location::Equipment},{13,Location::CabinC},{14,Location::Garden}}) {
            const auto& g=titan::crew::kPortals.at(gate);
            if (!g.alongX) w.To(g.x,0);
            w.Hold(gate);
            w.To(g.x+(g.alongX?(g.x<10?-3.:3.):0.),g.z+(g.alongX?0.:g.z<0?-3.:3.));
            w.Deck(20);
            w.At(loc);
            Check(!w.view.SeeBridge(),"Bridge pass leaked into upper deck");
            w.To(g.alongX?(g.x<10?6.:34.):g.x,0);
            w.At(Location::Avenue);
        }
    }
    w.Stairs(false,compact,true);
    Check(w.cuts==(compact?4:0),"Missing or repeated transition");
    if (compact) {
        w.view.District().PowerLift(true);
        w.Lift(false);
        w.Lift(true);
        w.Transfer(2);
        w.Transfer(0);
        w.Transfer(2);
        w.Transfer(1);
    }
    w.To(13.75,0);
    w.At(Location::Bridge);
    w.Deck(4);
    std::cout<<std::format("Returned to bridge after {} ticks, highest vertical step {:.4f} m\n",w.ticks,w.worstStep);
}

void CheckRecovery(const std::filesystem::path& root) {
    Walk w(root);
    w.fast=true;
    w.To(25.18,0);
    w.To(25.18,4.21);
    w.To(25.18,9.90);
    w.To(27.64,9.90);
    w.To(27.64,4.21);
    w.To(26.19,4.21);
    w.Deck(-12);
    w.To(26.64,4.21);
    w.Deck(0);
    w.To(26.18,4.21);
    w.Deck(-12);
    Check(w.cuts==3,"Immediate reversal must not re-trigger a crossing while idle");
    w.To(25.18,4.21);
    w.To(25.18,9.90);
    w.To(27.64,9.90);
    w.To(27.64,0);
    w.Lift(true);
}

// Approach a sill while looking along the wall, reverse on the threshold
// and return diagonally. A motor that only handles W fails this route.
void CheckSidePassages(const std::filesystem::path& root,bool fast) {
    Walk w(root);
    w.fast=fast;
    const auto pass=[&](std::size_t id,int sign) {
        const auto& g=titan::crew::kPortals.at(id);
        const pxVec3 forward=g.alongX?pxVec3(sign,0,0):pxVec3(0,0,sign);
        const pxVec3 side{forward.z,0,-forward.x};
        const pxVec3 center{g.x,g.y,g.z};
        const auto near=center-forward*1.63;
        w.To(near.x,near.z);
        w.Look(std::atan2(forward.z,forward.x));
        // Resolve to local axes after the view has settled. The first stride
        // turns out of the normal standing glance deadband.
        w.Idle(23);
        const auto reach=[&](pxVec3 target) {
            for(int i=0;i<235;++i) {
                const auto off=target-w.P();
                const double len=std::hypot(off.x,off.z);
                if (len<.075) return;
                const auto dir=off/len;
                w.Tick({.movement={glm::dot(dir,forward),glm::dot(dir,side)},.run=fast});
                const auto relative=w.P()-center;
                const double crossing=std::abs(glm::dot(relative,forward));
                Check(std::abs(relative.y)<.12,"Lateral crossing lost floor height");
                if (crossing<.12 && w.view.District().Open(id)<.47)
                    throw std::runtime_error("Walked through a closed door");
            }
            throw std::runtime_error(std::format("Gate {} blocked a side pass at {:.2f}, {:.2f}",
                                                 id,w.P().x,w.P().z));
        };
        reach(center+forward*1.63);
        reach(center+side*.322);
        w.Idle(79);
        reach(center+forward*.871-side*.413);
        reach(near+side*.285);
        reach(near);
    };
    pass(0,1);
    w.To(21,0);
    pass(3,1);
    w.To(24,0);
    pass(2,-1);
    w.To(24,-9.14);
    pass(17,-1);
    w.To(24,-11.88);
    pass(16,1);
    w.To(24,-12.81);
    pass(15,-1);
    w.To(24,0);
    w.To(27.92,0);
    pass(1,1);
    w.To(21,0);
    w.Lift(false);
    pass(4,1);
    w.To(21,0);
    pass(5,-1);
    w.To(24,0);
    pass(7,-1);
    w.To(26.99,0);
    pass(6,1);
    w.To(21,0);
    w.Lift(true);
    w.Transfer(2);
    pass(8,1);
    w.To(21,0);
    pass(9,1);
    w.To(31.3,0);
    pass(10,-1);
    w.To(20.44,0);
    pass(11,-1);
    w.To(9.18,0);
    pass(12,-1);
    w.To(9.18,0);
    pass(13,-1);
    w.To(10.74,0);
    pass(14,1);
    w.To(10.74,0);
    w.Transfer(1);
    w.To(13.75,0);
    w.Deck(4);
    std::cout << "Sideways and diagonal crossings of eighteen doors at " << (fast?4.:1.6) << " m/s passed.\n";
}

void CheckScenery() {
    using namespace titan::crew;
    const pxVec3 origin{3709.,-391.,1027.};
    Ambience clock;
    clock.ToggleExterior();
    int frames=0;
    for (int angle=0;angle<4;++angle) {
        for(int i=0;i<320;++i) {
            const auto rotation=glm::angleAxis(.02*i,glm::normalize(pxVec3{1.,2.,.5}));
            const auto camera=FrameWindow(clock,origin,rotation);
            for(int j=0;j<8;++j) {
                const auto end=kWindowCenter+kWindowExtent*pxVec3{j&1?1.:-1.,j&2?1.:-1.,j&4?1.:-1.};
                const auto point=camera.WorldToScreen(origin+rotation*end);
                Check(point && point->pixel.x>60 && point->pixel.x<kWindowSize.width-60 &&
                      point->pixel.y>42 && point->pixel.y<kWindowSize.height-42,"Clipped ship on commons wall");
            }
            clock.Advance(.5);
            ++frames;
        }
        clock.NextAngle();
    }
    std::cout<<frames<<" moving hull frames fit the commons wall.\n";
}

void CheckAmbience() {
    titan::crew::Ambience view;
    const auto start=view.Hour();
    view.Advance(1440.);
    Check(std::abs(view.Hour()-start)<1e-7,"Clock discontinuity");
    view.SetHour(0);
    view.Advance(1.7);
    Check(view.Daylight()==0 && !view.Cycling(),"Midnight not held");
    view.Shift(-1);
    view.Shift(-1);
    view.Advance(1.7);
    Check(view.Hour()==23,"Clock failed to wrap across midnight");
    view.ToggleScene();
    view.ToggleMovement();
    view.ToggleLights();
    const double frozen=view.Motion();
    view.Advance(4);
    Check(view.Motion()==frozen && view.Blend()==1 && view.Link()<.001,"Outlook controls are coupled");
    view.SetHour(12);
    view.Advance(4);
    Check(view.Hour()==12 && view.Daylight()==1 && view.Motion()==frozen,"Noon preset changed animation time");
    view.ToggleExterior();
    view.Advance(.375);
    Check(view.LiveBlend()>0 && view.LiveBlend()<1,"Exterior should crossfade");
    for (int i=0;i<4;++i) {
        Check(view.Live() && view.Angle()==static_cast<std::size_t>(i),"Missing leisure angle");
        view.NextAngle();
    }
    view.Advance(1.);
    Check(view.LiveBlend()==1. && view.Angle()==0 && view.Lake(),"Landscape lost during live picture");
    view.ToggleScene();
    view.Advance(1.);
    Check(!view.Live() && view.LiveBlend()==0 && view.Lake() && view.Motion()==frozen,"Return from exterior failed");
    view.ToggleCycle();
    view.Advance(8);
    Check(view.Hour()>12 && view.Motion()==frozen,"The two outlook clocks must run independently");
}

void CheckReservoir() {
    using H=titan::crew::Habitat;
    H sim;
    const auto mass=[&] {
        Check(std::abs(sim.WaterBalance())<1e-6 && sim.ReserveVolume()>-.00001,
              std::format("The water exercise lost mass ({:.10f} m3)",sim.WaterBalance()));
        for (auto cell : {H::Commons,H::Passage,H::Single,H::Double})
            Check(sim.Level(cell)>=0 && sim.Level(cell)<H::maxLevel+1e-7,"Invalid free surface");
    };
    sim.Fill();
    sim.Advance(6,{});
    Check(!sim.Active() && sim.Armed()==0 && sim.Volume()==0,"Starting an exercise requires confirmation");
    sim.Fill(); sim.Fill();
    sim.Advance(14,{});
    mass();
    Check(!sim.Filling() && sim.Level(H::Double)>2.86 && sim.Level(H::Passage)==0 && sim.ShaftDry(),
          "A closed door leaked");
    sim.Acknowledge(true);
    Check(!sim.Unread(true),"Acknowledgment did not silence existing notices");
    sim.Advance(6,{0,0,1});
    mass();
    Check(sim.Level(H::Passage)>.4 && !sim.ShaftDry() && sim.Unread(true),"Open door did not transfer water");
    const double before=sim.Level(H::Passage);
    sim.Advance(2,{});
    Check(std::abs(before-sim.Level(H::Passage))<1e-6,"Flow continued after closure");
    sim.Connect();
    sim.Advance(137,{});
    mass();
    Check(std::abs(sim.Level(H::Double)-sim.Level(H::Commons))<.001,"Duct failed to balance compartments");
    sim.Choose(H::All);
    sim.Fill();
    Check(sim.Armed()>0. && !sim.Filling(),"Changing the target bypassed confirmation");
    sim.Fill();
    sim.Advance(14,{});
    mass();
    Check(sim.Level(H::Passage)>2.849,"Multi-room exercise failed");
    sim.Restore();
    sim.Advance(6,{1,.5,1});
    mass();
    Check(sim.ShaftDry() && !sim.Active() && sim.Volume()==0,"Reset left water in the district");
    std::cout<<"Reservoir mass and flow checks passed.\n";
}

void CheckSwimming(const std::filesystem::path& root) {
    using H=titan::crew::Habitat;
    Walk w(root);
    w.fast=true;
    w.Lift(false);
    w.To(24,0);
    w.To(24,-6.68);
    w.Idle(105);
    Check(w.view.District().Open(7)==0,"Cabin B is not isolated");
    auto& plant=w.view.District().Systems();
    plant.Fill(); plant.Fill();
    w.Idle(880);
    Check(w.view.Swimming() && w.P().y>-14.78 && !w.view.Submerged(),
          std::format("Player did not reach the waterline at {:.3f} (level {:.3f})",w.P().y,plant.Level(H::Double)));
    for (int i=0;i<133;++i) w.Tick({.swimVertical=-1});
    Check(w.view.Submerged() && w.P().y<-15.96,"Player did not dive");
    for (int i=0;i<120;++i) w.Tick({.swimVertical=1});
    Check(!w.view.Submerged() && w.P().y>-14.68,"Surface command failed");
    w.Look(std::numbers::pi,0.);
    for (int i=0;i<242 && w.P().z<-.12;++i) w.Tick({.movement={0,1},.run=true,.swimVertical=-1});
    w.At(Location::Promenade);
    Check(plant.Level(H::Passage)>.012,"Opening the door did not wet the hall");
    w.Idle(110);
    plant.Choose(H::All);
    plant.Fill(); plant.Fill();
    w.Idle(904);
    Check(!w.view.District().LiftPowered() && w.view.Swimming(),"Flooded lift landing stayed in service");
    w.Look(std::numbers::pi/2);
    for (int i=0;i<205 && w.P().x<27.57;++i) w.Tick({.movement={0,1},.run=true});
    w.Look(std::numbers::pi);
    for (int i=0;i<485 && w.P().z<9.87;++i) w.Tick({.movement={0,1},.run=true});
    Check(w.P().z>9.79,std::format("Unable to swim to the landing ({:.3f}/{:.3f}/{:.3f})",w.P().x,w.P().y,w.P().z));
    w.To(25.18,9.9);
    w.To(25.18,4.16);
    w.Deck(-12);
    w.To(27.62,4.16);
    w.To(27.62,9.87);
    w.To(25.18,9.87);
    w.To(25.18,0);
    w.Deck(4);
    Check(!w.view.Swimming() && !w.view.District().LiftPowered(),"Emergency stair did not reach the dry deck");
    plant.Restore();
    w.Idle(350);
    Check(w.view.District().LiftPowered() && plant.Volume()==0,"Landing did not recover");
    std::cout<<"Swim, dive, door overflow and dry deck escape passed.\n";
}

void CheckResponder(const std::filesystem::path& root) {
    using H=titan::crew::Habitat;
    using Motion=titan::crew::Responder::Motion;
    Walk w(root);
    auto& d=w.view.District();
    auto& water=d.Systems();
    const auto& npc=d.Crew();
    Check(d.StationCrew(w.P()),"Could not station a companion");
    Check(water.SetCeiling(true),"Full-height mode unavailable");
    water.Fill(); water.Fill();
    w.Idle(1100);
    Check(npc.State()==Motion::Ready && d.Open(7)==0 && water.Level(H::Double)>3.8,"Companion triggered a premature release");
    Check(water.HoldDoor(H::Double,true),"Remote release refused");
    double lost=0,drift=0,peak=0;
    auto last=npc.State();
    for(int i=0;i<530;++i) {
        const auto before=npc.Center();
        w.Tick();
        Check(glm::length(npc.Center()-before)<.29,"Companion teleported");
        lost=std::max(lost,npc.Lean());
        drift=std::max(drift,npc.Travel());
        peak=std::max(peak,npc.PressureDrag());
        if (npc.State()!=last || i%75==0) {
            const auto p=npc.Center();
            std::cout<<std::format("Burst t={:.2f}s {} {:.2f}/{:.2f}/{:.2f} depth {:.2f} load {:.1f} N lean {:.2f}\n",
                        i*dt,npc.Title(),p.x,p.y,p.z,npc.Depth(),npc.PressureDrag(),npc.Lean());
            last=npc.State();
        }
    }
    std::cout<<std::format("Fall {:.3f}, drift {:.3f} m, peak {:.1f} N\n",lost,drift,peak);
    Check(lost>.96 && drift>.7,"Companion did not lose footing and drift in the surge");
    Check(!d.StationCrew(w.P()),"Exercise removed a swept companion");
    water.Restore();
    w.Idle(603);
    Check(npc.State()==Motion::Ready && npc.Lean()<.01 && npc.Swim()<.01,"Companion failed to regain balance");
    Check(d.StationCrew(w.P()) && !npc.Active(),"Companion could not return to duty");
    Check(water.BodyAt(1).radius==0,"An invisible obstacle survived recovery");
    Check(std::abs(water.WaterBalance())<1.e-6,"Companion changed mass");
}

void CheckDrillControls(const std::filesystem::path& root) {
    using H=titan::crew::Habitat;
    using Motion=titan::crew::Responder::Motion;
    Walk w(root);
    auto& d=w.view.District();
    auto& h=d.Systems();
    const auto& actor=d.Crew();
    Check(h.Choose(H::Passage) && !d.StationCrew(w.P()) && !h.HoldDoor(H::Passage,true),
          "A corridor inlet is not a single exercise doorway");
    Check(h.Choose(H::All) && !h.DoorSelected() && !h.HoldDoor(H::All,true),
          "All rooms incorrectly offered a common door");
    for(auto room:{H::Double,H::Single,H::Commons}) {
        Check(h.Choose(room) && !h.Confirmed() && h.DoorSelected(),"Exercise selection failed");
        Check(d.StationCrew(w.P()),"Companion could not reach dry training position");
        Check(d.StationCrew(w.P()) && !actor.Active(),"Could not recall before occupancy test");
        Check(!d.StationCrew({room==H::Double?24.15:room==H::Single?27.15:17.11,-16.,0.}),
              "Training position overlapped the player");
        Check(d.StationCrew(w.P()),"Companion could not be repositioned");
        h.Fill();
        w.Idle(18);
        Check(!h.Active() && h.Armed()>0.,"Exercise started without confirmation");
        h.Fill();
        w.Idle(21);
        h.Fill();
        w.Idle(201);
        Check(h.Level(room)<.12 && h.Level(room)>.01 && h.Confirmed(),"Low-head trial setup failed");
        Check(h.HoldDoor(room,true),"Low-head release refused");
        w.Idle(198);
        Check(actor.Lean()<.005 && actor.Travel()<.12,"Ankle-height water swept the companion away");
        h.Restore();
        w.Idle(198);
        Check(!h.Active() && !h.Confirmed() && actor.State()==Motion::Ready,
              "Small spill left the exercise active");
        if(room==H::Double) {
            Check(h.SetCeiling(true),"Height adjustment failed");
            h.Fill(); h.Fill();
            w.Idle(66);
            h.Fill();
            Check(h.SetCeiling(false) && !h.Confirmed(),"Height change inherited prior confirmation");
            h.Fill();
            Check(h.Armed()>0. && !h.Filling(),"Height change did not require confirmation");
            h.Restore();
            w.Idle(252);
        }
        Check(d.StationCrew(w.P()) && !actor.Active(),"Dry recall failed");
    }
    std::cout<<"All three shallow releases, restaging and fill confirmation passed.\n";
}

void CheckPanels() {
    titan::CdcScreenBinding screen{};
    screen.right={1,0,0};
    screen.up={0,1,0};
    screen.node.modelTransform=pxMat4(1.);
    screen.widthMeters=screen.heightMeters=1.;
    pixie::Camera3D camera;
    camera.SetViewport({1600,900});
    Check(camera.SetPerspective(60,.05,30) && camera.LookAt({0,0,0},{0,0,-1}),"Panel camera failed");
    auto project=[&](double x,double z) {
        auto mount=pxMat4(1.);
        mount[3]=pxVec4{x,0,z,1};
        return titan::ProjectPanel(camera.MakeView(),mount,screen).has_value();
    };
    Check(project(0,-4) && project(0,-.2) && project(2.3,-2),"Visible or zoomed panel was culled");
    Check(!project(2.8,-2) && !project(0,-40) && !project(0,4),"Offscreen panel still rendered");
    const auto period=[&](double z) {
        auto mount=pxMat4(1.);
        mount[3].z=z;
        const auto corners=titan::ProjectPanel(camera.MakeView(),mount,screen);
        Check(corners.has_value(),"Missing panel in refresh test");
        return titan::PanelPeriod(camera.MakeView(),*corners);
    };
    Check(period(-2.)==1 && period(-5.)==2 && period(-12.)==4,"Projected panel refresh interval");
    camera.SetViewport({3200,1800});
    Check(period(-5.)==1 && period(-12.)==2,"Panel interval did not follow output resolution");
    std::array<titan::PanelSchedule,4> stamps;
    for (unsigned tick=0;tick<=60;++tick) {
        unsigned refresh=0;
        for (unsigned j=0;j<4;++j) {
            const auto pass=2*tick+1;
            refresh+=stamps[j].Refresh(tick/60.,4,j,pass);
            Check(!stamps[j].Refresh(tick/60.,4,j,pass+1),"Redrew distant panel on an unchanged tick");
        }
        Check(refresh==(tick?1u:4u),"Panel phases produced a burst or missed an update");
    }
    auto& active=stamps.front();
    Check(active.Refresh(1.,4,0,124),"Culled panel not refreshed on return");
    Check(active.Refresh(.98,4,0,125),"Panel missed clock restart");
    Check(active.Refresh(.98,2,0,126),"Panel missed a new projection");
    Check(active.Refresh(.98,1,0,127) && active.Refresh(.98,1,0,128),"Close view throttled");
    Check(active.Refresh(-1.,4,0,129) && active.Refresh(-1.,4,0,130),"Active seat throttled");
    screen.right={-1,0,0};
    Check(!project(0,-4),"Back of an opaque panel still rendered");

    // The reflected eye sees a wide scene through a narrow opening. A
    // character on the edge has to remain visible even with the root off it.
    const pixie::MirrorPlane3D mirror{{0,0,-2},{0,0,1},{0,1,0},1.,2.};
    auto reflected=pixie::MakeReflectionView3D(camera.MakeView(),mirror);
    Check(reflected.has_value(),"Expected an active wall mirror");
    titan::MirrorAperture hole(*reflected,mirror);
    auto pose=pxMat4(1.);
    pose[3]=pxVec4(0.,-.9,0.,1.);
    Check(hole.Intersects(pose),"Lost central player reflection");
    for (double sign:{-1.,1.}) {
        pose[3].x=sign*2.1;
        Check(hole.Intersects(pose),"Clipped edge of a reflected gesture");
        pose[3].x=sign*4.;
        Check(titan::CharacterInView(*reflected,pose) && !hole.Intersects(pose),
              "Reflected character outside the mirror frame was not culled");
        pose[3].z=10.;
        Check(hole.Intersects(pose),"Reflected volume failed to expand behind the player");
        pose[3].z=0.;
    }
}

// A real 30 fps capture sends a mouse delta on only one of every two
// simulation ticks. Cover the acceleration and the hands-off return as well
// as the seam. A constant rate at 60 Hz can conceal an abrupt obstruction.
void CheckReturn(const std::filesystem::path& root) {
    bool pass=true;
    for (const auto size:{pixie::FramebufferSize{1728,972},pixie::FramebufferSize{2560,1080}}) {
        Walk w(root);
        w.fast=true;
        w.Transfer(2);
        w.view.Frame(size);
        w.To(25.18,0.);
        w.To(25.18,4.21);
        w.To(25.18,9.91);
        w.To(27.66,9.91);
        w.To(27.66,4.23);
        w.Look(-std::numbers::pi/2,glm::radians(-10.));
        w.Deck(16.);
        auto& v=w.view;
        pxVec3 prev=v.CameraEye()-v.CharacterEye(),atFrame=prev;
        double near=10,drop=0,jump=0,step=0,spin=0,turn=0,frameSpin=0;
        int worst=0;
        for (int k=0;k<184;++k) {
            CharacterCommand c;
            if(k<92) c.movement={0,1};
            c.look.freeLook=k>=10 && k<92;
            if(c.look.freeLook && k%2==0) {
                const auto t=glm::smoothstep(0.,39.,double((k-10)/2+1));
                c.look.yawDelta=glm::radians(-90.+135.*t)-v.CharacterState().viewYaw;
                c.look.pitchDelta=glm::radians(-10.+4.*t)-v.CharacterState().viewPitch;
            }
            const auto a=v.CharacterState().viewYaw;
            w.Tick(c);
            const double arc=std::remainder(v.CharacterState().viewYaw-a,2.*std::numbers::pi);
            if(c.look.freeLook) turn+=arc;
            if(k>=92) frameSpin+=arc;
            const auto now=v.CameraEye()-v.CharacterEye();
            const double d=glm::length(now);
            near=std::min(near,d);
            const double cut=glm::length(prev)-d;
            if(cut>drop){drop=cut; worst=k;}
            step=std::max(step,glm::distance(now,prev));
            if(k%2) {
                jump=std::max(jump,std::abs(glm::length(atFrame)-d));
                spin=std::max(spin,std::abs(glm::degrees(frameSpin)));
                atFrame=now;
                frameSpin=0;
            }
            prev=now;
        }
        std::cout<<std::format("135-degree replay {}: nearest {:.3f}, retract {:.3f} at tick {}, frame delta {:.3f}, travel {:.3f}, Alt release {:.2f} deg/frame, end {:.3f}/{:.3f}/{:.3f}\n",
            size.width,near,drop,worst,jump,step,spin,w.P().x,w.P().y,w.P().z);
        Check(std::abs(glm::degrees(turn)-135.)<.05 && w.cuts==1 && std::abs(w.P().y-8.)<.11 &&
              std::abs(w.P().z-4.2)<.17,"Replay missed the upper stair pan");
        Check(std::abs(v.CharacterState().bodyYaw-v.CharacterState().viewYaw)<.002,"Camera did not recenter");
        pass&=near>.755 && drop<.114 && jump<.204 && step<.311 && spin<8.6;
    }
    Check(pass,"Sudden change in the moving pan or return");
}

void CheckLandings(const std::filesystem::path& root) {
    Walk w(root);
    double nearest=10.,longest=0.,shortest=0.;
    // Hold W and Alt together across every landing. Test both edges of the
    // upper cutaway in each direction, at native ultrawide and at 16:9.
    for (const auto size:{pixie::FramebufferSize{2560,1080},pixie::FramebufferSize{1600,900}}) {
        w.view.Frame(size);
        for (bool fast:{true,false}) for (int pan:{-1,1}) for (bool up:{true,false}) {
            w.fast=fast;
            const double first=up?27.64:25.18, other=up?25.18:27.64;
            w.To(first,0);
            w.To(first,4.2);
            w.Deck(up?4.:20.);
            const auto cuts=w.cuts;
            auto across=[&](double x,int sign,std::string_view target) {
                const double dir=x>w.P().x?1.:-1.;
                w.Look(dir*std::numbers::pi/2,-.165);
                CharacterCommand c;
                c.movement={0,1};
                c.run=w.fast;
                const int ticks=int(std::lround(2.46/(dt*(w.fast?4.:1.6))));
                double near=20,drop=0,bounce=0,step=0,turned=0;
                auto previous=w.view.CameraEye()-w.view.CharacterEye();
                for(int k=0;k<ticks;++k) {
                    c.look.freeLook=k>=3;
                    if(c.look.freeLook)c.look.yawDelta=sign*glm::radians(w.fast?220.:130.)*dt;
                    const double oldHeading=w.view.CharacterState().viewYaw;
                    w.Tick(c);
                    if(c.look.freeLook)
                        turned+=std::remainder(w.view.CharacterState().viewYaw-oldHeading,2.*std::numbers::pi);
                    const auto now=w.view.CameraEye()-w.view.CharacterEye();
                    drop=std::max(drop,glm::length(previous)-glm::length(now));
                    bounce=std::max(bounce,glm::length(now)-glm::length(previous));
                    step=std::max(step,glm::distance(previous,now));
                    near=std::min(near,glm::length(now));
                    previous=now;
                }
                std::cout<<std::format("Landing {} {} {} {} {:+.2f} deg: near {:.3f}, retract {:.3f}, return {:.3f}, step {:.3f}\n",
                    size.width,up?"up":"down",target,w.fast?"run":"walk",glm::degrees(turned),near,drop,bounce,step);
                Check(std::abs(turned-c.look.yawDelta*(ticks-3))<.001,"Landing ignored or clamped free look");
                Check(std::abs(w.P().x-x)<.135,"A moving camera turn changed the crossing");
                Check(drop<.15 && bounce<.15 && step<.27,"Abrupt camera change on moving turn");
                nearest=std::min(nearest,near);
                longest=std::max(longest,bounce);
                shortest=std::max(shortest,drop);
                w.Idle(54);
            };
            for (int i=0;i<2;++i) {
                w.To(first,9.921);
                across(other,i?-pan:pan,"far");
                w.To(other,4.2);
                if(i==0)across(first,pan,"near");
            }
            w.To(other,0);
            w.Deck(up?20.:4.);
            Check(w.cuts==cuts+1,"Missing stair seam in moving turn");
        }
    }
    std::cout<<std::format("Closest {:.4f}, peak return {:.4f}, peak retraction {:.4f}\n",nearest,longest,shortest);
    Check(nearest>.79,"Camera pinned on moving turn");
}

void CheckOrbit(const std::filesystem::path& root) {
    Walk w(root);
    w.fast=true;
    const auto sweep=[&](std::string_view station) {
        w.Idle(66);
        const auto start=w.P();
        // Measure the actual game camera, including the shoulder trim.
        for (const auto size:{pixie::FramebufferSize{1600,900},pixie::FramebufferSize{2560,1080}}) {
            w.view.Frame(size);
            w.Idle(60);
            std::cout<<"Viewport "<<size.width<<"x"<<size.height<<"\n";
            for (int count:{180,-90,-180,90}) {
                double drop=0,restore=0,step=0,near=9,far=0;
                auto previous=w.view.CameraEye();
                double before=glm::distance(previous,w.view.CharacterEye());
                const double body=w.view.CharacterState().bodyYaw;
                CharacterCommand orbit;
                orbit.look.freeLook=true;
                orbit.look.yawDelta=2*std::numbers::pi/count;
                for (int t=0;t<std::abs(count);++t) {
                    w.Tick(orbit);
                    const auto eye=w.view.CameraEye();
                    const double length=glm::distance(eye,w.view.CharacterEye());
                    if (before-length>.088) std::cout<<std::format(
                        "Orbit approach {} tick {} yaw {:.2f} pitch {:.2f} distance {:.3f} -> {:.3f} at {:.3f}, {:.3f}\n",
                        station,t,glm::degrees(w.view.CharacterState().viewYaw),glm::degrees(w.view.CharacterState().viewPitch),
                        before,length,start.x,start.z);
                    drop=std::max(drop,before-length);
                    restore=std::max(restore,length-before);
                    step=std::max(step,glm::distance(previous,eye));
                    near=std::min(near,length);
                    far=std::max(far,length);
                    Check(glm::distance(start,w.P())<.01 && std::abs(w.view.CharacterState().bodyYaw-body)<.001,
                          "A camera orbit moved the character");
                    before=length;
                    previous=eye;
                }
                std::cout<<std::format("Orbit {} {:+4} deg/s: {:.3f}..{:.3f} m, retract {:.3f}, return {:.3f}, travel {:.3f} m/step\n",
                          station,21600/count,near,far,drop,restore,step);
                Check(drop<.101 && restore<.15 && step<.27,"Abrupt camera change during a continuous orbit");
                Check(near>.81 && far>1.95,"Camera pinned too close to the player during an orbit");
                w.Idle(105);
            }
        }
    };
    w.To(21,0);
    sweep("concourse");
    w.To(21,5.11);
    sweep("lift");
    w.To(21,0);
    w.To(24,0);
    w.To(24,-19.32);
    sweep("workshop");
    w.To(24,0);
    w.To(21,0);
    w.Transfer(2);
    w.To(31.3,0);
    w.To(31.3,-9.62);
    sweep("air");
    w.To(31.3,0);
    w.To(44.62,0);
    sweep("tanks");
    w.To(21,0);
    w.Transfer(0);
    w.To(24,0);
    w.To(24,-6.62);
    sweep("cabin");
}

void CheckPlant(const std::filesystem::path& root) {
    using namespace titan::crew;
    Walk w(root);
    auto& facility=w.view.District();
    auto& h=facility.Systems();
    const auto fanA=titan::scenes::Find(w.world,kAirPlant,kFan);
    const auto fanB=titan::scenes::Find(w.world,kAirPlant,kFan+1);
    const auto reserve=titan::scenes::Find(w.world,kWaterWorks,kIndicator);
    const auto used=titan::scenes::Find(w.world,kWaterWorks,kIndicator+1);
    using Instance=pixie::StaticModelInstance3D;
    const auto gauge=[&] {
        const double a=reserve.Get<Instance>().scaleY,b=used.Get<Instance>().scaleY;
        Check(std::abs(a+b-4.2)<.001,"Gauge height changed while transferring water");
        Check(std::abs((a/4.2)*Habitat::capacity-h.ReserveVolume())<.1,"Physical reservoir is out of sync");
    };
    Check(fanA && fanB && reserve && used,"Missing plant placements");
    Check(!facility.Visible(kAirPlant,w.view.CameraEye()),"Bridge rendered hidden plant");
    gauge();
    facility.FanSetting(2);
    facility.GardenSetting(0);
    facility.Outlook().SetHour(12);
    const double start=fanA.Get<Instance>().rotationZ;
    w.Idle(191);
    Check(std::abs(facility.FanSpeed()-37)<.23 && std::abs(start-fanA.Get<Instance>().rotationZ)>1. &&
          std::abs(fanA.Get<Instance>().rotationZ+fanB.Get<Instance>().rotationZ-11.)<.001,
          "Unseen rotors did not accelerate in opposite directions");
    Check(facility.Sun()<.02 && facility.Outlook().Daylight()>.99,"Greenhouse override affected commons clock");
    facility.GardenSetting(1);
    w.Idle(135);
    Check(facility.Sun()>.99,"Greenhouse failed to rejoin local time");
    h.Choose(Habitat::Double);
    h.Fill(); h.Fill();
    w.Idle(166);
    gauge();
    h.PumpSetting(0);
    h.Pump();
    const double initial=h.Volume();
    w.Idle(24);
    const double low=h.Volume();
    h.PumpSetting(2);
    w.Idle(24);
    const double high=h.Volume();
    Check(initial>low && low>high && std::abs((low-high)/(initial-low)-3.75)<.001,
          "Pump duty had no effect on the actual drain rate");
    gauge();
    h.Restore();
    w.Idle(180);
    gauge();
    Check(h.Volume()==0 && !h.Active(),"Reservoir did not recover");
    for (std::size_t i=0;i<kLenses.size();++i) {
        facility.Watch(static_cast<int>(i));
        const auto eye=facility.ActiveLens().eye;
        const auto area=facility.Locate(eye);
        Check(facility.Visible(District::Scope(area),eye),"Remote lens lost its own room");
        Check(area!=Location::CabinA && area!=Location::CabinB && area!=Location::CabinC &&
              area!=Location::Infirmary,"Public camera mounted in a private space");
    }
    facility.Watch(-1);
    std::cout << "Unattended fans, gauges, pump settings, lighting and camera scopes passed.\n";
}

void CheckLounge(const std::filesystem::path& root) {
    using titan::crew::Lounge;
    using H=titan::crew::Habitat;
    Walk w(root);
    w.fast=true;
    w.Lift(false);
    w.To(7.,0.);
    w.At(Location::Commons);
    auto& view=w.view;
    for (int group=0;group<int(titan::crew::kSettees.size());++group) {
        const auto middle=Lounge::Cushion(group*3+1);
        if (group<2) w.To(middle.Mark().x,0.);
        else {
            w.To(-.15,0.);
            w.To(-.15,middle.Mark().z);
        }
        for (int place=0;place<3;++place) {
            const auto index=3*group+place;
            const auto seat=Lounge::Cushion(index);
            w.To(seat.Mark().x,seat.Mark().z);
            w.Look(seat.yaw+std::numbers::pi,-.29);
            w.Tick({.interact=true});
            Check(view.Lounge().Index()==index,"Approach selected another cushion");
            double nearest=10.,greatest=0.;
            for (int i=0;i<167;++i) {
                const auto previous=view.CameraEye();
                w.Tick();
                nearest=std::min(nearest,glm::distance(view.CameraEye(),view.CharacterEye()));
                greatest=std::max(greatest,glm::distance(view.CameraEye(),previous));
            }
            std::cout<<std::format("Cushion {}: closest lens {:.3f} m, max step {:.3f} m, eye {:.3f} m\n",
                     index,nearest,greatest,view.CharacterEye().y+16.);
            Check(view.Lounge().Resting() && !view.Seated(),"Lounge entered the operator chair");
            Check(glm::distance(view.CharacterEye(),seat.Hip()+pxVec3(0,1.323,0))<.002,"Seated eye drifted");
            Check(nearest>.75 && greatest<.265,"Unexpected boom obstruction while sitting");
            w.Tick({.look={.switchPerspective=true}});
            w.Idle(30);
            Check(view.HideLocalHead() && view.Lounge().Resting(),"First person seated eye is occluded");
            w.Tick({.look={.switchPerspective=true}});
            w.Idle(25);
            if (place==0) w.Tick({.movement={0.,1.}});
            else w.Tick({.interact=true});
            w.Idle(90);
            Check(!view.Lounge().Active() && glm::distance(w.P(),seat.Mark())<.043,
                  "Stand did not return to the aisle");
        }
        if (group<2) w.To(middle.Mark().x,0.);
        else {
            w.To(-.15,middle.Mark().z);
            w.To(-.15,0.);
        }
    }
    const auto center=Lounge::Cushion(4).Mark();
    w.To(center.x,0.);
    w.To(center.x,center.z);
    w.Tick({.interact=true});
    w.Idle(163);
    Check(view.Lounge().Resting(),"Could not prepare wet exercise");
    auto& tank=view.District().Systems();
    tank.Choose(H::Commons);
    tank.Fill();
    w.Idle(24);
    tank.Fill();
    for(int n=0;n<750 && view.District().Depth(w.P())<.31;++n) w.Tick();
    Check(view.District().Depth(w.P())>=.3,"Exercise did not reach lounge");
    tank.Fill();
    w.Idle(111);
    Check(!view.Lounge().Active(),"Player remained seated in a flood");
    w.Tick({.interact=true});
    Check(!view.Lounge().Active(),"Submerged cushion remained usable");
    tank.Restore();
    w.Idle(382);
    w.To(center.x,0.);
    w.To(7.,0.);
    std::cout<<"All lounge seats, perspectives, standing exits and automatic flood exit passed.\n";
}

void CheckGraphics() {
    for (int maxSamples : {1,4,8,16,32}) {
        pixie::SceneQuality3D q;
        titan::LaunchQuality launch;
        launch.Update(q);
        Check(q.requested.samples==1,"Startup ran before the first device report");
        q.output={1920,1080};
        for (int n=2;n<=maxSamples;n*=2) q.sampleCounts.push_back(n);
        launch.Update(q);
        Check(q.requested==pixie::SceneQualitySettings3D{std::min(16,maxSamples),4,100},"Unexpected launch preset");
        if(maxSamples>1) {
            const int before=q.requested.samples;
            q.rejected=true;
            launch.Update(q);
            Check(q.requested.samples<before && !q.rejected,"No fallback after allocation failure");
        }
        q.applied=q.requested;
        launch.Update(q);
        q.Request({1,0,81});
        launch.Update(q);
        Check(q.requested.scalePercent==81,"Launch preset overrode the player");
    }
}

void CheckDesk() {
    using Layout=titan::crew::DeskLayout;
    using namespace titan::crew;
    const std::array sizes{pixie::FramebufferSize{1024,768},pixie::FramebufferSize{1280,720},
                           pixie::FramebufferSize{1600,900},pixie::FramebufferSize{1728,972},
                           pixie::FramebufferSize{2560,1080},pixie::FramebufferSize{3840,2160}};
    int hits=0;
    for (const auto& size:sizes) {
        const auto camera=Layout::Camera(size);
        for (int i=0;i<Layout::count;++i) {
            const auto& binding=deskKeys[i];
            Check(!binding.description.empty() && !binding.label.empty(),"An unlabeled control was installed");
            for (int j=0;j<i;++j)
                Check(binding.action!=deskKeys[j].action || binding.panorama!=deskKeys[j].panorama,
                      "Two desk keys do the same thing");
            for (auto x:{-.064,0.,.064}) for (auto z:{-.073,0.,.073}) {
                const auto image=camera.WorldToScreen(Layout::Cap(i)+pxVec3(x,0,z));
                Check(bool(image),"Missing desk key projection");
                const pxPoint p{std::round(image->pixel.x),std::round(image->pixel.y)};
                Check(p.x>0 && p.x<size.width && p.y>0 && p.y<.88*size.height,"Key outside visible desk area");
                Check(Layout::Pick(size,p)==i,"Physical key selects another function");
                ++hits;
            }
        }
        const auto label=camera.WorldToScreen({34.531,5.04,1.532});
        Check(label && label->pixel.y<size.height*.895 && label->pixel.x<size.width,
              "Desk group title covered by the help strip");
        Check(Layout::Pick(size,{0,0})<0 && Layout::Pick(size,{size.width*.5,size.height*.32})<0,
              "Empty area or screen selected a mechanical key");
    }
    DeskState state;
    state.Move(1,0);
    Check(state.hover==0,"Keyboard cannot acquire desk focus");
    state.Move(-1,-1);
    Check(state.hover==47,"Keyboard cannot reach the far corner");
    state.Move(1,1);
    Check(state.hover==0,"Keyboard focus did not wrap");
    std::cout<<std::format("Desk validated {} picks across {} outputs, keyboard and 48 distinct functions.\n",
                           hits,sizes.size());
}

} // namespace

int main(int argc,char** argv) {
    try {
        if (argc==3 && std::string_view(argv[2])=="--desk") {
            CheckPanels();
            CheckDesk();
            return 0;
        }
        if (argc==3 && std::string_view(argv[2])=="--return") {
            CheckReturn(argv[1]);
            return 0;
        }
        if (argc==3 && std::string_view(argv[2])=="--lounge") {
            CheckLounge(argv[1]);
            return 0;
        }
        if (argc==3 && std::string_view(argv[2])=="--landings") {
            CheckLandings(argv[1]);
            return 0;
        }
        if (argc==3 && std::string_view(argv[2])=="--orbit") {
            CheckOrbit(argv[1]);
            return 0;
        }
        Check(argc==2,"Pass the Lumen root");
        CheckGraphics();
        CheckDesk();
        CheckPanels();
        CheckScenery();
        CheckOrbit(argv[1]);
        CheckLandings(argv[1]);
        CheckReturn(argv[1]);
        CheckAmbience();
        CheckLounge(argv[1]);
        CheckReservoir();
        CheckResponder(argv[1]);
        CheckDrillControls(argv[1]);
        CheckSwimming(argv[1]);
        CheckSidePassages(argv[1],false);
        CheckSidePassages(argv[1],true);
        CheckPlant(argv[1]);
        CheckRoute(argv[1],false,true);
        CheckRoute(argv[1],true,true);
        CheckRoute(argv[1],false,false);
        CheckRecovery(argv[1]);
        std::cout<<"District traversal and quality checks passed.\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
