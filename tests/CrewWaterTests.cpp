#include "CrewHabitat.hpp"
#include "pixie/runtime/StaticModel3D.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using Water=titan::crew::Habitat;
using Clock=std::chrono::steady_clock;
constexpr double dt=1./60.;
void Require(bool condition,std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

struct Exercise {
    Water plant;
    std::vector<double> costs;
    std::ofstream output;
    int frame=0;
    explicit Exercise(const std::filesystem::path& root,const char* log) {
        std::string error;
        const auto body=pixie::LoadStaticGlb(root/"models/crew/district-collision.glb",error);
        if (!body) throw std::runtime_error(error);
        for (const auto& part:body->parts) plant.Rasterize(part.mesh);
        if (log) {
            output.open(log);
            Require(output.good(),"Cannot open flow profile");
            output<<"frame,volume,deficit,common,promenade,single,twin,wet_passage,near_door,far_door,landing,mouth_rate,surface_near,foam,step_us\n";
        }
    }
    void Step(int count,std::array<double,3> opening={}) {
        for (int i=0;i<count;++i) {
            const auto before=Clock::now();
            plant.Advance(dt,opening);
            const double micros=std::chrono::duration<double,std::micro>(Clock::now()-before).count();
            costs.push_back(micros);
            ++frame;
            if (output) {
                output<<std::format("{},{:.6f},{:.12f},{:.6f},{:.6f},{:.6f},{:.6f},{:.6f},{:.6f},{:.6f},{:.6f},{:.6f},{:.6f},{:.6f},{:.2f}\n",
                    frame,plant.Volume(),plant.WaterBalance(),plant.Level(Water::Commons),plant.Level(Water::Passage),
                    plant.Level(Water::Single),plant.Level(Water::Double),plant.At(24.,0.).depth,plant.LevelAt(24.,-2.42),
                    plant.LevelAt(17.,0.),plant.Landing(),plant.Transfer(Water::Double),plant.LevelAt(24.,-6.42),plant.At(24.,-6.42).foam,micros);
            }
            Require(std::abs(plant.WaterBalance())<1e-6,"Mass changed without an inlet, drain or reservoir exchange");
            Require(plant.ReserveVolume()>=-1e-7,"Overdrawn reservoir");
        }
    }
    void Inspect() const {
        std::vector<Water::Pixel> snapshot;
        plant.Read(snapshot);
        int wet=0;
        double high=0;
        for (const auto& p:snapshot) {
            Require(std::isfinite(p.surface+p.vx+p.vz+p.foam) && p.surface>=0 && p.foam>=0 && p.foam<=1.001f,
                    "Non-finite or negative water field");
            if (p.surface>.001) ++wet;
            high=std::max(high,double(p.surface));
        }
        std::cout<<std::format("Tick {}  water {:.3f} m3  residual {:.11f}  wet {} columns  crest {:.3f} m\n",
                               frame,plant.Volume(),plant.WaterBalance(),wet,high);
        Require(high<3.71,"A wave went through the ceiling");
    }
    void Cost() {
        std::sort(costs.begin(),costs.end());
        std::cout<<std::format("Wet update ({} samples): median {:.3f}, p95 {:.3f} ms\n",
                               costs.size(),costs[costs.size()/2]/1000,costs[costs.size()*95/100]/1000);
        costs.clear();
    }
};
// Record two synchronous experiments on the same patch of promenade. Cell
// centres, depth and both momentum-derived speeds are in SI units. The fixed
// capsule isolates flow diversion from the moving companion in the game.
void WritePatch(std::ostream& file,int tick,double aperture,const Water& free,const Water& prone) {
    for (int row=0;row<23;++row) for (int col=0;col<26;++col) {
        const double x=21.5+Water::spacing*col,z=-2.7+Water::spacing*row;
        const auto a=free.At(x,z),b=prone.At(x,z);
        file<<std::format("{},{:.5f},{:.1f},{:.1f},{:.5f},{:.5f},{:.5f},{:.5f},{:.5f},{:.5f}\n",
                          tick,aperture,x,z,a.depth,a.vx,a.vz,b.depth,b.vx,b.vz);
    }
}

void Burst(const std::filesystem::path& root,const char* profile) {
    std::ofstream map;
    if (profile) {
        map.open(profile);
        Require(map.good(),"Cannot open paired water field");
        map<<"tick,aperture,x,z,free_depth,free_vx,free_vz,prone_depth,prone_vx,prone_vz\n";
    }
    Exercise scenario(root,nullptr);
    auto& ready=scenario.plant;
    for (double x : {24.5,25.7,27.5,28.3}) {
        const double threshold=ready.At(x,2.71).floor;
        std::cout<<std::format("Stair sill at {:.2f} m, floor {:.3f} m\n",x,threshold);
        Require(threshold<.08,"Stair lintel acted as an invisible dam");
    }
    Require(ready.SetCeiling(true),"Cabin did not admit a ceiling fill");
    ready.Fill(); ready.Fill();
    scenario.Step(1160);
    Require(std::abs(ready.Level(Water::Double)-Water::ceiling)<.0001 && !ready.Filling(),
            "Could not fill the last air gap");
    Water open=ready, blocked=ready, partial=ready;
    blocked.SetBody(1,{24.1,-.75,1.,0.,.65,.226,0,.395});
    if (profile) WritePatch(map,0,0.,open,blocked);
    double peak=0,leak=0,pressure=0,side=0,shadow=0,landing=0;
    std::size_t droplets=0,bubbles=0;
    double bubbleTravel=0;
    Require(ready.Bubbles().empty(),"A sealed still room should not entrain air");
    for (int i=0;i<196;++i) {
        const double door=std::min(1.,i/28.);
        open.Advance(dt,{0,0,door});
        blocked.Advance(dt,{0,0,door});
        partial.Advance(dt,{0,0,door*.33});
        if (profile && (i+1)%4==0) WritePatch(map,i+1,door,open,blocked);
        if (i<36) {
            peak=std::max(peak,open.Transfer(Water::Double));
            leak=std::max(leak,partial.Transfer(Water::Double));
        }
        pressure=std::max(pressure,open.Pressure(Water::Double));
        droplets=std::max(droplets,open.Spray().size());
        bubbles=std::max(bubbles,open.Bubbles().size());
        for(const auto& b:open.Bubbles()) {
            const auto wet=open.At(b.x,b.z);
            const auto above=b.y-Water::base-wet.floor;
            Require(above>0 && above<wet.depth && b.radius>0 && b.life>0,
                    "Bubble inside an obstacle, above water or expired");
            bubbleTravel=std::max(bubbleTravel,double(b.z)+2.8);
        }
        if (i<=138) landing=std::max(landing,open.LevelAt(25.05,3.87));
        const auto front=open.At(24.1,-.7);
        const auto trail=blocked.At(24.1,-.7);
        side=std::max(side,std::abs(blocked.At(25.1,-.69).vx-open.At(25.1,-.69).vx));
        shadow=std::max(shadow,std::abs(front.vz-trail.vz));
        if (i%16==0) std::cout<<std::format("At {:3} d {:.2f}, v {:.2f} vs {:.2f}, downstream at z0 {:.2f}, {:.2f} m/s\n",
            i,front.depth,front.vz,trail.vz,open.At(24.,0.).depth,open.At(24.,0.).vz);
    }
    if (profile) {
        map.close();
        Require(map.good(),"Cannot finish paired water field");
    }
    std::cout<<std::format("Ceiling test {:.1f} kPa, {:.2f} vs {:.2f} m3/s full vs 1/3 aperture, lateral {:.2f} / axial {:.2f} m/s\n",
                          pressure,peak,leak,side,shadow);
    Require(pressure>36. && pressure<38.,"Full cabin pressure outside test band");
    std::cout<<std::format("First surge on stair landing {:.3f} m, peak {} droplets\n",landing,droplets);
    Require(landing>.12,"Surge failed to reach the emergency stair landing");
    Require(droplets>64 && droplets<=Water::maxDrops,"Burst spray missing or unbounded");
    std::cout<<std::format("Peak {} bubbles carried up to {:.2f} m from door\n",bubbles,bubbleTravel);
    Require(bubbles>64 && bubbles<=Water::maxBubbles && bubbleTravel>1.35,"Entrained air missing or stagnant");
    Require(peak>leak*1.7 && peak>8.,"Door openness had too little effect on flow");
    Require(side>.075 && shadow>.13,"No measurable diversion around a prone obstruction");
    for (const auto* plant:{&open,&blocked,&partial})
        Require(std::abs(plant->WaterBalance())<1.e-6,"Momentum coupling changed reservoir volume");
}
} // namespace

int main(int argc,char** argv) {
    try {
        Require(argc>=2,"Expected a Lumen project path");
        Burst(argv[1],argc>3?argv[3]:nullptr);
        Exercise s(argv[1],argc>2?argv[2]:nullptr);
        Water& w=s.plant;
        Require(std::abs(w.At(21.75,-5.14).floor-.842)<.04,"Cabin mattress not represented");
        Require(w.At(27.62,8.17).floor>1.43 && w.At(27.62,8.17).floor<1.87,"Stair slope missing");
        w.Fill(); w.Fill();
        s.Step(18);
        s.Inspect();
        const auto near=w.LevelAt(26.41,-7.1),far=w.LevelAt(21.83,-7.);
        Require(near>far+.025,"A flat fill replaced the advancing front");
        s.Step(42);
        s.Inspect();
        Require(w.At(21.75,-5.14).depth<.01,"Mattress flooded from underneath");
        s.Step(675);
        s.Inspect();
        s.Cost();
        Require(w.Level(Water::Passage)==0 && w.LevelAt(24.,-6.42)>2.5,"Door leaked or fill failed");
        s.Step(15,{0.,0.,.45});
        s.Inspect();
        Require(w.LevelAt(24.,-2.42)>.02 && w.LevelAt(17.,0.)<.001,"Flood propagated instantaneously");
        Require(w.Transfer(Water::Double)>0.,"Wrong direction of flow");
        s.Step(52,{0.,0.,1.});
        s.Inspect();
        s.Step(330,{0.,0.,1.});
        Require(w.LevelAt(17.,0.)>.1,"Door never wetted distant tiles");
        const double isolated=w.Level(Water::Double);
        s.Step(450);
        Require(std::abs(w.Level(Water::Double)-isolated)<1e-7,"Closed a door but volume kept flowing");
        const double height=w.LevelAt(24.06,-6.42);
        double peak=0,froth=0;
        for (int i=0;i<38;++i) {
            w.Wake(24.06,-6.42,.73,1.3,.76,1.,dt);
            s.Step(1);
            peak=std::max(peak,std::abs(w.LevelAt(24.06,-6.42)-height));
            froth=std::max(froth,w.At(24.06,-6.42).foam);
        }
        std::cout<<std::format("Moving-body response {:.2f} cm  foam {:.3f}\n",peak*100,froth);
        Require(peak>.008 && froth>.085,"The swimmer did not displace water");
        w.Choose(Water::All); w.Fill(); w.Fill();
        s.Step(90,{0.,0.,.68});
        s.Inspect();
        s.Step(820,{1.,1.,1.});
        s.Inspect();
        s.Cost();
        Require(!w.ShaftDry() && w.Landing()>2.35,"The lift sill did not get wet");
        for (int i=0;i<720;++i) {
            s.Step(1,{.5+.5*std::sin(i*.034),.5+.5*std::cos(i*.052),(i/30)%2?1.:0.});
        }
        s.Cost();
        s.Inspect();
        w.Restore(); s.Step(385,{1.,1.,1.});
        s.Inspect();
        Require(w.ShaftDry() && w.Volume()==0 && !w.Active(),"Incomplete recovery");
        Require(w.Spray().empty(),"Spray still active on a dry deck");
        w.Choose(Water::Commons);
        w.Fill(); w.Fill(); s.Step(85); w.Fill(); w.Connect();
        s.Step(840);
        Require(w.Level(Water::Double)>0. && w.Level(Water::Single)>0.,"Balancing never crossed the manifold");
        w.Restore(); s.Step(380);
        Require(w.Volume()==0,"Second recovery did not end");
        std::cout<<"Spatial water, clearance, overflow and recovery passed.\n";
        return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
