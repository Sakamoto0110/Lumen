#include "TitanDeployable.hpp"
#include "LumenScenes.hpp"
#include "WeaponMuzzles.hpp"
#include "pixie/runtime/StaticModel3D.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

std::string ReadFile(const char* path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Could not read Titan rig metadata");
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void CheckPose(const titan::DeployableSetup& setup) {
    pixie::World world;
    Check(world.CreateScope(titan::scenes::kSpace, "Space"), "Missing Space scope");
    auto model = [&world](std::string_view path) -> pixie::StaticModelInstance3D& {
        auto entity = world.Create(path);
        Check(world.SetScope(entity, titan::scenes::kSpace), "Cannot assign test model to Space");
        auto& instance = entity.Add<pixie::StaticModelInstance3D>();
        instance.model = path;
        return instance;
    };
    model(setup.mountModel);
    model(setup.cradleModel);
    model(setup.plateModel);
    auto instance = [&world](const std::string& path) -> pixie::StaticModelInstance3D& {
        pixie::StaticModelInstance3D* result = nullptr;
        world.Each<pixie::StaticModelInstance3D>([&](pixie::Entity, pixie::StaticModelInstance3D& candidate) {
            if (candidate.model == path) result = &candidate;
        });
        if (!result) throw std::runtime_error("Missing rig test model");
        return *result;
    };
    titan::TitanDeployable weapon;
    weapon.Bind(world, {}, setup);
    titan::BigGun gun(setup.Motion());
    Check(!gun.OrderExtension(true) && !titan::BigGun{}.ToggleInstallation(), "An absent gun accepted an order");
    const glm::dquat identity{1, 0, 0, 0};
    auto pose = [&] { weapon.ApplyPose(gun, {}, identity, true); };
    auto& mount = instance(setup.mountModel);
    auto& cradle = instance(setup.cradleModel);
    auto& plate = instance(setup.plateModel);
    pose();
    Check(weapon.Bound() && plate.visible && !mount.visible && !cradle.visible, "The slot did not start empty");
    gun.Step(1, 1, 3);
    Check(gun.Extension() == 0 && !gun.Extended(), "The empty station accepted movement");
    gun.ToggleInstallation();
    pose();
    Check(!plate.visible && mount.visible && cradle.visible, "Installation did not swap the plate and weapon");
    Check(glm::length(titan::ModelPosition(mount) - setup.closedPivot) < 1e-8, "Wrong closed pivot");

    gun.OrderExtension(true);
    gun.Step(1, 1, 1);
    pose();
    Check(gun.Extension() == 0.5 && !gun.Extended() && gun.TraverseDegrees() == 0,
          "The weapon turned or exposed a feed before it was extended");
    Check(glm::length(titan::ModelPosition(mount) - glm::mix(setup.closedPivot, setup.openPivot, 0.5)) < 1e-8,
          "Extension did not follow the authored linear trajectory");
    Check(gun.ElevationDegrees() == std::lerp(setup.closedElevation, setup.restElevation, 0.5),
          "Elevation did not follow extension");
    gun.Step(1, 1, 1);
    Check(gun.Extended(), "The extended weapon did not expose its feeds");
    gun.ToggleInstallation();
    Check(gun.Installed(), "An extended weapon was removed");
    gun.Step(1, 1, 30);
    Check(gun.TraverseDegrees() == setup.traverseLimits.y && gun.ElevationDegrees() == setup.elevationLimits.y,
          "The weapon exceeded an authored aim limit");

    gun.OrderExtension(false);
    gun.Step(-1, -1, 1);
    Check(gun.Extension() == 1 && gun.TraverseDegrees() > 0, "Retraction started before alignment");
    for (int frame = 0; frame < 1800; ++frame) gun.Step(1, 1, 1.0 / 60.0);
    Check(gun.Extension() == 0 && gun.TraverseDegrees() == 0 && !gun.Extended(),
          "The weapon did not retract or left a feed active");
    gun.ToggleInstallation();
    pose();
    Check(plate.visible && !mount.visible && !cradle.visible, "Removing the weapon did not restore its plate");
}

// The muzzle has to be the middle of the barrel's own end, and the direction square to that end.
void CheckMuzzle(const std::filesystem::path& models, const titan::WeaponMuzzle& muzzle) {
    constexpr double kTolerance = 0.05; // m, on barrels of 330 to 900 m
    std::string error;
    const auto model = pixie::LoadStaticGlb(models / std::filesystem::path(muzzle.partModel).filename(), error);
    if (!model) throw std::runtime_error("Could not load a weapon's model: " + error);
    Check(std::abs(glm::length(muzzle.direction) - 1.0) < 1e-5, "A barrel's direction is not a unit vector");

    const auto along = [&](const pxVec3& point) { return glm::dot(point - muzzle.positionMeters, muzzle.direction); };
    const auto aside = [&](const pxVec3& point) { return glm::length(point - muzzle.positionMeters - muzzle.direction * along(point)); };
    std::vector<pxVec3> face; // of every barrel of the weapon
    double closest = std::numeric_limits<double>::infinity();
    for (const auto& part : model->parts) {
        for (const auto& vertex : part.mesh.vertices) {
            const pxVec3 point(vertex.position);
            Check(along(point) < kTolerance, "A barrel reaches past its muzzle");
            if (along(point) < -1.0) continue;
            face.push_back(point);
            closest = std::min(closest, aside(point));
        }
    }
    // The reference barrel is the one around the muzzle. The others stand farther aside.
    std::erase_if(face, [&](const pxVec3& point) { return aside(point) > 1.5 * closest; });
    Check(face.size() >= 8, "There is no barrel at the muzzle");
    pxVec3 low = face.front(), high = face.front();
    for (const auto& point : face) {
        Check(along(point) > -kTolerance, "A barrel does not point along its direction");
        low = glm::min(low, point);
        high = glm::max(high, point);
    }
    Check(glm::length(0.5 * (low + high) - muzzle.positionMeters) < kTolerance, "A muzzle is not at the middle of its barrel");
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 3) return 2;
        const auto rig = titan::ReadTitanRigExport(ReadFile(argv[1]), ReadFile(argv[2]));
        for (const auto& gun : rig.stowedWeapons) CheckPose(gun);
        Check(rig.feeds.size() == 16, "Wrong number of camera feeds in the runtime rig");
        const auto models = std::filesystem::path(argv[1]).parent_path();
        const auto muzzles = titan::ReadWeaponMuzzles(ReadFile((models / "titan-muzzles.json").string().c_str()));
        Check(muzzles.size() == 6, "Not every weapon has a muzzle");
        for (const auto& muzzle : muzzles) CheckMuzzle(models, muzzle);
        std::cout << "The muzzles match the models. Both Titan slots, deployment, aim limits, stow alignment and camera availability passed.\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
