#pragma once

#include "pixie/runtime/CollisionWorld3D.hpp"
#include "pixie/runtime/StaticModel3D.hpp"
#include "pixie/runtime/World.hpp"

#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace titan {

// A transient world entity. The drawable and the swept sphere share this position.
struct Projectile3D {
    static constexpr double kRangeMeters = 1'000'000.0;
    static constexpr double kTrailSeconds = 1.0 / 60.0;
    static constexpr std::string_view kModel = "models/titan-pulse.glb";

    Projectile3D(pxVec3 from, pxVec3 forward, double speed, pixie::Entity emitter = {});
    pxVec3 At(double seconds) const;

    pxVec3 origin, direction, position;
    pixie::Entity source;
    pixie::Capsule3D collider{.radius = 6.0, .halfSegment = 0.0};
    double age = 0.0;
    double linearSeconds, duration;
};

class ProjectileScene {
public:
    struct Impact {
        pxVec3 position;
        pixie::Entity other;
    };
    using Solid = std::function<bool(pixie::Entity, const pixie::StaticModelInstance3D&)>;

    // Capture only exterior geometry, before the separately scaled bridge is built.
    void BindExterior(pixie::World& world);
    void AddObstacle(pixie::Entity entity, const pixie::Mesh3D& mesh);
    void Spawn(pixie::World& world, const Projectile3D& body, bool visible);
    void Step(pixie::World& world, double seconds, bool visible, const Solid& solid = {});
    std::span<const Impact> Impacts() const { return impacts_; }

private:
    struct Obstacle {
        pixie::Entity entity;
        std::unique_ptr<pixie::CollisionWorld3D> shape;
        pixie::Transform3D previous;
        pixie::Transform3D current;
        bool enabled = true;
    };
    std::vector<Obstacle> obstacles_;
    std::vector<Impact> impacts_;
};

} // namespace titan
