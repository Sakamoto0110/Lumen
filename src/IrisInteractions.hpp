#pragma once

#include "pixie/runtime/CharacterRig3D.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>

namespace titan {

/// Controls the right hand and seated foot contacts on Iris-gameplay. Sample
/// the base animation first. The stage draws the returned cup pose in metres.
class IrisInteractions {
public:
    bool Bind(const pixie::ModelInstance3D& actor) {
        IrisInteractions next;
        const auto limb = [&](pixie::TwoBoneIK3D& chain, const std::string& a,
                              const std::string& b, const std::string& c) {
            const auto root = actor.FindNode(a), middle = actor.FindNode(b), tip = actor.FindNode(c);
            if (!root || !middle || !tip) return false;
            chain.root = *root;
            chain.middle = *middle;
            chain.tip = *tip;
            const auto& nodes = actor.Asset().nodes;
            return nodes[*middle].parent == root && nodes[*tip].parent == middle &&
                   nodes[*root].rest && nodes[*middle].rest && nodes[*tip].rest;
        };
        if (!limb(next.arm_, "upper.R", "fore.R", "hand.R") ||
            !limb(next.legs_[0], "thigh.L", "calf.L", "foot.L") ||
            !limb(next.legs_[1], "thigh.R", "calf.R", "foot.R")) return false;
        if (!limb(next.lap_[0], "upper.L", "fore.L", "hand.L")) return false;
        next.lap_[1] = next.arm_;
        next.arm_.bendDirection = {-0.48, -1.0, -0.15};
        next.arm_.maximumBend = glm::radians(150.0);
        next.arm_.maximumSwing = glm::radians(155.0);
        // The two feet have distinct authored contact offsets. Sample the
        // seat-space pose once without changing the actor's playback clock.
        const auto sit = actor.FindClip("SitIdle");
        next.sitDown_ = actor.FindClip("SitDown");
        next.standUp_ = actor.FindClip("StandUp");
        auto contacts = actor;
        if (!sit || !contacts.Play(*sit)) return false;
        for (auto& leg : next.legs_) {
            leg.target = pxVec3(contacts.World(leg.tip)[3]);
            leg.maximumBend = glm::radians(145.0);
        }
        for (std::size_t i = 0; i < next.lap_.size(); ++i) {
            auto& arm = next.lap_[i];
            // Keep each rig's own hand spacing and wrist rotation. Anchor in
            // seat space so a glance does not lift either palm off the lap.
            const auto wrist = pxVec3(contacts.World(arm.tip)[3]);
            const auto knee = pxVec3(contacts.World(next.legs_[i].middle)[3]);
            arm.target = {std::lerp(wrist.x, knee.x, 0.52), wrist.y - 0.013, wrist.z};
            arm.bendDirection = pxVec3(contacts.World(arm.middle)[3] - contacts.World(arm.root)[3]);
            arm.maximumBend = glm::radians(150.0);
            arm.maximumSwing = glm::radians(155.0);
            next.lapOrientation_[i] = Rotation(contacts.World(arm.tip));
        }
        std::size_t digit = 0;
        for (const auto name : {"index.", "middle.", "ring.", "little.", "thumb."}) {
            for (int i = 1; i <= 3; ++i) {
                const auto id = actor.FindNode(name + std::to_string(i) + ".R");
                if (!id || !actor.Asset().nodes[*id].rest) return false;
                next.fingers_[digit++] = *id;
            }
        }
        next.asset_ = &actor.Asset();
        *this = next;
        return true;
    }

    bool RestHands(pixie::ModelInstance3D& actor, double weight) const {
        if (&actor.Asset() != asset_ || !std::isfinite(weight) || weight < 0 || weight > 1) return false;
        if (weight == 0 || HoldingCup() || reach_ > 0) return true;
        for (std::size_t i = 0; i < lap_.size(); ++i) {
            auto arm = lap_[i];
            arm.weight = weight;
            if (!pixie::SolveTwoBoneIK3D(actor, arm)) return false;
            Orient(actor, arm, lapOrientation_[i], weight);
            actor.Rebuild();
        }
        return true;
    }

    bool CupVisible() const { return visible_; }
    bool HoldingCup() const { return grip_.Socket().has_value(); }
    const pxMat4& CupWorld() const { return cup_; }
    /// Place a loose cup on the set before the first interaction.
    bool PlaceCup(pxVec3 worldCenter) {
        if (HoldingCup() || !pixie::IsFinite3D(worldCenter)) return false;
        cup_ = glm::translate(pxMat4(1.0), worldCenter);
        visible_ = true;
        return true;
    }

    bool Step(pixie::ModelInstance3D& actor, const pxMat4& modelToWorld, double seconds,
              bool seated, bool reachHeld, bool supplyCup=true) {
        if (&actor.Asset() != asset_ || !std::isfinite(seconds) || seconds < 0 ||
            !(glm::determinant(glm::dmat3(modelToWorld)) > 0)) return false;
        for (int i = 0; i < 4; ++i)
            if (!pixie::IsFinite3D(pxVec3(modelToWorld[i])) ||
                modelToWorld[i].w != (i == 3 ? 1.0 : 0.0)) return false;

        if (seated && supplyCup && !visible_) {
            // Leave the arm's swept path clear while sitting down and rising.
            cup_ = glm::translate(modelToWorld, pxVec3(-0.40, 0.84, 0.265));
            visible_ = true;
        }

        // StandUp still uses the seat origin. Once the root moves back to
        // standing space, retire the old targets immediately to avoid sliding.
        const auto clip = actor.Clip();
        const bool changingSeat = clip && (clip == sitDown_ || clip == standUp_);
        plant_ = seated || changingSeat ? Ramp(plant_, true, seconds / 0.20) : 0.0;
        if (plant_ > 0) {
            for (auto& leg : legs_) {
                const auto level = Rotation(actor.World(leg.tip));
                leg.bendDirection = pxVec3(actor.World(leg.middle)[3] - actor.World(leg.root)[3]);
                leg.weight = Ease(plant_);
                if (!pixie::SolveTwoBoneIK3D(actor, leg)) return false;
                // Compensate for the knee change so the animated sole stays flat.
                Orient(actor, leg, level, 1.0);
                actor.Rebuild();
            }
        }

        // Release before blending back to the walk or seated FK pose. The cup
        // keeps the exact last rendered pose even if the actor moves this tick.
        if (HoldingCup() && !reachHeld) cup_ = grip_.Release();
        const bool reaching = reachHeld && visible_ && (!changingSeat || HoldingCup());
        reach_ = Ramp(reach_, reaching, seconds / 0.35);
        if (reach_ == 0) return true;

        const auto shoulder = pxVec3(actor.World(arm_.root)[3]);
        if (HoldingCup()) {
            lift_ = Ramp(lift_, true, seconds / 0.26);
            const double lifted = Ease(lift_);
            wrist_ = glm::mix(contact_, carry_, lifted);
            wrist_.y += 0.24 * lifted * (1.0 - lifted);
        } else if (reaching) {
            const auto center = pxVec3(glm::inverse(modelToWorld) * cup_[3]);
            wrist_ = center - Palm() * gripOffset_ - shoulder;
            wrist_.y += 0.38 * reach_ * (1.0 - reach_);
        }
        arm_.target = shoulder + wrist_;
        arm_.weight = Ease(reach_);
        const auto result = pixie::SolveTwoBoneIK3D(actor, arm_);
        if (!result) return false;
        Orient(actor, arm_, Palm(), arm_.weight);

        const bool contact = reaching && reach_ == 1 && glm::length(result->reached - arm_.target) < 0.001;
        curl_ = Ramp(curl_, contact || HoldingCup(), seconds / 0.12);
        CurlFingers(actor);
        actor.Rebuild();
        if (!HoldingCup() && contact) {
            // Palm +Y points along the fingers, +Z into the cylinder. Keep
            // the cup upright with a fixed local wrist-to-cup transform.
            const pixie::BoneSocket3D socket{"cup.R", arm_.tip,
                {gripOffset_, glm::conjugate(Palm()), pxVec3(1.0)}};
            if (!grip_.Attach(actor, socket, modelToWorld)) return false;
            contact_ = wrist_;
            lift_ = 0;
        }
        if (HoldingCup()) {
            if (!grip_.Update(actor, modelToWorld)) return false;
            cup_ = grip_.World();
        }
        return true;
    }

private:
    static double Ramp(double value, bool up, double amount) {
        return std::clamp(value + (up ? amount : -amount), 0.0, 1.0);
    }
    static double Ease(double value) { return value * value * (3.0 - 2.0 * value); }
    static glm::dquat Rotation(const pxMat4& transform) {
        glm::dmat3 axes(transform);
        for (int i = 0; i < 3; ++i) axes[i] = glm::normalize(axes[i]);
        return glm::normalize(glm::quat_cast(axes));
    }
    static glm::dquat Palm() {
        // Cyclic permutation of the right hand's local axes to model Y, Z, X.
        return {0.5, 0.5, 0.5, 0.5};
    }
    static void Orient(pixie::ModelInstance3D& actor, const pixie::TwoBoneIK3D& limb,
                       glm::dquat target, double weight) {
        auto& local = actor.Edit(limb.tip).local.rotation;
        const auto desired = glm::conjugate(Rotation(actor.World(limb.middle))) * target;
        local = glm::normalize(glm::slerp(local, desired, weight));
    }
    void CurlFingers(pixie::ModelInstance3D& actor) const {
        if (curl_ == 0) return;
        constexpr std::array curl{0.28, 0.63, 0.56};
        constexpr std::array thumb{0.80, 0.37, 0.18};
        const double blend = Ease(curl_);
        for (std::size_t i = 0; i < fingers_.size(); ++i) {
            auto& local = actor.Edit(fingers_[i]).local.rotation;
            const auto angle = (i < 12 ? curl : thumb)[i % 3] * blend;
            if (i == 12) local *= glm::angleAxis(0.64 * blend, pxVec3(0, 0, 1));
            local = glm::normalize(local * glm::angleAxis(angle, pxVec3(1, 0, 0)));
        }
    }

    const pixie::ModelAsset3D* asset_ = nullptr;
    std::array<pixie::TwoBoneIK3D, 2> legs_{}, lap_{};
    std::array<glm::dquat, 2> lapOrientation_{};
    std::optional<std::size_t> sitDown_, standUp_;
    pixie::TwoBoneIK3D arm_;
    std::array<std::size_t, 15> fingers_{};
    pixie::BoneAttachment3D grip_;
    pxMat4 cup_{1.0};
    pxVec3 gripOffset_{0.0, 0.062, 0.047};
    pxVec3 carry_{-0.091, -0.135, 0.241};
    pxVec3 wrist_{0.0}, contact_{0.0};
    double plant_ = 0, reach_ = 0, lift_ = 0, curl_ = 0;
    bool visible_ = false;
};

} // namespace titan
