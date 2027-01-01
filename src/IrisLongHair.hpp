#pragma once

#include "IrisSecondaryMotion.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

namespace titan {

/// The long-hair study plays once per simulation tick. A second, lightweight
/// pose source supplies the walk on the same A09 skeleton. The head and face
/// retain the study clip. Toggling hair leaves both clocks and the path intact.
class IrisLongHair {
public:
    bool Bind(pixie::ModelInstance3D& actor, std::shared_ptr<const pixie::ModelAsset3D> gameplay = {}) {
        const auto clip = actor.FindClip("Iris | 3D controls");
        const auto neck = actor.FindNode("neck");
        if (!clip || !neck || !actor.Asset().nodes[*neck].parent) return false;
        IrisLongHair next;
        if (gameplay) {
            auto& gait = next.gait_.emplace(std::move(gameplay));
            const auto idle = gait.FindClip("Idle"), walk = gait.FindClip("Walk");
            if (!idle || !walk || !gait.Play(*walk)) return false;
            next.idle_ = *idle;
            next.walk_ = *walk;
            for (const auto name : {"pelvis", "spine", "chest",
                                    "thigh.L", "calf.L", "foot.L", "toes.L",
                                    "thigh.R", "calf.R", "foot.R", "toes.R",
                                    "clavicle.L", "upper.L", "fore.L", "hand.L",
                                    "clavicle.R", "upper.R", "fore.R", "hand.R"}) {
                const auto from = gait.FindNode(name), to = actor.FindNode(name);
                if (!from || !to) return false;
                next.transfers_.emplace_back(*from, *to);
            }
        }
        if (!next.motion_.Bind(actor) || next.motion_.HairJointCount() != 186 || !actor.Play(*clip))
            return false;
        next.asset_ = &actor.Asset();
        next.neck_ = *neck;
        next.parent_ = *actor.Asset().nodes[*neck].parent;
        *this = std::move(next);
        return true;
    }

    bool Live() const { return live_; }
    pxVec3 Wind() const { return wind_; }
    const IrisSecondaryMotion& Motion() const { return motion_; }
    /// Enable the recorded comparison at the same playback time and pose.
    bool SetLive(pixie::ModelInstance3D& actor, bool enabled) {
        if (&actor.Asset() != asset_) return false;
        if (enabled == live_) return true;
        if (!actor.SetActiveNodes(enabled ? motion_.AnimationMask() : std::span<const std::uint8_t>{}))
            return false;
        live_ = enabled;
        motion_.Reset();
        actor.Advance(0);
        return Pose(actor, 0);
    }

    bool Step(pixie::ModelInstance3D& actor, pxMat4& placement, double seconds, pxVec3 playerEye) {
        if (&actor.Asset() != asset_ || !std::isfinite(seconds) || seconds < 0 ||
            !pixie::IsFinite3D(playerEye)) return false;
        const double dt = std::min(seconds, 0.25);
        // Stay east of the mirror approach, beyond the rail (z=8.03) and
        // west of the stationary companion (x=7.5). Yield to a nearby player.
        const auto position = [&] {
            return pxVec3(6.45 + 0.35 * std::sin(phase_), 4.0, 9.67 + 0.95 * std::cos(phase_));
        };
        const auto relative = playerEye - position();
        const double distance = std::hypot(relative.x, relative.z);
        if (distance < 0.90) waiting_ = true;
        if (distance > 1.16) waiting_ = false;
        if (gait_) {
            const double speed = waiting_ ? 0.0 : 1.16;
            phase_ = std::fmod(phase_ + dt * speed, 2.0 * std::numbers::pi);
            const double dx = 0.35 * std::cos(phase_), dz = -0.95 * std::sin(phase_);
            heading_ = std::atan2(dx, dz);
            const auto clip = waiting_ ? idle_ : walk_;
            if (gait_->Clip() != clip && !gait_->Play(clip, true, 0.16)) return false;
            const double rate = waiting_ ? 1.0 : std::hypot(dx, dz) * speed / 1.6;
            gait_->Advance(rate * dt);
        }
        const auto feet = position();
        const auto delta = playerEye - feet;
        const double toward = std::atan2(delta.x, delta.z);
        const double turn = std::remainder(toward - heading_, 2.0 * std::numbers::pi);
        const double target = distance < 3.2 ? std::clamp(turn, -0.54, 0.54) : 0.0;
        gaze_ += std::clamp(target - gaze_, -dt * 3.1, dt * 3.1);
        const auto facing = glm::angleAxis(heading_, pxVec3(0, 1, 0));
        placement = placement_ = pixie::Transform3D{feet, facing, pxVec3(1.0)}.Matrix();

        actor.Advance(seconds);
        // Independent world gusts with calm intervals. A pedestrian passing
        // nearby also displaces air, so the response depends on actual input.
        const double t = actor.Time();
        const double burst = glm::smoothstep(0.15, 0.85, std::sin(t * 1.37 - 0.8));
        wind_ = pxVec3(8.0 * std::cos(t * 0.84), 0.6 * std::sin(t * 3.1), 4.2 * std::sin(t * 1.71)) * burst;
        if (lastEye_ && dt > 1e-6 && seconds <= 0.25 && distance < 1.8) {
            const auto drift = (playerEye - *lastEye_) / dt;
            const auto speed = glm::length(drift);
            if (speed < 6.0) wind_ += drift * (1.8 - distance);
        }
        lastEye_ = playerEye;
        return Pose(actor, seconds);
    }

private:
    bool Pose(pixie::ModelInstance3D& actor, double seconds) {
        for (const auto& [from, to] : transfers_) actor.Edit(to).local = gait_->Pose(from).local;
        if (gait_) actor.Rebuild();
        // Apply the same player-driven neck rotation in the recorded comparison.
        const auto parent = glm::normalize(glm::quat_cast(glm::dmat3(actor.World(parent_))));
        const auto yaw = glm::angleAxis(gaze_, pxVec3(0, 1, 0));
        auto& neck = actor.Edit(neck_).local.rotation;
        neck = glm::normalize(glm::conjugate(parent) * yaw * parent * neck);
        if (live_) return motion_.Step(actor, placement_, seconds, wind_);
        actor.Rebuild();
        return true;
    }

    const pixie::ModelAsset3D* asset_ = nullptr;
    IrisSecondaryMotion motion_;
    std::optional<pixie::ModelInstance3D> gait_;
    std::vector<std::pair<std::size_t, std::size_t>> transfers_;
    std::size_t idle_ = 0, walk_ = 0, neck_ = 0, parent_ = 0;
    pxMat4 placement_{1.0};
    std::optional<pxVec3> lastEye_;
    pxVec3 wind_{0.0};
    double phase_ = 0, heading_ = -std::numbers::pi / 2.0, gaze_ = 0;
    bool live_ = true, waiting_ = false;
};

} // namespace titan
