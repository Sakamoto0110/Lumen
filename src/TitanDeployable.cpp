#include "TitanDeployable.hpp"
#include "LumenScenes.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace titan {
namespace {

using Json = nlohmann::json;

pxVec3 Vector(const Json& value) {
    const auto [x, y, z] = value.get<std::array<double, 3>>();
    return {x, y, z};
}

pxVec3 Axis(const Json& value) {
    const pxVec3 axis = Vector(value);
    if (glm::length(axis) < 1e-8) throw std::runtime_error("A Titan weapon axis is zero");
    return glm::normalize(axis);
}

pxVec2 Limits(const Json& value) {
    const auto [minimum, maximum] = value.get<std::array<double, 2>>();
    if (minimum >= maximum) throw std::runtime_error("Titan weapon limits must be in ascending order");
    return {minimum, maximum};
}

DeployableSetup ReadWeapon(const Json& weapon) {
    const auto& files = weapon.at("files");
    const auto& mount = weapon.at("mount");
    const auto& cradle = weapon.at("cradle");
    return {
        .mountModel = "models/" + files.at("mount").get<std::string>(),
        .cradleModel = "models/" + files.at("cradle").get<std::string>(),
        .plateModel = "models/" + weapon.at("start_plate").at("file").get<std::string>(),
        .openPivot = Vector(mount.at("pivot_open")),
        .closedPivot = Vector(mount.at("pivot_closed")),
        .cradlePivot = Vector(cradle.at("pivot")),
        .traverseAxis = Axis(mount.at("traverse_axis")),
        .elevationAxis = Axis(cradle.at("elevation_axis")),
        .traverseLimits = Limits(mount.at("traverse_deg")),
        .elevationLimits = Limits(cradle.at("elevation_limits_deg")),
        .restElevation = cradle.at("elevation_rest_deg").get<double>(),
        .closedElevation = cradle.at("elevation_closed_deg").get<double>(),
    };
}

} // namespace

void TitanDeployable::Bind(pixie::World& world, const pixie::StaticModelInstance3D& hull, DeployableSetup setup) {
    *this = {};
    setup_ = std::move(setup);
    scenes::EachSpaceModel(world, [this](pixie::Entity entity, const pixie::StaticModelInstance3D& model) {
        if (model.model == setup_.mountModel) mount_ = entity;
        if (model.model == setup_.cradleModel) cradle_ = entity;
        if (model.model == setup_.plateModel) plate_ = entity;
    });
    if (Bound()) {
        const auto& plate = plate_.Get<pixie::StaticModelInstance3D>();
        const glm::dquat inverseHull = glm::conjugate(ModelRotation(hull));
        plateOffset_ = inverseHull * (ModelPosition(plate) - ModelPosition(hull));
        plateRest_ = inverseHull * ModelRotation(plate);
    }
}

std::string_view TitanDeployable::Status(const BigGun& gun) {
    switch (gun.CurrentPhase()) {
        case BigGun::Phase::Unavailable: return "Weapon configuration pending";
        case BigGun::Phase::Empty: return "Slot empty";
        case BigGun::Phase::Stowed: return "Stowed";
        case BigGun::Phase::Extending: return "Extending";
        case BigGun::Phase::Extended: return "Extended";
        case BigGun::Phase::Aligning: return "Returning to stow alignment";
        case BigGun::Phase::Retracting: return "Retracting";
    }
    return {};
}

std::optional<bool> TitanDeployable::DisplayVisibility(const BigGun& gun, std::string_view model) const {
    if (!Bound()) return std::nullopt;
    if (model == setup_.mountModel || model == setup_.cradleModel) return gun.Installed();
    if (model == setup_.plateModel) return !gun.Installed();
    return std::nullopt;
}

void TitanDeployable::ApplyPose(const BigGun& gun, const pxVec3& shipOrigin, const glm::dquat& shipRotation, bool exterior) {
    if (!Bound()) return;
    auto& mount = mount_.Get<pixie::StaticModelInstance3D>();
    auto& cradle = cradle_.Get<pixie::StaticModelInstance3D>();
    auto& plate = plate_.Get<pixie::StaticModelInstance3D>();
    const pxVec3 pivot = glm::mix(setup_.closedPivot, setup_.openPivot, gun.Extension());
    const pxVec3 mountPosition = shipOrigin + shipRotation * pivot;
    const glm::dquat mountRotation = shipRotation * glm::angleAxis(glm::radians(gun.TraverseDegrees()), setup_.traverseAxis);
    const pxVec3 cradlePosition = mountPosition + mountRotation * (setup_.cradlePivot - setup_.openPivot);
    const glm::dquat elevation = glm::angleAxis(glm::radians(gun.ElevationDegrees() - setup_.restElevation), setup_.elevationAxis);
    SetModelPose(mount, mountPosition, mountRotation);
    SetModelPose(cradle, cradlePosition, mountRotation * elevation);
    SetModelPose(plate, shipOrigin + shipRotation * plateOffset_, shipRotation * plateRest_);
    mount.visible = cradle.visible = exterior && gun.Installed();
    plate.visible = exterior && !gun.Installed();
}

TitanRigExport ReadTitanRigExport(std::string_view weapons, std::string_view cameras) {
    TitanRigExport result;
    const auto weaponDocument = Json::parse(weapons);
    for (const auto& weapon : weaponDocument.at("guns")) {
        const auto id = weapon.at("id").get<std::string>();
        if (id == "rear_gun") result.stowedWeapons[0] = ReadWeapon(weapon);
        if (id == "top_gun") result.stowedWeapons[1] = ReadWeapon(weapon);
    }
    const auto cameraDocument = Json::parse(cameras);
    for (const auto& [file, part] : cameraDocument.at("parts").items()) {
        for (const auto& camera : part.at("cameras")) {
            const auto q = camera.at("rotation_xyzw").get<std::array<double, 4>>();
            result.feeds.push_back({
                .id = camera.at("id").get<std::string>(),
                .partModel = "models/" + file,
                .offset = Vector(camera.at("position")),
                .rotation = glm::normalize(glm::dquat{q[3], q[0], q[1], q[2]}),
                .verticalFovDegrees = camera.at("fov_deg").get<double>(),
                .requiresExtension = camera.at("visible_when") == "extended",
            });
        }
    }
    return result;
}

} // namespace titan
