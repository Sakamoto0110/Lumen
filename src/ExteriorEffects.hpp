#pragma once

#include "ModelPose.hpp"
#include "Projectile3D.hpp"
#include "WeaponMuzzles.hpp"
#include "sim/ShipSimulation.hpp"

#include "pixie/render/View.hpp"
#include "pixie/render/gl/GlVertexArray.hpp"
#include "pixie/render/gl/ShaderProgram.hpp"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace titan {

class ExteriorEffects {
public:
    static constexpr double kNearClip = 5.0;

    ~ExteriorEffects() {
        quad_.Destroy();
        program_.Destroy();
    }
    void Reset();
    void Bind(std::size_t index, const WeaponMuzzle& socket, int count);
    void SetGuns(std::size_t index, int count) { anchors_.at(index).count = count; }
    void Observe(pixie::Entity entity, std::string_view model);
    std::optional<pxVec3> PartPosition(std::size_t index) const;
    std::string FlightLabel(pixie::World& world, std::size_t index) const;
    void BindExterior(pixie::World& world) { scene_.BindExterior(world); }
    void Update(pixie::World& world, double seconds, std::span<const FiredShot> events, bool visible,
                const ProjectileScene::Solid& solid);
    void Draw(pixie::World& world, const pixie::View& view, bool inDisplay = false);

private:
    struct Anchor {
        WeaponMuzzle socket;
        int count = 0;
        pixie::Entity part;
    };
    std::array<Anchor, kStationCount> anchors_{};
    struct Flash {
        pxVec3 position;
        double age = 0.0;
    };
    ProjectileScene scene_;
    std::vector<Flash> impacts_;
    pixie::GlVertexArray quad_;
    pixie::ShaderProgram program_;
};

} // namespace titan
