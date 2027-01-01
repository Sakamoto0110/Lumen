#include "CrewHabitat.hpp"

#include "pixie/render/3d/Mesh3D.hpp"

#include <chrono>
#include <stdexcept>
#include <utility>

namespace titan::crew {
namespace {
using H=Habitat;
constexpr std::array<H::Cell,4> all{H::Commons,H::Passage,H::Single,H::Double};
constexpr double gravity=9.81, epsilon=1.e-9;

// Integrate the signed hydrostatic head across the wetted door face. The
// lower segment is submerged on both sides, the upper segment discharges
// freely. Water above the lintel still contributes to pressure below it.
double DoorFlux(double a,double b) {
    constexpr double opening=2.48, contraction=.666;
    const double high=std::max(a,b), low=std::min(a,b);
    const double common=std::min(opening,low), wet=std::min(opening,high);
    const auto power=[](double x) { return x*std::sqrt(std::max(x,0.)); };
    const double submerged=common*std::sqrt(high-low);
    const double exposed=(power(high-common)-power(high-wet))*(2./3.);
    return std::copysign(contraction*std::sqrt(2*gravity)*(submerged+exposed),a-b);
}

// The deck is flooded through several low service grilles, not by raising
// every column simultaneously. The broad sources keep the exercise brisk.
double Source(double x,double z,H::Cell room) {
    const auto slit=[](double a,double b,double w,double d) {
        return std::max(0.,1.-std::pow(a/w,2)-std::pow(b/d,2));
    };
    switch (room) {
    case H::Double: return slit(x-26.45,z+7.14,.74,2.55)+slit(x-24.,z+4.22,1.69,.57);
    case H::Single: return slit(x-30.78,z,.71,2.5)+slit(x-33.66,z-2.91,1.69,.58);
    case H::Passage:
        return slit(x-18.25,z+1.86,1.89,.61)+slit(x-25.95,z+1.88,1.84,.61)+
               slit(x-23.15,z-1.82,1.71,.54);
    case H::Commons:
        return slit(x+4.61,z,3.21,1.27)+slit(x-2.41,z,2.46,1.26)+
               slit(x-10.8,z,2.61,1.17)+slit(x+5.38,std::abs(z)-7.55,3.17,1.42)+
               slit(x-5.85,std::abs(z)-6.97,4.41,1.04)+slit(x-13.19,z,.67,7.94);
    default: return 0.;
    }
}
} // namespace

int Habitat::Index(double x,double z) {
    if (!std::isfinite(x) || !std::isfinite(z) || x<x0+spacing || x>=x0+(width-1)*spacing ||
        z<z0+spacing || z>=z0+(height-1)*spacing) return -1;
    return static_cast<int>((x-x0)/spacing)+static_cast<int>((z-z0)/spacing)*width;
}

void Habitat::Shape() {
    if (!cells_.empty()) return;
    cells_.resize(width*height);
    for (int i=0;i<width*height;++i) {
        auto& a=cells_[i];
        const double x=X(i),z=Z(i);
        a.cell=Region(x,z);
        if (a.cell==All) continue;
        if (z>=2.86 && a.cell==Passage) {
            if (z>8.76) a.bed=2.;
            else if (z>=5.46) {
                const double ramp=(z-5.46)/3.30;
                a.bed=x<26.42 ? 4-2*ramp:2*ramp;
                if (std::abs(x-26.42)<.12) a.bed=4.;
            }
        }
    }
}

void Habitat::Rasterize(const pixie::Mesh3D& mesh) {
    if (ready_) throw std::logic_error("Cannot replace the bed during a water exercise");
    Shape();
    // Rasterize solid collision tops instead of the render mesh. This includes
    // tables, sofas, beds and cabinets while avoiding hanging lights and lintels.
    for (const auto& tri:mesh.triangles) {
        const pxVec3 a(mesh.vertices[tri.a].position), b(mesh.vertices[tri.b].position),
                     c(mesh.vertices[tri.c].position);
        const auto ab=b-a,ac=c-a;
        const double det=ab.x*ac.z-ab.z*ac.x;
        if (std::abs(det)<1.e-8 || std::max({a.y,b.y,c.y})<=base+.02 ||
            std::min({a.y,b.y,c.y})>base+3.7) continue;
        const int x1=std::max(1,int((std::min({a.x,b.x,c.x})-x0)/spacing));
        const int x2=std::min(width-2,int((std::max({a.x,b.x,c.x})-x0)/spacing));
        const int z1=std::max(1,int((std::min({a.z,b.z,c.z})-z0)/spacing));
        const int z2=std::min(height-2,int((std::max({a.z,b.z,c.z})-z0)/spacing));
        for (int k=z1;k<=z2;++k) for (int j=x1;j<=x2;++j) {
            const int n=k*width+j;
            const double x=X(n),z=Z(n);
            auto& column=cells_[n];
            if (column.cell==All || (z>2.86 && column.cell==Passage)) continue;
            // Door thresholds stay level. Their frame tops are above the water.
            if ((std::abs(z)<1.22 && (std::abs(x-15.04)<.32 || std::abs(x-29.16)<.32)) ||
                (std::abs(z+2.86)<.33 && std::abs(x-24)<1.21) ||
                (std::abs(z-2.86)<.33 && (std::abs(x-26.42)<2.18 || std::abs(x-21)<1.2))) continue;
            const double u=((x-a.x)*ac.z-(z-a.z)*ac.x)/det;
            const double v=((z-a.z)*ab.x-(x-a.x)*ab.z)/det;
            if (u<-.00001 || v<-.00001 || u+v>1.00001) continue;
            const double y=a.y+u*ab.y+v*ac.y-base;
            column.bed=std::max(column.bed,y);
        }
    }
}

void Habitat::Prepare() {
    if (ready_) return;
    Shape();
    for (int i=0;i<width*height;++i) {
        auto& a=cells_[i];
        const double x=X(i),z=Z(i);
        if (a.bed>maxLevel+.26 && a.cell!=Single && a.cell!=Double) a.cell=All;
        if (a.cell==All) continue;
        auto& room=rooms_[a.cell];
        room.indices.push_back(i);
        if (a.bed<.061) {
            const double gain=Source(x,z,a.cell);
            if (gain>.001) room.vents.push_back({i,gain});
        }
        if (a.cell==Commons && cells_[i+1].cell==Passage && std::abs(z)<1.2)
            doors_.push_back({i,true,Commons,std::abs(z),0});
        if (a.cell==Passage && cells_[i+1].cell==Single && std::abs(z)<1.2)
            doors_.push_back({i,true,Single,std::abs(z),1});
        if (a.cell==Double && cells_[i+width].cell==Passage && std::abs(x-24)<1.2)
            doors_.push_back({i,false,Double,std::abs(x-24),2});
    }
    for (auto& r:rooms_) {
        for (int i:r.indices) {
            const auto bed=cells_[i].bed;
            for (int k=1;k<bins;++k) r.fillCurve[k]+=square*std::max(0.,k*.01-bed);
        }
        r.target=r.fillCurve[287];
        double total=0;
        for (const auto& vent:r.vents) total+=vent.gain;
        if (total<=0) throw std::runtime_error("No open water grilles in compartment");
        for (auto& vent:r.vents) vent.gain/=total*square;
    }
    ready_=true;
}

std::size_t Habitat::Columns() const {
    std::size_t result=0;
    for (const auto& r:rooms_) result+=r.indices.size();
    return result;
}

void Habitat::AddWater(Cell c,double amount) {
    if (amount<=0) return;
    water_[c]+=amount;
    // Near full immersion the manifold distributes over more submerged
    // outlets. This avoids a standing jet through the ceiling of a cabin.
    const auto& r=rooms_[c];
    const double diffuse=std::clamp((levels_[c]-1.15)/1.64,0.,1.)*.85;
    double local=amount*(1.-diffuse), remaining=amount;
    for (const auto& vent:r.vents) {
        auto& a=cells_[vent.index];
        const double supply=std::min(local*vent.gain,std::max(0.,Target(c)+.125-a.depth-a.bed));
        a.depth+=supply;
        a.foam=std::min(1.f,a.foam+static_cast<float>(supply*1.56));
        remaining-=supply*square;
    }
    if (remaining>1.e-10) {
        double available=0;
        for (int i:r.indices) if(cells_[i].bed<.061) available+=square;
        const double uniform=remaining/available;
        for (int i:r.indices) if(cells_[i].bed<.061) cells_[i].depth+=uniform;
    }
}

void Habitat::DrainWater(Cell c,double amount) {
    if (amount<=0 || water_[c]<=0.) return;
    // Low-point drains spread over each room. Proportional removal keeps all
    // local depths nonnegative and brings the very last puddle back to tank.
    const double fraction=std::max(0.,1.-amount/water_[c]);
    for (int i:rooms_[c].indices) {
        auto& a=cells_[i];
        a.depth*=fraction;
        a.east*=fraction;
        a.south*=fraction;
        a.mx*=fraction;
        a.mz*=fraction;
        a.foam*=static_cast<float>(fraction);
    }
    water_[c]*=fraction;
}

void Habitat::SupplyWater(double dt) {
    if (filling_) {
        bool more=false;
        for (auto c:all) {
            if (selected_!=c && selected_!=All) continue;
            const double target=Target(c)>maxLevel ? rooms_[c].fillCurve.back():rooms_[c].target;
            const double q=std::max(0.,std::min({dt*.236*rooms_[c].target/maxLevel,ReserveVolume(),target-water_[c]}));
            AddWater(c,q);
            delivered_+=q;
            more|=water_[c]<target-.00001;
        }
        if (!more || ReserveVolume()<.00001) filling_=false;
    } else if (pumping_) {
        for (auto c:all) {
            const double take=std::min(dt*pumpSupply_*(recovery_?.749:.197*PumpCapacity())*rooms_[c].target/maxLevel,water_[c]);
            DrainWater(c,take);
            delivered_-=take;
        }
        if (Volume()<=0.) {
            pumping_=false;
            if (recovery_) recovery_=active_=false;
        }
    }
}

// The optional service manifold is independent from the sliding door flux.
void Habitat::Balance(double dt) {
    for (auto c:{Commons,Single,Double}) {
        const double delta=levels_[c]-levels_[Passage];
        if (std::abs(delta)<.000025) continue;
        const auto source=delta>0?c:Passage, target=delta>0?Passage:c;
        const double q=.631*1.85*std::sqrt(2*gravity*std::abs(delta));
        const double equal=.72*std::abs(delta)/(1./areas[source]+1./areas[target]);
        const double amount=std::max(0.,std::min({q*dt,equal,water_[source],rooms_[target].target-water_[target]}));
        DrainWater(source,amount);
        AddWater(target,amount);
        flux_[c]+=source==c?amount:-amount;
    }
}


void Habitat::StepWater(double dt,const std::array<double,3>& gates) {
    // Conservative finite volumes for depth plus both components of horizontal
    // momentum. Hydrostatic reconstruction at bed steps keeps a still lake at
    // rest. HLL wave speeds carry the shallow leading sheet into a dry cell.
    const double lambda=dt/spacing;
    std::array<bool,4> busy{};
    for (auto c:all) busy[c]=water_[c]>0;
    for (const auto& door:doors_) if (gates[door.gate]>.001 && (busy[door.room] || busy[Passage]))
        busy[door.room]=busy[Passage]=true;
    for (auto c:all) if (busy[c]) {
        for (int i:rooms_[c].indices) {
            auto& a=cells_[i];
            a.pushX=a.pushZ=0.;
            a.openEast=a.openSouth=1.f;
        }
    }
    for(const auto& body:bodies_) if(body.radius>0 && body.thickness>0) Obstruct(body,dt);
    const auto face=[&]<bool East>(Column& a,Column& b) {
        auto& flow=East?a.east:a.south;
        if (a.depth<1.e-7 && b.depth<1.e-7) { flow=0.; return; }
        const double bed=std::max(a.bed,b.bed);
        const double h=std::max(0.,a.depth+a.bed-bed), k=std::max(0.,b.depth+b.bed-bed);
        if (h+k<1.e-7) { flow=0.; return; }
        const double ia=1./std::max(.016,a.depth), ib=1./std::max(.016,b.depth);
        const double u=(East?a.mx:a.mz)*ia, v=(East?b.mx:b.mz)*ib;
        const double t=(East?a.mz:a.mx)*ia, r=(East?b.mz:b.mx)*ib;
        const double cl=std::sqrt(gravity*h),cr=std::sqrt(gravity*k);
        const double slow=std::min(0.,h<1e-5?v-2.*cr:std::min(u-cl,v-cr));
        const double fast=std::max(0.,k<1e-5?u+2.*cl:std::max(u+cl,v+cr));
        const double open=East?a.openEast:a.openSouth;
        const double inv=open/std::max(1.e-6,fast-slow);
        const double q=h*u, p=k*v, drag=slow*fast;
        const double left=.5*gravity*h*h,right=.5*gravity*k*k;
        flow=(fast*q-slow*p+drag*(k-h))*inv;
        const double normal=(fast*(q*u+left)-slow*(p*v+right)+drag*(p-q))*inv;
        const double tangent=flow*(flow>0.?t:r);
        // The pressure of a blocked face acts against the solid, including
        // when the solid is a moving character. The unblocked part carries
        // both momentum components through the cell boundary.
        const double aPush=open*left-normal-(1.-open)*std::max(0.,q)*(u+cl);
        const double bPush=normal-open*right-(1.-open)*std::min(0.,p)*(cr-v);
        (East?a.pushX:a.pushZ)+=aPush;
        (East?b.pushX:b.pushZ)+=bPush;
        (East?a.pushZ:a.pushX)-=tangent;
        (East?b.pushZ:b.pushX)+=tangent;
    };
    for (auto c:all) {
        if (!busy[c]) continue;
        for (int i:rooms_[c].indices) {
            auto& a=cells_[i];
            auto& b=cells_[i+1];
            auto& e=cells_[i+width];
            if (b.cell==c) face.template operator()<true>(a,b);
            if (e.cell==c) face.template operator()<false>(a,e);
        }
    }
    Four widths{};
    head_.fill(0.);
    for (const auto& door:doors_) {
        const int stride=door.east?1:width;
        auto& a=cells_[door.index];
        auto& b=cells_[door.index+stride];
        auto& flow=door.east?a.east:a.south;
        const double opening=std::clamp(gates[door.gate],0.,1.);
        const double aperture=std::clamp((opening*1.2-door.lateral)/spacing+.5,0.,1.)*
                              (door.east?a.openEast:a.openSouth);
        const double here=.54*a.depth+.46*cells_[door.index-stride].depth;
        const double there=.54*b.depth+.46*cells_[door.index+stride*2].depth;
        widths[door.room]+=spacing;
        head_[door.room]+=spacing*(door.room==Single?there-here:here-there);
        const double qmax=aperture*2.48*std::sqrt(2.*gravity*ceiling);
        flow=aperture>0 ? std::clamp(std::lerp(flow,aperture*DoorFlux(here,there),std::min(1.,dt*15.)),
                                     -qmax,qmax) : 0.;
        if (flow==0.) continue;
        auto& donor=flow>0.?a:b;
        auto& receiver=flow>0.?b:a;
        const double amount=std::min(std::abs(flow),donor.depth*.61/lambda);
        flow=std::copysign(amount,flow);
        const double carrier=amount/std::max(.014,donor.depth);
        donor.pushX-=carrier*donor.mx;
        donor.pushZ-=carrier*donor.mz;
        const double jet=std::copysign(std::min(5.45,.76*std::sqrt(2.*gravity*std::abs(here-there))),flow);
        (door.east?receiver.pushX:receiver.pushZ)+=amount*jet;
        (door.east?receiver.pushZ:receiver.pushX)+=carrier*(door.east?donor.mz:donor.mx);
        receiver.foam=std::min(1.f,receiver.foam+float(dt*amount*.356));
    }
    for(auto c:all) if(widths[c]>0.) head_[c]/=widths[c];
    // A positivity limiter protects the last shallow cells of a drying front.
    for (auto c:all) {
        if (!busy[c]) continue;
        for (int i:rooms_[c].indices) {
            auto& a=cells_[i];
            const double outgoing=lambda*(std::max(0.,a.east)+std::max(0.,a.south)
                                  -std::min(0.,cells_[i-1].east)-std::min(0.,cells_[i-width].south));
            a.limit=outgoing>a.depth ? a.depth/outgoing:1.;
        }
    }
    for (auto c:all) {
        if (!busy[c]) continue;
        for (int i:rooms_[c].indices) {
            auto& a=cells_[i];
            a.east*=a.east>0?a.limit:cells_[i+1].limit;
            a.south*=a.south>0?a.limit:cells_[i+width].limit;
        }
    }
    for (const auto& door:doors_) {
        const auto& a=cells_[door.index];
        const double volume=(door.east?a.east:a.south)*dt*spacing;
        flux_[door.room]+=door.room==Single?-volume:volume;
    }
    for (auto c:all) {
        if (!busy[c]) continue;
        double sum=0;
        for (int i:rooms_[c].indices) {
            auto& a=cells_[i];
            const double dx=cells_[i-1].east-a.east,dz=cells_[i-width].south-a.south;
            const double delta=lambda*(dx+dz);
            a.depth=std::max(0.,a.depth+delta);
            sum+=a.depth;
            if (a.depth<.00008) { a.mx=a.mz=a.foam=0; continue; }
            a.mx+=lambda*a.pushX;
            a.mz+=lambda*a.pushZ;
            const double momentum=std::sqrt(a.mx*a.mx+a.mz*a.mz);
            const double friction=.149+.092*momentum/(a.depth*std::max(.126,a.depth));
            const double rate=std::min(1./(1.+dt*friction),5.45*a.depth/std::max(epsilon,momentum));
            a.mx*=rate;
            a.mz*=rate;
            const double turbulence=std::abs(dx)+std::abs(dz);
            const double aeration=std::max(0.,turbulence-.17)*.53+std::max(0.,delta-.009)*14.;
            a.foam=a.depth>.001?static_cast<float>(std::min(1.,a.foam*(1.-dt*1.67)+dt*aeration)):0.f;
        }
        water_[c]=sum*square;
        if ((c==Single || c==Double) && sum>0.) ClipRoof(c);
    }
}
void Habitat::ClipRoof(Cell c) {
    auto& room=rooms_[c];
    const double full=room.fillCurve.back();
    if (water_[c]>=full-1e-8) {
        // Incompressible and vented. Once full there is no free surface left
        // in this room. Return any overflow to the exercise tank.
        delivered_-=water_[c]-full;
        water_[c]=full;
        for (int i:room.indices) {
            auto& a=cells_[i];
            a.depth=std::max(0.,ceiling-a.bed);
            a.mx=a.mz=0;
            if (cells_[i+1].cell==c) a.east=0;
            if (cells_[i+width].cell==c) a.south=0;
            a.foam=0;
        }
        return;
    }
    // Redistribute water forced against the ceiling into the unfilled
    // columns of the same cabin. This is not a compressible air simulation.
    double excess=0;
    for (int i:room.indices) {
        auto& a=cells_[i];
        const double extra=a.depth-std::max(0.,ceiling-a.bed);
        if (extra>0.) { a.depth-=extra; excess+=extra; }
    }
    if (excess<=0.) return;
    const double fraction=excess/(excess+(full-water_[c])/square);
    for (int i:room.indices) {
        auto& a=cells_[i];
        a.depth+=fraction*std::max(0.,ceiling-a.depth-a.bed);
    }
}

void Habitat::Obstruct(const Body& body,double dt) {
    const int index=Index(body.x,body.z);
    if(index<0) return;
    const int count=1+int(std::ceil((body.half+body.radius)/spacing));
    const auto suppress=[&](double x,double z,double wet,double bed,float& permeability) {
        if (wet<=.001) return;
        const double t=std::clamp(body.axisX*x+body.axisZ*z,-body.half,body.half);
        x-=t*body.axisX;
        z-=t*body.axisZ;
        const double r=std::sqrt(x*x+z*z);
        const double coverage=std::clamp(.5+(body.radius-r)/spacing,0.,1.);
        const double submerged=std::max(0.,std::min(bed+wet,body.bottom+body.thickness)-std::max(bed,body.bottom));
        const double blocked=coverage*submerged/std::max(.002,wet);
        if(blocked<=0.) return;
        // Remaining open area lets water overtop a fallen body. Pressure on
        // the next tick redirects the stopped flux around its silhouette.
        permeability*=static_cast<float>(std::pow(std::max(.018,1.-blocked),dt*120.));
    };
    for (int j=-count;j<=count;++j) for (int k=-count;k<=count;++k) {
        const int i=index+j*width+k;
        if (i<=width || i>=width*(height-1)-1) continue;
        auto& a=cells_[i];
        if(a.cell==All) continue;
        const double x=X(i)-body.x,z=Z(i)-body.z;
        suppress(x+spacing*.5,z,std::max(a.depth,cells_[i+1].depth),std::min(a.bed,cells_[i+1].bed),a.openEast);
        suppress(x,z+spacing*.5,std::max(a.depth,cells_[i+width].depth),std::min(a.bed,cells_[i+width].bed),a.openSouth);
    }
}

void Habitat::UpdateGauges() {
    for (auto c:all) {
        const auto& curve=rooms_[c].fillCurve;
        const auto it=std::lower_bound(curve.begin()+1,curve.end(),water_[c]);
        if (it==curve.end()) { levels_[c]=ceiling; continue; }
        const auto k=it-curve.begin();
        const double f=(water_[c]-curve[k-1])/std::max(epsilon,curve[k]-curve[k-1]);
        levels_[c]=.01*(double(k-1)+f);
    }
    landing_=std::max({LevelAt(20.45,2.38),LevelAt(21,2.38),LevelAt(21.55,2.38)});
    if (landing_>.132) isolated_=true;
    if (landing_<.048) isolated_=false;
}

void Habitat::Solve(double dt,const std::array<double,3>& gates) {
    SupplyWater(dt);
    if (link_) Balance(dt);
    if (Volume()>0.) {
        StepWater(dt,gates);
        StepSpray(dt);
    } else {
        head_.fill(0.);
        drops_.clear();
        air_.clear();
    }
    UpdateGauges();
}

void Habitat::Advance(double seconds,const std::array<double,3>& gates,bool enabled) {
    if (!std::isfinite(seconds) || seconds<=0.) return;
    using Clock=std::chrono::steady_clock;
    const auto start=measure_ ? Clock::now() : Clock::time_point{};
    elapsed_+=seconds;
    armed_=std::max(0.,armed_-seconds);
    test_=std::max(0.,test_-seconds);
    const double initial=Volume();
    flux_.fill(0.);
    if (filling_ || pumping_ || initial>0.) {
        Prepare();
        // Two wet substeps per game tick bound the two-dimensional wave CFL.
        const auto ticks=static_cast<std::size_t>(std::ceil(seconds*120.));
        const double dt=seconds/static_cast<double>(ticks);
        for (std::size_t i=0;i<ticks && (filling_ || pumping_ || Volume()>0.);++i) {
            Solve(dt,gates);
            if (measure_) ++work_.solves;
        }
    }
    rate_=(Volume()-initial)/seconds;
    for (double& amount:flux_) amount/=seconds;
    acknowledged_&=Warnings(enabled);
    if (measure_) {
        ++work_.ticks;
        work_.milliseconds+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    }
}

Habitat::Sample Habitat::At(double x,double z) const {
    const int i=Index(x,z);
    if (i<0 || cells_.empty()) return {};
    const auto& a=cells_[i];
    const double inv=1./std::max(.045,a.depth);
    return {a.bed,a.depth,a.mx*inv,a.mz*inv,a.foam};
}

double Habitat::LevelAt(double x,double z) const {
    if (!ready_ || Volume()<=0.) return 0.;
    const int i=Index(x,z);
    if (i<0 || cells_[i].cell==All) return 0.;
    const int stepX=x<X(i)?-1:1,stepZ=z<Z(i)?-width:width;
    const double u=std::abs(x-X(i))/spacing,v=std::abs(z-Z(i))/spacing;
    const auto& center=cells_[i];
    if (center.depth<.0001) return 0.;
    const auto sample=[&](int j) {
        const auto& neighbor=cells_[j];
        const auto& wet=neighbor.cell!=center.cell || neighbor.depth<.001 ? center : neighbor;
        return wet.depth+wet.bed;
    };
    return std::lerp(std::lerp(sample(i),sample(i+stepX),u),
                     std::lerp(sample(i+stepZ),sample(i+stepX+stepZ),u),v);
}

// Couple a moving body to the neighbouring fluxes. The displacement impulse
// is momentum, not a height decal. It generates a bow wave and trailing wake.
void Habitat::Wake(double x,double z,double vx,double vz,double vy,double swim,double dt) {
    const int n=Index(x,z);
    if (!ready_ || n<0 || !(dt>0.) || cells_[n].depth<.025) return;
    const double speed=std::min(5.,std::hypot(vx,vz));
    const double radius=.56+swim*.23;
    const double treading=swim*.26*std::sin(elapsed_*6.9);
    const double lift=std::clamp(std::abs(vy)*.96+speed*.244+treading,-.5,2.42);
    const int span=static_cast<int>(std::ceil(radius/spacing));
    if (speed<.002 && std::abs(lift)<.004) return;
    const double effort=std::clamp((speed+.79*std::abs(vy)-.45)*.38,0.,1.);
    if (effort>0.) {
        Splash(n,vx*.4,vz*.4,effort,dt*129.*effort);
        // A stroke pulls a little surface air down into the wake.
        if (swim>.06 && cells_[n].depth<ceiling-.08)
            Aerate(n,-vx*.22,-vz*.22,dt*154.*effort*swim,.92);
    }
    for (int iz=-span;iz<=span;++iz) for (int ix=-span;ix<=span;++ix) {
        const int i=n+iz*width+ix;
        if (i<width+1 || i>=width*(height-1)-1) continue;
        auto& a=cells_[i];
        if (a.cell!=cells_[n].cell || a.depth<.002) continue;
        const double rx=(X(i)-x)/radius,rz=(Z(i)-z)/radius;
        const double weight=std::max(0.,1.-rx*rx-rz*rz);
        if (weight<=0) continue;
        const double impulse=dt*2.18*weight*weight*std::min(1.185,a.depth);
        a.mx+=impulse*(.54*vx+lift*rx*3.82);
        a.mz+=impulse*(.54*vz+lift*rz*3.82);
        a.foam=std::min(1.f,a.foam+static_cast<float>(dt*weight*(speed*.59+std::abs(vy)*.77)));
    }
}

float Habitat::Random() {
    random_=random_*1664525U+1013904223U;
    return float(random_>>8)*(1.f/16777216.f);
}

void Habitat::Splash(int index,double dx,double dz,double strength,double count,double heightOffset) {
    if (drops_.size()>=maxDrops || count<=0.) return;
    const auto& source=cells_[index];
    if (source.depth<.014 || source.depth+source.bed>ceiling-.085) return;
    const int amount=std::min(int(count+Random()),int(maxDrops-drops_.size()));
    const double h=base+source.bed+source.depth;
    for (int j=0;j<amount;++j) {
        const float theta=Random()*6.28318531f;
        const float u=std::cos(theta),v=std::sin(theta);
        const float radius=.052f+Random()*.119f;
        const float spread=float(strength)*(.31f+Random()*1.97f);
        const float speed=.32f+.68f*Random();
        const float size=.0031f+.0117f*Random()*Random()+float(.0036*strength);
        const float rise=.44f+float(strength)*(.28f+Random()*1.96f);
        drops_.push_back({float(X(index))+radius*u,float(h+.012+heightOffset*Random()),float(Z(index))+radius*v,
            size,float(dx)*speed+spread*u,rise,float(dz)*speed+spread*v,.39f+.486f*Random()});
    }
}

void Habitat::Aerate(int index,double dx,double dz,double count,double depth) {
    if (count<=0. || air_.size()>=maxBubbles) return;
    const auto& source=cells_[index];
    if (source.depth<.11 || source.depth+source.bed>=ceiling-.04) return;
    const int amount=std::min(int(Random()+count),int(maxBubbles-air_.size()));
    const double surface=base+source.bed+source.depth;
    const double reach=std::min(source.depth-.045,depth);
    for (int i=0;i<amount;++i) {
        const float size=.0022f+.0093f*Random()*Random();
        const double below=.042+(reach-.042)*Random();
        const float x=float(X(index))+.175f*(Random()-.5f),z=float(Z(index))+.175f*(Random()-.5f);
        const float vx=float(dx)+.54f*(Random()-.5f),vz=float(dz)+.54f*(Random()-.5f);
        air_.push_back({x,float(surface-below),z,size,vx,-.36f*Random(),vz,.53f+1.64f*Random()});
    }
}

void Habitat::StepSpray(double dt) {
    const float step=float(dt);
    const float drag=1.f-std::exp(-step*8.6f);
    std::erase_if(air_,[&](Drop& p) {
        p.life-=step;
        const auto here=At(p.x,p.z);
        if (p.life<=0 || here.depth<=.02) return true;
        // Small bubbles follow the horizontal current and gradually lose
        // their downward momentum. Larger bubbles rise faster.
        const float rise=.19f+21.f*p.radius;
        p.vy=std::lerp(p.vy,rise,drag);
        p.vx=std::lerp(p.vx,float(here.vx),drag);
        p.vz=std::lerp(p.vz,float(here.vz),drag);
        p.x+=p.vx*step;
        p.z+=p.vz*step;
        p.y+=p.vy*step;
        const auto there=At(p.x,p.z);
        const auto height=p.y-base-there.floor;
        return height<=p.radius || height+p.radius>=there.depth;
    });
    std::erase_if(drops_,[&](Drop& p) {
        p.life-=step;
        p.vy-=float(gravity)*step;
        p.x+=p.vx*step;
        p.z+=p.vz*step;
        p.y+=p.vy*step;
        if (p.life<=0.f || p.y<base || p.y>=base+ceiling-.014) return true;
        const int k=Index(p.x,p.z);
        if (k<0 || cells_[k].cell==All) return true;
        return p.y<base+cells_[k].bed+cells_[k].depth-.006;
    });
    for (const auto& door:doors_) {
        const int i=door.index, stride=door.east?1:width;
        const double q=door.east?cells_[i].east:cells_[i].south;
        const double strength=std::clamp((std::abs(q)-.54)*.173,0.,1.);
        if (strength<=0.) continue;
        const int dir=q>0?stride:-stride,source=q>0?i:i+stride;
        const double emission=std::copysign(1.78+2.14*strength,q);
        const double reach=std::min(2.43,cells_[source].depth);
        // Narrow jets atomize as they meet the lower, slower pool.
        for (int n=2;n<=8;++n) {
            const int k=source+dir*n;
            const double gap=reach-cells_[k].depth;
            if (gap<=.14 || cells_[k].bed>.14) continue;
            const double amount=dt*strength*std::min(1.,gap);
            Splash(k,door.east?emission:0.,door.east?0.:emission,strength,
                   amount*36.,gap*std::max(.02,.89-n*.104));
            if (n<=6) Aerate(k,door.east?emission:0.,door.east?0.:emission,
                              amount*33.,std::min(1.51,.77*gap));
        }
    }
}

void Habitat::Read(std::vector<Pixel>& output) const {
    output.resize(width*height);
    if (cells_.empty()) { std::fill(output.begin(),output.end(),Pixel{}); return; }
    for (int i=0;i<width*height;++i) {
        const auto& a=cells_[i];
        if (a.depth<.0005) {
            // Extend a wet neighbour just inside solid furniture so the true
            // render surface, not a stair-step grid mask, clips the water.
            double level=0;
            if (a.bed>.01 && i>=width+1 && i<width*(height-1)-1) {
                for (const int offset:{-1,1,-width,width}) {
                    const auto& b=cells_[i+offset];
                    if (b.depth>.002 && b.cell==a.cell)
                        level=std::max(level,std::min(a.bed-.006,b.depth+b.bed));
                }
            }
            output[i]={float(level),0,0,0};
            continue;
        }
        const double inv=1./std::max(.045,a.depth);
        double level=a.bed+a.depth,weight=6.,sum=level*weight;
        // Only smooth the rendered crest, keeping the floor contact line,
        // partitions and the conserved cell averages intact.
        for (int offset:{-width,-1,1,width,-width-1,-width+1,width-1,width+1}) {
            const auto& b=cells_[i+offset];
            if (b.cell!=a.cell || (b.depth<.0005 && b.bed>.06)) continue;
            const double w=(std::abs(offset)==1 || std::abs(offset)==width)?2.:1.;
            sum+=w*(b.bed+b.depth);
            weight+=w;
        }
        const double shaped=std::lerp(level,sum/weight,std::clamp(a.depth*6.,0.,1.));
        output[i]={float(std::max(a.bed,shaped)),float(a.mx*inv),float(a.mz*inv),a.foam};
    }
    // Hydrostatic orifice flux has no interior cells in the door throat.
    // Reconstruct a curved free jet on its downstream side. Its vertical
    // reach is bounded by the lintel and dies with the measured discharge.
    for (const auto& door:doors_) {
        const int i=door.index, step=door.east?1:width;
        const double q=door.east?cells_[i].east:cells_[i].south;
        if (std::abs(q)<.14) continue;
        const int donor=q>0?i:i+step, dir=q>0?step:-step, start=donor+dir;
        const double high=std::min(2.455,cells_[donor].depth);
        const double low=cells_[start].depth;
        const double gain=std::clamp((std::abs(q)-.14)/5.1,0.,1.);
        if (high<=low+.048 || low>2.455) continue;
        // Advect the irregular shear layer rather than sweeping a rigid arc
        // across the threshold. The coherent lip contracts near each jamb.
        // This is a reconstruction only, never fed into the volume ledger.
        const double lateral=door.east?Z(i):X(i);
        const double speed=std::max(.65,std::abs(q)/std::max(.14,high));
        const double shear=std::clamp((door.lateral-.52)/.68,0.,1.);
        const double jet=std::min(high,low+(high-low)*(.52+.48*gain));
        const double length=(.44+.88*gain)*(1.-.31*shear*shear);
        for (int j=0;j<8;++j) {
            const int index=start+dir*j;
            const auto& col=cells_[index];
            if (col.cell!=cells_[start].cell || col.depth<.006 || col.bed>.16) break;
            const double distance=(.5+j)*spacing;
            const double travel=elapsed_-distance/speed;
            const double curl=.55*std::sin(5.3*lateral+4.4*travel)+
                              .29*std::sin(11.7*lateral-6.8*travel)+
                              .16*std::cos(4.9*lateral-9.8*travel);
            const double t=std::min(1.,distance/(length*(1.+.24*curl)));
            const double shape=(1.-t*t*(3.-2.*t))*(1.-.09*(1.-curl)*t);
            auto& point=output[index];
            point.surface=std::max(point.surface,float(std::lerp(double(point.surface),jet,shape*std::min(1.,gain*3.))));
            point.foam=std::max(point.foam,float(gain*(.34+1.57*t*(1.-t)+.16*curl)));
        }
    }
}

} // namespace titan::crew
