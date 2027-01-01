#pragma once

#include "CrewLayout.generated.hpp"
#include "pixie/runtime/CharacterCamera3D.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

namespace titan::crew {

// A cushion has a contact point on the seat and a standing mark in the aisle.
// Only the latter is a destination for the upright collision capsule. The
// animated hips travel over the cushion while the feet stay in the footwell.
class Lounge {
public:
    struct Place {
        int id;
        pxVec3 center,forward;
        double yaw;
        pxVec3 Mark() const { return center+.909*forward; }
        pxVec3 Hip() const { return center+.199*forward; }
    };
    static Place Cushion(int index) {
        const auto& couch=kSettees.at(static_cast<std::size_t>(index/3));
        const auto yaw=glm::radians(couch.yaw);
        const pxVec3 front(std::sin(yaw),0.,-std::cos(yaw));
        const pxVec3 across(-front.z,0.,front.x);
        return {index,pxVec3(couch.x,couch.y,couch.z)+((index%3-1)*kCushionPitch)*across,front,yaw};
    }

    static std::optional<Place> Nearest(pxVec3 feet) {
        if (std::abs(feet.y-kSettees[0].y)>.09 || feet.x>1.8 || feet.x< -6. || std::abs(feet.z)>7.5)
            return std::nullopt;
        std::optional<Place> best;
        double distance=.59;
        for (int i=0;i<int(kSettees.size())*3;++i) {
            const auto seat=Cushion(i);
            const auto gap=feet-seat.Mark();
            const double normal=glm::dot(gap,seat.forward);
            const double d=glm::length(gap);
            if (normal>=-.193 && normal<=.319 && d<distance) {
                best=seat;
                distance=d;
            }
        }
        return best;
    }

    void Timing(double sit,double stand,double stride) {
        if (sit>.1 && stand>.1 && stride>0.) {
            lowerTime_=sit;
            riseTime_=stand;
            stride_=stride;
        }
    }
    bool Active() const { return state_!=State::Away; }
    bool Aligning() const { return state_==State::Approach; }
    bool Seated() const { return state_==State::Lower || state_==State::Rest; }
    bool Resting() const { return state_==State::Rest; }
    int Index() const { return Active()?seat_.id:-1; }
    double Yaw() const { return seat_.yaw; }
    double Weight() const {
        if (state_==State::Lower) return glm::smoothstep(.08,.85,time_/lowerTime_);
        if (state_==State::Rise) return 1.-glm::smoothstep(.08,.92,time_/riseTime_);
        return Resting()?1.:0.;
    }
    pxVec3 PoseOrigin(pxVec3 standing) const {
        auto at=glm::mix(standing-stride_*seat_.forward,seat_.Hip(),Weight());
        at.y=standing.y;
        return at;
    }
    pxVec3 Eye(pxVec3 standing) const {
        return glm::mix(standing,seat_.Hip()+pxVec3(0,1.323,0),Weight());
    }

    // Align at walking speed, using the existing motor, turn and sweep paths.
    // A second press queues a rise. A wet footwell does not wait for user input.
    void Advance(pxVec3 feet,const pixie::CharacterCameraState3D& pose,double depth,
                 bool interact,bool moving,double dt) {
        if (!Active()) {
            if (!interact || depth>.105) return;
            auto nearby=Nearest(feet);
            if (!nearby) return;
            seat_=*nearby;
            exit_=false;
            released_=!moving;
            Set(State::Approach);
            return;
        }
        time_+=dt;
        if (!moving) released_=true;
        if (interact || (released_ && moving) || depth>.14) exit_=true;
        if (depth>.637 || std::abs(feet.y-seat_.center.y)>.146) { Set(State::Away); return; }
        switch (state_) {
        case State::Approach:
            if (exit_ || time_>2.1) Set(State::Away);
            else if (glm::distance(feet,seat_.Mark())<.045 &&
                     std::abs(Wrap(pose.bodyYaw-seat_.yaw))<.009 &&
                     std::abs(Wrap(pose.viewYaw-seat_.yaw))<.009) {
                initialPitch_=pose.viewPitch;
                Set(State::Lower);
            }
            break;
        case State::Lower:
            if (time_>=lowerTime_) Set(exit_?State::Rise:State::Rest);
            break;
        case State::Rest:
            if (exit_) Set(State::Rise);
            break;
        case State::Rise:
            if (time_>=riseTime_) Set(State::Away);
            break;
        case State::Away: break;
        }
    }
    pxVec3 Approach(pxVec3 feet,double dt) const {
        auto delta=seat_.Mark()-feet;
        delta.y=0.;
        return delta/std::max(dt,glm::length(delta)/1.35);
    }
    pixie::CharacterLookInput3D Look(const pixie::CharacterCameraState3D& pose,
                                     pixie::CharacterLookInput3D input,double dt) {
        if (Aligning()) {
            input.center=input.freeLook=false;
            const auto angle=Wrap(seat_.yaw-pose.viewYaw);
            const auto rate=std::min({3.61,23.*(time_+dt),std::sqrt(42.*std::abs(angle))});
            input.yawDelta=std::clamp(angle,-rate*dt,rate*dt);
            input.pitchDelta=std::clamp(-.056-pose.viewPitch,-2.35*dt,2.35*dt);
        } else if (Active()) {
            input.freeLook=true;
            // Look toward the centre of the screen once while lowering.
            // Real mouse movement immediately takes precedence.
            if (input.center || input.yawDelta!=0. || input.pitchDelta!=0.) aim_=false;
            if (aim_ && state_==State::Lower && seat_.forward.x<-.99) {
                const auto target=pxVec3(-8.454,-10.287,0)-Eye(seat_.Mark()+pxVec3(0,1.65,0));
                const auto yaw=std::atan2(target.x,-target.z);
                const double third=1.-pose.firstPersonWeight;
                const auto pitch=std::atan2(target.y,std::hypot(target.x,target.z)+pose.distance*third)-.131*third;
                const double u=glm::smoothstep(.01,.99,time_/lowerTime_);
                input.yawDelta=Wrap(seat_.yaw+u*Wrap(yaw-seat_.yaw)-pose.viewYaw);
                input.pitchDelta=std::lerp(initialPitch_,pitch,u)-pose.viewPitch;
            }
        }
        return input;
    }
private:
    enum class State { Away, Approach, Lower, Rest, Rise };
    static double Wrap(double v) { return std::remainder(v,2.*std::numbers::pi); }
    void Set(State next) {
        state_=next;
        time_=0;
        aim_=next==State::Lower;
    }
    Place seat_{};
    State state_=State::Away;
    bool exit_=false, released_=false;
    bool aim_=false;
    double time_=0.,lowerTime_=1.4,riseTime_=1.3,stride_=.379,initialPitch_=-.056;
};

} // namespace titan::crew
