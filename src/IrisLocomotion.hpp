#pragma once

#include "pixie/runtime/CharacterCamera3D.hpp"
#include "pixie/runtime/CharacterRig3D.hpp"
#include "pixie/runtime/TurnInPlace3D.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace titan {

/// The bridge maps authored Iris tracks to the runtime's heading and contact
/// solvers. A legacy actor has no turn set and keeps the raw motor heading.
class IrisLocomotion {
public:
    struct Foot {
        std::array<double, 3> world{};
        std::uint64_t plantId = 0;
        double slipMm = 0, angleError = 0;
        bool planted = false;
        std::array<double, 3> knee{};
    };

    bool Bind(const pixie::ModelInstance3D& actor, const nlohmann::json& mapping) {
        *this = {};
        IrisLocomotion candidate;
        try {
            if (!candidate.Load(actor, mapping.at("clips"))) return false;
        } catch (const nlohmann::json::exception&) {
            return false;
        }
        candidate.enabled_ = true;
        *this = std::move(candidate);
        return true;
    }

    bool Enabled() const { return enabled_; }
    const Foot& Contact(std::size_t side) const { return legs_.at(side).sample; }
    const pixie::TurnPose3D& Turn() const { return turn_; }
    double StrideYaw() const { return strideYaw_; }
    double BlendDuration(std::optional<std::size_t> from, std::size_t to) const {
        return enabled_ && from && tracks_[*from].travel && tracks_[to].travel &&
               tracks_[*from].strafe != tracks_[to].strafe ? lateralFade : 0.16;
    }

    // Input and travel retain the camera's heading. Only the presented pose
    // waits for the support change. Never feed the pose lag into mouse input.
    const pixie::TurnPose3D& Plan(const pixie::CharacterCameraState3D& look, double followStop,
                                 bool moving, bool seated, double seconds) {
        if (!enabled_ || seated || !initialized_) {
            planner_.Reset(look.bodyYaw);
            initialized_ = !seated;
            finishingStride_ = false;
            ResetFeet();
            turn_ = {look.bodyYaw, std::nullopt, 0};
            return turn_;
        }
        std::optional<double> intended;
        if (look.following && !look.freeLook && !look.returning) {
            const double gap = std::remainder(look.viewYaw - look.bodyYaw, 2 * std::numbers::pi);
            if (std::abs(gap) > followStop) intended = look.bodyYaw + gap - std::copysign(followStop, gap);
        }
        // When the motor stops it can still have one small follow correction
        // pending. Finish it as part of the last stride, even below the
        // stationary step threshold. A new glance still uses normal turns.
        const bool settle = finishingStride_ && !moving && !turn_.clip &&
            std::abs(std::remainder(look.bodyYaw - turn_.yaw, 2 * std::numbers::pi)) <= followStop &&
            std::abs(std::remainder(look.viewYaw - look.bodyYaw, 2 * std::numbers::pi)) <= 2 * followStop;
        turn_ = planner_.Update(look.bodyYaw, moving || settle, seconds, intended);
        targetYaw_ = intended.value_or(look.bodyYaw);
        finishingStride_ = moving || (settle && look.following);
        return turn_;
    }

    // Rotate the sampled stride into the motor's actual travel direction.
    // A backward clip already reverses the step. A strafe starts at +/-90
    // degrees, so only the remaining angle belongs on the hips.
    void OrientStride(pixie::ModelInstance3D& actor, pxVec2 velocity, double seconds) {
        if (!enabled_ || !initialized_ || !spine_ || !chest_) return;
        double target = 0;
        if (actor.Clip() && tracks_[*actor.Clip()].travel && glm::length(velocity) >= 0.01) {
            const double x = velocity.x, y = velocity.y;
            target = tracks_[*actor.Clip()].strafe
                ? std::atan2(x < 0 ? y : -y, std::abs(x))
                : std::atan2(y < 0 ? -x : x, std::abs(y));
        }
        // A change such as W to W+D keeps the same clip and phase. Ease the
        // extra yaw independently, including the return to the idle stance.
        strideTarget_ = target;
        const double limit = glm::radians(lateralBlend_ && strideBlend_ > 0 ? 45.0 / lateralFade : 360.0) * seconds;
        strideYaw_ += std::clamp(target - strideYaw_, -limit, limit);
        if (std::abs(strideYaw_) < 1e-7) return;
        // Use the original parent frames for all corrections. The rotations
        // share the model up axis, and cancel at the chest before gaze IK.
        const auto rotate = [&](std::size_t node, double weight) {
            const auto parent = actor.Asset().nodes[node].parent;
            const auto basis = parent ? glm::normalize(glm::quat_cast(glm::dmat3(actor.World(*parent))))
                                      : glm::dquat(1, 0, 0, 0);
            const auto yaw = glm::angleAxis(-weight * strideYaw_, pxVec3(0, 1, 0));
            auto& joint = actor.Edit(node).local;
            joint.rotation = glm::normalize(glm::conjugate(basis) * yaw * basis * joint.rotation);
            if (node == pelvis_) {
                const auto point = yaw * pxVec3(actor.World(node)[3]);
                joint.position = parent ? pxVec3(glm::inverse(actor.World(*parent)) * pxVec4(point, 1)) : point;
            }
        };
        rotate(pelvis_, 1.0);
        rotate(*spine_, -0.5);
        rotate(*chest_, -0.5);
        if (tail_) rotate(*tail_, -0.85);
        actor.Rebuild();
    }

    /// Solve contacts on a fresh sample, before arm IK, hair and skinning.
    bool Apply(pixie::ModelInstance3D& actor, const pxMat4& placement, double seconds) {
        if (!enabled_ || !initialized_) return true;
        if (!actor.Clip() || *actor.Clip() >= tracks_.size()) return false;
        const auto clip = *actor.Clip();
        const auto& track = tracks_[clip];
        const double phase = track.idle ? 0 : actor.Time() / actor.Asset().clips[clip].duration;
        const auto root = pxVec3(placement[3]);
        if (lastClip_ && glm::length(root - lastRoot_) > 0.25) ResetFeet();
        // On a gait change the new clip's stance schedule describes the fully
        // weighted pose. Let the old support ease out as the stride blends in.
        // Turn clips start and finish at the authored idle stance.
        if (lastClip_ && *lastClip_ != clip) {
            lateralBlend_ = false;
            if (track.travel || tracks_[*lastClip_].travel) {
                strideBlend_ = BlendDuration(lastClip_, clip);
                lateralBlend_ = strideBlend_ == lateralFade;
            }
        }
        strideBlend_ = std::max(0.0, strideBlend_ - seconds);
        const bool changingAxis = lateralBlend_ && strideBlend_ > 1e-6;
        if (changingAxis) SeparateLegs(actor);
        lastRoot_ = root;
        lastClip_ = clip;
        std::array<bool, 2> contact{};
        const pxMat4 toModel = glm::inverse(placement);
        double lower = 0;
        const bool redirecting = track.travel && std::abs(strideTarget_ - strideYaw_) > 1e-6;
        const auto left = pxVec3(std::cos(strideTarget_), 0, std::sin(strideTarget_));
        for (std::size_t i = 0; i < legs_.size(); ++i) {
            auto& leg = legs_[i];
            const auto ankle = pxVec3(actor.World(leg.ankle)[3]);
            // The locomotion metadata includes toe roll. A raised heel in
            // that interval is not a rigid sole contact.
            contact[i] = track.idle || (track.Support(i, phase) && (!track.travel || ankle.y <= 0.175));
            if (strideBlend_ > 1e-6 && (track.travel || track.idle))
                contact[i] = !changingAxis && leg.lock.Planted() && strideBlend_ > 0.125 && contact[i];
            // Changing diagonal mid-stance can put the old anchor across
            // the new line of travel. Keep supports with half a shoe of
            // clearance and wait for the hips to align before replanting.
            if (redirecting && !track.strafe && contact[i]) {
                const auto anchor = pxVec3(toModel * pxVec4(leg.lock.Anchor(), 1));
                contact[i] = leg.lock.Planted() && glm::dot(anchor, left) * (i ? -1 : 1) >= 0.050;
            }
            const double yaw = track.LandingCorrection(i, phase, targetYaw_ - turn_.yaw);
            if (!contact[i]) {
                if (std::abs(yaw) > 1e-6 && !AimSwing(actor, leg, yaw)) return false;
                continue;
            }
            // Record first contact on the authored floor, before a correction
            // for the other leg can shift this foot below ground.
            if (!leg.lock.Planted()) {
                const auto landing = glm::rotate(placement, yaw, pxVec3(0, 1, 0));
                if (!leg.lock.Update(actor, landing, true, 0)) return false;
            }
            const auto target = pxVec3(toModel * pxVec4(leg.lock.Anchor(), 1));
            const auto hip = pxVec3(actor.World(leg.thigh)[3]);
            const auto knee = pxVec3(actor.World(leg.calf)[3]);
            const auto reach = glm::length(hip - knee) + glm::length(knee - ankle) - 0.0002;
            const auto d = hip - target;
            lower = std::max(lower, d.y - std::sqrt(std::max(0.0, reach * reach - d.x * d.x - d.z * d.z)));
        }
        // Lower the shared pelvis just enough before either leg is solved.
        // The character motor, camera and world-space targets do not move.
        drop_ = std::min(0.085, std::max(lower, drop_ * std::exp(-seconds * 24.0)));
        if (drop_ > 1e-6) {
            const auto parent = actor.Asset().nodes[pelvis_].parent;
            const auto down = pxVec4(0, -drop_, 0, 0);
            actor.Edit(pelvis_).local.position += pxVec3(parent ? glm::inverse(actor.World(*parent)) * down : down);
            actor.Rebuild();
        }
        bool toeChanged = false;
        // The second swing of a short turn can finish before a full gait
        // release. Free the lifted shoe early enough to follow its arc.
        const bool quickRelease = !track.rootYaw.empty() || redirecting;
        for (std::size_t i = 0; i < legs_.size(); ++i) {
            auto& leg = legs_[i];
            if (!leg.lock.Update(actor, placement, contact[i], seconds, quickRelease ? 0.050 : 0.120)) return false;
            auto& sample = leg.sample;
            if (!sample.planted && leg.lock.Planted()) ++sample.plantId;
            // Iris shoes have weights on both the ankle and the toe. Hold
            // the articulated forefoot during support and restore toe roll
            // through the start of push-off.
            if (leg.toes) {
                auto& toe = actor.Edit(*leg.toes).local.rotation;
                if (leg.lock.Planted() && !sample.planted) leg.bend = toe;
                leg.hold = leg.lock.Planted() ? 1.0 : std::max(0.0, leg.hold - seconds / (quickRelease ? 0.045 : 0.065));
                if (leg.hold > 0.0) {
                    toe = glm::normalize(glm::slerp(toe, leg.bend, glm::smoothstep(0.0, 1.0, leg.hold)));
                    toeChanged = true;
                }
            }
            sample.planted = leg.lock.Planted();
            sample.slipMm = leg.lock.DriftMeters() * 1000;
            sample.angleError = leg.lock.AngleError();
            const auto point = placement * actor.World(leg.ankle)[3];
            sample.world = {point.x, point.y, point.z};
            const auto knee = placement * actor.World(leg.calf)[3];
            sample.knee = {knee.x, knee.y, knee.z};
        }
        if (toeChanged) actor.Rebuild();
        return true;
    }

private:
    struct Track {
        bool strafe = false;
        bool idle = false, travel = false;
        std::array<std::vector<std::array<double, 2>>, 2> spans;
        std::vector<double> rootYaw;

        // The last footfall is already oriented for the end of the authored
        // turn. Warp that foot in flight by the difference between the two
        // remaining arcs. Once planted, its anchor must stay fixed.
        double LandingCorrection(std::size_t side, double phase, double remaining) const {
            if (rootYaw.empty()) return 0;
            const auto& support = spans[side];
            const double lift = support[support.size() - 2][1];
            const double land = support.back()[0];
            if (phase <= lift || land <= lift) return 0;
            const double sample = std::clamp(phase, 0.0, 1.0) * static_cast<double>(rootYaw.size() - 1);
            const auto i = std::min(static_cast<std::size_t>(sample), rootYaw.size() - 2);
            const double authored = rootYaw.back() - std::lerp(rootYaw[i], rootYaw[i + 1], sample - i);
            // Further mouse travel may require another step. Do not aim the
            // current swing at a destination beyond its usable arc.
            const double limit = std::abs(rootYaw.back()) * 0.5;
            const double correction = std::remainder(authored - remaining, 2 * std::numbers::pi);
            return glm::smoothstep(lift, land, phase) * std::clamp(correction, -limit, limit);
        }
        bool Support(std::size_t side, double phase) const {
            for (const auto& [a, b] : spans[side]) {
                if (a < b ? (a <= phase && phase <= b) : (a <= phase || phase <= b)) return true;
            }
            return false;
        }
        bool Read(const nlohmann::json& phases, bool gait) {
            travel = gait;
            for (std::size_t side = 0; side < 2; ++side) {
                const auto& entries = phases.at(side == 0 ? "L" : "R");
                if (!entries.is_array() || entries.empty()) return false;
                const auto add = [&](const nlohmann::json& interval) {
                    if (!interval.is_array() || interval.size() != 2) return false;
                    const double a = interval.at(0).get<double>(), b = interval.at(1).get<double>();
                    if (!(a >= 0 && a <= 1 && b >= 0 && b <= 1) || a == b || (a == 1 && b == 0) ||
                        (!gait && (a > b || (!spans[side].empty() && a < spans[side].back()[1])))) return false;
                    spans[side].push_back({a,b});
                    return true;
                };
                if (gait) {
                    if (!add(entries)) return false;
                } else {
                    for (const auto& interval : entries) if (!add(interval)) return false;
                    if (spans[side].size() < 2 || spans[side].front()[0] != 0 || spans[side].back()[1] != 1)
                        return false;
                }
            }
            // Turns must keep at least one foot down. Running may include flight.
            if (!gait) {
                double end = 0;
                auto l = spans[0].begin(), r = spans[1].begin();
                while (l != spans[0].end() || r != spans[1].end()) {
                    const auto& span = r == spans[1].end() ||
                        (l != spans[0].end() && (*l)[0] <= (*r)[0]) ? *l++ : *r++;
                    if (span[0] > end) return false;
                    end = std::max(end, span[1]);
                }
            }
            return true;
        }
    };

    bool Load(const pixie::ModelInstance3D& actor, const nlohmann::json& clips) {
        const auto idle = actor.FindClip("Idle"), pelvis = actor.FindNode("pelvis");
        if (!idle || !pelvis) return false;
        pelvis_ = *pelvis;
        spine_ = actor.FindNode("spine");
        chest_ = actor.FindNode("chest");
        tail_ = actor.FindNode("tail.01");
        tracks_.resize(actor.Asset().clips.size());
        tracks_[*idle].idle = true;
        for (const auto name : {"Walk", "WalkBack", "Run", "RunBack", "StrafeLeft", "StrafeRight",
                                "RunStrafeLeft", "RunStrafeRight"}) {
            const auto index = actor.FindClip(name);
            if (!index) return false;
            tracks_[*index].strafe = std::string_view(name).find("Strafe") != std::string_view::npos;
            const double duration = actor.Asset().clips[*index].duration;
            if (!std::isfinite(duration) || duration <= 0 ||
                !tracks_[*index].Read(clips.at(name).at("contactPhases"), true)) return false;
        }
        std::vector<pixie::TurnClip3D> turns;
        for (std::size_t side = 0; side < 2; ++side) {
            const std::string suffix = side ? ".R" : ".L";
            const auto thigh = actor.FindNode("thigh" + suffix), calf = actor.FindNode("calf" + suffix),
                       foot = actor.FindNode("foot" + suffix);
            auto& leg = legs_[side];
            if (!thigh || !calf || !foot || !leg.lock.Bind(actor, *thigh, *calf, *foot)) return false;
            leg.thigh = *thigh;
            leg.calf = *calf;
            leg.ankle = *foot;
            leg.toes = actor.FindNode("toes" + suffix);
            for (const int size : {20, 45, 90, 180}) {
                const std::string name = (side ? "TurnRight" : "TurnLeft") + std::to_string(size);
                const auto id = actor.FindClip(name);
                if (!id) return false;
                const auto& spec = clips.at(name);
                const double duration = actor.Asset().clips[*id].duration;
                if (!tracks_[*id].Read(spec.at("contactPhases"), false)) return false;
                auto curve = spec.at("rootYawDegrees").get<std::vector<double>>();
                if (curve.size() < 3 || std::abs(curve.back() - (side ? size : -size)) > 1e-4) return false;
                for (double& angle : curve) angle = glm::radians(angle);
                tracks_[*id].rootYaw = curve;
                turns.push_back({*id, duration, std::move(curve)});
            }
        }
        return planner_.Configure(turns);
    }

    void ResetFeet() {
        for (auto& leg : legs_) {
            leg.lock.Reset();
            leg.hold = 0;
            leg.sample.planted = false;
            leg.sample.slipMm = leg.sample.angleError = 0;
        }
        lastClip_.reset();
        lateralBlend_ = false;
        drop_ = strideBlend_ = strideYaw_ = strideTarget_ = 0;
    }
    struct Leg {
        pixie::FootLock3D lock;
        std::size_t thigh = 0, calf = 0, ankle = 0;
        std::optional<std::size_t> toes;
        glm::dquat bend{1, 0, 0, 0};
        double hold = 0;
        Foot sample;
    };
    // The strafe and reverse tracks put the knees on opposite sides of
    // the travel line. Ease both thighs outward around the pelvis forward
    // axis while the clips overlap. Leave the authored endpoints alone.
    void SeparateLegs(pixie::ModelInstance3D& actor) const {
        const auto position = [&](std::size_t node) { return pxVec3(actor.World(node)[3]); };
        auto left = position(legs_[0].thigh) - position(legs_[1].thigh);
        left.y = 0;
        if (glm::dot(left, left) < 1e-8) return;
        left = glm::normalize(left);
        const auto forward = glm::cross(left, pxVec3(0, 1, 0));
        const auto ankles = position(legs_[0].ankle) - position(legs_[1].ankle);
        const auto knees = position(legs_[0].calf) - position(legs_[1].calf);
        // Iris model-space clearance divided by both legs' lever arms
        // gives the opening angle in radians. Cap it at about 12 degrees.
        const double angle = std::clamp(std::max((0.115 - glm::dot(ankles, left)) / 1.45,
                                                 (0.105 - glm::dot(knees, left)) / 0.71), 0.0, 0.21);
        if (angle == 0) return;
        const double weight = glm::smoothstep(0.0, lateralFade / 2, std::min(strideBlend_, lateralFade - strideBlend_));
        const auto basis = glm::normalize(glm::quat_cast(glm::dmat3(actor.World(pelvis_))));
        const auto axis = glm::conjugate(basis) * forward;
        for (std::size_t i = 0; i < legs_.size(); ++i) {
            auto& rotation = actor.Edit(legs_[i].thigh).local.rotation;
            rotation = glm::normalize(glm::angleAxis((i ? -angle : angle) * weight, axis) * rotation);
        }
        actor.Rebuild();
    }

    static bool AimSwing(pixie::ModelInstance3D& actor, const Leg& leg, double yaw) {
        const auto orientation = [](const pxMat4& matrix) {
            glm::dmat3 basis(matrix);
            for (int i = 0; i < 3; ++i) basis[i] = glm::normalize(basis[i]);
            return glm::normalize(glm::quat_cast(basis));
        };
        const auto rotation = glm::angleAxis(yaw, pxVec3(0, 1, 0));
        const auto ankle = actor.World(leg.ankle);
        const auto bend = pxVec3(actor.World(leg.calf)[3] - actor.World(leg.thigh)[3]);
        if (!pixie::SolveTwoBoneIK3D(actor, {leg.thigh, leg.calf, leg.ankle, rotation * pxVec3(ankle[3]), bend}))
            return false;
        const auto parent = actor.Asset().nodes[leg.ankle].parent;
        if (!parent) return false;
        actor.Edit(leg.ankle).local.rotation =
            glm::normalize(glm::conjugate(orientation(actor.World(*parent))) * rotation * orientation(ankle));
        actor.Rebuild();
        return true;
    }
    std::array<Leg, 2> legs_;
    std::vector<Track> tracks_;
    std::size_t pelvis_ = 0;
    std::optional<std::size_t> spine_, chest_, tail_;
    double strideYaw_ = 0, strideTarget_ = 0;
    static constexpr double lateralFade = 0.20;
    bool lateralBlend_ = false;
    std::optional<std::size_t> lastClip_;
    pxVec3 lastRoot_{0};
    pixie::TurnInPlace3D planner_;
    pixie::TurnPose3D turn_{};
    double drop_ = 0, strideBlend_ = 0, targetYaw_ = 0;
    bool enabled_ = false, initialized_ = false, finishingStride_ = false;
};

} // namespace titan
