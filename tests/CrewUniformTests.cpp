#include "BridgePlayer.hpp"
#include "CrewUniform.hpp"
#include "OutfitBatches.hpp"
#include <map>
#include "IrisInteractions.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using titan::crew::Uniform;
using Asset=pixie::ModelAsset3D;
using Model=pixie::ModelInstance3D;
namespace fs=std::filesystem;

void Require(bool pass,std::string_view why) {
    if (!pass) throw std::runtime_error(std::string(why));
}

Asset Load(const fs::path& path) {
    std::string error;
    auto asset=pixie::LoadModelGlb(path,error);
    Require(asset.has_value(),error);
    return std::move(*asset);
}

// Deform both representations at the same time. Check triangle order within
// each material including every corner, its texture coordinate and shading.
struct Corner {
    pxVec3f position,normal;
    pxVec2f uv;
    pxVec4f tangent;
    bool operator==(const Corner&) const=default;
};

auto ClothAt(Model& model,bool duty,std::string_view clip) {
    const auto id=model.FindClip(clip);
    Require(id && model.Play(*id,false) && model.Seek(.38),"Failed to pose comparison garment");
    Uniform::Wear(model,duty);
    std::map<std::size_t,std::vector<Corner>> result;
    const auto& data=model.Asset();
    pixie::Mesh3D mesh;
    std::vector<pxVec4f> tangents;
    unsigned count=0;
    for (std::size_t i=0;i<data.nodes.size();++i) {
        const auto& node=data.nodes[i];
        if (!node.mesh || !model.Visible(i)) continue;
        if (!Uniform::Clothing(node.name) && !node.name.starts_with(Uniform::prefix)) continue;
        const auto& primitives=data.meshes.at(*node.mesh);
        for (std::size_t j=0;j<primitives.size();++j) {
            ++count;
            auto& stream=result[primitives[j].material];
            model.Deform(i,j,mesh,&tangents);
            for (const auto& t:mesh.triangles) for (auto index:{t.a,t.b,t.c}) {
                const auto& v=mesh.vertices.at(index);
                stream.push_back({v.position,v.normal,v.uv,tangents.empty()?pxVec4f(0.f):tangents.at(index)});
            }
        }
    }
    return std::pair{std::move(result),count};
}

void CheckBatches(Model& original) {
    auto asset=std::make_shared<Asset>(original.Asset());
    titan::crew::BatchOutfits(*asset);
    Model batches(asset);
    for (bool duty:{false,true}) for (std::string_view clip:{"Wave","SitIdle"}) {
        const auto [source,was]=ClothAt(original,duty,clip);
        const auto [packed,now]=ClothAt(batches,duty,clip);
        Require(!source.empty() && source==packed,"A batched triangle or material changed");
        Require(now<was,"Garment batching did not reduce surface count");
        if (clip=="Wave") std::cout<<(duty?"Duty":"Civilian")<<" garment draws "<<was<<" -> "<<now<<'\n';
    }
}

void CheckFit(const fs::path& root,const titan::BridgePlayer& actor,std::string_view file,std::string_view wrongFit) {
    auto asset=std::make_shared<Asset>(Load(root/actor.model));
    const auto original=asset->nodes.size();
    const auto clips=asset->clips.size();
    const auto shapes=asset->meshes.size();
    const auto joints=asset->skins.at(0).joints;
    bool refused=false;
    try { Uniform::Attach(*asset,root/wrongFit); }
    catch (const std::runtime_error& e) {
        refused=std::string_view(e.what()).starts_with("Uniform does not fit joint");
    }
    Require(refused && asset->nodes.size()==original && asset->meshes.size()==shapes,
            "A uniform for another skeleton was attached");
    Uniform::Attach(*asset,root/file);
    Require(asset->nodes.size()==original+8 && asset->meshes.size()==shapes+8,"Unexpected attachment count");
    Require(asset->clips.size()==clips && asset->skins.size()==1 && asset->skins[0].joints==joints,
            "Uniform changed motion data or created another rig");
    Model model{asset};
    CheckBatches(model);
    std::size_t costume=0,normal=0;
    for (std::size_t i=0;i<asset->nodes.size();++i) {
        const auto& n=asset->nodes[i];
        if (!n.mesh) continue;
        if (i>=original) {
            Require(n.skin==0 && n.name.starts_with(Uniform::prefix),"Disconnected uniform node");
        } else if (!Uniform::Clothing(n.name)) continue;
        for (const auto& part:asset->meshes.at(*n.mesh)) {
            if (i<original) normal+=part.mesh.triangles.size();
            else costume+=part.mesh.triangles.size();
        }
    }
    Require(normal && costume && costume<=33000,"Unexpected triangle budget");
    const auto wave=model.FindClip("Wave");
    Require(wave && model.Play(*wave) && model.Seek(.68),"Cannot play wave clip");
    const double time=model.Time();
    for (const bool active:{false,true,false,true}) {
        Uniform::Wear(model,active);
        for (std::size_t i=0;i<asset->nodes.size();++i) {
            const auto& n=asset->nodes[i];
            if (n.mesh) Require(model.Visible(i)==(i>=original?active:!active || !Uniform::Clothing(n.name)),
                               "Hidden body part or two visible outfits");
        }
        Require(model.Time()==time && model.Clip()==wave,"Changing clothes interrupted the current animation");
    }
    // Look both ways in the lounge without dragging the hands with the chest.
    titan::IrisInteractions contacts;
    Require(contacts.Bind(model),"Cannot bind lounge contacts");
    const auto chair=model.FindClip("SitIdle");
    Require(chair && model.Play(*chair),"Missing seated posture");
    const auto chest=model.FindNode("chest").value();
    const auto left=model.FindNode("hand.L").value(),right=model.FindNode("hand.R").value();
    const auto wrist=[&](std::size_t joint) { return pxVec3(model.World(joint)[3]); };
    const auto check=[&](double yaw,double pitch) {
        Require(model.Seek(0),"Failed to reset sitting pose");
        auto& rotation=model.Edit(chest).local.rotation;
        rotation=rotation*glm::angleAxis(yaw,pxVec3(0,1,0))*glm::angleAxis(pitch,pxVec3(1,0,0));
        model.Rebuild();
        Require(contacts.RestHands(model,1.),"Invalid lap pose");
    };
    check(0.,0.);
    const auto a=wrist(left), b=wrist(right);
    for (const double yaw:{-.108,.108}) for (const double pitch:{-.087,.087}) {
        check(yaw,pitch);
        Require(glm::length(a-wrist(left))<.002 && glm::length(b-wrist(right))<.002,
                "A hand left the lap during a glance");
    }
    pixie::Mesh3D mesh;
    std::size_t samples=0;
    for (std::size_t clip=0;clip<clips;++clip) {
        Require(model.Play(clip,false),"Cannot play clip");
        for (const double point:{0.,.25,.5,.75,1.}) {
            Require(model.Seek(asset->clips[clip].duration*point),"Cannot seek into clip");
            for (std::size_t i=original;i<asset->nodes.size();++i) {
                const auto& parts=asset->meshes.at(asset->nodes[i].mesh.value());
                for (std::size_t j=0;j<parts.size();++j) {
                    model.Deform(i,j,mesh);
                    Require(!mesh.vertices.empty(),"Missing cloth geometry");
                    for (const auto& v:mesh.vertices) {
                        Require(glm::length(v.position)<3.f && glm::length(v.normal)>.5f,
                                "Non-finite, unbound or degenerate cloth vertex");
                    }
                }
            }
            ++samples;
        }
    }
    std::cout<<actor.id<<" clothing only: "<<normal<<" civilian, "<<costume<<" duty triangles. "
             <<clips<<" clips, "<<samples<<" sampled poses.\n";
}
}

int main(int argc,char** argv) {
    try {
        Require(argc==2,"Pass the Lumen root");
        CheckFit(argv[1],titan::defaultPlayer,Uniform::path,Uniform::responder);
        CheckFit(argv[1],titan::irisPlayer,Uniform::responder,Uniform::path);
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
