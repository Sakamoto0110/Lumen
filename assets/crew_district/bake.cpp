// Offline lightmap baker for the L3 cutaway. All rays are in original ship metres.
// Input and output are pipes from build.py. No GPU or third-party runtime required.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {

using u32 = std::uint32_t;
using Byte = unsigned char;
struct V {
    float x,y,z;
    float operator[](int i) const { return i==0?x:i==1?y:z; }
    V operator+(V b) const {return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b) const {return {x-b.x,y-b.y,z-b.z};}
    V operator*(V b) const {return {x*b.x,y*b.y,z*b.z};}
    V operator*(float t) const {return {x*t,y*t,z*t};}
};
V Min(V a,V b) { return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)}; }
V Max(V a,V b) { return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)}; }
float Dot(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
V Cross(V a,V b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
V Unit(V a) { return a*(1/std::sqrt(Dot(a,a))); }
float Clamp(float s){return std::clamp(s,0.f,1.f);}
float Noise(u32 v) {
    v^=v>>16; v*=0x7feb352du; v^=v>>15; v*=0x846ca68bu; v^=v>>16;
    return float(v&65535u)/65535.f;
}
struct Header {u32 version,width,height,triangles,charts,rays,gutter;};
struct Chart {u32 x,y,w,h,finish; V corner,u,v,n;};
struct RawTriangle {V a,b,c,emission;};
struct Triangle {V a,u,v,emission,mid,lo,hi;};
struct Node {
    V lo{1e8f,1e8f,1e8f},hi{-1e8f,-1e8f,-1e8f};
    int start=0,count=0,left=0,right=0,axis=0;
};
struct Ray {V o,d,inv;};
struct Hit {float t; const Triangle* tri;};
struct BVH {
    std::vector<Triangle> tris;
    std::vector<Node> nodes;
    // The bridge has long plates crossing thousands of small independent
    // fittings. A median split by the widest extent gives overlapping trees.
    // Estimate the traversal cost on all three centroid axes instead.
    struct Bucket {
        V lo{1e8f,1e8f,1e8f}, hi{-1e8f,-1e8f,-1e8f};
        int count=0;
        void Extend(V a,V b,int n) {
            lo=Min(lo,a);
            hi=Max(hi,b);
            count+=n;
        }
        float Cost() const {
            const auto d=hi-lo;
            return count*(d.x*d.y+d.y*d.z+d.x*d.z);
        }
    };
    static constexpr int bins=12;
    int Build(int first,int n,int depth=0) {
        const int index=static_cast<int>(nodes.size());
        nodes.emplace_back();
        Node t;
        V low=t.lo, high=t.hi;
        const auto it=tris.begin()+first;
        for (auto p=it;p!=it+n;++p) {
            t.lo=Min(t.lo,p->lo);
            t.hi=Max(t.hi,p->hi);
            low=Min(low,p->mid);
            high=Max(high,p->mid);
        }
        if (n<=4) {
            t.start=first;
            t.count=n;
            nodes[index]=t;
            return index;
        }
        const auto d=high-low;
        int axis=d.x>d.y?(d.x>d.z?0:2):(d.y>d.z?1:2);
        float split=0, best=1e30f;
        int left=0;
        if (depth<40) {
            for(int a=0;a<3;++a) {
                if (d[a]<.00001f) continue;
                std::array<Bucket,bins> b;
                const float scale=bins/d[a];
                for(auto p=it;p!=it+n;++p) {
                    const int k=std::clamp(int((p->mid[a]-low[a])*scale),0,bins-1);
                    b[k].Extend(p->lo,p->hi,1);
                }
                std::array<float,bins> right{};
                Bucket r,l;
                for(int k=bins-1;k>0;--k){
                    r.Extend(b[k].lo,b[k].hi,b[k].count);
                    right[k]=r.Cost();
                }
                for(int k=0;k<bins-1;++k) {
                    l.Extend(b[k].lo,b[k].hi,b[k].count);
                    if(!l.count || l.count==n)continue;
                    const float cost=l.Cost()+right[k+1];
                    if(cost<best) {
                        axis=a;
                        split=low[a]+(k+1)/scale;
                        best=cost;
                    }
                }
            }
            left=int(std::partition(it,it+n,[axis,split](const Triangle& tr){
                return tr.mid[axis]<split;
            })-it);
        }
        if(left==0 || left==n) {
            left=n/2;
            std::nth_element(it,it+left,it+n,[axis](const Triangle& a,const Triangle& b){
                return a.mid[axis]<b.mid[axis];
            });
        }
        t.axis=axis;
        t.left=Build(first,left,depth+1);
        t.right=Build(first+left,n-left,depth+1);
        nodes[index]=t;
        return index;
    }
    void Intersect(const Ray& r,int node,Hit& hit) const {
        const Node& n=nodes[node];
        const auto a=(n.lo-r.o)*r.inv, b=(n.hi-r.o)*r.inv;
        const auto lo=Min(a,b),hi=Max(a,b);
        if(std::max(std::max(lo.x,lo.y),std::max(lo.z,.0001f))>
           std::min(std::min(hi.x,hi.y),std::min(hi.z,hit.t)))return;
        if (n.count) {
            for(int i=n.start;i<n.start+n.count;++i){
                const auto& tri=tris[i];
                const V h=Cross(r.d,tri.v);
                const float den=Dot(tri.u,h);
                if(std::abs(den)<1e-8f)continue;
                const float inv=1.f/den;
                const auto s=r.o-tri.a;
                const float u=Dot(s,h)*inv;
                if(u<0 || u>1)continue;
                const auto q=Cross(s,tri.u);
                const float v=Dot(r.d,q)*inv;
                if(v<0 || v+u>1)continue;
                const float d=Dot(tri.v,q)*inv;
                // Coplanar diffuser faces in the original ceiling plates may
                // hit at exactly the same depth as their metal housings.
                if(d<=.0003f || d>hit.t)continue;
                if(d<hit.t || (hit.tri && Dot(tri.emission,tri.emission)>
                                         Dot(hit.tri->emission,hit.tri->emission)))
                    hit={d,&tri};
            }
        } else {
            bool reverse=r.d[n.axis]<0;
            Intersect(r,reverse?n.right:n.left,hit);
            Intersect(r,reverse?n.left:n.right,hit);
        }
    }
    Hit Trace(V point,V dir,float limit)const {
        auto inv=[](float d){return std::abs(d)<1e-9f?1e9f:1.f/d;};
        Hit hit{limit,nullptr};
        Intersect({point,dir,{inv(dir.x),inv(dir.y),inv(dir.z)}},0,hit);
        return hit;
    }
};

struct Color {Byte r,g,b;};
Color Encode(V c) {
    auto sample=[](float x){return static_cast<Byte>(std::round(std::pow(Clamp(x),1.f/2.2f)*255));};
    return {sample(c.x),sample(c.y),sample(c.z)};
}

V Finish(u32 which, V p, V n, u32 seed) {
    const float a=std::abs(n.y)>.9f?p.x:std::abs(n.z)>.9f?p.x:p.z;
    const float b=std::abs(n.y)>.9f?p.z:p.y;
    const float grain=Noise(seed)-.5f;
    const V one{1,1,1};
    if(which==1) { // Walnut or oak, soft pores parallel to the long axis.
        const float w=b+.0061f*std::sin(a*2.17f+b*3)+.011f*std::sin(a*3.1f+b*5.23f);
        const float bands=std::sin(w*29)+.38f*std::cos(w*87+1.2f*std::sin(a*2.04f))+.27f*std::sin(w*116);
        const float pores=.075f*std::sin(w*147+std::sin(a*3.9f));
        const float c=.892f+.061f*bands+.081f*grain+pores;
        return {c,c*.987f,c*.945f};
    }
    if(which==2) { // Closed-loop upholstery.
        return one*(.904f+.124f*grain+.028f*std::sin(114*a+43*b)+.016f*std::cos(48*b));
    }
    if(which==3) { // Bead blasted structural panels.
        return one*(.945f+.052f*grain+.018f*std::sin(12*a+std::sin(7*b))+.017f*std::cos(33*b));
    }
    if(which==4) { // Woven deck coating, only perceptible up close.
        return one*(.911f+.068f*grain+.036f*std::sin((a-b)*49)*std::sin((a+b)*49));
    }
    return one*(.976f+.026f*grain);
}

struct Baker {
    Header input;
    BVH scene;
    std::vector<Chart> charts;
    std::vector<Color> output;
    std::vector<V> directions;
    std::atomic<u32> next{0};
    template<class T> T read() {
        T x{};
        if(std::fread(&x,sizeof(x),1,stdin)!=1)throw std::runtime_error("Short input in crew bake");
        return x;
    }
    void Load() {
        static_assert(sizeof(RawTriangle)==48 && sizeof(Chart)==68 && sizeof(Color)==3);
        input=read<Header>();
        if(input.version!=1 || input.width==0 || input.height==0 || input.width>8192 || input.height>8192 ||
           input.rays==0 || input.rays>1024 || !input.triangles || input.triangles>1500000 || input.charts>100000 ||
           input.gutter>12)throw std::runtime_error("Bad crew bake header");
        for(u32 i=0;i<input.triangles;++i) {
            auto [a,b,c,e]=read<RawTriangle>();
            scene.tris.push_back({a,b-a,c-a,e,(a+b+c)*(1.f/3),Min(a,Min(b,c)),Max(a,Max(b,c))});
        }
        scene.Build(0,static_cast<int>(scene.tris.size()));
        for(u32 i=0;i<input.charts;++i){
            auto c=read<Chart>();
            if(c.w==0 || c.h==0 || c.x<input.gutter || c.y<input.gutter ||
               std::uint64_t(c.x)+c.w+input.gutter>input.width ||
               std::uint64_t(c.y)+c.h+input.gutter>input.height)
                throw std::runtime_error("Invalid crew chart");
            charts.push_back(c);
        }
        for(u32 i=0;i<input.rays;++i){
            const float z=(.5f+i)/input.rays, theta=(i+.184f)*2.3999632f;
            directions.push_back({std::sqrt(z)*std::cos(theta),std::sqrt(z)*std::sin(theta),std::sqrt(1-z)});
        }
        output.resize(input.width*input.height,{255,255,255});
    }
    void Worker(){
        while(true) {
            const auto idx=next.fetch_add(1);
            if(idx>=charts.size())return;
            const auto& c=charts[idx];
            const V tangent=Unit(c.u),bitangent=Unit(Cross(c.n,tangent));
            const float range=1.75f;
            const V normal=c.n;
            std::vector<V> values(c.w*c.h);
            for(u32 y=0;y<c.h;++y)for(u32 x=0;x<c.w;++x){
                const auto id=y*c.w+x;
                const auto p=c.corner+c.u*((x+.5f)/c.w)+c.v*((y+.5f)/c.h);
                const auto start=p+normal*.009f;
                const float tw=Noise(idx*3347u+id)*6.28318f;
                const auto t=tangent*std::cos(tw)+bitangent*std::sin(tw);
                const auto b=Cross(normal,t);
                float sum=0;
                V bounce{};
                for(const auto& h:directions) {
                    const auto d=t*h.x+b*h.y+normal*h.z;
                    const auto hit=scene.Trace(start,d,range);
                    if(!hit.tri)continue;
                    const float w=1-hit.t/range;
                    sum+=w*w;
                    bounce=bounce+hit.tri->emission*(w*w);
                }
                const float ao=std::max(.225f,1-1.32f*sum/input.rays);
                values[id]=V{ao,ao,ao}+bounce*(1.64f/input.rays);
            }
            const int pad=static_cast<int>(input.gutter);
            for(int y=-pad;y<int(c.h)+pad;++y)for(int x=-pad;x<int(c.w)+pad;++x){
                const int a=std::clamp(x,0,int(c.w)-1);
                const int b=std::clamp(y,0,int(c.h)-1);
                V weighted{};
                float mass=0;
                for(int oy=-1;oy<=1;++oy)for(int ox=-1;ox<=1;++ox) {
                    const int xx=std::clamp(a+ox,0,int(c.w)-1);
                    const int yy=std::clamp(b+oy,0,int(c.h)-1);
                    const float weight=float((2-std::abs(ox))*(2-std::abs(oy)));
                    weighted=weighted+values[yy*c.w+xx]*weight;
                    mass+=weight;
                }
                const auto p=c.corner+c.u*((a+.5f)/c.w)+c.v*((b+.5f)/c.h);
                const auto tint=Finish(c.finish,p,c.n,idx*3347u+b*c.w+a);
                output[(c.y+y)*input.width+c.x+x]=Encode((weighted*(1.f/mass))*tint);
            }
        }
    }
    void Render(){
        const auto workers=std::clamp(std::thread::hardware_concurrency()/2,2u,12u);
        std::vector<std::thread> threads;
        for(u32 i=0;i<workers;++i)threads.emplace_back(&Baker::Worker,this);
        for(auto& thread:threads)thread.join();
        if(std::fwrite(output.data(),sizeof(Color),output.size(),stdout)!=output.size())
            throw std::runtime_error("Short crew bake write");
    }
};
#include "sky.inc"
} // namespace

int main(int argc,char** argv){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    try {
        if (argc==2) {
            const std::string_view mode=argv[1];
            if (mode=="--outlook" || mode=="--panorama" || mode=="--weather") {
                sky::Write(mode!="--panorama",mode=="--weather");
                return 0;
            }
            throw std::runtime_error("Unknown texture type");
        }
        Baker bake;
        bake.Load();
        bake.Render();
        return 0;
    } catch(const std::exception& error){
        std::fprintf(stderr,"%s\n",error.what());
        return 1;
    }
}
