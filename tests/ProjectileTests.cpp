#include "Projectile3D.hpp"
#include "CdcModelBindings.hpp"
#include "sim/FireDirector.hpp"

#include "pixie/platform/Input.hpp"
#include "pixie/render/3d/Mesh3D.hpp"
#include "pixie/runtime/StaticModel3D.hpp"
#include "pixie/runtime/World.hpp"

#include <cmath>
#include <stdexcept>

namespace {

using titan::Projectile3D;
using titan::ProjectileScene;

constexpr double kSpeed = 1.0;
constexpr pxVec3 kOrigin{-215.0, 37.0, 85.0};
constexpr pxVec3 kAxis{1.0, 0.0, 0.0};
constexpr double kEnd = Projectile3D::kRangeMeters;
static_assert(kEnd == 1'000'000.0);

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

double GameTime(double meters) {
    return titan::FireDirector::FlightSeconds(meters / 1000.0, kSpeed);
}

pixie::Entity OnlyBody(pixie::World& world) {
    pixie::Entity result;
    int count = 0;
    world.Each<Projectile3D>([&](pixie::Entity entity, const Projectile3D&) {
        ++count;
        result = entity;
    });
    Check(count == 1, "Expected one independent projectile entity");
    Check(result.Has<pixie::StaticModelInstance3D>(), "The moving entity has no model component");
    return result;
}

void CheckPose(pixie::Entity entity, double meters, bool visible) {
    Check(entity.IsAlive(), "The moving entity disappeared before the end of its animation");
    const auto& body = entity.Get<Projectile3D>();
    const auto& model = entity.Get<pixie::StaticModelInstance3D>();
    Check(std::abs(body.age - GameTime(meters)) < 1e-8, "Projectile age diverged from the game clock");
    Check(glm::length(body.position - (kOrigin + kAxis * meters)) < 0.001,
          "World-space animation did not match the game clock");
    Check(glm::length(pxVec3{model.x, model.y, model.z} - body.position) < 0.001,
          "The model did not follow its own body");
    Check(model.model == Projectile3D::kModel && model.visible == visible,
          "The exterior model lost its asset or visibility");
}

void CheckMotionAndExpiry() {
    std::string error;
    const auto asset = pixie::LoadStaticGlb(titan::ProjectAsset(Projectile3D::kModel), error);
    Check(asset && !asset->parts.empty(), "The runtime could not load the exterior projectile mesh");
    pixie::World world;
    ProjectileScene scene;
    const auto source = world.Create("Moving anchor");
    source.Add<pixie::StaticModelInstance3D>().x = kOrigin.x;
    scene.Spawn(world, Projectile3D(kOrigin, kAxis, kSpeed, source), false);
    const auto entity = OnlyBody(world);
    Check(entity != source, "Spawn reused the anchor instead of creating a separate entity");
    CheckPose(entity, 0.0, false);

    source.Get<pixie::StaticModelInstance3D>().x += 125.0;
    double elapsed = 0.0;
    const auto advanceTo = [&](double meters, bool visible) {
        const double time = GameTime(meters);
        scene.Step(world, time - elapsed, visible);
        elapsed = time;
        Check(scene.Impacts().empty(), "Free motion reported an impact");
        CheckPose(entity, meters, visible);
    };
    advanceTo(200'000.0, true);
    advanceTo(200'001.0, true);
    advanceTo(240'000.0, false);
    advanceTo(400'000.0, true);
    advanceTo(400'001.0, true);
    advanceTo(kEnd - 1.0, true);
    scene.Step(world, GameTime(kEnd) - elapsed, true);
    Check(!entity.IsAlive() && source.IsAlive(), "The 1,000 km cutoff did not remove only the moving entity");
    Check(scene.Impacts().empty(), "Expiry at the cutoff reported an impact");
}

void CheckCrossingBodies() {
    pixie::World world;
    ProjectileScene scene;
    world.AddSystem(pixie::SystemPhase::Physics, "Crossing bodies",
                    [&](pixie::World& current, const pixie::FrameTime& time, const pixie::Input&) {
        scene.Step(current, time.delta, true);
        if (current.Steps() == 0) {
            scene.Spawn(current, Projectile3D(kOrigin, kAxis, kSpeed), true);
            scene.Spawn(current, Projectile3D(kOrigin + kAxis * 900.0, -kAxis, kSpeed), true);
        }
    });
    pixie::Input input;
    world.Step(1.0 / 60.0, input);
    Check(world.Registry().view<Projectile3D>().size() == 2, "Deferred creation did not produce two entities");
    world.Step(1.0 / 60.0, input);
    Check(world.Registry().view<Projectile3D>().empty() && scene.Impacts().size() == 1,
          "Two crossing entities missed each other or produced duplicate impact events");
    Check(glm::length(scene.Impacts().front().position - (kOrigin + 450.0 * kAxis)) < 0.01,
          "Contact between two moving entities was placed outside their crossing");
}

pixie::Entity AddBox(pixie::World& world, ProjectileScene& scene, const pixie::Mesh3D& box,
                     double meters, double height = 0.0) {
    const auto entity = world.Create("Thin test box");
    auto& model = entity.Add<pixie::StaticModelInstance3D>();
    model.x = kOrigin.x + meters;
    model.y = kOrigin.y + height;
    model.z = kOrigin.z;
    scene.AddObstacle(entity, box);
    return entity;
}

void CheckFirstContact() {
    pixie::World world;
    const auto box = pixie::MakeBoxMesh3D({0.02f, 4.0f, 4.0f});
    ProjectileScene scene;
    // Both boxes lie between frames. Register the farther one first.
    const auto farBox = AddBox(world, scene, box, 900.0);
    const auto nearBox = AddBox(world, scene, box, 320.0);
    const Projectile3D body(kOrigin, kAxis, kSpeed);
    scene.Spawn(world, body, true);
    const auto entity = OnlyBody(world);
    world.AddSystem(pixie::SystemPhase::PreUpdate, "Move visual entities",
                    [&](pixie::World& current, const pixie::FrameTime& time, const pixie::Input&) {
                        scene.Step(current, time.delta, true);
                    });
    pixie::Input input;
    world.Step(1.0 / 60.0, input);
    const auto impacts = scene.Impacts();
    Check(impacts.size() == 1 && impacts.front().other == nearBox,
          "The first contact depended on box registration order or skipped a thin box");
    const auto face = kOrigin + kAxis * (320.0 - 0.02);
    Check(glm::length(impacts.front().position - face) <= body.collider.radius + 0.01,
          "The impact was recorded away from the first box");
    Check(!entity.IsAlive() && nearBox.IsAlive() && farBox.IsAlive(),
          "Deferred removal did not preserve both obstacles");
    world.Step(1.0 / 60.0, input);
    Check(scene.Impacts().empty(), "A previous frame's impact was reported twice");
}

void CheckColliderRadius() {
    pixie::World world;
    const auto box = pixie::MakeBoxMesh3D({0.02f, 4.0f, 4.0f});
    ProjectileScene scene;
    const Projectile3D body(kOrigin, kAxis, kSpeed);
    const double radius = body.collider.radius;
    Check(radius > 0.0, "The moving collider has no extent");
    // The centre line clears both boxes. Only the second edge overlaps the sphere.
    AddBox(world, scene, box, 140.0, 4.0 + 1.5 * radius);
    const auto touching = AddBox(world, scene, box, 420.0, 4.0 + 0.5 * radius);
    scene.Spawn(world, body, false);
    const auto entity = OnlyBody(world);
    scene.Step(world, GameTime(270.0), false);
    Check(entity.IsAlive() && scene.Impacts().empty(), "A near miss outside the collider radius counted as contact");
    scene.Step(world, GameTime(540.0) - GameTime(270.0), false);
    Check(!entity.IsAlive() && scene.Impacts().size() == 1 && scene.Impacts().front().other == touching,
          "A hidden model lost its collider or ignored a grazing contact");
}

void CheckOvershoot() {
    pixie::World world;
    const auto box = pixie::MakeBoxMesh3D({0.02f, 4.0f, 4.0f});
    ProjectileScene scene;
    AddBox(world, scene, box, kEnd + 1'000.0);
    scene.Spawn(world, Projectile3D(kOrigin, kAxis, kSpeed), true);
    const auto entity = OnlyBody(world);
    const double overshoot = GameTime(kEnd + 10'000.0);
    scene.Step(world, overshoot, true);
    Check(!entity.IsAlive() && scene.Impacts().empty(), "An overshooting frame crossed the animation cutoff");

    // A large final frame must still process the part of the path before expiry.
    const auto inside = AddBox(world, scene, box, kEnd - 50.0);
    scene.Spawn(world, Projectile3D(kOrigin, kAxis, kSpeed), true);
    const auto second = OnlyBody(world);
    const double before = GameTime(kEnd - 100.0);
    scene.Step(world, before, true);
    CheckPose(second, kEnd - 100.0, true);
    scene.Step(world, overshoot - before, true);
    Check(!second.IsAlive() && scene.Impacts().size() == 1 && scene.Impacts().front().other == inside,
          "An overshooting frame skipped a contact before the cutoff");
}

} // namespace

void CheckProjectiles() {
    CheckMotionAndExpiry();
    CheckCrossingBodies();
    CheckFirstContact();
    CheckColliderRadius();
    CheckOvershoot();
}
