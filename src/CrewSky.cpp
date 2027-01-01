#include "CrewSky.hpp"

#include "CdcModelBindings.hpp"
#include "GraphicsState.hpp"
#include "pixie/core/Image.hpp"

#include <cmath>
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>
#include <string>
#include <string_view>

namespace titan::crew {
namespace {

constexpr auto displayVertex=R"glsl(
#version 450 core
layout(location=0) uniform mat4 vp;
layout(location=5) uniform int garden;
out vec2 uv;
void main() {
    uv = vec2(gl_VertexID >> 1, gl_VertexID & 1);
    vec3 p = vec3(-8.454, -10.287 + (0.5-uv.y)*7.784, (0.5-uv.x)*17.821);
    if (garden==1) p=vec3(10.74+(0.5-uv.x)*12.738,23.994+(0.5-uv.y)*5.573,13.077);
    gl_Position = vp * vec4(p,1.0);
}
)glsl";

constexpr auto displayFragment=R"glsl(
#version 450 core

layout(binding=0) uniform sampler2D weather;
layout(binding=1) uniform sampler2D mountains;
layout(binding=2) uniform sampler2D outside;
layout(location=6) uniform float broadcast;
layout(location=4) uniform vec3 time; // civil hour, independent motion time, landscape blend
in vec2 uv;
out vec4 color;
const float pi = 3.14159265;
const float aspect = 1120.0/2560.0;
const vec3 gold = vec3(1.0,.53,.209);
const vec3 frost = vec3(.35,.64,.99);

float sat(float t) { return clamp(t,0.,1.); }
float hash(vec2 xy) {
    vec3 p = fract(vec3(xy.xyx)*vec3(.1031,.103,.0973));
    p += dot(p,p.yzx+19.39);
    return fract((p.x+p.y)*p.z);
}
float field(vec2 p) {
    vec2 b=floor(p), u=fract(p);
    u=u*u*(3.-2.*u);
    return mix(mix(hash(b),hash(b+vec2(1,0)),u.x),
               mix(hash(b+vec2(0,1)),hash(b+vec2(1,1)),u.x),u.y);
}
float clouds(vec2 p) {
    return field(p)*.55+field(p*2.11)*.264+field(p*4.07)*.127+field(p*9.113)*.059;
}
float flare(vec2 d, float scale) {
    d*=scale;
    float q=dot(d,d);
    return .19*exp(-74.*q)+2.6*exp(-3240.*q)+.49*exp(-abs(d.y)*926.-abs(d.x)*8.);
}
vec3 orbit(vec2 p, float h, float t) {
    float a=(h-6.)*pi/12.;
    float alt=sin(a);
    float day=smoothstep(-.234,.46,alt);
    float dusk=exp(-alt*alt*14.);
    float sunX=.5-.28*cos(a);
    vec2 sun=vec2(sunX, .197-.158*alt);
    vec2 delta=p-sun;
    vec2 xy=(p-vec2(.37,1.539))/1.35;
    float r=dot(xy,xy);
    float limb=exp(-abs(r-1.)*49.);
    float hot=exp(-abs(p.x-sunX)*8.)*dusk;
    vec3 atm=mix(vec3(.065,.156,.426),vec3(.149,.581,1.026),sat(.79*day+.56*dusk));
    vec3 shine=mix(atm,vec3(1.49,.711,.35),hot);
    vec3 result;
    vec2 sampleUV=vec2(p.x,p.y/aspect);
    if (r>1.) {
        vec2 drift=vec2(.0029*sin(.063*t),.0019*sin(.037*t));
        vec2 margin=smoothstep(vec2(0.),vec2(.081),min(sampleUV,1.-sampleUV));
        vec2 lookup=sampleUV+drift*margin;
        float top=1.539-sqrt(1.8225-pow(abs(lookup.x-.37),2.));
        lookup.y=min(lookup.y,(top-.002)/aspect);
        vec3 sky=textureLod(weather,lookup,0.).rgb;
        float glint=sin(1.1*t+123.*field(floor(lookup*vec2(129.,66.))));
        sky+=max(sky-.297,vec3(0))*(.102*glint);
        result=sky*mix(.81,1.13,day)+shine*(.747*limb+.237*exp(-(r-1.)*12.));
        result+=frost*(day*.093);
    } else {
        float z=sqrt(max(0.,1.-r));
        vec2 flow=vec2(sin(.047*t)*.017+sin(.028*t+16.*p.y)*.007,
                       cos(.052*t+5.*p.x)*.004)*smoothstep(.023,.211,z);
        vec3 ground=textureLod(weather,sampleUV,0.).rgb;
        vec2 margin=smoothstep(vec2(0.),vec2(.106),min(sampleUV,1.-sampleUV));
        vec2 flowUV=sampleUV+flow*margin;
        float lower=1.539-sqrt(1.8225-pow(abs(flowUV.x-.37),2.));
        flowUV.y=max(flowUV.y,min(.999,(lower+.001)/aspect));
        vec2 bank=textureLod(weather,flowUV,0.).gb;
        float slope=dot(vec3(xy.x,-xy.y,z),normalize(vec3(-.97*cos(a),.29+.43*alt,-.31+.71*alt)));
        float lit=smoothstep(-.052,.389,slope)*smoothstep(-.44,.17,alt);
        float shade=.051+.95*lit+.188*dusk;
        vec3 base=mix(vec3(.021,.143,.336),vec3(.063,.276,.263),ground.r);
        vec3 ocean=base*(1.082-.46*bank.x);
        vec3 cloud=mix(vec3(.63,.727,.838),vec3(.929,.971,1.),bank.y);
        result=mix(ocean,cloud,bank.y)*shade;
        result=mix(result,atm,exp(-z*4.37)*.84);
        float cities=step(.79,field(p*512.))*smoothstep(.25,.961,ground.r);
        cities*=smoothstep(.36,.73,field(p*93.))*(1.-bank.y)*(1.-lit);
        result+=vec3(.871,.485,.149)*cities;
        result+=shine*(limb*.941+.166*exp(-z*4.812))+vec3(.512*exp(-abs(r-1.)*231.));
    }
    result+=vec3(1.31,.71,.377)*flare(delta,1.)*smoothstep(-.175,.018,alt);
    return result;
}


vec3 alpine(vec2 p,float h,float t) {
    const float horizon=776./2560.;
    bool lake=p.y>horizon;
    float depth=max(p.y-horizon,0.);
    float waves=field(vec2(31.*p.x+.28*t,438.*depth-1.35*t));
    float twirl=.62*waves+.38*field(vec2(233.*p.x,1210.*depth-2.*t));
    if (lake) {
        p.y=horizon-depth+(twirl-.5)*(.004+.15*depth);
        p.x+=(waves-.5)*(.001+.017*depth);
    }
    float a=(h-6.)*pi/12.;
    float alt=sin(a);
    float day=smoothstep(-.239,.414,alt);
    float dusk=exp(-alt*alt*12.);
    vec2 sun=vec2(.5-.269*cos(a),.199-.143*alt);
    vec2 moon=vec2(.5+.278*cos(a),.215+.149*alt);
    float y=sat(p.y/horizon);
    vec2 d=p-sun;
    float sheen=exp(-abs(d.x)*6.);
    vec3 top=mix(vec3(.006,.017,.045),vec3(.054,.317,.573),day);
    vec3 horizonColor=mix(vec3(.104,.189,.277),vec3(.895,.917,.987),day);
    vec3 haze=mix(horizonColor,vec3(1.21,.538,.273),dusk*(.67+.33*sheen));
    vec3 sky=mix(top,haze,pow(y,1.35));
    vec2 cloudCoord=p*vec2(6.137,19.4)+vec2(-.021*t,0);
    float cloud=smoothstep(.441,.791,clouds(cloudCoord+field(p*7.+.013*t)));
    sky=mix(sky,mix(vec3(.051,.064,.137),vec3(1,.992,.95),day)+gold*dusk*.274,cloud*.618);
    float ribbon=sin(p.x*7.+sin(p.x*24.+t*.059)*.861+.041*t)*.031;
    float seam=p.y-(.129+ribbon);
    float curtain=exp(-abs(seam)*(seam<0.?19.:93.))*(.35+.65*field(vec2(197.*p.x,.189*t)));
    sky+=mix(vec3(.076,.661,.511),vec3(.39,.182,.693),sat(.9*sin(5.*p.x+t*.036)))*curtain*(1.-day)*(1.-dusk);
    vec2 coords=p*891.;
    float stars=step(.995,hash(floor(coords)))*exp(-dot(fract(coords)-.5,fract(coords)-.5)*27.);
    sky+=vec3(stars*(1.-day)*(.79+.209*sin(t+111.*p.x)));
    float lunar=length(p-moon);
    sky+=vec3(.909,.938,1.)*((1.-smoothstep(.013,.0137,lunar))+.32*exp(-lunar*42.))*(1.-day);
    sky+=mix(gold,vec3(1.),day)*smoothstep(-.165,.084,alt)*
         (flare(d,1.4)+(1.-smoothstep(.0153,.016,length(d))));
    vec3 geo=textureLod(mountains,clamp(vec2(p.x,y),vec2(.0001),vec2(.9998)),0.).rgb;
    float dist=geo.r;
    float snowy=smoothstep(.586,.893,geo.g);
    vec3 cliff=mix(vec3(.048,.101,.16),vec3(.263,.413,.577),day)*geo.g;
    cliff=mix(cliff,vec3(.074,.209,.173)*(.36+.61*day)*(.55+.92*geo.g),smoothstep(.397,.625,dist));
    cliff=mix(cliff,mix(vec3(.17,.25,.446),vec3(.91,.974,1.),day),snowy);
    float mist=pow(max(0.,1.-dist),3.31)*(.633+.12*sin(6.*p.x+t*.078)+.324*y);
    vec3 ridge=mix(cliff,haze,mist);
    ridge+=mix(gold,vec3(1,.746,.49),day)*geo.b*(1.76-1.6*day);
    ridge+=vec3(.964,.519,.257)*sheen*dusk*max(0.,.586-dist);
    vec3 rgb=mix(sky,ridge,smoothstep(.02,.12,dist));
    if (lake) {
        rgb=mix(rgb*.852,vec3(.019,.129,.175),.16+.27*depth);
        rgb+=mix(frost,gold,sat(day+dusk))*(.2+day*.6)*pow(twirl,8.)*
             (1.+9.*exp(-37.*abs(p.x-(day>.246?sun.x:moon.x))));
        rgb+=vec3(.387,.713,.788)*pow(twirl,8.)*.747;
    }
    return rgb;
}
void main() {
    vec2 p=uv*vec2(1.,aspect);
    vec3 live=vec3(0.);
    if(broadcast>0.) {
        vec2 at=vec2(uv.x,1.-uv.y);
        vec2 halfPixel=.5/vec2(textureSize(outside,0));
        live=texture(outside,clamp(at,halfPixel,1.-halfPixel)).rgb;
        if(broadcast>=1.) { color=vec4(live,1.); return; }
    }
    float link=time.z;
    vec3 a=link>=1.?vec3(0.):orbit(p,time.x,time.y);
    vec3 b=link<=0.?vec3(0.):alpine(p,time.x,time.y);
    color=vec4(mix(mix(a,b,link),live,broadcast),1.);
}
)glsl";

constexpr auto domeVertex=R"glsl(
#version 450 core
layout(location=0) uniform mat4 inverseCamera;
out vec3 ray;
void main() {
    vec2 p=vec2(gl_VertexID>>1,gl_VertexID&1)*2.-1.;
    ray=(inverseCamera*vec4(p,1.,1.)).xyz;
    gl_Position=vec4(p,1.,1.);
}
)glsl";

constexpr auto domeFragment=R"glsl(
#version 450 core
layout(early_fragment_tests) in;
layout(binding=0) uniform sampler2D starfield;
layout(location=4) uniform float seconds;
in vec3 ray;
out vec4 color;
void main() {
    const float pi=3.14159265;
    vec3 dir=normalize(ray);
    vec2 uv=vec2(atan(dir.z,dir.x)*.5/pi,acos(clamp(dir.y,-1.,1.))/pi);
    uv.x+=seconds/86400.;
    vec2 dx=dFdx(uv),dy=dFdy(uv);
    dx.x-=round(dx.x); dy.x-=round(dy.x);
    vec3 sky=textureGrad(starfield,uv,dx,dy).rgb;
    vec3 bright=max(vec3(0.),sky-vec3(.234));
    float twinkle=.753+.247*sin(1.475*seconds+dot(dir,vec3(337.,978.,151.)));
    color=vec4(sky+bright*(twinkle*.89),1.);
}
)glsl";

void Load(pixie::Texture& target,std::string_view path) {
    std::string error;
    const auto img=pixie::LoadPngFile(ProjectAsset(path),error);
    if (!img || !target.Create(*img)) throw std::runtime_error(std::string(path)+" "+error);
    glTextureParameteri(target.Id(),GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTextureParameteri(target.Id(),GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(target.Id(),GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTextureParameteri(target.Id(),GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
}

void Render(const pixie::ShaderProgram& program,pixie::GlVertexArray& quad,const glm::mat4& matrix) {
    if (!quad.Id()) quad.Create();
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glBindVertexArray(quad.Id());
    glUseProgram(program.Id());
    glUniformMatrix4fv(0,1,GL_FALSE,glm::value_ptr(matrix));
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);
}

} // namespace

Sky::~Sky() {
    weather_.Destroy(); range_.Destroy(); dome_.Destroy();
    domeShader_.Destroy(); display_.Destroy(); quad_.Destroy();
}

void Sky::PrepareOutlook() {
    if (triedDisplay_) return;
    RestoreGraphics restore;
    triedDisplay_=true;
    Load(weather_,"models/crew/weather.png");
    Load(range_,"models/crew/alpine.png");
    display_.Create("L3 outlook",displayVertex,displayFragment);
}

void Sky::PaintOutlook(const pixie::View& view,const Ambience& clock,double gardenHour,GLuint frame) {
    PrepareOutlook();
    RestoreGraphics restore;
    if (!display_.IsValid()) return;
    GLint previousTexture{},previousSampler{};
    glActiveTexture(GL_TEXTURE1);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousTexture);
    glGetIntegerv(GL_SAMPLER_BINDING,&previousSampler);
    glBindSampler(1,0);
    glBindTexture(GL_TEXTURE_2D,range_.Id());
    glBindTextureUnit(0,weather_.Id());
    glBindSampler(0,0);
    const bool garden=gardenHour>=0.;
    GLint outside{},sampler{};
    glActiveTexture(GL_TEXTURE2);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&outside);
    glGetIntegerv(GL_SAMPLER_BINDING,&sampler);
    glBindSampler(2,0);
    glBindTexture(GL_TEXTURE_2D,frame?frame:range_.Id());
    glProgramUniform1f(display_.Id(),6,frame && !garden?static_cast<float>(clock.LiveBlend()):0.f);
    glProgramUniform1i(display_.Id(),5,garden?1:0);
    glProgramUniform3f(display_.Id(),4,static_cast<float>(garden?gardenHour:clock.Hour()),
                      static_cast<float>(clock.Motion()),garden?1.f:static_cast<float>(clock.Blend()));
    Render(display_,quad_,glm::mat4(view.ViewProjection()));
    glBindSampler(2,sampler);
    glBindTexture(GL_TEXTURE_2D,outside);
    glActiveTexture(GL_TEXTURE1);
    glBindSampler(1,previousSampler);
    glBindTexture(GL_TEXTURE_2D,previousTexture);
}

void Sky::PaintSpace(const pixie::View& view,double seconds) {
    RestoreGraphics restore;
    if (!triedDome_) {
        triedDome_=true;
        Load(dome_,"models/crew/panorama.png");
        glTextureParameteri(dome_.Id(),GL_TEXTURE_WRAP_S,GL_REPEAT);
        domeShader_.Create("Lumen celestial sphere",domeVertex,domeFragment);
    }
    if (!domeShader_.IsValid()) return;
    glBindTextureUnit(0,dome_.Id());
    glBindSampler(0,0);
    glProgramUniform1f(domeShader_.Id(),4,static_cast<float>(std::fmod(seconds,86400.)));
    auto rotation=view.ViewMatrix();
    rotation[3]=pxVec4(0.,0.,0.,1.);
    Render(domeShader_,quad_,glm::mat4(glm::inverse(view.ProjectionMatrix()*rotation)));
}

} // namespace titan::crew
