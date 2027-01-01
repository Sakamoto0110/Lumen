#pragma once

#include "ModelPose.hpp"
#include "WeaponMuzzles.hpp"
#include "sim/ShipSimulation.hpp"
#include "WeaponBindings.hpp"

#include "pixie/runtime/StaticModel3D.hpp"
#include "pixie/runtime/World.hpp"

#include <glm/gtc/quaternion.hpp>

#include <optional>

namespace titan {

// The two main mounts use the existing Titan study. The front mounts have no
// mass study yet; proportional reference loads are temporary game tuning. All four turn all the way
// round: at their lowest elevation the barrels clear the hull by 27 degrees at every angle.
//
// A mount is built for every gun that fits on it, motors included. The guns that are not there yet only take their weight off.
inline bool IsMainTurret(const WeaponBinding& binding) { return binding.mostGuns > 1; }

inline AxisSetup TraverseSetup(const WeaponBinding& binding) {
    const double scale = std::max(1, binding.mostGuns) / 3.0;
    const double missing = std::max(0, binding.mostGuns - binding.gunCount);
    const double fullMass = titan_asset::kTraverseMassKg * scale;
    return {fullMass - missing * titan_asset::kGunMassKg,
            titan_asset::kTraverseInertia * scale - missing * titan_asset::kGunTraverseInertia,
            titan_asset::kTraversePowerWatts * scale, titan_asset::kTraverseTorque * scale,
            188.0, titan_asset::kTurretReduction, 0.8, -180.0, 180.0, fullMass};
}

inline AxisSetup ElevationSetup(const WeaponBinding& binding) {
    const auto inertia = [](int guns) { return std::max(1, guns) * titan_asset::kGunMassKg * 560.0 * 560.0 / 3.0; };
    const double ratio = inertia(binding.mostGuns) / titan_asset::kTraverseInertia;
    return {std::max(1, binding.gunCount) * titan_asset::kGunMassKg, inertia(binding.gunCount), titan_asset::kTraversePowerWatts * ratio,
            titan_asset::kTraverseTorque * ratio, 34.0, titan_asset::kTurretReduction,
            0.65, -30.0, 25.0, std::max(1, binding.mostGuns) * titan_asset::kGunMassKg};
}

inline MountSetup SetupOf(const WeaponBinding& binding) {
    // A main turret keeps six rounds in its turntable, as the ammunition design says. The front guns' small
    // magazine has no number yet.
    const bool main = IsMainTurret(binding);
    return {TraverseSetup(binding), ElevationSetup(binding), {}, {binding.gunCount, main ? 6 : 2, main ? 1800 : 24}};
}

inline MountSetup SetupOf(WeaponBinding binding, int guns) {
    binding.gunCount = guns;
    return SetupOf(binding);
}

struct CameraFocus {
    pxVec3 position;
    pxVec3 target;
};

// The models of one mount. The simulation owns its motion; this only poses what it is told.
class WeaponMount {
public:
    explicit WeaponMount(const WeaponBinding& binding) : binding_(binding) {}

    void Observe(pixie::Entity entity, const pixie::StaticModelInstance3D& model) {
        if (model.model == binding_.traverseModel) {
            if (traverseModel_) invalid_ = true;
            else traverseModel_ = entity;
        } else if (model.model == binding_.elevationModel) {
            if (elevationModel_) invalid_ = true;
            else elevationModel_ = entity;
        } else if (!binding_.outerGunsModel.empty() && model.model == binding_.outerGunsModel) {
            outerGuns_ = entity;
        }
    }

    void BindToHull(const pixie::StaticModelInstance3D& hull) {
        const auto traverseAxis = UnitAxis(binding_.traverseAxis);
        const auto elevationAxis = UnitAxis(binding_.elevationAxis);
        if (!traverseAxis || !elevationAxis) {
            invalid_ = true;
            return;
        }
        if (invalid_ || !traverseModel_ || !elevationModel_) return;

        const auto& traverse = traverseModel_.Get<pixie::StaticModelInstance3D>();
        const auto& elevation = elevationModel_.Get<pixie::StaticModelInstance3D>();
        const glm::dquat inverseHull = glm::conjugate(ModelRotation(hull));
        const glm::dquat restTraverse = ModelRotation(traverse);
        const glm::dquat inverseTraverse = glm::conjugate(restTraverse);
        traverseOffset_ = inverseHull * (ModelPosition(traverse) - ModelPosition(hull));
        traverseRest_ = inverseHull * restTraverse;
        elevationOffset_ = inverseTraverse * (ModelPosition(elevation) - ModelPosition(traverse));
        elevationRest_ = inverseTraverse * ModelRotation(elevation);
        traverseAxis_ = *traverseAxis;
        elevationAxis_ = *elevationAxis;
        bound_ = true;
    }

    bool Bound() const { return bound_ && traverseModel_ && elevationModel_; }
    bool Invalid() const { return invalid_; }
    bool TakesGuns() const { return Bound() && outerGuns_; } // whether the game can change how many it has
    const WeaponBinding& Binding() const { return binding_; }

    void ApplyPose(const Mount& mount, const pxVec3& shipOrigin, const glm::dquat& shipRotation) {
        if (!Bound()) return;
        const pxVec3 traversePivot = shipOrigin + shipRotation * traverseOffset_;
        const glm::dquat traverseRotation = shipRotation * traverseRest_ *
            glm::angleAxis(mount.traverse.Angle(), traverseAxis_);
        const pxVec3 elevationPivot = traversePivot + traverseRotation * elevationOffset_;
        const glm::dquat elevationRotation = traverseRotation *
            glm::angleAxis(mount.elevation.Angle(), elevationAxis_) * elevationRest_;
        SetModelPose(traverseModel_.Get<pixie::StaticModelInstance3D>(), traversePivot, traverseRotation);
        auto& elevation = elevationModel_.Get<pixie::StaticModelInstance3D>();
        SetModelPose(elevation, elevationPivot, elevationRotation);
        if (!outerGuns_) return;
        // One gun stands in the middle, two on the sides, and three take every place. All of them share the pivot.
        const auto guns = mount.guns.Barrels().size();
        auto& outer = outerGuns_.Get<pixie::StaticModelInstance3D>();
        SetModelPose(outer, elevationPivot, elevationRotation);
        elevation.visible = guns != 2;
        outer.visible = guns > 1;
    }

    // The weapon as the simulation sees it, in the hull's axes, once its models are bound.
    std::optional<WeaponGeometry> Geometry(const WeaponMuzzle& muzzle) const {
        if (!Bound()) return std::nullopt;
        const auto plain = [](const pxVec3& v) { return Vector3{v.x, v.y, v.z}; };
        return WeaponGeometry{plain(traverseOffset_), plain(traverseRest_ * traverseAxis_), plain(traverseRest_ * elevationAxis_),
                              plain(traverseRest_ * elevationRest_ * muzzle.direction)};
    }

    std::optional<CameraFocus> Inspect(const glm::dquat& shipRotation) const {
        if (!Bound()) return std::nullopt;
        const auto& model = traverseModel_.Get<pixie::StaticModelInstance3D>();
        const pxVec3 pivot = ModelPosition(model);
        const pxVec3 outward = ModelRotation(model) * traverseAxis_;
        const double distance = IsMainTurret(binding_) ? 1550.0 : 1000.0;
        return CameraFocus{pivot + outward * distance + shipRotation * pxVec3{370.0, 420.0, 0.0},
                           pivot + outward * 160.0 + shipRotation * pxVec3{-180.0, 0.0, 0.0}};
    }

private:
    static std::optional<pxVec3> UnitAxis(const std::array<double, 3>& values) {
        const pxVec3 axis{values[0], values[1], values[2]};
        const double length = glm::length(axis);
        if (!std::isfinite(length) || length < 1e-6) return std::nullopt;
        return axis / length;
    }

    WeaponBinding binding_;
    pixie::Entity traverseModel_;
    pixie::Entity elevationModel_;
    pixie::Entity outerGuns_;
    pxVec3 traverseAxis_{};
    pxVec3 elevationAxis_{};
    pxVec3 traverseOffset_{};
    pxVec3 elevationOffset_{};
    glm::dquat traverseRest_{1.0, 0.0, 0.0, 0.0};
    glm::dquat elevationRest_{1.0, 0.0, 0.0, 0.0};
    bool invalid_ = false;
    bool bound_ = false;
};

} // namespace titan
