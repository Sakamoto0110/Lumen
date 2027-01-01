// Exercise the actual game supply, protection, cabin loads and instruments.
// This executable creates no window, GL context or game player.
#include "sim/Engineering.hpp"
#include "CrewTerminal.hpp"
#include "EngineeringProof.hpp"
#include "MainSceneFixture.hpp"
#include "pixie/runtime/StaticModel3D.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <iostream>
#include <stdexcept>

namespace {
using namespace titan;
using namespace titan::electrical;
constexpr double dt = 1. / 60.;
constexpr double unit = 1'000'000.;
void Check(bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}
bool Near(double a, double b, double tolerance = 1.e-4) {
    return std::abs(a - b) <= tolerance;
}

struct Rig {
    Engineering plant;
    PowerNetwork network;
    Policy policy;
    Demand demand;
    std::array<double, 2> hotel{.14 * unit, .08 * unit};

    explicit Rig(Initial state = {}) {
        PowerSetup grid;
        grid.distributors = {{"A", .70 * unit}, {"B", .70 * unit}};
        grid.ties = {{0, 1}};
        grid.loads = {{LoadGroup::HullServices, {0, 1}}, {LoadGroup::Essential, {0, 1}}};
        plant.Install(grid, .10 * unit, state);
        network.Reset(grid);
    }
    const Meters& Read() const { return plant.Read(); }
    void Step(int ticks = 1, double seconds = dt) {
        for (int i = 0; i < ticks; ++i) {
            const auto before = Read();
            plant.SetInputs(policy, demand);
            policy.request = Command::None;
            plant.Step(network, hotel, seconds);
            const auto& m = Read();
            Check(m.fuel >= 0. && m.fuel <= before.fuel, "Fuel grew or became negative");
            Check(Near(before.fuel - m.fuel, m.fuelRate * seconds, 1.e-10), "Fuel debit disagrees with meter");
            Check(m.output >= 0. && m.output <= m.capacity + 1.e-5, "Power exceeded available generation");
            Check(m.output<=m.generationLimit+1.e-5 && m.generationLimit<=m.linkLimit+1.e-5,
                  "Bridge generation ceiling disagrees with plant or trunk");
            Check(m.delivered >= 0. && m.delivered <= m.linkLimit + 1.e-5, "Link throughput exceeded");
            Check(Near(m.output + m.StorageWatts(), m.delivered), "Trunk energy not conserved");
            double balance = m.output - m.storageLoss;
            for (std::size_t bank = 0; bank < 2; ++bank) {
                const auto& b = m.banks[bank];
                Check(b.energy >= 0. && b.energy <= b.capacity, "Storage capacity violated");
                balance += (before.banks[bank].energy - b.energy) / seconds;
            }
            Check(Near(balance, m.delivered), "Battery efficiency or charge debit wrong");
            Check(m.banks[0].watts * m.banks[1].watts >= 0., "Banks charging one another");
            Check(Near(m.feeders[0].watts + m.feeders[1].watts, m.distribution), "Distributor totals disagree");
            double loads = network.LoadAt(0).suppliedWatts + network.LoadAt(1).suppliedWatts;
            for (const auto& branch : m.circuits) {
                Check(branch.delivered >= 0. && branch.delivered <= branch.wanted + 1.e-6, "Overfed service");
                Check(branch.fraction >= 0. && branch.fraction <= 1., "Invalid service fraction");
                loads += branch.delivered;
            }
            Check(Near(loads + m.conversionLoss + m.driveWatts, m.delivered), "AC losses double billed");
        }
    }
};

void CheckRegulation() {
    Check(Near(Engineering::Boost(0.), 1.), "Gain at idle");
    Check(Near(Engineering::Boost(.01), 1.05, .003), "Low injection has no effect");
    Check(Engineering::Boost(.31) - Engineering::Boost(.30) < Engineering::Boost(.30) - Engineering::Boost(.29),
          "Injection curve has no knee");
    Rig r;
    r.Step(90 * 60);
    Check(r.Read().Reserve() > .9999 && r.Read().Service(Circuit::Air) > .999, "Automatic charge failed");
    const double normal = r.Read().output;
    r.policy.drive = 90;
    r.Step();
    Check(r.Read().StorageWatts() > 0., "Spool delay not bridged");
    r.Step(600);
    Check(r.Read().output > normal && Near(r.Read().driveWatts, .9 * 1.80 * unit), "Drive load is not linear");
    r.policy.drive = 120;
    r.policy.injection = 15;
    r.Step(45 * 60);
    const auto& hot = r.Read();
    Check(Near(hot.driveWatts, 1.2 * 1.8 * unit) && hot.thrust < 1.12 && hot.driveHeat > .68,
          "Hot drives lost electrical cost or kept full thrust");
    const double stabilized = hot.thrust;
    r.Step(60 * 60);
    Check(Near(stabilized, r.Read().thrust, .006), "Hot drive did not settle");
    r.policy.drive = 40;
    r.policy.injection = 0;
    r.Step(55 * 60);
    Check(Near(r.Read().thrust, .40) && r.Read().driveHeat < .40, "Drive did not cool");
}

void CheckReserves() {
    Rig r;
    r.policy.request = Command::Standby;
    r.policy.bank[1] = BankMode::Keep;
    r.Step(300);
    Check(r.Read().fuel == 1. && r.Read().output == 0., "Standby consumed the fuel supply");
    Check(r.Read().banks[0].Fraction() < .8 && Near(r.Read().banks[1].Fraction(), .85), "Protected bank drained");
    r.policy.bank[0] = BankMode::Isolated;
    r.Step();
    Check(r.Read().delivered == 0. && r.Read().Service(Circuit::Air) == 0., "Isolated storage leaked");
    r.policy.bank[1] = BankMode::Auto;
    r.Step();
    Check(r.Read().Service(Circuit::Air) > .999 && r.Read().curtailed, "Priority shedding failed");
    r.policy.request = Command::Start;
    r.Step(300);
    Check(r.Read().reactor == Reactor::Starting && !r.Read().output, "Cold start skipped the delay");
    r.Step(210);
    Check(r.Read().reactor == Reactor::Online && r.Read().output > 0., "Reactor did not restart");
    Rig empty({.fuel = .00002, .charge = {0., 0.}});
    empty.Step(180);
    Check(empty.Read().reactor == Reactor::Empty && !empty.Read().fuel, "Tank was not finite");
    empty.policy.request = Command::Start;
    empty.Step(600);
    Check(Near(empty.Read().delivered, 0.) && empty.Read().reactor == Reactor::Empty, "Empty restart created energy");
}

void CheckRouting() {
    Rig r;
    r.policy.ac = Route::B;
    r.policy.dc = Route::A;
    r.demand.use[Id(Circuit::Pumps)] = 1.5;
    r.demand.use[Id(Circuit::Air)] = 2.;
    r.demand.use[Id(Circuit::Lift)] = 1.;
    r.Step();
    Check(r.Read().circuits[Id(Circuit::Lift)].limited && r.Read().Service(Circuit::Lift) < .90,
          "AC bottleneck missing");
    Check(Near(r.Read().Service(Circuit::Pumps), 1.), "Drainage lost priority to lift");
    Check(r.Read().conversionLoss > 0., "Missing inverter loss");
    r.network.SetTie(0, TieMode::Open);
    r.network.Switch(1, false);
    r.Step();
    Check(!r.Read().Service(Circuit::Air) && Near(r.Read().Service(Circuit::Lights), 1.), "A dead B fed AC");
    r.policy.ac = Route::A;
    r.Step();
    Check(Near(r.Read().Service(Circuit::Air), 1.), "Rerouting did not transfer AC");
    r.policy.open[Id(Circuit::Pumps)] = true;
    r.Step();
    Check(!r.Read().Service(Circuit::Pumps) && Near(r.Read().Service(Circuit::Lift), 1.), "Local relay ineffective");
    r.policy.dc = Route::Isolated;
    r.Step();
    Check(!r.Read().Service(Circuit::Garden) && Near(r.Read().Service(Circuit::Air), 1.), "DC cut crossed into AC");
}

void CheckHeat() {
    Rig r;
    r.policy.drive = 130;
    r.policy.injection = 60;
    bool dimmed=false, dark=false, cut=false;
    for (int tick=0;tick<55*60;++tick) {
        r.Step();
        const auto& g=r.Read();
        if (g.temperature>=.70 && g.temperature<.90 && g.linkLive)
            dimmed=dimmed || (g.LampGain()>0. && g.LampGain()<1.);
        if (g.temperature>=.90 && g.reactor==Reactor::Online)
            dark=dark || (g.PanelBlackout() && g.output>0.);
        if (g.shed && g.reactor==Reactor::Online)
            cut=cut || (g.Service(Circuit::Lights)==0. && g.linkLive);
    }
    Check(dimmed && dark && cut,"Thermal stages failed");
    Check(r.Read().reactor == Reactor::Stalled && r.Read().wear > 0., "Thermal stall missing");
    r.policy.injection = 0;
    r.policy.drive = 35;
    r.Step(25 * 60);
    Check(r.Read().reactor == Reactor::Stalled, "Reactor restarted without operator");
    Check(!r.Read().linkLive && !r.Read().StorageWatts() && r.Read().shed &&
          !r.network.Distributors()[0].energised && !r.network.Distributors()[1].energised,
          "Thermal shutdown restored the main link before a cold start");
    r.policy.request = Command::Start;
    r.Step(12 * 60);
    Check(r.Read().reactor == Reactor::Online, "Cooled plant did not restart");
}

void CheckIdleAndTransitions() {
    Rig idle({.charge={1.,1.}});
    idle.hotel = {};
    idle.policy.drive = 0;
    idle.demand.use.fill(0.);
    idle.Step();
    Check(idle.Read().linkLive && !idle.Read().delivered && idle.Read().Service(Circuit::Air)==1.,
          "An unloaded link was mistaken for a power cut");
    idle.policy.request=Command::Standby;
    idle.policy.bank.fill(BankMode::Keep);
    idle.Step();
    Check(!idle.Read().linkLive && !idle.network.Distributors()[0].energised &&
          idle.Read().Service(Circuit::Air)==0., "Protected banks energised an idle branch");

    // Vary the fixed step, policy, routing, load and available energy together.
    // The Rig checks the energy balance independently after every single step.
    for (unsigned n=0;n<5;++n) {
        Rig r({.fuel=n==0?.001:1.,.charge={n%2?.99:.001,n%3?.37:0.}});
        unsigned seed = 61u+n;
        auto draw=[&](unsigned upper) {
            seed=seed*1664525u+1013904223u;
            return (seed>>8)%upper;
        };
        for (int j=0;j<1200;++j) {
            auto& p=r.policy;
            p.drive=static_cast<int>(draw(150));
            p.injection=static_cast<int>(draw(66));
            p.ac=static_cast<Route>(draw(4));
            p.dc=static_cast<Route>(draw(4));
            for (auto& b:p.bank) b=static_cast<BankMode>(draw(3));
            for (auto& open:p.open) open=draw(4)==0;
            if (draw(90)==0) p.request=Command::Standby;
            if (draw(20)==0) p.request=Command::Start;
            for (auto& use:r.demand.use) use=draw(218)*.01;
            for (auto& load:r.hotel) load=unit*(draw(75)*.01);
            r.Step(1+int(draw(5)),1./(15.+draw(105)));
            const auto& g=r.Read();
            Check(!g.PanelBlackout() || g.LampGain()==0., "Unpowered indicator was lit");
            Check(g.linkLive || (g.output==0. && g.delivered==0.),"Disconnected link delivered energy");
            for (std::size_t i=0;i<count;++i) {
                const auto& c=g.circuits[i];
                Check(!c.isolated || (!c.input && !c.fraction),"Isolated service drew power");
            }
        }
    }
}

void CheckDrain() {
    Rig r;
    crew::District district;
    auto& water = district.Systems();
    water.Choose(crew::Habitat::Single);
    water.Fill();
    water.Fill();
    const auto update = [&](int ticks) {
        for (int i = 0; i < ticks; ++i) {
            r.demand = district.GridDemand();
            r.Step();
            district.Supply(r.Read());
            water.Advance(dt, {});
        }
    };
    update(60);
    water.Pump();
    const auto start = water.Volume();
    Check(start > 0., "Flood test did not fill");
    r.policy.ac = Route::Isolated;
    update(30);
    Check(Near(water.Volume(), start) && !district.LiftPowered() && water.Pumping(), "Offline pump moved water");
    r.policy.ac = Route::B;
    update(30);
    Check(water.Volume() < start && district.LiftPowered(), "Pump or lift did not recover");
    Check(std::abs(water.WaterBalance()) < 1.e-6, "Water lost at relay transition");
}
void CheckHazards() {
    using S=crew::ElectricalStation;
    Rig r;
    r.Step();
    S station;
    auto press=[&](int action) { return station.Press(action,r.Read(),r.policy); };
    for (int id=0;id<S::PartCount;++id) {
        press(id);
        const auto c=station.Controls(r.Read(),r.policy);
        Check(c.count>0 && c.count<=4,"Part needs one contextual key bank");
        for (const auto size : {pxVec2(1280,720),pxVec2(1920,1080),pxVec2(3440,1440),pxVec2(1024,768)}) {
            const crew::PanelLayout layout(size,1160,650);
            const auto hit=[&](crew::HitBox a) {
                const auto center=layout.At(a.x+a.w*.5,a.y+a.h*.5);
                Check(center.x>=0 && center.x<size.x && center.y>=0 && center.y<size.y,"Hit box offscreen");
                return station.Pick(layout.Local(center),c);
            };
            Check(hit(S::parts[id])==id,"Part picks another circuit");
            for (int j=0;j<c.count;++j)
                Check(hit(S::Key(j,c.count))==int(S::First)+j,"Wrong contextual key");
            Check(hit(S::exit)==S::Exit && hit(S::habitat)==S::HabitatPage && hit(S::reset)==S::Reset,"Wrong header hit");
        }
    }
    press(S::Core);
    press(S::Fourth);
    Check(station.Pending() && r.policy.request==Command::None,"One click shut the plant down");
    station.Advance(3.5);
    Check(!station.Pending(),"Standby did not expire");
    press(S::Fourth);
    station.Blur();
    Check(!station.Pending(),"Confirmation carried over a focus change");
    press(S::Fourth);
    press(S::Fourth);
    Check(r.policy.request==Command::Standby,"Second press did not request standby");
    r.Step(120);
    const double reserve=r.Read().Reserve();
    press(S::Reset);
    r.Step();
    Check(r.Read().Reserve()<=reserve && r.Read().reactor==Reactor::Standby,"Auto reset restored stored energy");
    press(S::Core);
    press(S::Fourth);
    r.Step(600);
    Check(r.Read().reactor==Reactor::Online,"Start control did not restart the ship");
    press(S::Inverter);
    press(S::Fourth);
    Check(station.Pending() && r.policy.ac==Route::Auto,"Unguarded group isolation");
    press(S::Direct);
    press(S::Fourth);
    Check(station.Pending() && r.policy.dc==Route::Auto,"Armed state jumped to another branch");
    press(S::Fourth);
    r.Step();
    Check(r.Read().Service(Circuit::Lights)==0. && r.Read().Service(Circuit::Air)>.99,"Wrong service cut");
    press(S::Reset);
    r.Step();
    Check(r.Read().Service(Circuit::Lights)>.99,"Auto failed to restore a distribution path");
}

bool BlockedBySurface(const pixie::Mesh3D& mesh,pxVec3 eye,pxVec3 point) {
    const auto delta=point-eye;
    for (const auto& tri:mesh.triangles) {
        const pxVec3 a(mesh.vertices[tri.a].position);
        const auto ab=pxVec3(mesh.vertices[tri.b].position)-a;
        const auto ac=pxVec3(mesh.vertices[tri.c].position)-a;
        const auto p=glm::cross(delta,ac);
        const double area=glm::dot(ab,p);
        if (std::abs(area)<1.e-10) continue;
        const auto offset=eye-a;
        const double u=glm::dot(offset,p)/area;
        if (u<0. || u>1.) continue;
        const auto q=glm::cross(offset,ab);
        const double v=glm::dot(delta,q)/area;
        if (v<0. || u+v>1.) continue;
        const double t=glm::dot(ac,q)/area;
        if (t>0. && t<.99999) return true;
    }
    return false;
}

void CheckReadability(const pixie::StaticModel3D& station) {
    using B=crew::BridgeReports;
    const auto& layout=titan_asset::kCdcRoomBinding;
    const auto xyz=[](const auto& a) { return pxVec3(a[0],a[1],a[2]); };
    const auto home=xyz(layout.operatorPosition)-xyz(layout.consolePosition);
    const auto& rot=layout.operatorRotation;
    const glm::dquat look(rot[3],rot[0],rot[1],rot[2]);
    Check(layout.rail.has_value(),"Missing seat positions");
    for (const auto& pane:B::Glasses(pxMat4(1.))) {
        if (pane.slot==B::Main || pane.slot==B::Services) continue;
        auto eye=home;
        if (pane.slot==B::Port || pane.slot==B::Starboard)
            eye+=xyz(layout.rail->travelAxis)*layout.rail->stopsMeters[pane.slot==B::Port?0:2];
        for (const auto viewport: {pixie::FramebufferSize{1920,1080},pixie::FramebufferSize{2560,1080}}) {
            pixie::Camera3D cam;
            cam.SetViewport(viewport);
            Check(cam.SetPerspective(layout.verticalFovDegrees,.05,30) &&
                  cam.LookAt(eye,eye+look*pxVec3(0,0,-1),look*pxVec3(0,1,0)), "Seat projection failed");
            const auto vp=cam.MakeView().ViewProjection();
            for (double u:{-1.,0.,1.}) for (double v:{-1.,0.,1.}) {
                const auto point=pane.center+u*pane.right+v*pane.up;
                const auto clip=vp*pxVec4(point,1.);
                if (clip.w<=0. || std::abs(clip.x)>.99*clip.w || std::abs(clip.y)>.99*clip.w)
                    throw std::runtime_error(std::format("Report {} clipped at {}x{}",int(pane.slot),viewport.width,viewport.height));
                if (viewport.width==1920) for (const auto& part:station.parts)
                    if (BlockedBySurface(part.mesh,eye,point))
                        throw std::runtime_error(std::format("Report {} obscured at {} {}",int(pane.slot),u,v));
            }
        }
    }
}

void CheckFurniture(const std::filesystem::path& root) {
    // Read both pairs through the SDK's CPU loader. The runtime geometry must
    // preserve the original parts in order, adding only the furniture finish.
    std::size_t added = 0;
    for (const auto* name : {"cdc-console-v2.glb", "cdc-console-v2-chair.glb"}) {
        std::string error;
        const auto raw=pixie::LoadStaticGlb(root/"assets/cdc_console_v2"/name,error);
        if (!raw) throw std::runtime_error(std::string(name)+" source import failed. "+error);
        const auto model=pixie::LoadStaticGlb(root/"models"/name,error);
        if (!model) throw std::runtime_error(std::string(name)+" game import failed. "+error);
        Check(!model->images.empty(),"The cabinet transfer sheet was lost");
        if (std::string_view(name)=="cdc-console-v2.glb") CheckReadability(*model);
        Check(model->parts.size()>raw->parts.size() && model->parts.size()<=raw->parts.size()+12,
              "The refit did not preserve the source assembly or exceeded its material budget");
        for (std::size_t i=0; i<model->parts.size(); ++i) {
            const auto& part=model->parts[i];
            Check(part.material<model->materials.size() && part.mesh.IsValid(),"Invalid cabinet mesh");
            if (i>=raw->parts.size()) {
                added+=part.mesh.triangles.size();
                continue;
            }
            const auto& original=raw->parts[i].mesh;
            Check(part.mesh.vertices.size()==original.vertices.size() &&
                  part.mesh.triangles.size()==original.triangles.size(),"Original furniture topology changed");
            for (std::size_t v=0; v<original.vertices.size(); ++v)
                Check(original.vertices[v].position==part.mesh.vertices[v].position,
                      "The refit moved an existing part");
        }
    }
    Check(added>0 && added<=15000,"Refit exceeded the combined furniture budget");
    std::cout<<"Bridge furniture loaded. "<<added<<" new triangles. Original vertices preserved.\n";
}

void CheckStation(const std::filesystem::path& root) {
    using namespace titan::crew;
    using K=pixie::Key;
    pixie::World world;
    tests::LoadMainScene(world,root);
    auto entry=scenes::Find<scenes::BridgeEntry3D>(world,scenes::kBridge,scenes::kEntry);
    auto& start=entry.Get<scenes::BridgeEntry3D>();
    start.x=-10.98;
    start.y=0.;
    start.z=1.96;
    start.yawDegrees=90.;
    titan::CdcView view;
    view.Build(world,0);
    Check(view.SetActive(true) && view.CharacterActive(),"On-foot engineering fixture unavailable");
    view.Frame({1280,720});
    auto& district=view.District();
    Check(district.Console(view.CharacterFeet())==District::Station::Engineer,"The engineer cannot reach the post");
    Check(district.Console({-13.,4.,.7})==District::Station::None,"Station leaked through the mezzanine");
    Check(district.Console({-13.,8.,.7})==District::Station::None,"Station leaked through the gallery");
    Rig rig;
    rig.Step();
    district.Supply(rig.Read());
    Terminal terminal;
    pixie::Input input;
    auto update=[&](bool focus=true) {
        const bool result=terminal.Update(input,view,{1280,720},true,focus,dt);
        input.EndUpdate();
        return result;
    };
    auto tap=[&](K key) {
        input.SetKey(int(key),true);
        input.SetKey(int(key),false);
        return update();
    };
    auto click=[&](HitBox r) {
        const PanelLayout layout({1280.,720.},1160.,650.);
        input.SetCursor(layout.At(r.x+r.w*.5,r.y+r.h*.5));
        input.SetMouseButton(int(pixie::MouseButton::Left),true);
        input.SetMouseButton(int(pixie::MouseButton::Left),false);
        return update();
    };
    Check(!tap(K::F3) && !terminal.Open(),"Engine telemetry key opened a game panel");
    Check(tap(K::E) && terminal.Name()=="Electrical","Bridge engineering use did not reach the grid");
    Check(tap(K::F3) && terminal.Name()=="Electrical","Engine telemetry key closed a panel");
    Check(tap(K::Right) && tap(K::Enter) && district.GridControls().injection==5,"Ordered key events failed");
    Check(click(ElectricalStation::parts[ElectricalStation::Drain]),"Click escaped the instrument");
    Check(click(ElectricalStation::Key(1,2)) && district.GridControls().open[Id(Circuit::Pumps)],"Wrong local relay");
    Check(tap(K::R) && !district.GridControls().open[Id(Circuit::Pumps)],"Policy restore failed");
    Check(tap(K::Tab) && terminal.Name()=="Rack","Habitat shortcut failed");
    Check(click({200,13,143,42}) && terminal.Name()=="Electrical","Power tab missed");
    Check(click(ElectricalStation::exit) && !terminal.Open(),"Electrical close leaked");
    Check(tap(K::F7) && terminal.Name()=="Rack","Habitat shortcut missing");
    Check(tap(K::F7) && !terminal.Open(),"Habitat shortcut does not close");
    Check(tap(K::F5) && terminal.Name()=="Electrical","Remote engineering shortcut failed");
    Check(click(ElectricalStation::Key(3,4)) && update(false) && click(ElectricalStation::Key(3,4)) &&
          district.GridControls().request==Command::None,"Focus loss kept an armed operation");
    Check(tap(K::Escape) && !terminal.Open(),"Esc must close only the instrument");
    Check(!update(),"Closed instrument keeps input");
    const auto glass=BridgeReports::Glasses(view.ConsoleTransform());
    for (std::size_t i=0;i<glass.size();++i) {
        const auto& pane=glass[i];
        const auto r=BridgeReports::panes[i];
        for (std::size_t j=0;j<i;++j) {
            const auto other=BridgeReports::panes[j];
            Check(r.x+r.w<=other.x || other.x+other.w<=r.x || r.y+r.h<=other.y || other.y+other.h<=r.y,
                  "Report rectangles overlap on the shared sheet");
        }
        Check(int(i)==int(pane.slot) && r.x>=0 && r.y>=0 && r.x+r.w<=2020 && r.y+r.h<=932,"Bad atlas area");
        const double ratio=glm::length(pane.right)/glm::length(pane.up);
        Check(std::abs(ratio/(r.w/r.h)-1.)<.03,"Distorted glass");
        const auto forward=glm::normalize(glm::cross(pane.right,pane.up));
        const auto eye=pane.center+forward*2.;
        pixie::Camera3D camera;
        camera.SetViewport({1280,720});
        Check(camera.SetPerspective(60,.05,30) && camera.LookAt(eye,pane.center,{0,1,0}),"Camera setup failed");
        const auto clip=camera.MakeView().ViewProjection();
        Check(BridgeReports::Visible(pane,eye,clip),"A visible report was culled");
        Check(!BridgeReports::Visible(pane,pane.center-forward,clip),"Sheet is visible through its back");
        Check(!BridgeReports::Visible(pane,pane.center+13.*forward,clip),"Distant report kept redrawing");
    }
}


void Proofs(const std::filesystem::path& folder) {
    using Station=crew::ElectricalStation;
    using Book=crew::BridgeReports;
    Rig r({.fuel=.842, .charge={.754,.918}});
    crew::District district;
    Station station;
    auto capture=[&](std::string_view name) {
        tests::Proof image;
        station.Paint(image,r.Read(),r.policy);
        if (!folder.empty()) image.Save(folder/std::format("power-{}.svg",name));
    };
    r.Step(90);
    capture("normal");
    if (!folder.empty()) {
        std::ofstream planes(folder/"bridge-report-planes.csv");
        planes<<"slot,x,y,z,rightX,rightY,rightZ,upX,upY,upZ,u,v,w,h\n";
        for (const auto& pane:Book::Glasses(pxMat4(1.))) {
            const auto rect=Book::panes[pane.slot];
            planes<<int(pane.slot);
            for (const auto& v:{pane.center,pane.right,pane.up})
                planes<<','<<v.x<<','<<v.y<<','<<v.z;
            planes<<','<<rect.x<<','<<rect.y<<','<<rect.w<<','<<rect.h<<'\n';
        }
        if (!planes) throw std::runtime_error("Could not save the report glass placement");
    }
    for (int i=0; i<Book::pages; ++i) {
        tests::Proof image;
        district.GridControls()=r.policy;
        district.Supply(r.Read());
        Book::Paint(image,district,static_cast<Book::Page>(i));
        if (!folder.empty()) image.Save(folder/std::format("bridge-report-{}.svg",i),2020,932);
    }
    for (int i=0;i<Station::PartCount;++i) {
        station.Press(i,r.Read(),r.policy);
        capture(std::format("part-{:02}",i));
    }
    r.policy.ac=Route::Isolated;
    r.demand.use[Id(Circuit::Pumps)]=1.5;
    r.Step();
    station.Press(Station::Inverter,r.Read(),r.policy);
    capture("ac");
    if (!folder.empty()) {
        tests::Proof notification;
        district.Supply(r.Read());
        district.GridControls()=r.policy;
        Book::Paint(notification,district,Book::Page::Habitat);
        notification.Save(folder/"bridge-report-alert.svg",2020,932);
    }
    r.policy.ac=Route::Auto;
    r.policy.bank[1]=BankMode::Keep;
    r.policy.request=Command::Standby;
    r.Step(480);
    station.Press(Station::StorageA,r.Read(),r.policy);
    capture("island");
    r.policy.request=Command::Start;
    r.Step(50);
    station.Press(Station::Core,r.Read(),r.policy);
    capture("starting");
    r.policy.drive=125;
    r.policy.injection=60;
    r.Step(60*19);
    capture("hot");
    r.Step(60*20);
    capture("stalled");
}
} // namespace

int main(int argc, char** argv) try {
    CheckRegulation();
    CheckReserves();
    CheckRouting();
    CheckHeat();
    CheckIdleAndTransitions();
    CheckDrain();
    CheckHazards();
    Proofs(argc>2 ? std::filesystem::path(argv[2]) : std::filesystem::path{});
    if (argc>1) {
        CheckFurniture(argv[1]);
        CheckStation(argv[1]);
    }
    std::cout << "Engineering OK. Balance, fuel, banks, drives, relays, heat, recovery and drainage.\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
