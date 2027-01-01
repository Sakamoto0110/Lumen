#pragma once

namespace titan::crew::shaders {

inline constexpr auto waterVertex=R"glsl(
#version 450 core

layout(location=0) uniform mat4 vp;
layout(location=8) uniform vec4 viewer;  // time in w
layout(location=9) uniform vec4 grid;    // corner xz, spacing, floor
layout(location=10) uniform vec4 optics; // underwater weight, light level, daylight, pass
layout(binding=2) uniform sampler2D field;
out vec3 world;
out vec3 column;

const ivec2 corners[6]=ivec2[6](ivec2(0,0),ivec2(0,1),ivec2(1,0),
                                ivec2(1,0),ivec2(0,1),ivec2(1,1));
void main() {
    if (optics.w>0.) {
        world=vec3(0.);
        column=vec3(0.);
        gl_Position=vec4(2.*vec2(gl_VertexID>>1,gl_VertexID&1)-1.,0.,1.);
        return;
    }
    ivec2 size=textureSize(field,0);
    int i=gl_VertexID/6;
    ivec2 center=ivec2(i%size.x,i/size.x);
    vec2 st=(vec2(center)+1.)/vec2(size);
    vec4 wet=textureGather(field,st,0);
    if (max(max(wet.x,wet.y),max(wet.z,wet.w))<=.0005) {
        gl_Position=vec4(0.,0.,2.,1.);
        world=column=vec3(0.);
        return;
    }
    ivec2 k=center+corners[gl_VertexID%6];
    // Triangulate between cell centres. A dry neighbour has a vertex below
    // the deck, so the hardware clips a continuous shore instead of revealing
    // the square footprint of every cell as soon as it becomes wet.
    vec4 surface=texelFetch(field,k,0);
    vec2 p=grid.xy+(vec2(k)+.5)*grid.z;
    float time=viewer.w;
    float wind=.0047*sin(dot(p,vec2(3.,5.3))-time*3.1)
             +.0036*sin(dot(p,vec2(-7.7,4.))-time*3.6);
    float height=surface.r+wind*smoothstep(.01,.19,surface.r)-.016*(1.-smoothstep(.0,.06,surface.r));
    float agitation=surface.a*smoothstep(.021,.27,surface.r)*min(1.,length(surface.gb)*.5);
    height+=agitation*(.052*sin(p.y*12.1-time*9.3+p.x*6.8)+.026*cos(p.x*14.+time*8.6));
    height=mix(surface.r,height,smoothstep(.15,.44,distance(p,viewer.xz)));
    world=vec3(p.x,grid.w+height,p.y);
    column=surface.gba;
    gl_Position=vp*vec4(world,1.);
}
)glsl";

inline constexpr auto waterFragment=R"glsl(
#version 450 core

layout(location=0) uniform mat4 vp;
layout(location=4) uniform mat4 inverseVP;
layout(location=8) uniform vec4 viewer;
layout(location=9) uniform vec4 grid;
layout(location=10) uniform vec4 optics;
layout(binding=0) uniform sampler2D base;
layout(binding=1) uniform sampler2D distanceBuffer;
layout(location=11) uniform float film;
layout(binding=2) uniform sampler2D field;
in vec3 world;
in vec3 column;
out vec4 pixel;

float sat(float x) { return clamp(x,0.,1.); }
float hash(vec2 q) {
    vec3 p=fract(vec3(q.xyx)*vec3(.1031,.0973,.1099));
    p+=dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
float noise(vec2 p) {
    vec2 b=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(b),hash(b+vec2(1.,0.)),f.x),
               mix(hash(b+vec2(0.,1.)),hash(b+1.),f.x),f.y);
}
vec3 positionOf(vec2 st,float z) {
    vec4 p=inverseVP*vec4(2.*vec3(st,z)-1.,1.);
    return p.xyz/p.w;
}
float depth(vec2 st) { return textureLod(distanceBuffer,st,0.).r; }

float beams(vec3 p,float time) {
    vec2 q=p.xz+vec2(.34,.2)*p.y;
    q*=2.61;
    q+=.27*sin(q.yx*2.32+time*.94)+.31*cos(q*.95-time*.54);
    float a=sin(q.x*3.36+time*.91)+sin(q.y*3.66-time*.63)+
            .7*sin(4.36*dot(q,vec2(.76,.651))+time);
    return pow(1.-sat(abs(a)*.47),4.)+.22;
}

vec3 transmit(vec3 source,vec3 terrain,float path,float day,float t) {
    vec3 tint=mix(vec3(.036,.159,.176),vec3(.091,.318,.361),day);
    vec3 tau=exp(-max(0.,path)*vec3(.284,.127,.092));
    vec3 dazzle=vec3(.047,.098,.112)*beams(terrain,t)*exp(-.35*path)*sat(path*2.65);
    return (source+dazzle*day)*tau+tint*(1.-tau);
}

// A ray leaving a steep wave can cross water again before it reaches the
// deck. Accumulate only the submerged parts of this short secondary path.
// This also preserves the silhouette of a leg crossing the broken surface.
float wetPath(vec3 a,vec3 b) {
    vec2 inv=1./(grid.z*vec2(textureSize(field,0)));
    float sum=0.;
    for (int i=0;i<6;++i) {
        vec3 p=mix(a,b,(float(i)+.5)/6.);
        float surface=textureLod(field,(p.xz-grid.xy)*inv,0.).r;
        sum+=smoothstep(-.054,.054,grid.w+surface-p.y)*step(.001,surface);
    }
    return distance(a,b)*(sum/6.);
}

// Screen-space reflection in view depth, with a short binary correction.
// Reject geometry under the wave and fade ray exits into the deck lighting.
vec4 reflectScene(vec3 p,vec3 ray,float jitter,float side) {
    vec4 hit=vec4(0.);
    float previous=.055;
    float d=.128+jitter*.042;
    for (int i=0;i<18;++i) {
        vec3 q=p+ray*d;
        vec4 clip=vp*vec4(q,1.);
        if(clip.w<=.05) break;
        vec2 uv=clip.xy/clip.w*.5+.5;
        vec2 margin=min(uv,1.-uv);
        if(min(margin.x,margin.y)<.003) break;
        float surface=depth(uv);
        if (clip.z/clip.w>=2.*surface-1.) {
            vec3 point=positionOf(uv,surface);
            if ((point.y-p.y)*side>-.035 && distance(point,q)<.51+.32*d) {
                float a=previous,b=d;
                for (int j=0;j<3;++j) {
                    float mid=.5*(a+b);
                    vec4 s=vp*vec4(p+ray*mid,1.);
                    vec2 v=s.xy/s.w*.5+.5;
                    if (s.z/s.w>=2.*depth(v)-1.) { b=mid; uv=v; }
                    else a=mid;
                }
                float edge=smoothstep(.003,.085,min(margin.x,margin.y));
                hit=vec4(textureLod(base,uv,0.).rgb,edge);
                break;
            }
        }
        previous=d;
        d=d*1.202+.102;
    }
    return hit;
}

vec2 ripples(vec2 p,float t,float power) {
    vec2 g=vec2(0.);
    vec2 k=vec2(1.36,.72);
    mat2 R=mat2(.3817,.9243,-.9243,.3817);
    float frequency=5.3;
    float weight=.038*power;
    for(int i=0;i<7;++i) {
        float phase=dot(k,p)*frequency+t*sqrt(9.81*frequency)+sin(p.y*1.6+t*.24);
        g+=k*(cos(phase)*weight);
        p+=.004*k*sin(phase);
        k=R*k;
        weight*=.795;
        frequency*=1.523;
    }
    return g;
}

vec3 ambientReflection(vec3 p,vec3 ray,float day) {
    // The fall-back is a reflection probe approximation for off-camera
    // ceiling strips. Its coordinates are in metres, not viewport pixels.
    float high=(p.x<15.04)?-4.65:-12.22;
    float d=(high-p.y)/max(.05,abs(ray.y));
    vec2 pos=p.xz+ray.xz*d;
    float sheet=smoothstep(.05,.8,ray.y);
    float width=abs(fract((pos.x+.26)/2.41)-.5);
    float strip=(1.-smoothstep(.041,.094,width))*smoothstep(.12,.4,ray.y);
    strip*=.23+.77*(1.-smoothstep(1.13,2.44,abs(pos.y)));
    vec3 lit=mix(vec3(.183,.263,.322),vec3(.475,.546,.589),sheet);
    vec3 rim=p.x<15.04?vec3(.72,.52,.367):vec3(.78,.933,1.);
    return (lit+strip*rim)*(.321+.679*day);
}

// A drained lens is wet but does not tint several metres of air. Measure
// the line through the retreating crest for the residual image only.
vec3 filmView(vec2 st,vec3 target,float day,float time) {
    vec2 warp=vec2(sin(31.*st.y+time*2.03),cos(st.x*21.+time*1.24));
    vec3 body=textureLod(base,st+.0016*warp,0.).rgb;
    float path=.048+wetPath(viewer.xyz,target);
    return transmit(body,target,path,day,time);
}

vec3 submergedView(vec2 st,vec3 target,float day,float time) {
    vec3 ray=target-viewer.xyz;
    float path=max(.0001,length(ray));
    ray/=path;
    vec2 distortion=.0016*vec2(sin(31.*st.y+time*2.03),cos(st.x*21.+time*1.24));
    vec3 body=textureLod(base,st+distortion*sat(path*.721),0.).rgb;
    vec3 color=transmit(body,target,path,day,time);
    float glow=pow(sat(.5+ray.y*.72),3.);
    float shaft=pow(noise((ray.xz+.3*viewer.xz)*11.+.11*time),3.);
    color+=vec3(.061,.167,.172)*glow*(.546+shaft)*sat(path*.4)*day;
    return color*(1.-.168*dot(st-.5,st-.5));
}

void main() {
    vec2 resolution=vec2(textureSize(base,0)), st=gl_FragCoord.xy/resolution;
    vec3 eye=viewer.xyz;
    float time=viewer.w;
    float day=optics.y*(eye.x<15.04?mix(.38,1.,optics.z):1.);
    vec3 original=textureLod(base,st,0.).rgb;
    float sceneDepth=depth(st);
    vec3 target=positionOf(st,sceneDepth);
    if (optics.w>0.) {
        // The GPU clips the water mesh at the near plane. A half-submerged
        // camera can therefore see air and water within the same frame.
        // Classify each near-plane ray before shading the part past the clip.
        vec3 start=positionOf(st,0.);
        vec2 coord=(start.xz-grid.xy)/(grid.z*vec2(textureSize(field,0)));
        float height=textureLod(field,coord,0.).r;
        float wet=smoothstep(-.012,.014,height+grid.w-start.y)*step(.0001,height);
        if (wet<=.0 && film<=.008) discard;
        vec3 body=original;
        if (wet<1. && film>.008) body=mix(original,filmView(st,target,day,time),film*.53);
        if (wet>0.) body=mix(body,submergedView(st,target,day,time),wet);
        pixel=vec4(body,1.);
        return;
    }

    vec3 delta=world-eye;
    float distanceToSurface=length(delta);
    vec3 incoming=normalize(delta);
    float path=max(0.,distance(target,eye)-distanceToSurface);
    vec2 wetUV=(world.xz-grid.xy)/(grid.z*vec2(textureSize(field,0)));
    vec3 velocity=textureLod(field,wetUV,0.).gba;
    vec2 v=clamp(velocity.xy,vec2(-3.),vec2(3.));
    float rapid=sat(length(v)*.65+column.z);
    vec2 p=world.xz;
    float phase=fract(.58*time),phaseB=fract(.58*time+.5);
    float blend=abs(phase*2.-1.);
    vec2 a=p-v*phase*.591,b=p-v*phaseB*.591;
    vec2 detail=mix(ripples(a,time,1.),ripples(b,time,1.),blend);
    detail*=mix(.59,1.52,rapid)*mix(1.,.32,smoothstep(5.,22.,distanceToSurface));
    vec2 dx=vec2(1./float(textureSize(field,0).x),0.);
    vec2 dz=vec2(0.,1./float(textureSize(field,0).y));
    float h=world.y-grid.w;
    vec4 heights=vec4(textureLod(field,wetUV-dx,0.).r,textureLod(field,wetUV+dx,0.).r,
                      textureLod(field,wetUV-dz,0.).r,textureLod(field,wetUV+dz,0.).r);
    heights=mix(vec4(h),heights,smoothstep(vec4(.012),vec4(.192),heights));
    vec2 slope=(heights.xz-heights.yw)*(.5/grid.z);
    vec3 N=normalize(vec3(slope.x+detail.x,1.,slope.y+detail.y));
    bool below=!gl_FrontFacing;
    if (below) N=-N;
    float cosine=sat(dot(-incoming,N));
    float fresnel=.031+.937*pow(1.-cosine,4.21);
    vec3 reflection=reflect(incoming,N);
    float shift=sat(path*.92)*sat(5./(distanceToSurface+.3));
    vec2 bend=(vp*vec4(N.x,0.,N.z,0.)).xy;
    vec2 refractUV=st+clamp(bend*.019,vec2(-.012,-.018),vec2(.012,.018))*shift;
    // Keep foreground silhouettes intact across refraction discontinuities.
    float dzRefract=depth(refractUV);
    float discontinuity=length(target-positionOf(refractUV,dzRefract));
    float valid=step(gl_FragCoord.z-.000002,dzRefract)*
                (1.-smoothstep(.053,.238,discontinuity/max(1.,distanceToSurface*.5)));
    refractUV=mix(st,refractUV,valid);
    vec3 terrain=positionOf(refractUV,depth(refractUV));
    vec3 transparent=textureLod(base,refractUV,0.).rgb;
    float breaking=smoothstep(.24,1.04,length(slope))*smoothstep(.17,.8,rapid+velocity.z);
    float crossing=1.-smoothstep(.24,1.68,distanceToSurface);
    float waterPath=below?distanceToSurface:path;
    if (below || breaking>.02) {
        float measured=wetPath(world,terrain);
        waterPath=below?distanceToSurface+measured:mix(path,measured,breaking);
    }
    vec3 volume=transmit(transparent,terrain,waterPath,day,time);
    vec3 reflected=ambientReflection(world,reflection,day);
    if(!below && reflection.y>.012) {
        vec4 probe=reflectScene(world+.015*N,reflection,hash(floor(world.xz*32.)),1.);
        reflected=mix(reflected,probe.rgb,probe.a);
    }
    if (below) {
        // Total internal reflection. Trace back into the submerged cabin.
        // A mottled deck and coloured scattering cover off-screen rays.
        float d=min(18.,h/max(.031,-reflection.y));
        vec3 floorHit=world+d*reflection;
        float patches=noise(floorHit.xz*1.61+time*.12);
        vec3 deck=mix(vec3(.145,.278,.29),vec3(.235,.364,.37),patches);
        vec3 fallback=transmit(deck,floorHit,d,day,time);
        vec4 probe=reflectScene(world+.019*N,reflection,hash(floor(world.xz*31.)),-1.);
        reflected=mix(fallback,transmit(probe.rgb,floorHit,min(d,4.6),day,time),.69*probe.a);
        reflected=(reflected+vec3(.041,.084,.089)*beams(world,time))*(.31+day*.69);
        fresnel=mix(.045,.967,1.-smoothstep(.573,.731,cosine));
    }
    float spark=pow(sat(dot(reflection,normalize(vec3(.414,.673,-.547)))),116.);
    spark+=.53*pow(sat(dot(reflection,normalize(vec3(-.332,.852,.66)))),248.);
    float rough=abs(slope.x)+abs(slope.y);
    float turbulence=mix(noise(a*17.),noise(b*17.),blend);
    float lace=noise(p*6.6+v*.171+time*.14);
    float froth=smoothstep(.65,1.26,velocity.z*.86+min(.48,rough*.42)+turbulence*.49);
    float rim=(1.-smoothstep(.017,.156,path))*smoothstep(.0,.036,path);
    float foam=sat(.66*froth*rapid*smoothstep(.31,.93,lace+.36*turbulence)+.19*rim*(.34+turbulence));
    if (below) foam*=.42;
    float mirror=below?fresnel:.05+.672*fresnel*(1.-.39*rapid)*smoothstep(.0,.43,path);
    // Short, aerated waves scatter the coherent return. Keep the view out
    // of the water readable as the near plane crosses a breaking crest.
    float scattered=max(.78*breaking,.93*crossing*rapid);
    mirror*=1.-scattered;
    foam*=1.-.61*crossing;
    vec3 color=mix(volume,reflected,sat(mirror));
    color+=day*(spark*vec3(.62,.74,.76)+vec3(.021,.044,.049)*rapid*(1.-.86*crossing));
    color=mix(color,vec3(.728,.858,.883)*(.45+day*.55),foam);
    if (below) {
        // A glancing ray through the aerated lip can return to the same
        // volume almost immediately. End that thin air gap continuously at
        // the submerged view, rather than outlining the grid silhouette.
        float gap=max(0.,distance(terrain,eye)-waterPath);
        float turbulent=smoothstep(.18,.92,velocity.z+.35*length(v));
        float lift=smoothstep(.04,1.22,gap);
        float edge=mix(1.,lift,turbulent)*smoothstep(.001,.15,path);
        if (edge<1.) color=mix(submergedView(st,target,day,time),color,edge);
    } else {
        color=mix(original,color,smoothstep(.001,.081,path));
        if (film>.008) color=mix(color,filmView(st,target,day,time),film*.84);
    }
    pixel=vec4(color,1.);
}
)glsl";

inline constexpr auto sprayVertex=R"glsl(
#version 450 core
layout(location=0) uniform mat4 vp;
layout(location=4) uniform vec4 camera; // pixel dimensions, focal scale, brightness
layout(location=5) uniform vec2 medium;
layout(location=0) in vec4 bead;
layout(location=1) in vec4 motion;
out vec2 uv;
out float opacity;
void main() {
    uv=vec2((gl_VertexID&1)*2-1,(gl_VertexID>>1)*2-1);
    vec4 p=vp*vec4(bead.xyz,1.);
    vec4 d=vp*vec4(motion.xyz,0.);
    vec2 v=(d.xy-p.xy*d.w/max(.05,p.w))*camera.xy;
    float speed=max(length(v),1.);
    vec2 dir=speed>1.01?v/speed:vec2(0.,1.);
    float radius=bead.w*camera.z;
    float streak=mix(.0054,.00067,medium.x);
    vec2 extent=dir*uv.x*(radius+speed*streak)+vec2(-dir.y,dir.x)*uv.y*radius;
    gl_Position=p+vec4(extent/camera.xy,0.,0.);
    opacity=smoothstep(.0,.19,motion.w)*smoothstep(.06,.64,p.w)*smoothstep(.0,1.45,radius/max(.05,p.w));
    opacity*=medium.y*exp(-medium.x*max(0.,p.w)*.212);
}
)glsl";

inline constexpr auto sprayFragment=R"glsl(
#version 450 core
layout(location=4) uniform vec4 camera;
layout(location=5) uniform vec2 medium;
in vec2 uv;
in float opacity;
out vec4 pixel;
void main() {
    float d=dot(uv,uv);
    if (medium.x>.5) {
        float ring=smoothstep(.22,.66,d)*(1.-smoothstep(.66,.99,d));
        float highlight=1.-smoothstep(.018,.167,dot(uv-vec2(.31,.46),uv-vec2(.31,.46)));
        vec3 air=mix(vec3(.33,.62,.68),vec3(.87,1.,1.),.54*ring+.68*highlight);
        pixel=vec4(air*(.42+.58*camera.w),opacity*(.35*ring+.65*highlight));
        return;
    }
    float gleam=1.-smoothstep(.02,.89,d);
    float spark=1.-smoothstep(.012,.29,dot(uv-vec2(.19,.19),uv-vec2(.19,.19)));
    vec3 bead=mix(vec3(.49,.72,.78),vec3(.96,.99,1.),.43*gleam+.51*spark);
    pixel=vec4(bead*(.34+.66*camera.w),opacity*(.391*gleam+.521*spark));
}
)glsl";

} // namespace titan::crew::shaders
