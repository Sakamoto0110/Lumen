#pragma once

#include "CdcModelBindings.hpp"
#include "pixie/render/View.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace titan {

using PanelCorners=std::array<pxVec3f,4>;

// A live screen has a physical backing. Use the same front as the screen
// picking ray. Only reject a quad if all four corners are outside a common
// clip plane. Large panels can cover the entire view with no corner inside.
inline std::optional<PanelCorners> ProjectPanel(const pixie::View& view,const pxMat4& mount,
                                                const CdcScreenBinding& face) {
    const pxVec3 x=pxVec3{face.right[0],face.right[1],face.right[2]}*(face.widthMeters*.5);
    const pxVec3 y=pxVec3{face.up[0],face.up[1],face.up[2]}*(face.heightMeters*.5);
    const auto offset=glm::normalize(glm::cross(x,y))*.005;
    const auto model=mount*face.node.modelTransform;
    const auto local=view.ViewMatrix()*model;
    const auto axis=glm::cross(pxVec3(local*pxVec4(x,0)),pxVec3(local*pxVec4(y,0)));
    if (glm::dot(axis,pxVec3(local*pxVec4(offset,1)))>0.) return std::nullopt;
    const std::array points{-x+y+offset,-x-y+offset,x+y+offset,x-y+offset};
    PanelCorners corners;
    std::array<pxVec4,4> clip;
    for (std::size_t i=0;i<4;++i) {
        const auto world=model*pxVec4(points[i],1);
        corners[i]=pxVec3f(world);
        clip[i]=view.ViewProjection()*world;
    }
    for (int i=0;i<3;++i)
        for (double side:{-1.,1.})
            if (std::all_of(clip.begin(),clip.end(),[&](pxVec4 v){return side*v[i]>v.w+.0001;}))
                return std::nullopt;
    return corners;
}

// Distant screens keep their full texture and use a fresh quad every draw.
// Only the offscreen pass can be reused. A near-plane crossing, a seat in
// use, or an image large enough to read gets a fresh pass every frame.
inline unsigned PanelPeriod(const pixie::View& view,const PanelCorners& corners) {
    const auto size=view.Viewport();
    if (size.width<1 || size.height<1) return 1;
    const pxVec2 scale{size.width*.5,size.height*.5};
    pxVec2 lo{1.e10},hi{-1.e10};
    for (const auto& p:corners) {
        const auto clip=view.ViewProjection()*pxVec4(pxVec3(p),1.);
        if (clip.w<2.5) return 1;
        const pxVec2 xy=pxVec2(clip)/clip.w*scale;
        lo=glm::min(lo,xy);
        hi=glm::max(hi,xy);
    }
    const double extent=std::max(hi.x-lo.x,hi.y-lo.y);
    if (extent>=220.) return 1;
    return extent<100.?4u:2u;
}

class PanelSchedule {
public:
    // Stagger independent faces over simulation time. Invalidate the image
    // on first exposure, after culling, on a clock reset or on a size change.
    bool Refresh(double seconds,unsigned period,unsigned phase,std::uint64_t pass) {
        const auto tick=std::int64_t(std::floor(60.*std::max(0.,seconds)+1.e-5));
        const auto slot=(tick+phase)/std::max(1u,period);
        const bool repaint=seconds<0. || period<=1 || period!=period_ ||
                           pass_+1!=pass || slot!=slot_ || tick<tick_;
        period_=period;
        tick_=tick;
        slot_=slot;
        pass_=pass;
        return repaint;
    }
private:
    unsigned period_=0;
    std::int64_t tick_=0,slot_=0;
    std::uint64_t pass_=0;
};

} // namespace titan
