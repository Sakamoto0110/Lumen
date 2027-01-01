#pragma once

#include "pixie/runtime/ModelInstance3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace titan::crew {

// An IRIS garment is a set of replacement body surfaces, including the limbs
// covered by those surfaces. Keep the actor's neck, tail, hair, facial targets,
// animation tracks and nodes in their original order.
class Uniform {
public:
    static constexpr std::string_view path="models/crew/duty.glb";
    static constexpr std::string_view responder="models/crew/duty-iris.glb";
    static constexpr std::string_view prefix="L3 / ";
    static bool Clothing(std::string_view name) {
        return name.starts_with("07 ") || name.starts_with("08 ") || name.starts_with("09 ") ||
               name.starts_with("10 ") || name.starts_with("11 ");
    }

    // Only the 62 garment joint names and their bind matrices have to match.
    // A player can have additional bones, e.g. the IRIS eye controls.
    static void Attach(pixie::ModelAsset3D& actor,const std::filesystem::path& file) {
        std::string error;
        auto item=pixie::LoadModelGlb(file,error);
        if (!item) throw std::runtime_error("Cannot load duty uniform: "+error);
        if (item->skins.size()!=1 || actor.skins.size()!=1 || !item->textures.empty() ||
            !item->clips.empty() || item->meshes.empty())
            throw std::runtime_error("Unexpected uniform asset layout");
        const auto& body=actor.skins.front();
        const auto& source=item->skins.front();
        if (body.joints.size()>std::numeric_limits<std::uint16_t>::max())
            throw std::runtime_error("Too many actor joints");
        std::unordered_map<std::string,std::size_t> targets;
        for (std::size_t i=0;i<body.joints.size();++i) {
            const auto& name=actor.nodes.at(body.joints[i]).name;
            if (!targets.emplace(name,i).second) throw std::runtime_error("Duplicate body joint "+name);
        }
        std::vector<std::uint16_t> mapping;
        for (std::size_t i=0;i<source.joints.size();++i) {
            const auto& name=item->nodes.at(source.joints[i]).name;
            const auto target=targets.find(name);
            if (target==targets.end()) throw std::runtime_error("Missing joint "+name);
            const auto delta=source.inverseBind.at(i)-body.inverseBind.at(target->second);
            for (int j=0;j<4;++j) for (int k=0;k<4;++k)
                if (!(std::abs(delta[j][k])<=.0001))
                    throw std::runtime_error("Uniform does not fit joint "+name);
            mapping.push_back(static_cast<std::uint16_t>(target->second));
        }

        const auto materialOffset=actor.materials.size(),meshOffset=actor.meshes.size();
        for (auto& mesh:item->meshes) for (auto& part:mesh) {
            if (part.influences.size()!=part.mesh.vertices.size() || !part.targets.empty() ||
                part.material>=item->materials.size())
                throw std::runtime_error("Invalid skinned uniform primitive");
            part.material+=materialOffset;
            for (auto& vertex:part.influences)
                for (auto& joint:vertex.joints) joint=mapping.at(joint);
        }
        const auto host=std::find_if(actor.nodes.begin(),actor.nodes.end(),[](const auto& node) {
            return node.skin==0 && node.mesh && Clothing(node.name);
        });
        if (host==actor.nodes.end()) throw std::runtime_error("No clothing surface to replace");
        const auto parent=host->parent;
        for (auto& node:item->nodes) if (node.mesh) {
            if (node.skin!=0 || !Clothing(node.name) || !node.weights.empty() || node.local!=pxMat4(1.))
                throw std::runtime_error("Unexpected attachment surface "+node.name);
            node.name=std::string(prefix)+node.name;
            node.parent=parent;
            *node.mesh+=meshOffset;
        }
        for (auto& material:item->materials) actor.materials.push_back(std::move(material));
        for (auto& mesh:item->meshes) actor.meshes.push_back(std::move(mesh));
        for (auto& node:item->nodes) if (node.mesh) actor.nodes.push_back(std::move(node));
    }

    static void Wear(pixie::ModelInstance3D& model,bool uniform) {
        const auto& nodes=model.Asset().nodes;
        for (std::size_t i=0;i<nodes.size();++i) if (nodes[i].mesh) {
            if (nodes[i].name.starts_with(prefix)) model.SetVisible(i,uniform);
            else if (Clothing(nodes[i].name)) model.SetVisible(i,!uniform);
        }
    }
};

} // namespace titan::crew
