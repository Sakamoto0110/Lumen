#pragma once

#include "CrewHabitat.hpp"

#include "pixie/render/View.hpp"
#include "pixie/render/gl/GlVertexArray.hpp"
#include "pixie/render/gl/ShaderProgram.hpp"

namespace titan::crew {

// A single, context-local resolve. Both water layers sample opaque geometry
// from this image, never the framebuffer they are writing to.
class WaterPass {
public:
    ~WaterPass();
    // True only if the surface was actually submitted to the renderer.
    bool Draw(const pixie::View& view,const Habitat& water,float daylight);
private:
    void Initialize();
    void Resize(int width,int height);
    void ClearTarget();

    std::vector<Habitat::Pixel> field_;
    GLuint resolved_=0,color_=0,depth_=0,texture_=0,droplets_=0;
    int width_=0,height_=0;
    pxVec3 lastEye_{0.};
    double lastTime_=-1.,film_=0.;
    pixie::GlVertexArray vao_,sprayVao_;
    pixie::ShaderProgram water_,spray_;
};

} // namespace titan::crew
