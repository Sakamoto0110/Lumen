#pragma once

#include <glm/glm.hpp>
#include <initializer_list>

namespace titan {

// Bound each rigid part once in its own space. Use the animated transform
// for this draw and reject only when an entire box misses a clip plane.
struct PartBounds {
    glm::vec3 low{}, high{};
    bool empty=true;

    void Include(const glm::vec3& point) {
        low=empty ? point : glm::min(point,low);
        high=empty ? point : glm::max(point,high);
        empty=false;
    }
    bool InView(const glm::mat4& clipRows) const {
        if (empty) return true;
        const auto center=(low+high)*.5f;
        const auto radius=(high-low)*.5f;
        for (int axis=0;axis<3;++axis) {
            for (float sign : {-1.f,1.f}) {
                const auto plane=clipRows[3]+sign*clipRows[axis];
                const glm::vec3 normal(plane);
                const float support=glm::dot(glm::abs(normal),radius);
                // Keep a margin for the float operations in the vertex shader.
                const float magnitude=glm::dot(glm::abs(normal),glm::abs(center))+glm::abs(plane.w)+support;
                if (glm::dot(normal,center)+plane.w+support < -.001f-1.e-5f*magnitude) return false;
            }
        }
        return true;
    }
};

} // namespace titan
