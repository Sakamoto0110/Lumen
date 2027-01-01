#pragma once

#include "CdcDisplays.hpp"
#include "CrewSky.hpp"
#include "CrewFraming.hpp"
#include "GraphicsState.hpp"
#include "PanelProjection.hpp"
#include "pixie/render/3d/Camera3D.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

namespace titan::crew {

// A leisure picture from the same Space scene as the walkable ship. One
// reusable offscreen frame belongs to this World and is never a second World.
class Window {
public:
    static bool InSight(const pixie::View& view) {
        CdcScreenBinding surface{};
        surface.node.modelTransform=glm::translate(pxMat4(1.),pxVec3(-8.454,-10.287,0));
        surface.widthMeters=17.821;
        surface.heightMeters=7.784;
        surface.right={0,0,-1};
        surface.up={0,1,0};
        return ProjectPanel(view,pxMat4(1.),surface).has_value();
    }

    GLuint Draw(const Ambience& clock,double seconds,pxVec3 origin,glm::dquat rotation,
                pixie::World& world,CdcDisplays& models,const CdcDisplays::ModelVisible& include,
                const pixie::Lighting3D& lighting,Sky& sky) {
        if(clock.LiveBlend()<=0) return 0;
        if(valid_ && angle_==clock.Angle() && seconds>=last_ && seconds-last_<1./30.-1.e-6)
            return surface_.ColorTexture();

        RestoreGraphics restore;
        if(!surface_.IsValid() && !surface_.CreateWithDepth(kWindowSize)) return 0;
        const auto vista=FrameWindow(clock,origin,rotation).MakeView();
        surface_.Bind();
        glDisable(GL_SCISSOR_TEST);
        glDepthMask(GL_TRUE);
        pixie::ClearColor(.008f,.017f,.035f,1.f);
        pixie::ClearDepth();
        valid_=models.DrawLandscape(world,include,vista,lighting);
        if(!valid_) return 0;
        sky.PaintSpace(vista,seconds);
        angle_=clock.Angle();
        last_=seconds;
        ++renders_;
        return surface_.ColorTexture();
    }
    std::uint64_t Renders() const { return renders_; }

private:
    pixie::RenderTarget surface_;
    std::size_t angle_=0;
    std::uint64_t renders_=0;
    double last_=0;
    bool valid_=false;
};

} // namespace titan::crew
