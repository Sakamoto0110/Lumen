#pragma once

#include "pixie/render/3d/PlanarReflection3D.hpp"

#include <array>

namespace titan {

// Retain the whole gesture envelope, including hair and outstretched hands.
// All separating planes are evaluated in rig space so rotation and actor
// scale are applied exactly once.
inline bool CharacterOutside(const pxVec4& plane) {
    const double support=glm::dot(glm::abs(pxVec3(plane)),pxVec3(1.22,1.15,1.22));
    return plane.y*.9+plane.w < -support;
}

inline bool CharacterInView(const pixie::View& view,const pxMat4& placement) {
    const auto m=glm::transpose(view.ViewProjection()*placement);
    for (int axis=0;axis<3;++axis)
        for (double sign:{-1.,1.})
            if (CharacterOutside(m[3]+sign*m[axis])) return false;
    return true;
}

// The reflection texture covers a full viewport. Only rays through the
// physical rectangle are sampled in the room. The virtual eye and each
// edge form the four inward-facing planes of that smaller volume.
class MirrorAperture {
public:
    MirrorAperture(const pixie::View& reflected,const pixie::MirrorPlane3D& mirror) {
        const pxVec3 eye(glm::inverse(reflected.ViewMatrix())[3]);
        const auto right=glm::normalize(glm::cross(mirror.up,mirror.normal));
        const auto up=glm::normalize(glm::cross(mirror.normal,right));
        // Include a narrow margin around the frame for filtered edge samples.
        const auto x=right*(mirror.width*.5+.04);
        const auto y=up*(mirror.height*.5+.04);
        const auto center=mirror.center;
        const std::array corners{center-x-y,center+x-y,center+x+y,center-x+y};
        for (int i=0;i<4;++i) {
            auto normal=glm::cross(corners[i]-eye,corners[(i+1)%4]-eye);
            if (glm::dot(normal,center-eye)<0.) normal=-normal;
            planes_[i]=pxVec4(normal,-glm::dot(normal,eye));
        }
    }

    bool Intersects(const pxMat4& placement) const {
        const auto toRig=glm::transpose(placement);
        for (const auto& boundary:planes_)
            if (CharacterOutside(toRig*boundary)) return false;
        return true;
    }

private:
    std::array<pxVec4,4> planes_;
};

} // namespace titan
