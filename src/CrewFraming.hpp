#pragma once

#include "CrewAmbience.hpp"
#include "pixie/render/3d/Camera3D.hpp"

#include <glm/gtc/quaternion.hpp>
#include <cmath>
#include <numbers>

namespace titan::crew {

// The museum-style presentation frames the exterior in the 2.8 model's local
// coordinates. Its visual midpoint differs from the simulation pivot.
inline constexpr pxVec3 kWindowCenter{43,0,0};
inline constexpr pxVec3 kWindowExtent{5050,650,1010};
inline constexpr pixie::FramebufferSize kWindowSize{2048,896};

inline pixie::Camera3D FrameWindow(const Ambience& clock,pxVec3 origin,glm::dquat rotation) {
    const double t=clock.Motion()*2.*std::numbers::pi/160.;
    pxVec3 offset;
    switch(clock.Angle()) {
        case 1: offset={-3310.,2060.,-8150.}; break;
        case 2: offset={-1480.,8720.,3260.}; break;
        case 3: offset={7460.,-2240.,4770.}; break;
        default: offset={5480.*std::cos(t),2160.+1070.*std::sin(t),7540.+550.*std::sin(t)}; break;
    }
    // Aim along the bisector to keep the ends centred in perspective. Then
    // enclose all eight corners, with room to spare above the physical sill.
    constexpr pxVec3 end{kWindowExtent.x,0.,0.};
    const auto forward=glm::normalize(glm::normalize(end-offset)+glm::normalize(-end-offset));
    const auto right=glm::normalize(glm::cross(forward,pxVec3{0,1,0}));
    const auto up=glm::cross(right,forward);
    constexpr double aspect=double(kWindowSize.width)/kWindowSize.height;
    double tanY=0.;
    for(int i=0;i<8;++i) {
        const auto ray=kWindowExtent*pxVec3{(i&1)?1.:-1.,(i&2)?1.:-1.,(i&4)?1.:-1.}-offset;
        const double depth=glm::dot(forward,ray);
        tanY=std::max({tanY,std::abs(glm::dot(right,ray))/(aspect*.938*depth),
                       std::abs(glm::dot(up,ray))/(.887*depth)});
    }
    const pxVec3 eye=origin+rotation*(kWindowCenter+offset);
    pixie::Camera3D camera;
    camera.SetViewport(kWindowSize);
    camera.LookAt(eye,eye+rotation*forward,rotation*up);
    camera.SetPerspective(glm::degrees(2*std::atan(tanY)),200.,20000.);
    return camera;
}

} // namespace titan::crew
