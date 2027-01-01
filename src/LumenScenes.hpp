#pragma once

#include "pixie/runtime/ComponentTypes.hpp"
#include "pixie/runtime/Scene.hpp"
#include "pixie/runtime/StaticModel3D.hpp"
#include "pixie/runtime/World.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace titan::scenes {

// One simulation. These are membership IDs in main.scene, never project destinations.
inline constexpr pixie::ScopeId kSpace{0x5350414345000001};
inline constexpr pixie::ScopeId kBridge{0x4252494447450001};
inline constexpr std::uint64_t kHull = 0x151d83d3204b71b5;
inline constexpr std::uint64_t kRoom = 0xb71d6e0000000001;
inline constexpr std::uint64_t kConsole = 0xb71d6e0000000002;
inline constexpr std::uint64_t kChair = 0xb71d6e0000000003;
inline constexpr std::uint64_t kKestrel = 0xb71d6e0000000004;
inline constexpr std::uint64_t kEntry = 0xb71d6e0000000005;

struct BridgeEntry3D {
    double x, y, z, yawDegrees;
};

inline void Describe(pixie::ComponentTypes& types) {
    types.AddData<BridgeEntry3D>("BridgeEntry3D")
        .Field<&BridgeEntry3D::x>("x")
        .Field<&BridgeEntry3D::y>("y")
        .Field<&BridgeEntry3D::z>("z")
        .Field<&BridgeEntry3D::yawDegrees>("yawDegrees");
}

template<class Component = pixie::StaticModelInstance3D>
pixie::Entity Find(pixie::World& world, pixie::ScopeId scope, std::uint64_t id) {
    pixie::Entity result;
    world.Each<pixie::SceneId, Component>([&](pixie::Entity entity, const auto& identity, const auto&) {
        if (identity.value == id && world.ScopeOf(entity) == scope) result = entity;
    });
    return result;
}

template<class Visitor>
void EachSpaceModel(pixie::World& world, Visitor&& visit) {
    world.Each<pixie::StaticModelInstance3D>([&](pixie::Entity entity, auto& model) {
        if (world.ScopeOf(entity) == kSpace) visit(entity, model);
    });
}

// The 0.8 static renderer has one visibility bit per instance. Apply the main
// camera mask only during play, keeping the unmasked selection for the feeds.
class SceneViews {
public:
    void Restore() {
        for (auto entity : masked_) {
            if (entity) {
                if (auto* model = entity.TryGet<pixie::StaticModelInstance3D>()) model->visible = true;
            }
        }
        masked_.clear();
    }

    void Present(pixie::World& world, pixie::ScopeId camera, pixie::Entity customDraw = {}) {
        PresentWhere(world, [camera](pixie::ScopeId scope) { return scope == camera; }, customDraw);
    }

    template<class Filter>
    void PresentWhere(pixie::World& world, Filter include, pixie::Entity customDraw = {}, pixie::Entity excluded = {}) {
        world.Each<pixie::StaticModelInstance3D>([&](pixie::Entity entity, auto& model) {
            if (!model.visible) return;
            const auto scope = world.ScopeOf(entity);
            // Unscoped runtime objects have their own presentation rules.
            if (entity != customDraw && entity != excluded && (!scope || scope->value == 0 || include(*scope))) return;
            masked_.push_back(entity);
            model.visible = false;
        });
    }

    bool VisibleInFeed(pixie::Entity entity, const pixie::StaticModelInstance3D& model) const {
        return model.visible || std::ranges::find(masked_, entity) != masked_.end();
    }

private:
    std::vector<pixie::Entity> masked_;
};

} // namespace titan::scenes
