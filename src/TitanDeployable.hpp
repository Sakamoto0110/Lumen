#pragma once

#include "ModelPose.hpp"
#include "sim/BigGun.hpp"
#include "sim/WeaponGeometry.hpp"
#include "pixie/runtime/World.hpp"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace titan {

struct DeployableSetup {
    std::string mountModel;
    std::string cradleModel;
    std::string plateModel;
    pxVec3 openPivot{};
    pxVec3 closedPivot{};
    pxVec3 cradlePivot{};
    pxVec3 traverseAxis{};
    pxVec3 elevationAxis{};
    pxVec2 traverseLimits{};
    pxVec2 elevationLimits{};
    double restElevation{};
    double closedElevation{};

    BigGunSetup Motion() const {
        return {traverseLimits.x, traverseLimits.y, elevationLimits.x, elevationLimits.y, restElevation, closedElevation};
    }
    WeaponGeometry Geometry(const pxVec3& barrel) const {
        const auto plain = [](const pxVec3& v) { return Vector3{v.x, v.y, v.z}; };
        return {plain(openPivot), plain(traverseAxis), plain(elevationAxis), plain(barrel)};
    }
};

// The models of one big gun and its slot. The simulation owns its state; this only shows it.
class TitanDeployable {
public:
    void Bind(pixie::World& world, const pixie::StaticModelInstance3D& hull, DeployableSetup setup);
    bool Bound() const { return mount_ && cradle_ && plate_; }
    std::string_view CradleModel() const { return setup_.cradleModel; }
    std::optional<bool> DisplayVisibility(const BigGun& gun, std::string_view model) const;
    static std::string_view Status(const BigGun& gun);
    void ApplyPose(const BigGun& gun, const pxVec3& shipOrigin, const glm::dquat& shipRotation, bool exterior);

private:
    DeployableSetup setup_;
    pixie::Entity mount_;
    pixie::Entity cradle_;
    pixie::Entity plate_;
    pxVec3 plateOffset_{};
    glm::dquat plateRest_{1.0, 0.0, 0.0, 0.0};
};

struct TitanFeed {
    std::string id;
    std::string partModel;
    pxVec3 offset{};
    glm::dquat rotation{1.0, 0.0, 0.0, 0.0};
    double verticalFovDegrees{};
    bool requiresExtension = false;
    pixie::Entity part;
};

struct TitanRigExport {
    std::array<DeployableSetup, 2> stowedWeapons;
    std::vector<TitanFeed> feeds;
};

TitanRigExport ReadTitanRigExport(std::string_view weapons, std::string_view cameras);

} // namespace titan
