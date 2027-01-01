#pragma once

#include "CrewUniform.hpp"

#include <map>
#include <optional>
#include <tuple>
#include <vector>

namespace titan::crew {

// Only the render copy of an outfit is changed. Each set of clothing always
// switches as one (Uniform::Wear). Skinned positions use a common palette in
// model space. Keep the face, hair, morph channels and translucent ordering
// untouched. Single-use meshes keep their authored node identities.
inline void BatchOutfits(pixie::ModelAsset3D& asset) {
    using Primitive=pixie::ModelPrimitive3D;
    using Key=std::tuple<bool,std::size_t,std::optional<std::size_t>,std::size_t,bool>;
    struct Destination { std::size_t mesh,part; };
    std::map<Key,Destination> first;
    std::vector<unsigned> references(asset.meshes.size());
    for (const auto& node:asset.nodes) if (node.mesh) ++references.at(*node.mesh);

    for (const auto& node:asset.nodes) {
        const bool uniform=node.name.starts_with(Uniform::prefix);
        if ((!uniform && !Uniform::Clothing(node.name)) || !node.mesh || !node.skin ||
            references[*node.mesh]!=1 || !node.weights.empty() || !node.targetNames.empty()) continue;
        auto& parts=asset.meshes[*node.mesh];
        std::vector<Primitive> input;
        input.swap(parts);
        parts.reserve(input.size());
        for (auto& p:input) {
            if (!p.targets.empty() || p.mesh.vertices.size()!=p.influences.size() ||
                asset.materials.at(p.material).surface.alpha==pixie::MaterialAlpha3D::Blend) {
                parts.push_back(std::move(p));
                continue;
            }
            const Key key{uniform,*node.skin,node.parent,p.material,p.tangents.empty()};
            const Destination here{*node.mesh,parts.size()};
            const auto [found,inserted]=first.try_emplace(key,here);
            if (inserted) {
                parts.push_back(std::move(p));
                continue;
            }
            auto& out=asset.meshes[found->second.mesh][found->second.part];
            // Bound the largest skinning job. Small cuffs can share a single
            // upload while large surfaces still run on different workers.
            if (out.mesh.vertices.size()+p.mesh.vertices.size()>8192) {
                found->second=here;
                parts.push_back(std::move(p));
                continue;
            }
            const auto offset=static_cast<std::uint32_t>(out.mesh.vertices.size());
            out.mesh.vertices.insert(out.mesh.vertices.end(),p.mesh.vertices.begin(),p.mesh.vertices.end());
            out.tangents.insert(out.tangents.end(),p.tangents.begin(),p.tangents.end());
            out.influences.insert(out.influences.end(),p.influences.begin(),p.influences.end());
            for (const auto& t:p.mesh.triangles)
                out.mesh.triangles.push_back({offset+t.a,offset+t.b,offset+t.c});
        }
    }
}

} // namespace titan::crew
