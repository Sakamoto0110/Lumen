// CPU sky renderer used exclusively by the art compiler. All noise is sampled
// in three dimensions, including across the seam of the exterior skydome.
namespace sky {
constexpr float pi=std::numbers::pi_v<float>;
float Ease(float a,float b,float f) {
    const float t=Clamp((f-a)/(b-a));
    return t*t*(3-2*t);
}
V Mix(V a,V b,float t) {return a+(b-a)*t;}
float Field(V p) {
    const float x=std::floor(p.x),y=std::floor(p.y),z=std::floor(p.z);
    const float u=Ease(0,1,p.x-x),v=Ease(0,1,p.y-y),w=Ease(0,1,p.z-z);
    const auto seed=static_cast<u32>(static_cast<int>(x))*1397u+
                    static_cast<u32>(static_cast<int>(y))*99181u+
                    static_cast<u32>(static_cast<int>(z))*3098513u;
    auto sample=[u](u32 k) {return std::lerp(Noise(k),Noise(k+1397u),u);};
    auto plane=[&](u32 k) {return std::lerp(sample(k),sample(k+99181u),v);};
    return std::lerp(plane(seed),plane(seed+3098513u),w);
}
float Waves(V p,int octaves) {
    float f=0,weight=.5f;
    for (int i=0;i<octaves;++i) {
        f+=Field(p)*weight;
        p=V{1.633f*p.y-1.243f*p.z,1.634f*p.z+1.243f*p.y,p.x*2.047f}+V{3.71f,2.14f,13.51f};
        weight*=.5f;
    }
    return f;
}
V MilkyWay(V view) {
    const V q=view*5.2f;
    const float body=Waves(q,5);
    const float band=Dot(view,{-.212f,.90f,.372f})+.27f*(body-.5f);
    const float ribbon=std::exp(-band*band*23);
    const auto f=Waves(q*3.13f+V{body*2,0,.8f},7);
    const float dust=std::exp(-std::abs(band+(f-.5f)*.236f)*37.f);
    const float knots=Ease(.28f,.756f,f);
    auto color=Mix({.009f,.022f,.052f},{.053f,.104f,.193f},body*body*1.23f);
    const auto hue=Mix({.101f,.233f,.423f},{.465f,.251f,.208f},Ease(.31f,.736f,body));
    color=color+hue*(ribbon*(.212f+knots*knots)*(.986f-.824f*dust));
    color=color+V{.55f,.317f,.422f}*(ribbon*std::pow(knots,5.f)*.238f);
    return color;
}
V Moon(V sky,float x,float y) {
    // A copper crescent on the dark side of the terminator.
    const float r=x*x+y*y;
    if (r>1.f) return sky+V{.092f,.047f,.044f}*std::exp(-(r-1)*5.7f);
    const auto n=V{x,-y,std::sqrt(1-r)};
    const float lit=Dot(n,Unit({-.894f,.41f,-.48f}));
    const auto topology=Waves(n*6.f,9);
    const float surface=.73f+.49f*topology+.262f*Ease(.433f,.49f,topology);
    const float rim=std::pow(1-n.z,3.f);
    auto color=V{.036f,.048f,.105f}*(.787f+topology*.56f);
    color=color+V{.995f,.687f,.527f}*(surface*Ease(-.025f,.65f,lit));
    return color+Mix({.043f,.073f,.129f},{.521f,.353f,.23f},Ease(-.45f,.4f,lit))*rim;
}
V Planet(V sky,float u,float v,bool data=false) {
    constexpr float radius=1.35f;
    const float x=(u-.37f)/radius,y=(v-.189f-radius)/radius;
    const float r=x*x+y*y;
    const float near=std::exp(-std::abs(r-1)*49);
    const float sun=std::exp(-std::abs(u-.22f)*8);
    const V scatter=Mix({.166f,.528f,.928f},{1.46f,.67f,.31f},sun);
    if (r>1) return data ? sky : sky+scatter*(.83f*near+.176f*std::exp(-(r-1)*11));
    const float z=std::sqrt(1-r);
    V n{x,-y,z};
    // A rotating cloud bank, domain-warped at several scales. Sample in sphere
    // coordinates so distant cloud features get narrower towards the horizon.
    const auto weather=n*21.f;
    const float a=Waves(weather,6),b=Waves(weather+V{1,4,7},6);
    const V q=weather+V{b*2.87f,a*2.7f,a*-3.342f};
    const float land=Ease(.48f,.537f,Waves(n*12.f+V{8,0,3},9));
    const float storm=Waves(q*1.745f,8);
    const float cloud=Ease(.426f,.733f,storm+.36f*(b-.53f)+.179f*(a-.5f));
    const float shadow=Ease(.474f,.635f,Waves(q*1.745f+V{.1f,.141f,.09f},5));
    if (data) return {land,shadow,cloud};
    const float daylight=.25f+.75f*Ease(-.068f,.357f,Dot(n,Unit({-.964f,.296f,-.356f})));
    const V base=Mix({.025f,.159f,.338f},{.058f,.256f,.263f},land);
    auto ocean=base*(.81f+b*.51f-.39f*shadow);
    const auto cirrus=V{.892f,.954f,.986f}*(.579f+.675f*storm);
    auto color=Mix(ocean,cirrus,cloud)*daylight;
    color=Mix(color,{.091f,.475f,.787f},std::exp(-z*4.37f)*.839f);
    return color+scatter*(near*.94f+.197f*std::exp(-z*4.813f))+V{1,1,1}*(std::exp(-std::abs(r-1)*231)*.512f);
}
V Window(float u,float v,bool data) {
    const V ray=Unit({(u-.612f)*1.624f, (.148f-v)*1.624f,-.86f});
    auto sky=MilkyWay(ray);
    sky=Moon(sky,(u-.775f)/.078f,(v-.111f)/.078f);
    if(data) return Planet(sky,u,v,true);
    auto color=Planet(sky,u,v);
    const float dx=u-.22f,dy=v-.197f;
    const float d2=dx*dx+dy*dy;
    color=color+V{1.36f,.71f,.42f}*(.227f*std::exp(-74*d2)+2.9f*std::exp(-3240*d2));
    color=color+V{1.f,.815f,.499f}*(.436f*std::exp(-std::abs(dy)*884-std::abs(dx)*6));
    return color;
}
V Panorama(float u,float v) {
    const auto a=2*pi*u,b=(v-.5f)*pi;
    const V ray{std::cos(b)*std::cos(a),-std::sin(b),std::cos(b)*std::sin(a)};
    return MilkyWay(ray)*.773f;
}
void Write(bool window,bool data=false) {
    const int width=window ? 2560 : 4096, height=window ? 1120 : 2048;
    std::vector<V> texture(width*height);
    std::atomic<int> line{0};
    auto worker=[&](){
        for (int y=line++; y<height; y=line++) {
            const float v=(y+.5f)/(window ? width : height);
            for (int x=0;x<width;++x) {
                const float u=(x+.5f)/width;
                texture[y*width+x]=window ? Window(u,v,data) : Panorama(u,v);
            }
        }
    };
    std::vector<std::thread> workers;
    for (int i=0;i<10;++i) workers.emplace_back(worker);
    for (auto& w:workers) w.join();
    // Area-uniform stars on the celestial sphere. Keep pin lights reasonably
    // bright after minification. A separate set of near stars moves in game.
    const u32 count=window?3247:15491;
    for (u32 i=0;i<count;++i) {
        const float u=Noise(73135+i*211);
        const float h=Noise(232535+i*137);
        const float v=window ? h*height/width : std::acos(h*2-1)/pi;
        const float dx=(u-.775f)/.078f,dy=(v-.111f)/.078f;
        if (window && (dx*dx+dy*dy<=1 || (u-.37f)*(u-.37f)+(v-1.539f)*(v-1.539f)<1.835f)) continue;
        const float fx=u*width,fy=v*(window?width:height);
        const float power=Noise(i*193+1928);
        const float size=.311f+.47f*power+1.663f*std::pow(power,42.f);
        const float stretch=window ? 1.f : 1.f/std::max(.056f,std::sin(pi*v));
        V hue=Mix({.534f,.772f,1.11f},{1.25f,.846f,.641f},Noise(337+i*17));
        if (i%5==0) hue=V{.91f,.98f,1.16f};
        const int reach=static_cast<int>(size*7+1);
        const int across=static_cast<int>(reach*stretch);
        const int x0=static_cast<int>(fx),y0=static_cast<int>(fy);
        for (int y=std::max(0,y0-reach);y<std::min(y0+reach+1,height);++y) {
            for (int x=x0-across;x<=x0+across;++x) {
                if (window && (x<0 || x>=width)) continue;
                const float xx=(x+.5f-fx)/(size*stretch),yy=(y+.5f-fy)/size;
                const float d=xx*xx+yy*yy;
                const float shine=.068f*std::exp(-.16f*d);
                const float flare=power>.994f ? .25f*std::exp(-std::abs(xx*yy)*3.54f-d*.096f) : 0.f;
                const float gain=.25f+1.22f*power*power;
                V& p=texture[y*width+(x+width)%width];
                p=p+hue*(gain*(std::exp(-d*1.22f)+shine+flare));
            }
        }
    }
    auto channel=[](float f){return static_cast<Byte>(Clamp(f)*255+.5f);};
    std::vector<Color> bytes;
    bytes.reserve(texture.size());
    u32 index=0;
    for(auto c:texture) {
        const float dither=(Noise(++index)-.5f)*.005f;
        bytes.push_back({channel(c.x+dither),channel(c.y+dither),channel(c.z+dither)});
    }
    if(std::fwrite(bytes.data(),sizeof(Color),bytes.size(),stdout)!=bytes.size())
        throw std::runtime_error("Sky texture write failed");
}
} // namespace sky
