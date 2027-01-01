#include "CrewWater.hpp"
#include "CrewWaterShaders.hpp"

#include "GraphicsState.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>

namespace titan::crew {
namespace {
GLuint Texture2D(GLenum format,int width,int height,GLenum filter) {
    GLuint name=0;
    glCreateTextures(GL_TEXTURE_2D,1,&name);
    glTextureStorage2D(name,1,format,width,height);
    glTextureParameteri(name,GL_TEXTURE_MIN_FILTER,filter);
    glTextureParameteri(name,GL_TEXTURE_MAG_FILTER,filter);
    glTextureParameteri(name,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTextureParameteri(name,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return name;
}

// Follow the exact triangles uploaded for the lens. The ballistic lip at a
// doorway can be well above the depth averaged by the swimming controller.
double LensHeight(const std::vector<Habitat::Pixel>& field,pxVec3 eye) {
    const double x=(eye.x-Habitat::x0)/Habitat::spacing-.5;
    const double z=(eye.z-Habitat::z0)/Habitat::spacing-.5;
    if (x<0 || x>=Habitat::width-1 || z<0 || z>=Habitat::height-1) return 0.;
    const int k=int(x)+Habitat::width*int(z);
    const double u=x-int(x),v=z-int(z);
    const double a=field[k].surface,b=field[k+1].surface;
    const double c=field[k+Habitat::width].surface,d=field[k+Habitat::width+1].surface;
    return u+v<=1. ? a+u*(b-a)+v*(c-a) : d+(1.-u)*(c-d)+(1.-v)*(b-d);
}

struct SavedUnits {
    std::array<GLint,2> textures{},samplers{};
    SavedUnits() {
        for (unsigned i=0;i<2;++i) {
            glActiveTexture(GL_TEXTURE1+i);
            glGetIntegerv(GL_TEXTURE_BINDING_2D,&textures[i]);
            glGetIntegerv(GL_SAMPLER_BINDING,&samplers[i]);
        }
    }
    ~SavedUnits() {
        for (unsigned i=0;i<2;++i) {
            glActiveTexture(GL_TEXTURE1+i);
            glBindTexture(GL_TEXTURE_2D,textures[i]);
            glBindSampler(i+1,samplers[i]);
        }
    }
};
} // namespace

WaterPass::~WaterPass() {
    ClearTarget();
    if (texture_) glDeleteTextures(1,&texture_);
    if (droplets_) glDeleteBuffers(1,&droplets_);
    sprayVao_.Destroy();
    spray_.Destroy();
    vao_.Destroy();
    water_.Destroy();
}

void WaterPass::ClearTarget() {
    if (resolved_) glDeleteFramebuffers(1,&resolved_);
    if (color_) glDeleteTextures(1,&color_);
    if (depth_) glDeleteTextures(1,&depth_);
    resolved_=color_=depth_=0;
    width_=height_=0;
}

void WaterPass::Resize(int width,int height) {
    if (resolved_ && width_==width && height_==height) return;
    ClearTarget();
    glCreateFramebuffers(1,&resolved_);
    color_=Texture2D(GL_RGBA8,width,height,GL_LINEAR);
    depth_=Texture2D(GL_DEPTH_COMPONENT24,width,height,GL_NEAREST);
    glNamedFramebufferTexture(resolved_,GL_COLOR_ATTACHMENT0,color_,0);
    glNamedFramebufferTexture(resolved_,GL_DEPTH_ATTACHMENT,depth_,0);
    if (glCheckNamedFramebufferStatus(resolved_,GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Water resolve target is incomplete");
    width_=width;
    height_=height;
}

void WaterPass::Initialize() {
    if (vao_.Id()) return;
    vao_.Create();
    texture_=Texture2D(GL_RGBA32F,Habitat::width,Habitat::height,GL_LINEAR);
    water_.Create("Crew deck water",shaders::waterVertex,shaders::waterFragment);
    if (!water_.IsValid()) throw std::runtime_error("Cannot initialize the water surface shader");
    spray_.Create("Crew deck spray",shaders::sprayVertex,shaders::sprayFragment);
    if (!spray_.IsValid()) throw std::runtime_error("Cannot initialize the spray shader");
    sprayVao_.Create();
    glCreateBuffers(1,&droplets_);
    static_assert(sizeof(Habitat::Drop)==sizeof(float)*8);
    glNamedBufferData(droplets_,Habitat::maxDrops*sizeof(Habitat::Drop),nullptr,GL_STREAM_DRAW);
    const GLuint array=sprayVao_.Id();
    glVertexArrayVertexBuffer(array,0,droplets_,0,sizeof(Habitat::Drop));
    glVertexArrayBindingDivisor(array,0,1);
    for (GLuint i=0;i<2;++i) {
        glVertexArrayAttribFormat(array,i,4,GL_FLOAT,GL_FALSE,16*i);
        glVertexArrayAttribBinding(array,i,0);
        glEnableVertexArrayAttrib(array,i);
    }
}

bool WaterPass::Draw(const pixie::View& view,const Habitat& water,float daylight) {
    if (water.Volume()<=.0001) return false;
    const auto size=view.Viewport();
    if (size.width<1 || size.height<1) return false;
    const pxVec3 eye(glm::inverse(view.ViewMatrix())[3]);
    if (eye.y>-3.5) return false;
    RestoreGraphics restore;
    SavedUnits bindings;
    Initialize();
    Resize(size.width,size.height);
    GLint current{};
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&current);
    glDisable(GL_SCISSOR_TEST);
    // The quality target is RGBA8 + D24. Resolve color and depth once before
    // writing any water pixels. A plain window back buffer may be D24S8.
    GLint samples{};
    glGetIntegerv(GL_SAMPLES,&samples);
    if (!current && !samples) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER,0);
        glCopyTextureSubImage2D(color_,0,0,0,0,0,width_,height_);
        glCopyTextureSubImage2D(depth_,0,0,0,0,0,width_,height_);
    } else {
        glBlitNamedFramebuffer(current,resolved_,0,0,width_,height_,0,0,width_,height_,
                               GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT,GL_NEAREST);
    }
    static_assert(sizeof(Habitat::Pixel)==sizeof(float)*4);
    water.Read(field_);
    glTextureSubImage2D(texture_,0,0,0,Habitat::width,Habitat::height,GL_RGBA,GL_FLOAT,field_.data());
    glBindTextureUnit(0,color_);
    glBindTextureUnit(1,depth_);
    glBindTextureUnit(2,texture_);
    for (unsigned i=0;i<3;++i) glBindSampler(i,0);
    glBindVertexArray(vao_.Id());
    glUseProgram(water_.Id());
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    const glm::mat4 vp(view.ViewProjection()),inverse(glm::inverse(view.ViewProjection()));
    glUniformMatrix4fv(0,1,GL_FALSE,glm::value_ptr(vp));
    glUniformMatrix4fv(4,1,GL_FALSE,glm::value_ptr(inverse));
    glUniform4f(8,float(eye.x),float(eye.y),float(eye.z),float(std::fmod(water.Time(),65536.)));
    glUniform4f(9,float(Habitat::x0),float(Habitat::z0),float(Habitat::spacing),float(Habitat::base));
    const double surface=LensHeight(field_,eye);
    const double clearance=Habitat::base+surface-eye.y;
    const auto submersion=surface>0.?float(glm::smoothstep(-.056,.066,clearance)):0.f;
    // A thin lens film clears over a fraction of a simulated second. Use
    // fixed-step time so capture, pause and high refresh agree. A camera
    // cut must never inherit water from another compartment.
    const double dt=water.Time()-lastTime_;
    if (dt<0. || dt>.24 || glm::distance(lastEye_,eye)>.87) film_=0.;
    else film_*=std::exp(-dt*9.6);
    film_=std::max(film_,double(submersion));
    lastEye_=eye;
    lastTime_=water.Time();
    const float film=float(film_)-submersion;
    glUniform1f(11,film);
    const auto lighting=water.Lighting();
    const float brightness=lighting==LightingMode::Quiet?.36f:lighting==LightingMode::Emergency?.23f:1.f;
    if ((surface>0. && clearance>-.26) || film>.008f) {
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glUniform4f(10,submersion,brightness,daylight,1.f);
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);
    }
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glUniform4f(10,submersion,brightness,daylight,0.f);
    // The surface can lie between the eye and the opaque camera's near
    // plane. Preserve those fragments so refraction does not abruptly end
    // across the image. Do not change the near plane of the rest of the game.
    const bool clamp=glIsEnabled(GL_DEPTH_CLAMP)==GL_TRUE;
    glEnable(GL_DEPTH_CLAMP);
    glDrawArrays(GL_TRIANGLES,0,6*Habitat::width*Habitat::height);
    if (!clamp) glDisable(GL_DEPTH_CLAMP);
    const auto& mist=water.Spray();
    const auto& bubbles=water.Bubbles();
    if ((!mist.empty() && submersion<1.f) || (!bubbles.empty() && submersion>0.f)) {
        GLint sr=0,dr=0,sa=0,da=0;
        glGetIntegeri_v(GL_BLEND_SRC_RGB,0,&sr);
        glGetIntegeri_v(GL_BLEND_DST_RGB,0,&dr);
        glGetIntegeri_v(GL_BLEND_SRC_ALPHA,0,&sa);
        glGetIntegeri_v(GL_BLEND_DST_ALPHA,0,&da);
        glEnable(GL_BLEND);
        glBlendFuncSeparatei(0,GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
        glDepthMask(GL_FALSE);
        glBindVertexArray(sprayVao_.Id());
        glUseProgram(spray_.Id());
        glUniformMatrix4fv(0,1,GL_FALSE,glm::value_ptr(vp));
        const float focal=glm::length(glm::vec3(vp[0].y,vp[1].y,vp[2].y))*float(height_);
        glUniform4f(4,float(width_),float(height_),focal,brightness);
        static_assert(Habitat::maxBubbles<=Habitat::maxDrops);
        auto emit=[&](const auto& particles,bool underwater,float weight) {
            if (weight<=0.f || particles.empty()) return;
            glNamedBufferSubData(droplets_,0,particles.size()*sizeof(Habitat::Drop),particles.data());
            glUniform2f(5,underwater?1.f:0.f,weight);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,static_cast<GLsizei>(particles.size()));
        };
        emit(mist,false,1.f-float(film_));
        emit(bubbles,true,submersion);
        glBlendFuncSeparatei(0,sr,dr,sa,da);
    }
    return true;
}

} // namespace titan::crew
