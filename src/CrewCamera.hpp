#pragma once

#include "pixie/runtime/CharacterCamera3D.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace titan::crew {

// Use the direction and framing of the native orbit. Predict a turn into a
// console before a corner abruptly shortens the boom. The previous displayed
// lens can be well inside the SDK orbit, so a chord that clipped the outer
// camera need not interrupt this one. Validate both sweeps before using it.
class CameraBoom {
public:
    void Reset() { ready_=false; }

    // Matched stair landings share the same local collision geometry. Carry
    // the displayed lens and its spring into destination coordinates.
    void ShiftHeight(double delta) {
        if (ready_) {
            last_.y+=delta;
            previous_.y+=delta;
        }
    }

    void Step(const pixie::CharacterCamera3D& camera,const pixie::CollisionWorld3D& room,
              pxVec3 eye,double aspect,double dt) {
        const auto& pose=camera.State();
        const auto boom=camera.Camera().Position()-eye;
        const double length=glm::length(boom);
        const auto travel=eye-last_;
        last_=eye;
        // Shoulder changes (including the wider framing across the lift
        // controls) can pivot the boom faster than the commanded mouse arc.
        const double yaw=std::atan2(boom.z,boom.x);
        const double change=std::remainder(yaw-yaw_,2*std::numbers::pi);
        yaw_=yaw;
        if (!ready_ || pose.firstPersonWeight>.001 || length<.15 || dt<=0 || dt>.12 ||
            glm::length(travel)>.55 || std::abs(change)>.43) {
            ready_=true;
            rate_=0.;
            limit_=length;
            previous_=eye+boom;
            return;
        }

        const auto& optics=camera.settings;
        const double dy=optics.nearClip*std::tan(glm::radians(optics.verticalFovDegrees)*.5);
        const double radius=std::hypot(optics.nearClip,dy,dy*aspect)+optics.clearance;
        const auto velocity=pxVec3{travel.x,0,travel.z}/dt;
        // Input may be sampled only once per two or three fixed steps.
        // Integrate angular velocity over a short interval, including quiet
        // ticks, so the camera anticipates the end of a narrow divider.
        rate_=std::lerp(rate_,std::clamp(change/dt,-14.,14.),1.-std::exp(-dt*19.));
        const double rate=std::clamp(rate_,-5.6,5.6);
        const double reach=std::max(length,limit_);
        const auto direction=boom/length;
        // The SDK may still be easing out of a collision on its longer orbit.
        // Keep the shorter displayed orbit where possible. Its radial path and
        // chord are both checked below against the current geometry.
        double want=std::max(length,std::min({limit_,.82,pose.distance}));
        const auto probe=[&](double angle,double t,double slack) {
            const double c=std::cos(angle),s=std::sin(angle);
            const pxVec3 ray{c*direction.x-s*direction.z,direction.y,c*direction.z+s*direction.x};
            const auto anchor=eye+velocity*t;
            if (const auto hit=room.SweepSphere(anchor,anchor+reach*ray,radius+.078+.26*t,optics.ignoreCollider))
                want=std::min(want,std::max(.82,hit->distance+slack));
        };
        // Leave room to start a pan in either direction even at rest.
        probe(.165,0.,.037);
        probe(-.165,0.,.037);
        // A camera beside a cylindrical tank can sweep into it during the
        // first few frames, before the rate filter settles.
        // Reserve a little lateral room when the player is standing still.
        if (glm::length(velocity)<.18) {
            probe(.552,0.,.257);
            probe(-.552,0.,.257);
        }
        if (std::abs(rate)>.06 || glm::length(velocity)>.18) {
            for (int k=1;k<=7;++k) {
                const double t=k*.046;
                probe(rate*t,t,2.72*t);
                if (std::abs(rate)>.5) probe(rate*t*1.37,t,2.94*t);
            }
        }
        const double ease=1.-std::exp(-dt*10.);
        const double approach=want<limit_?std::max(want,limit_-dt*4.8):std::lerp(limit_,want,ease);
        limit_=std::min(length,approach);
        if (approach>length) {
            auto safe=approach;
            if (auto hit=room.SweepSphere(eye,eye+direction*safe,radius+.002,optics.ignoreCollider))
                safe=hit->distance;
            // The SDK checks a different (usually much longer) chord.
            // Find the farthest clear point on our own radial segment when
            // only the tip of that segment is hidden behind an obstacle.
            const auto blocked=[&](double d) {
                return room.SweepSphere(previous_,eye+direction*d,radius,optics.ignoreCollider).has_value();
            };
            if(safe>length && blocked(safe) && !blocked(0.)) {
                double lo=0.,hi=safe;
                for(int i=0;i<9;++i) {
                    const double mid=(lo+hi)*.5;
                    if(blocked(mid)) hi=mid; else lo=mid;
                }
                safe=lo;
            }
            if(safe>length && !blocked(safe)) limit_=safe;
        }
        previous_=eye+direction*limit_;
    }

    void Apply(pixie::Camera3D& camera,pxVec3 eye,pxVec3 forward) const {
        if (!ready_) return;
        const auto ray=camera.Position()-eye;
        const auto length=glm::length(ray);
        if (std::abs(length-limit_)<.001 || length<.15 || glm::distance(eye,last_)>.0001) return;
        camera.LookAt(previous_,previous_+forward);
    }

private:
    pxVec3 last_{},previous_{};
    double yaw_=0.,limit_=0.,rate_=0.;
    bool ready_=false;
};

} // namespace titan::crew
