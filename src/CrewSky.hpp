#pragma once

#include "CrewAmbience.hpp"
#include "pixie/render/View.hpp"
#include "pixie/render/gl/GlVertexArray.hpp"
#include "pixie/render/gl/ShaderProgram.hpp"
#include "pixie/render/gl/Texture.hpp"

namespace titan::crew {

// All resources live in the World graphics context. The preview GLB retains
// a static dawn poster for hosts that do not run the game's world pass.
class Sky {
public:
    ~Sky();
    void PrepareOutlook();
    void PaintOutlook(const pixie::View& view,const Ambience& clock,double gardenHour=-1.,GLuint frame=0);
    void PaintSpace(const pixie::View& view,double seconds);
private:
    pixie::GlVertexArray quad_;
    pixie::Texture weather_, range_, dome_;
    pixie::ShaderProgram domeShader_, display_;
    bool triedDome_=false,triedDisplay_=false;
};

} // namespace titan::crew
