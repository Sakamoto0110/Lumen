#pragma once

#include "pixie/core/Image.hpp"
#include "pixie/render/3d/MeshRenderer3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace titan::crew {

// Static light maps cannot ground a moving character. Project each contact
// onto the same support as the animated feet. On the switchback the collision
// ramp is continuous, so split the decal at the eleven visible stair nosings.
class Contacts {
public:
    ~Contacts() { buffer_.Destroy(); image_.Destroy(); }
    void Begin() { used_=0; }
    void Body(pxVec3 base) {
        Project(base.x,base.y,base.z,.54,.50,0);
    }
    void Shoe(pxVec3 ankle,double support) {
        const double lift=std::max(0.,ankle.y-support-.168);
        if (lift>.21) return;
        Project(ankle.x,support,ankle.z,.207+lift*.3,.207+lift*.3,
                lift<.045 ? 1 : lift<.12 ? 2 : 3);
    }
    void Append(std::vector<pixie::MeshPlacement3D>& draws) {
        if (!used_) return;
        if (!image_.IsValid()) CreateTexture();
        // Keep indices resident while the contacts overlap a varying number of treads.
        if (!buffer_.IsValid() || used_>capacity_) {
            capacity_=std::max<std::size_t>(used_,16);
            mesh_.vertices.resize(capacity_*4);
            mesh_.triangles.clear();
            for (std::uint32_t i=0;i<capacity_*4;i+=4) {
                mesh_.triangles.push_back({i,i+2,i+1});
                mesh_.triangles.push_back({i,i+3,i+2});
            }
            Fill();
            buffer_.Destroy();
            if (!buffer_.Create(mesh_)) throw std::runtime_error("Contact geometry upload failed");
        } else {
            Fill();
            if (!buffer_.UpdateVertices(mesh_.vertices)) throw std::runtime_error("Invalid foot contact");
        }
        auto& draw=draws.emplace_back();
        draw.mesh=&buffer_;
        draw.material=&material_;
        draw.castsShadow=draw.receivesShadow=false;
    }
private:
    void CreateTexture() {
        constexpr int n=96;
        pixie::Image pixels;
        pixels.width=n;
        pixels.height=n*4;
        pixels.pixels.resize(n*n*4*4);
        constexpr double strength[]={.375,.57,.308,.129};
        for (int row=0;row<4;++row)
            for (int x=0;x<n;++x) for (int y=0;y<n;++y) {
                const double u=(x+.5)*2/n-1,v=(y+.5)*2/n-1;
                const double r2=u*u+v*v;
                const double t=std::max(0.,1.-r2);
                const double shadow=strength[row]*t*t*std::exp(-r2*(row==0?1.61:3.45));
                pixels.pixels[4*(n*(row*n+y)+x)+3]=static_cast<std::uint8_t>(std::lround(255*shadow));
            }
        if (!image_.Create(pixels)) throw std::runtime_error("Cannot upload contact atlas");
        material_.albedo=&image_;
        material_.baseColor=pxVec4f(0,0,0,1);
        material_.roughness=1;
        material_.alpha=pixie::MaterialAlpha3D::Blend;
    }
    void Fill() {
        for (std::size_t i=used_*4;i<capacity_*4;++i) {
            mesh_.vertices[i]=mesh_.vertices[i%4];
            mesh_.vertices[i].uv={0,0};
        }
    }
    void Project(double x,double support,double z,double rx,double rz,int row) {
        auto patch=[&](double z0,double z1,double y) {
            const double start=std::max(z-rz,z0), end=std::min(z+rz,z1);
            if (end<start+.0001) return;
            if ((used_+1)*4>mesh_.vertices.size()) mesh_.vertices.resize((used_+1)*4);
            for (int i=0;i<4;++i) {
                const double depth=i>=2?end:start;
                auto& v=mesh_.vertices[used_*4+i];
                const bool right=i==1 || i==2;
                v.position=pxVec3f(right?x+rx:x-rx,y,depth);
                v.uv=pxVec2f(right?1.:0.,(row+.5+(depth-z)/rz*.5)*.25);
            }
            ++used_;
        };
        if (x>23.93 && x<28.91 && z+rz>5.46 && z-rz<8.76) {
            const bool first=x<26.42;
            const double t=std::clamp((z-5.46)/3.30,0.,1.);
            const double top=4*std::round((support+2*(first?t:2-t))/4.);
            patch(z-rz,5.46,top-(first?0:4)+.014);
            for (int i=0;i<11;++i) {
                const double midpoint=(i+.5)/11;
                patch(5.46+.30*i,5.76+.30*i,top-2*(first?midpoint:2-midpoint)+.005);
            }
            patch(8.76,z+rz,top-2+.006);
        } else {
            const double offset=support< -15.5 ? .044 : .015;
            patch(z-rz,z+rz,support+offset);
        }
    }
    std::size_t used_{},capacity_{};
    pixie::Mesh3D mesh_;
    pixie::MeshBuffer3D buffer_;
    pixie::Texture image_;
    pixie::VisualMaterial3D material_;
};

} // namespace titan::crew
