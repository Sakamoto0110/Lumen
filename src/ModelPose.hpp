#pragma once

#include "pixie/runtime/StaticModel3D.hpp"

#include <glm/gtc/quaternion.hpp>

namespace titan {

inline pxVec3 ModelPosition(const pixie::StaticModelInstance3D& model) {
    return {model.x, model.y, model.z};
}

inline glm::dquat ModelRotation(const pixie::StaticModelInstance3D& model) {
    return glm::dquat(glm::radians(pxVec3{model.rotationX, model.rotationY, model.rotationZ}));
}

inline void SetModelPose(pixie::StaticModelInstance3D& model, const pxVec3& position,
                         const glm::dquat& rotation) {
    const pxVec3 degrees = glm::degrees(glm::eulerAngles(rotation));
    model.x = position.x;
    model.y = position.y;
    model.z = position.z;
    model.rotationX = degrees.x;
    model.rotationY = degrees.y;
    model.rotationZ = degrees.z;
}

} // namespace titan
