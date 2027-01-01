#include "Projectile3D.hpp"
#include "LumenScenes.hpp"

#include "CdcModelBindings.hpp"
#include "ModelPose.hpp"
#include "sim/FireDirector.hpp"

#include <algorithm>
#include <cmath>
#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/intersect.hpp>
#include <iostream>
#include <optional>

namespace titan {
namespace {

pixie::Transform3D Pose(const pixie::StaticModelInstance3D& model) {
    return {.position = ModelPosition(model), .rotation = ModelRotation(model)};
}

pxVec3 Local(const pixie::Transform3D& pose, const pxVec3& point) {
    return glm::conjugate(pose.rotation) * (point - pose.position);
}

void Place(pixie::StaticModelInstance3D& model, const Projectile3D& body, bool visible) {
    const pxVec3 axis{1, 0, 0};
    const glm::dquat rotation(axis, body.direction);
    SetModelPose(model, body.position, rotation);
    model.scaleX = model.scaleY = model.scaleZ = body.collider.radius;
    model.visible = visible;
}

} // namespace

Projectile3D::Projectile3D(pxVec3 from, pxVec3 forward, double speed, pixie::Entity emitter)
    : origin(from), direction(glm::normalize(forward)), position(from), source(emitter),
      linearSeconds(FireDirector::FlightSeconds(FireDirector::kLinearRangeKm, speed)),
      duration(FireDirector::FlightSeconds(kRangeMeters / 1000.0, speed)) {}

pxVec3 Projectile3D::At(double seconds) const {
    if (seconds <= 0.0) return origin;
    if (seconds >= duration) return origin + direction * kRangeMeters;
    // Match the game's clock, including the transition to compressed time beyond 240 km.
    const double t = seconds / linearSeconds;
    const double km = FireDirector::kLinearRangeKm * (t <= 1.0 ? t : std::exp(t - 1.0));
    return origin + direction * (km * 1000.0);
}

void ProjectileScene::AddObstacle(pixie::Entity entity, const pixie::Mesh3D& mesh) {
    const auto& model = entity.Get<pixie::StaticModelInstance3D>();
    if (obstacles_.empty() || obstacles_.back().entity != entity) {
        obstacles_.push_back({entity, std::make_unique<pixie::CollisionWorld3D>(), Pose(model), Pose(model)});
    }
    const pixie::Transform3D local{.scale = {model.scaleX, model.scaleY, model.scaleZ}};
    if (!obstacles_.back().shape->AddStaticMesh(mesh, local))
        std::cerr << "Skipped invalid collision mesh in " << model.model << '\n';
}

void ProjectileScene::BindExterior(pixie::World& world) {
    obstacles_.clear();
    impacts_.clear();
    scenes::EachSpaceModel(world, [this](pixie::Entity entity, const auto& model) {
        if (model.model.empty() || entity.Has<Projectile3D>()) return;
        std::string error;
        if (const auto asset = pixie::LoadStaticGlb(ProjectAsset(model.model), error)) {
            for (const auto& part : asset->parts) AddObstacle(entity, part.mesh);
        } else {
            std::cerr << "Exterior collider unavailable for " << model.model << ": " << error << '\n';
        }
    });
}

void ProjectileScene::Spawn(pixie::World& world, const Projectile3D& body, bool visible) {
    world.Defer([body, visible](pixie::World& current) {
        auto entity = current.Create("Titan pulse");
        entity.Add<Projectile3D>(body);
        auto& model = entity.Add<pixie::StaticModelInstance3D>();
        model.model = Projectile3D::kModel;
        Place(model, body, visible);
    });
}

void ProjectileScene::Step(pixie::World& world, double seconds, bool visible, const Solid& solid) {
    impacts_.clear();
    if (seconds <= 0.0 || !std::isfinite(seconds)) return;
    for (auto& obstacle : obstacles_) {
        obstacle.enabled = false;
        if (!obstacle.entity) continue;
        const auto* model = obstacle.entity.TryGet<pixie::StaticModelInstance3D>();
        if (!model) continue;
        obstacle.previous = obstacle.current;
        obstacle.current = Pose(*model);
        obstacle.enabled = solid ? solid(obstacle.entity, *model) : model->visible;
    }

    struct Motion {
        pixie::Entity entity;
        pxVec3 from, to;
        double fraction, radius;
        bool removed = false;
    };
    struct Contact {
        double time;
        std::size_t index;
        std::optional<std::size_t> partner;
        Impact impact;
    };
    std::vector<Motion> motions;
    std::vector<Contact> contacts;
    world.Each<Projectile3D>([&](pixie::Entity entity, Projectile3D& body) {
        const double travel = std::min(seconds, body.duration - body.age);
        const auto from = body.position;
        body.age += travel;
        body.position = body.At(body.age);
        const double fraction = travel / seconds;
        const std::size_t index = motions.size();
        motions.push_back({entity, from, body.position, fraction, body.collider.radius});
        // The meshes stay in local coordinates even when their scene nodes move.
        // Sweep the entire step, clipped to the remaining lifetime, against each rigid part.
        for (const auto& obstacle : obstacles_) {
            if (!obstacle.enabled || obstacle.entity == body.source) continue;
            const auto start = Local(obstacle.previous, from);
            const auto end = Local(obstacle.current, body.position);
            const auto movement = end - start;
            const auto hit = obstacle.shape->MoveCapsule(start, body.collider, movement, 1.0).firstHit;
            if (!hit) continue;
            const double along = hit->distance / glm::length(movement);
            const auto point = glm::mix(from, body.position, along) -
                               obstacle.current.rotation * hit->normal * body.collider.radius;
            contacts.push_back({along * fraction, index, std::nullopt, {point, obstacle.entity}});
        }
    });

    // Two moving spheres can meet between ticks. Evaluate them over the time both exist.
    for (std::size_t i = 0; i < motions.size(); ++i) {
        const auto& a = motions[i];
        for (std::size_t j = i + 1; j < motions.size(); ++j) {
            const auto& b = motions[j];
            const double shared = std::min(a.fraction, b.fraction);
            const auto delta = (a.to - a.from) * (shared / a.fraction) - (b.to - b.from) * (shared / b.fraction);
            const double length = glm::length(delta);
            const double radius = a.radius + b.radius;
            double distance = 0;
            if (glm::length(a.from - b.from) > radius &&
                (length == 0 || !glm::intersectRaySphere(a.from, delta / length, b.from, radius * radius, distance) ||
                 distance > length)) continue;
            const double time = length > 0.0 ? shared * distance / length : 0.0;
            const auto first = glm::mix(a.from, a.to, time / a.fraction);
            const auto second = glm::mix(b.from, b.to, time / b.fraction);
            contacts.push_back({time, i, j, {glm::mix(first, second, a.radius / radius), b.entity}});
        }
    }
    std::ranges::sort(contacts, {}, &Contact::time);
    for (const auto& contact : contacts) {
        auto& motion = motions[contact.index];
        if (motion.removed || (contact.partner && motions[*contact.partner].removed)) continue;
        motion.removed = true;
        if (contact.partner) motions[*contact.partner].removed = true;
        impacts_.push_back(contact.impact);
    }
    for (const auto& motion : motions) {
        const auto& body = motion.entity.Get<Projectile3D>();
        if (motion.removed || body.age + 1e-9 >= body.duration) world.Destroy(motion.entity);
        else Place(motion.entity.Get<pixie::StaticModelInstance3D>(), body, visible);
    }
}

} // namespace titan
