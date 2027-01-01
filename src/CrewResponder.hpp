#pragma once

#include "CrewHabitat.hpp"
#include "pixie/runtime/CollisionWorld3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string_view>

namespace titan::crew {

// A drill transfers the existing companion to the promenade. Her positioning,
// balance, slip and displacement are simulated even with her camera off.
class Responder {
public:
    enum class Motion { Off, Ready, Bracing, Falling, Swept, Floating, Rising };
    std::string_view Title() const {
        constexpr std::array<std::string_view,7> titles{
            "Off duty","Ready","Bracing","Falling","Swept","Floating","Rising"};
        return titles[static_cast<int>(state_)];
    }
    Motion State() const { return state_; }
    bool Active() const { return state_!=Motion::Off; }
    pxVec3 Center() const { return {where_.x,Habitat::base+hip_,where_.y}; }
    pxVec3 Feet() const { return Center()-pxVec3{0,.982,0}; }
    double Yaw() const { return yaw_; }
    double Lean() const { return lean_; }
    double Brace() const { return brace_; }
    double Roll() const { return roll_; }
    double Time() const { return clock_; }
    double Swim() const { return swim_; }
    double Speed() const { return glm::length(velocity_); }
    double Travel() const { return glm::length(where_-home_); }
    double PressureDrag() const { return load_; }
    double Depth() const { return water_; }
    Habitat::Cell Station() const { return station_; }

    bool Stage(Habitat& h,pxVec3 feet) {
        if (Active()) {
            if (lean_>.002 || swim_>.005 || h.Level(Habitat::Passage)>.1 || state_==Motion::Falling) return false;
            *this=Responder{};
            h.SetBody(1,{});
            return true;
        }
        if (h.Level(Habitat::Passage)>.04 || h.Recovery()) return false;
        pxVec2 station{24.15,-.745};
        double yaw=0;
        if (h.Inlet()==Habitat::Single) { station={27.15,.165}; yaw=std::numbers::pi/2.; }
        else if (h.Inlet()==Habitat::Commons) { station={17.11,.15}; yaw=-std::numbers::pi/2.; }
        else if (h.Inlet()!=Habitat::Double) return false;
        if (feet.y<-11. && std::hypot(feet.x-station.x,feet.z-station.y)<1.1) return false;
        station_=h.Inlet();
        where_=home_=station;
        yaw_=yaw;
        state_=Motion::Ready;
        h.SetBody(1,Shape());
        return true;
    }
    // World-space capsule projected onto the water grid. It expands along
    // the torso during the fall, then contracts as the companion gets up.
    Habitat::Body Shape() const {
        if (!Active()) return {};
        const auto axis=Facing();
        const double prone=std::sin(lean_*std::numbers::pi*.5);
        const double thickness=std::lerp(1.71,.362,prone);
        return {where_.x,where_.y,axis.x,axis.y,.657*prone,.214,
                std::max(0.,hip_-std::lerp(.982,.185,prone)),thickness};
    }
    bool InDoor(double x,double z,bool alongX,double width) const {
        if (!Active()) return false;
        const auto footprint=Shape();
        const double ax=std::abs(footprint.axisX)*footprint.half+footprint.radius;
        const double az=std::abs(footprint.axisZ)*footprint.half+footprint.radius;
        return std::abs(x-where_.x)<ax+(alongX?.175:width*.5) &&
               std::abs(z-where_.y)<az+(alongX?width*.5:.175);
    }
    void Step(Habitat& plant,const pixie::CollisionWorld3D& space,double dt) {
        if (!Active() || dt<=0) return;
        clock_+=dt;
        const auto facing=Facing();
        const auto front=where_+facing*(.534+.56*lean_);
        const auto here=plant.At(where_.x,where_.y), upstream=plant.At(front.x,front.y);
        // Sample the incident current just outside the actor's own footprint.
        // Probing the solid centre alone would read a near-zero velocity.
        const pxVec2 incident{upstream.vx,upstream.vz};
        const pxVec2 local{here.vx,here.vz};
        const double height=std::clamp(here.depth*.66+upstream.depth*.34,0.,Habitat::ceiling);
        water_=std::lerp(water_,height,1.-std::exp(-dt*15.));
        pxVec2 flow=incident*.74+local*.26;
        const double magnitude=glm::length(flow);
        if (magnitude>4.7) flow*=4.7/magnitude;
        const auto relative=flow-velocity_;
        const double speed=glm::length(relative);
        const double area=std::min(std::max(here.depth,upstream.depth*.638),1.4)*.347;
        // Approximate broadside drag on a clothed human. A surge breaks
        // balance after a sustained impulse, not because a timer expired.
        // Stagnation in front of the body slows the water at the nose of
        // the obstacle. Include the unbalanced pressure across the body too,
        // otherwise a perfectly blocking silhouette would feel almost no force.
        const auto shapeBefore=Shape();
        const auto pressure=[&](pxVec2 offset) {
            const auto at=where_+offset;
            const auto probe=plant.At(at.x,at.y);
            // Compare the two pressures at the same absolute elevation.
            // Equal free surfaces on stair treads have different depths.
            const bool solid=probe.depth<.0001 && probe.floor>shapeBefore.bottom+.055;
            const auto& column=solid?here:probe;
            const double head=column.depth>.0001?
                std::max(0.,column.floor+column.depth-shapeBefore.bottom):0.;
            const double heightInWater=std::min(head,shapeBefore.thickness);
            return 997.*9.81*heightInWater*(head-.5*heightInWater);
        };
        const pxVec2 across{-facing.y,facing.x};
        const pxVec2 a=facing*(.34+shapeBefore.half);
        const pxVec2 b=across*.34;
        const auto thrust=facing*((pressure(-a)-pressure(a))*.178)+
            across*((pressure(-b)-pressure(b))*(.178+.413*lean_));
        const auto net=thrust+relative*(.5*997.*.95*area*speed);
        load_=glm::length(net);
        const double sideForce=std::clamp(glm::dot(net,across)/436.,-1.,1.);
        roll_=std::lerp(roll_,sideForce*lean_,1.-std::exp(-dt*4.84));
        const double grip=std::lerp(194.,77.,std::clamp(water_/1.26,0.,1.));
        impulse_=std::max(0.,impulse_+dt*(load_-grip));
        impulse_=std::min(109.,impulse_);
        brace_=std::lerp(brace_,std::clamp(load_/410.,0.,1.),1.-std::exp(-dt*10.));
        const bool down=state_==Motion::Falling || state_==Motion::Swept;
        if (down || state_==Motion::Floating || lean_>.45) impulse_=0.;
        if (!down && state_!=Motion::Floating && impulse_>=49. && water_<1.59) {
            state_=Motion::Falling;
            duration_=0;
        }
        duration_+=dt;
        if (state_==Motion::Falling) {
            const double p=std::clamp(duration_/.626,0.,1.);
            lean_=std::max(lean_,p*p*(2.-p));
            if (p>=1.) { state_=Motion::Swept; duration_=0; }
        } else if (state_==Motion::Swept) {
            if(duration_>1.07 && water_>1.15 && load_<154.) {
                state_=Motion::Floating; duration_=0;
            } else if (duration_>1.11 && water_<.81 && load_<85. && Speed()<.38) {
                state_=Motion::Rising; duration_=0;
            }
        } else if (state_==Motion::Rising) {
            lean_=1.-glm::smoothstep(0.,1.64,duration_);
            if (lean_<=.0001) { state_=Motion::Ready; lean_=0; }
        } else if (water_>1.30 || (state_==Motion::Floating && water_>.96)) {
            state_=Motion::Floating;
            lean_=std::max(0.,lean_-dt*.778);
        } else {
            lean_=std::max(0.,lean_-dt*1.12);
            state_=brace_>.087?Motion::Bracing:Motion::Ready;
        }
        if (magnitude>.41 && (state_==Motion::Falling || state_==Motion::Swept)) {
            // Feet point up-current while the shoulders drift downstream.
            const double target=std::atan2(-flow.x,flow.y);
            const double diff=std::remainder(target-yaw_,2.*std::numbers::pi);
            yaw_+=std::clamp(diff,-dt*.94,dt*.94);
        }
        swim_=std::lerp(swim_,state_==Motion::Floating?1.:0.,1.-std::exp(-4.*dt));
        const auto shape=Shape();
        const double floor=Support(where_);
        const double lift=floor+std::clamp(water_-.237,.204,2.83);
        const double upright=floor+.982+swim_*std::max(0.,water_-1.396);
        const double target=std::lerp(upright,lift,std::sin(lean_*std::numbers::pi*.5));
        const double before=hip_;
        hip_=std::lerp(hip_,target,1.-std::exp(-dt*14.2));
        const bool loose=lean_>.002 || state_==Motion::Floating || state_==Motion::Falling;
        if (load_>.01 && (loose || load_>grip)) {
            const double effective=std::min(10.,(loose?load_:load_-grip)/68.);
            velocity_+=net*(effective*dt/load_);
        }
        if (Speed()>3.276) velocity_*=3.276/Speed();
        const double friction=loose?std::lerp(6.2,.43,std::clamp(water_/.51,0.,1.)):8.;
        velocity_*=std::exp(-dt*friction);
        Move(space,shape,dt);
        const auto axis=Facing()*shape.half;
        const double foot=std::max({Support(where_),Support(where_-axis),Support(where_+axis)});
        const double extended=std::cos(std::numbers::pi*.5*lean_);
        hip_=std::max(hip_,foot+std::max(.196,.982*extended-.048*std::sin(lean_*std::numbers::pi)));
        if (water_>.01) plant.Wake(where_.x,where_.y,velocity_.x,velocity_.y,(hip_-before)/dt,
                                   std::max(swim_,lean_),dt);
        plant.SetBody(1,Shape());
    }

private:
    static double Support(pxVec2 at) {
        // Only one walkable ramp rises from the exercise floor. The other
        // lane ends in a bulkhead. Use the same continuous slope as locomotion.
        if (at.x<26.42 || at.x>28.93 || at.y<=5.46 || at.y>11.24) return 0.;
        return std::clamp((at.y-5.46)*2./3.3,0.,2.);
    }
    pxVec2 Facing() const { return {std::sin(yaw_),-std::cos(yaw_)}; }
    void Move(const pixie::CollisionWorld3D& space,const Habitat::Body& body,double dt) {
        if(Speed()<.001) { velocity_={0,0}; return; }
        pixie::Capsule3D probe;
        probe.radius=.224;
        probe.halfSegment=std::max(0.,.68*(1.-lean_));
        const double mid=std::clamp(Center().y,Habitat::base+probe.radius+probe.halfSegment+.004,
                                    Habitat::base+Habitat::ceiling-probe.radius-probe.halfSegment-.15);
        pxVec3 travel{velocity_.x,0.,velocity_.y};
        for (int i:{0,-1,1}) {
            if(i!=0 && body.half<.025) break;
            const pxVec3 start{body.x+body.half*body.axisX*i,mid,body.z+body.half*body.axisZ*i};
            const auto next=space.MoveCapsule(start,probe,travel,dt);
            travel=(next.position-start)/dt;
            travel.y=0;
        }
        velocity_={travel.x,travel.z};
        where_+=dt*velocity_;
    }

    pxVec2 home_{0},where_{0},velocity_{0};
    double hip_=.982, yaw_=0, water_=0, impulse_=0, load_=0, duration_=0;
    double lean_=0, swim_=0, brace_=0, roll_=0, clock_=0;
    Motion state_=Motion::Off;
    Habitat::Cell station_=Habitat::Double;
};

} // namespace titan::crew
