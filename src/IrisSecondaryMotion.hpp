#pragma once

#include "pixie/runtime/CharacterRig3D.hpp"

#include <cstdint>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace titan {

/// Maps the gameplay and reference rigs to the same runtime simulation.
/// Keep one controller per actor. Bind once, then step after body animation
/// and IK. Both eye and reflection draws reuse the resulting skinned pose.
class IrisSecondaryMotion {
public:
    bool Bind(pixie::ModelInstance3D& actor) {
        const auto& nodes = actor.Asset().nodes;
        std::vector<std::uint8_t> animated(nodes.size(), 1);
        std::vector<pixie::SpringChain3D> chains;
        std::vector<pixie::BoneCollider3D> body;
        std::size_t guides = 0;
        std::vector<std::size_t> hairJoints;
        const auto append = [&](pixie::SpringChain3D spring) {
            for (const auto node : spring.nodes) animated[node] = 0;
            chains.push_back(std::move(spring));
        };

        // The short haircut has 22 two-link guides. The long variant has 20
        // nine-link guides and three two-link fringes. The original bob is rigid.
        for (const auto& node : nodes) {
            const std::string_view name = node.name;
            const bool longHair = name.starts_with("Long.") && name.ends_with(".01");
            const bool shortHair = name.starts_with("Hair.") && name.ends_with(".A");
            if (!longHair && !shortHair) continue;
            const auto prefix = node.name.substr(0, node.name.rfind('.') + 1);
            pixie::SpringChain3D hair;
            for (int i = 1; i <= (longHair ? 9 : 2); ++i) {
                const std::string suffix = longHair ? "0" + std::to_string(i) : (i == 1 ? "A" : "B");
                const auto index = actor.FindNode(prefix + suffix);
                if (!index) return false;
                hair.nodes.push_back(*index);
            }
            hair.tip.y = longHair ? 0.054 : 0.048;
            hair.stiffness = longHair ? 175.0 : 250.0;
            hair.damping = longHair ? 17.0 : 22.0;
            hair.gravity.y = longHair ? -2.0 : -0.8;
            hair.windScale = longHair ? 0.90 : 0.45;
            // Include the rendered lock width. Across the waist-length study's
            // shoulder and back, the 99th percentile guide offset is 23 mm.
            hair.radius = longHair ? 0.0235 : 0.008;
            hair.maximumSwing = longHair ? 1.05 : 0.54;
            ++guides;
            hairJoints.insert(hairJoints.end(), hair.nodes.begin(), hair.nodes.end());
            append(std::move(hair));
        }

        for (const auto name : {"ear.L", "ear.R"}) {
            const auto index = actor.FindNode(name);
            if (!index) return false;
            pixie::SpringChain3D ear;
            ear.nodes = {*index};
            ear.tip.y = 0.075;
            ear.stiffness = 310;
            ear.damping = 18;
            ear.gravity.y = -0.45;
            ear.windScale = 0.28;
            ear.radius = 0.007;
            ear.maximumSwing = 0.35;
            append(std::move(ear));
        }
        pixie::SpringChain3D tail;
        for (int i = 1; i <= 9; ++i) {
            const auto index = actor.FindNode("tail.0" + std::to_string(i));
            if (!index) return false;
            tail.nodes.push_back(*index);
        }
        tail.tip.y = 0.060;
        tail.stiffness = 115;
        tail.damping = 12;
        tail.gravity.y = -0.75;
        tail.windScale = 0.42;
        tail.radius = 0.020;
        tail.maximumSwing = 0.70;
        append(std::move(tail));

        // All offsets are in the local space of the named bone. A single
        // static torso collider would lag the shoulders while reaching or seated.
        const auto add = [&](std::string_view a, std::string_view b, double radius,
                             pxVec3 offsetA = pxVec3(0.0), pxVec3 offsetB = pxVec3(0.0)) {
            const auto first = actor.FindNode(a), second = actor.FindNode(b);
            if (!first || !second) return false;
            body.push_back({{*first, offsetA}, {*second, offsetB}, radius});
            return true;
        };
        if (!add("head", "head", 0.095, {0, 0.080, 0}, {0, 0.102, 0}) ||
            !add("neck", "head", 0.048) ||
            !add("pelvis", "spine", 0.081, {0, 0.100, 0}, {0, 0.018, 0}) ||
            !add("upper.L", "upper.R", 0.055)) return false;
        for (const auto side : {".L", ".R"}) {
            const std::string suffix = side;
            const double x = suffix == ".L" ? 0.044 : -0.044;
            if (!add("spine", "neck", 0.076, {x, 0, -0.006}, {x, -0.042, -0.006}) ||
                !add("clavicle" + suffix, "upper" + suffix, 0.051) ||
                !add("upper" + suffix, "fore" + suffix, 0.046) ||
                !add("fore" + suffix, "hand" + suffix, 0.036)) return false;
        }

        if (!simulation_.Bind(actor, chains, body) || !actor.SetActiveNodes(animated)) return false;
        mask_ = std::move(animated);
        guideCount_ = guides;
        hairJoints_ = std::move(hairJoints);
        return true;
    }

    bool Step(pixie::ModelInstance3D& actor, const pxMat4& modelToWorld, double seconds,
              pxVec3 wind = pxVec3(0.0)) {
        return simulation_.Step(actor, modelToWorld, seconds, wind);
    }

    void Reset() { simulation_.Reset(); }
    /// Intersect this mask with the chosen skeletal LOD before setting active nodes.
    std::span<const std::uint8_t> AnimationMask() const { return mask_; }
    std::span<const pixie::PosedBoneCollider3D> Colliders() const { return simulation_.Colliders(); }
    std::span<const pxVec3> Tips() const { return simulation_.Tips(); }
    std::size_t GuideCount() const { return guideCount_; }
    std::size_t HairJointCount() const { return hairJoints_.size(); }
    /// The joint at the start of each simulated hair segment, in Tips() order.
    std::span<const std::size_t> HairJoints() const { return hairJoints_; }

private:
    pixie::SecondaryMotion3D simulation_;
    std::vector<std::uint8_t> mask_;
    std::size_t guideCount_ = 0;
    std::vector<std::size_t> hairJoints_;
};

} // namespace titan
