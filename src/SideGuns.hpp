#pragma once

// What stands on the side sets of each flank: four triangles of hardpoints, on their turntables. For now only models, to see
// them on the ship. They have no station, and nothing fires them. A flank changes all four of its sets at once.

#include "LumenScenes.hpp"
#include "ModelPose.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace titan {

class SideGuns {
public:
    enum class Flank : std::size_t { Starboard, Port };
    // Every set empty behind its doors, or with three weapons of 1, with one of 2 beside one of 1, or with one of 3.
    enum class Loadout : std::size_t { Empty, One, Two, Three };
    static constexpr std::size_t kLoadouts = 4;

    void Bind(pixie::World& world, const pixie::StaticModelInstance3D& hull) {
        *this = {};
        constexpr std::array<std::string_view, 2> sides{"starboard", "port"};
        constexpr std::array<std::string_view, kLoadouts> kinds{"empty", "one", "two", "three"};
        const glm::dquat inverseHull = glm::conjugate(ModelRotation(hull));
        scenes::EachSpaceModel(world, [&](pixie::Entity entity, const pixie::StaticModelInstance3D& model) {
            for (std::size_t side = 0; side < sides.size(); ++side) {
                for (std::size_t kind = 0; kind < kLoadouts; ++kind) {
                    if (model.model != "models/side-guns-" + std::string(sides[side]) + "-" + std::string(kinds[kind]) + ".glb") continue;
                    flanks_[side].parts[kind] = {entity, inverseHull * (ModelPosition(model) - ModelPosition(hull)), inverseHull * ModelRotation(model)};
                }
            }
        });
    }

    bool Bound(Flank flank) const {
        for (const auto& part : Of(flank).parts) if (!part.entity) return false;
        return true;
    }
    Loadout Installed(Flank flank) const { return Of(flank).loadout; }
    void Install(Flank flank, Loadout loadout) {
        if (Bound(flank)) flanks_[static_cast<std::size_t>(flank)].loadout = loadout;
    }

    void ApplyPose(const pxVec3& shipOrigin, const glm::dquat& shipRotation) {
        for (auto& flank : flanks_) {
            for (std::size_t kind = 0; kind < kLoadouts; ++kind) {
                auto& part = flank.parts[kind];
                if (!part.entity) continue;
                auto& model = part.entity.Get<pixie::StaticModelInstance3D>();
                SetModelPose(model, shipOrigin + shipRotation * part.offset, shipRotation * part.rest);
                model.visible = kind == static_cast<std::size_t>(flank.loadout);
            }
        }
    }

private:
    struct Part {
        pixie::Entity entity;
        pxVec3 offset{};
        glm::dquat rest{1.0, 0.0, 0.0, 0.0};
    };
    struct Sets {
        std::array<Part, kLoadouts> parts;
        Loadout loadout = Loadout::Empty;
    };
    const Sets& Of(Flank flank) const { return flanks_[static_cast<std::size_t>(flank)]; }

    std::array<Sets, 2> flanks_;
};

} // namespace titan
