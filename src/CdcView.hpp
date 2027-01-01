#pragma once

#include "CdcBinding.hpp"
#include "CdcModelBindings.hpp"
#include "CharacterControls.hpp"
#include "CrewCamera.hpp"
#include "CrewDistrict.hpp"
#include "CrewDeskLayout.hpp"
#include "CrewLounge.hpp"
#include "CrewPace.hpp"
#include "LumenScenes.hpp"
#include "ModelPose.hpp"

#include "pixie/render/3d/Camera3D.hpp"
#include "pixie/runtime/CharacterMotor3D.hpp"
#include "pixie/runtime/World.hpp"
#include "pixie/runtime/WorldView3D.hpp"

#if defined(LUMEN_HAS_EXPORTED_CDC_BINDINGS)
#include "TitanCdcBindings.hpp"
#endif
#if defined(LUMEN_HAS_CDC_WALKING)
#include "CdcCollisionAsset.hpp"
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <string_view>
#include <vector>

namespace titan {

// The CDC and external test views share the same logical World.
class CdcView {
public:
    void Build(pixie::World& world, std::size_t selected) {
        *this = CdcView{};
#if defined(LUMEN_HAS_EXPORTED_CDC_BINDINGS)
        const auto& layout = titan_asset::kCdcRoomBinding;
        room_ = scenes::Find(world, scenes::kBridge, scenes::kRoom);
        console_ = scenes::Find(world, scenes::kBridge, scenes::kConsole);
        carriage_ = scenes::Find(world, scenes::kBridge, scenes::kChair);
        if (!Available()) return;

        const auto& console = console_.Get<pixie::StaticModelInstance3D>();
        // The exported eye and standing markers are in room space. Keep them
        // relative to the authored console if its placement changes in Edit.
        const auto delta = ModelRotation(console) * glm::inverse(Quaternion(layout.consoleRotation));
        const auto place = [&](const pxVec3& point) {
            return ModelPosition(console) + delta * (point - Vector(layout.consolePosition));
        };
        std::string assetError;
        if (const auto bench = pixie::LoadModelGlb(ProjectAsset(console.model), assetError)) {
            if (auto bindings = ReadCdcModelBindings(*bench, assetError)) bindings_ = std::move(*bindings);
        }
        eye_ = place(Vector(layout.operatorPosition));
        seatedEye_ = eye_;
        operatorRotation_ = delta * Quaternion(layout.operatorRotation);
        ResetLook(operatorRotation_);
        fovDegrees_ = layout.verticalFovDegrees;
        if (layout.rail && carriage_) {
            const auto& rail = *layout.rail;
            const auto& model = carriage_.Get<pixie::StaticModelInstance3D>();
            railAxis_ = delta * glm::normalize(Vector(rail.travelAxis));
            railStops_ = rail.stopsMeters;
            railPosition_ = railStops_[1];
            carriageHome_ = ModelPosition(model);
            carriageRotation_ = ModelRotation(model);
        }

#if defined(LUMEN_HAS_CDC_WALKING)
        if (layout.standPosition) {
            standPosition_ = place(Vector(*layout.standPosition));
        } else {
            const pxVec3 seatedForward = operatorRotation_ * pxVec3{0.0, 0.0, -1.0};
            const pxVec3 backward = glm::normalize(pxVec3{-seatedForward.x, 0.0, -seatedForward.z});
            standPosition_ = pxVec3{seatedEye_.x, console.y, seatedEye_.z} + backward * 0.3;
        }
        const auto entry = scenes::Find<scenes::BridgeEntry3D>(world, scenes::kBridge, scenes::kEntry);
        if (entry && LoadCollision(world)) {
            const auto& spawn = entry.Get<scenes::BridgeEntry3D>();
            const auto facing = glm::angleAxis(glm::radians(spawn.yawDegrees), pxVec3{0, 1, 0});
            motor_.capsule.radius = 0.30;
            motor_.capsule.halfSegment = 0.60;
            Spawn({spawn.x, spawn.y, spawn.z});
            // Leave room for the follow camera behind the player at the entry
            // door. Keep the authored spawn if the lane has no supporting floor.
            const auto inside = pixie::MoveCharacter3D(*collision_, motor_, motion_, facing * pxVec3{0, 0, -1.5}, 1.0);
            if (inside.grounded && std::abs(inside.position.y - motion_.position.y) < 0.1) {
                motion_ = inside;
                eye_ = CharacterFeet() + pxVec3{0.0, kEyeHeight, 0.0};
            }
            ResetLook(facing);
            seated_ = false;
            character_.settings.verticalFovDegrees = fovDegrees_;
            character_.settings.farClip = 60.0;
            RebaseCharacter();
        }
#endif

        for (const auto& marker : titan_asset::kCdcLightBindings) {
            // The export gives the full cone; Light3D takes the half-angle.
            const float outer = static_cast<float>(std::clamp(marker.outerAngleDegrees * 0.5, 1.0, 89.0));
            lights_.push_back({.kind = pixie::LightKind3D::Spot,
                               .position = Vector(marker.position),
                               .direction = glm::normalize(Vector(marker.direction)),
                               .color = pxVec3f(Vector(marker.color)),
                               .intensity = static_cast<float>(marker.intensity),
                               .range = static_cast<float>(marker.rangeMeters),
                               .innerAngleDegrees = outer * 0.75f,
                               .outerAngleDegrees = outer});
        }
        SetSelection(selected);
#else
        (void)world;
        (void)selected;
#endif
    }

    bool Available() const { return room_ && console_; }
    bool Active() const { return active_ && Available(); }
    bool WalkAvailable() const { return collision_ != nullptr; }
    bool Walking() const { return Active() && WalkAvailable() && !seated_; }
    bool Seated() const { return Active() && seated_; }
    bool FreeCameraActive() const { return freeCamera_.has_value(); }
    bool Exploring() const { return Active() && exploring_ && !FreeCameraActive(); }
    bool CharacterActive() const { return Walking() && !FreeCameraActive(); }

    const pixie::CharacterCameraState3D& CharacterState() const { return character_.State(); }
    const pixie::CharacterCameraSettings3D& CharacterSettings() const { return character_.settings; }
    void SetSteppedTurning(bool enabled) { steppedTurning_ = enabled; }
    pxVec3 CharacterFeet() const { return motion_.position - pxVec3{0.0, kBodyHalfHeight, 0.0}; }
    pxVec3 CharacterEye() const { return eye_; }
    bool HideLocalHead() const {
        const auto& state=CharacterState();
        return state.hideHead && (state.firstPersonWeight>.001 || !district_.Enabled() || swim_>.01 ||
            glm::distance(CameraEye(),eye_)<character_.settings.hideHeadRadius+.18);
    }
    double SwimWeight() const { return swim_; }
    double SwimSpeed() const { return glm::length(walkVelocity_); }
    void SetPace(crew::Pace pace) { pace_=pace; }
    const crew::Pace& TravelPace() const { return pace_; }
    bool Swimming() const { return swim_>.5; }
    bool Submerged() const { return district_.Depth(eye_)>.026; }
    const crew::District& District() const { return district_; }
    crew::District& District() { return district_; }
    const crew::Lounge& Lounge() const { return lounge_; }
    void SetLoungeTiming(double sit,double stand,double stride) { lounge_.Timing(sit,stand,stride); }
    void BeginDistrictStep(double seconds) {
        steppedDistrict_=false;
        district_.Advance(seconds);
    }
    void FinishDistrictStep(double seconds) {
        if (steppedDistrict_ || !district_.Enabled() || !collision_) return;
        // Menus, exterior cameras and seat changes can skip the walking
        // controller. None may freeze the landing doors or the other actor.
        if (NeedsPassiveMotion()) {
            MoveCharacter({},seconds);
            if (steppedDistrict_) return;
        }
        const bool aboard=WalkAvailable() && !seated_;
        if (!aboard) district_.Systems().SetBody(0,{});
        const auto ride=district_.Step(*collision_,aboard?CharacterFeet():pxVec3(0.),seconds,false);
        if (aboard && ride!=0.) {
            motion_.position.y+=ride;
            eye_.y+=ride;
        }
    }
    pxVec3 CameraEye() const { return Camera(viewport_).Position(); }
    bool SeeBridge() const { return district_.Visible(scenes::kBridge, CameraEye()); }
    bool InBridge() const { return district_.Locate(eye_) == crew::Location::Bridge; }
    double SeatYaw() const {
        const auto forward = (atSecond_ ? second_->rotation : operatorRotation_) * pxVec3(0, 0, -1);
        return std::atan2(forward.x, -forward.z);
    }
    pxVec2 CharacterMotion() const { return walkVelocity_; } // right and forward, metres per second
    // The camera and the pose sample one phase per full left/right stride.
    // Read the authored lengths after Build, in seconds, from the active rig.
    bool SetGaitDurations(double walk, double run, double back, double left, double right) {
        const std::array durations{walk, run, back, left, right};
        for (const auto value : durations) if (!std::isfinite(value) || value <= 0) return false;
        gaitDurations_ = {walk, run, back, left, right};
        return true;
    }
    bool SetGaitDurations(double walk, double run, double back, double left, double right,
                          double runBack, double runLeft, double runRight) {
        const std::array durations{walk, run, back, left, right, runBack, runLeft, runRight};
        for (const auto value : durations) if (!std::isfinite(value) || value <= 0) return false;
        gaitDurations_ = durations;
        return true;
    }
    std::string_view GaitClip() const {
        if (glm::length(walkVelocity_) < 0.01) return "Idle";
        return kGaitClips[CurrentGait()];
    }
    double GaitPhase() const { return gaitPhase_; }
    double BobAmplitude() const { return character_.settings.bobAmplitude; }
    bool WaveStarted() const { return waveStarted_; }
    bool PauseStudy() const { return pauseStudy_; }
    bool ShowcaseStarted() const { return showcase_; }
    bool CupHeld() const { return cupHeld_; }
    void SetCupHeld(bool held) { cupHeld_ = held && Active() && !FreeCameraActive(); }

    void SuspendCharacter() {
        cupHeld_ = false;
        waveStarted_ = pauseStudy_ = showcase_ = false;
        walkVelocity_ = pxVec2{0.0};
        character_.Suspend();
    }

    bool ToggleExploration() {
        if (!Active() || !WalkAvailable()) return false;
        const bool entering = !Exploring();
        if (entering && seated_ && !ToggleSeat()) return false;
        freeCamera_.reset();
        exploring_ = entering;
        return true;
    }

    void StopExploration() { exploring_ = false; }

    bool ToggleFreeCamera() {
        if (!Active()) return false;
        if (freeCamera_) freeCamera_.reset();
        else if (Walking()) {
            freeCamera_ = CameraPose{CameraEye(), CharacterState().viewYaw, CharacterState().viewPitch};
            SuspendCharacter();
        } else freeCamera_ = CameraPose{eye_, yaw_, pitch_};
        return true;
    }

    void Fly(pxVec3 direction, double distance) {
        if (!freeCamera_) return;
        const auto forward = Forward(freeCamera_->yaw, freeCamera_->pitch);
        const pxVec3 up{0.0, 1.0, 0.0};
        const auto right = glm::normalize(glm::cross(forward, up));
        auto motion = right * direction.x + up * direction.y + forward * direction.z;
        const double length = glm::length(motion);
        if (length > 1.0) motion /= length;
        freeCamera_->eye += motion * distance;
    }

    // The other bench: where its operator's eyes are, where they stand up, and what the player bumps into there.
    struct Seat {
        pxVec3 eye{};
        glm::dquat rotation{1.0, 0.0, 0.0, 0.0};
        pxVec3 stand{};
        double fovDegrees = 60.0;
    };
    void AddSeat(const Seat& seat, const pixie::StaticModel3D* obstacle, const pixie::Transform3D& placement) {
        second_ = seat;
        if (!collision_ || !obstacle) return;
        for (const auto& part : obstacle->parts) collision_->AddStaticMesh(part.mesh, placement);
    }
    bool AtSecondSeat() const { return Seated() && atSecond_; }
    // Which bench the player is closer to, for what needs only one of them.
    bool NearSecondSeat() const {
        if (!second_) return false;
        if (Seated()) return atSecond_;
        const auto& eye = freeCamera_ ? freeCamera_->eye : eye_;
        return glm::length(eye - second_->eye) < glm::length(eye - seatedEye_);
    }
    // From one bench straight to the other, and from anywhere on foot to the second one.
    bool SwitchSeat() {
        if (!Active() || !second_ || RailMoving() || !InBridge()) return false;
        atSecond_ = !seated_ || !atSecond_;
        seated_ = true;
        Settle();
        return true;
    }
    std::optional<pixie::Ray3D> Ray(pxPoint pixel) const { return Camera(viewport_).ScreenRay(pixel); }

    bool HasRail() const { return static_cast<bool>(carriage_) && !(seated_ && atSecond_); }
    int RailStop() const { return railStop_; }
    void FrameServiceDesk(bool enabled) { frameServiceDesk_=enabled; }
    bool RailMoving() const { return static_cast<bool>(carriage_) && railPosition_ != railStops_[railStop_]; }
    void RequestRailStop(int direction) {
        if (!Seated() || !HasRail()) return;
        railStop_ = std::clamp(railStop_ + direction, 0, static_cast<int>(railStops_.size() - 1));
    }

    void TickRail(double seconds) {
        if (!RailMoving() || seconds <= 0.0 || !std::isfinite(seconds)) return;
        const double destination = railStops_[railStop_];
        const double travel = std::min(std::abs(destination - railPosition_), 1.6 * seconds);
        if (travel >= std::abs(destination - railPosition_)) railPosition_ = destination;
        else railPosition_ += std::copysign(travel, destination - railPosition_);
        MoveCarriage();
        if (seated_ && !atSecond_) eye_ = seatedEye_ + RailOffset();
    }
    bool CanSit() const { return CloseTo(standPosition_ + RailOffset()) || (second_ && CloseTo(second_->stand)); }

    bool ToggleSeat() {
        if (!Active() || !collision_ || RailMoving()) return false;
        if (seated_) {
            Spawn(atSecond_ ? second_->stand : standPosition_ + RailOffset());
            ResetLook(atSecond_ ? second_->rotation : operatorRotation_);
            pitch_ = 0.0;
            seated_ = false;
            RebaseCharacter();
        } else if (CanSit()) {
            atSecond_ = second_ && CloseTo(second_->stand);
            Settle();
            seated_ = true;
        } else {
            return false;
        }
        return true;
    }

    // Free flight, the observer and Space may own the controls. The body
    // remains inside, following the car, rising from its seat or floating.
    bool NeedsPassiveMotion() const {
        return WalkAvailable() && !seated_ &&
            (lounge_.Active() || district_.Riding() || swim_>0. ||
             (district_.Systems().Active() && CharacterFeet().y< -3.));
    }
    void DriveCharacter(const CharacterCommand& command,double seconds) {
        if (CharacterActive()) MoveCharacter(command,seconds);
    }
private:
    void MoveCharacter(const CharacterCommand& command, double seconds) {
        if (!std::isfinite(seconds) || seconds <= 0.0) return;
        character_.settings.bobAmplitude =
            std::clamp(character_.settings.bobAmplitude + 0.006 * command.adjustBob, 0.0, 0.036);
        // Sample travel intent before the motor. W must steer on the first tick,
        // even when the previous frame was a planted glance.
        const bool moving=glm::dot(command.movement,command.movement)>0;
        if (district_.Enabled() && (lounge_.Active() || command.interact))
            lounge_.Advance(CharacterFeet(),CharacterState(),district_.Depth(CharacterFeet()),
                            command.interact,moving,seconds);
        const auto look=lounge_.Look(CharacterState(),command.look,seconds);
        const bool planted = steppedTurning_ && !moving && !lounge_.Active();
        const auto startTurn = character_.settings.followStart, stopTurn = character_.settings.followStop;
        // Leave glances alone at rest. While walking, finish aligning the stride
        // with the view instead of accumulating a six-degree drift down a corridor.
        if ((moving || lounge_.Aligning()) && !look.freeLook) {
            character_.settings.followStart = .0001;
            character_.settings.followStop = 0;
        }
        const double returnHalfLife=character_.settings.returnToBody.halfLifeSeconds;
        const auto& before=character_.State();
        if(district_.Enabled() && !look.freeLook && (before.freeLook || before.returning) &&
           look.yawDelta==0. && look.pitchDelta==0. && !look.center) {
            // Limit the initial rate of a large Alt release. Keep the usual
            // near-target damping, immediate recenter and manual interruption.
            const double delta=std::max(std::abs(std::remainder(before.viewYaw-before.bodyYaw,2.*std::numbers::pi)),
                                        std::abs(before.viewPitch));
            const double step=glm::radians(232.)*seconds;
            if(delta>step) character_.settings.returnToBody.halfLifeSeconds=
                std::max(returnHalfLife,-seconds*std::numbers::ln2/std::log1p(-step/delta));
        }
        const bool updated = planted ? character_.UpdatePlanted(look, seconds) :
                                       character_.Update(look, seconds);
        character_.settings.returnToBody.halfLifeSeconds=returnHalfLife;
        character_.settings.followStart = startTurn;
        character_.settings.followStop = stopTurn;
        if (!updated) return;
        waveStarted_ = command.wave;
        if (command.outfit || (command.interact && district_.Locker(CharacterFeet()))) district_.ChangeClothes();
        pauseStudy_ = command.pauseStudy;
        showcase_ = command.showcase;
        const auto velocity = lounge_.Aligning() ? lounge_.Approach(CharacterFeet(),seconds) :
                              lounge_.Active() ? pxVec3(0.) :
                              character_.MoveDirection(command.movement) * (command.run ? kRunSpeed : kWalkSpeed);
        const auto start = motion_.position;
        double remaining = seconds;
        const double factor=moving && !lounge_.Active() ? pace_.Factor(command.run) : 1.;
        // Keep the normal maximum travel per door and capsule sweep even at 4x.
        const double topSpeed=std::max(kRunSpeed,factor*(command.run?kRunSpeed:kWalkSpeed));
        const double maxStep=kRunSpeed/(60.*topSpeed);
        // The session advances at a fixed timestep. Bound larger caller steps too.
        while (remaining > 0.0) {
            // Absorb roundoff rather than issuing an almost zero-length collision sweep.
            const double step = remaining<=maxStep*(1.+1e-10) ? remaining : maxStep;
            const auto previous = CharacterFeet();
            steppedDistrict_=true;
            const double ride = district_.Step(*collision_, previous, step, command.interact && remaining == seconds,
                                                remaining == seconds ? command.liftStop : -1);
            if (district_.Riding() || ride != 0) {
                motion_.position.y += ride;
                eye_.y += ride;
                motion_.verticalVelocity = 0;
                motion_.grounded = true;
            } else {
                const double water=district_.WaterLevel(previous);
                const double depth=water-previous.y;
                const bool afloat=depth>1.322 || (swim_>.01 && depth>.93);
                const double mix=1-std::exp(-step*(afloat?5.:7.4));
                swim_=std::lerp(swim_,afloat?1.:0.,mix);
                if (swim_<.0001) swim_=0.;
                auto motor=motor_;
                if (afloat) {
                    // A spring tracks the surface. Both the vertical motion and
                    // the horizontal stroke still sweep the full player capsule.
                    const double clock=district_.Systems().Time();
                    const double surface=water-1.403+std::sin(clock*2.41)*.038;
                    const double target=command.swimVertical<0?crew::Habitat::base+.009:
                                        district_.FloatTarget(previous,surface+(command.swimVertical>0?.191:0.));
                    motor.gravity=0;
                    const double request=std::clamp((target-previous.y)*5.12,-1.65,1.94);
                    motion_.verticalVelocity=std::lerp(motion_.verticalVelocity,request,1-std::exp(-step*8.54));
                    if (motion_.verticalVelocity>0.08 || command.swimVertical<0) motor.stepHeight=0;
                }
                const double wet=std::clamp(depth/1.25,0.,1.);
                auto adjusted=velocity*(afloat?1.:factor)*std::lerp(1.,command.run?.564:.852,wet);
                if (wet>.001) {
                    const auto flow=district_.Systems().At(previous.x,previous.z);
                    const double drift=lounge_.Active()?0.:wet*std::lerp(.045,.32,swim_);
                    adjusted.x+=drift*std::clamp(flow.vx,-2.,2.);
                    adjusted.z+=drift*std::clamp(flow.vz,-2.,2.);
                }
                motion_=pixie::MoveCharacter3D(*collision_,motor,motion_,adjusted,step);
                if (wet>.001) {
                    const auto delta=(CharacterFeet()-previous)/step;
                    district_.Systems().Wake(previous.x,previous.z,delta.x,delta.z,delta.y,swim_,step);
                    const auto at=CharacterFeet();
                    const double stroke=std::clamp(glm::length(adjusted)*.43,0.,1.)*swim_;
                    district_.Systems().SetBody(0,{at.x,at.z,std::sin(CharacterState().bodyYaw),-std::cos(CharacterState().bodyYaw),
                        .44*stroke,.181,std::max(0.,at.y-crew::Habitat::base+.619*stroke),1.704-.795*stroke});
                }
                else district_.Systems().SetBody(0,{});
                const double shift = district_.StairTransition(previous, CharacterFeet());
                motion_.position.y += shift;
                eye_.y += shift;
                if (shift!=0.) boom_.ShiftHeight(shift);
            }
            const double targetY = motion_.position.y + kEyeHeight - kBodyHalfHeight;
            const double smoothedY = eye_.y + (targetY - eye_.y) * (1.0 - std::exp(-12.0 * step));
            eye_ = {motion_.position.x, std::clamp(smoothedY, targetY - 0.15, targetY + 0.15), motion_.position.z};
            remaining -= step;
        }
        if (lounge_.Active()) eye_=lounge_.Eye(CharacterFeet()+pxVec3(0,kEyeHeight,0));
        // Base the stride on the distance the motor actually travelled. Sliding
        // along a wall changes the local gait and a full stop removes the bob.
        const auto displacement = motion_.position - start;
        walkVelocity_ = {glm::dot(displacement, character_.MoveDirection({1, 0})) / seconds,
                         glm::dot(displacement, character_.MoveDirection({0, 1})) / seconds};
        const double speed = glm::length(walkVelocity_);
        if (speed >= 0.01) {
            const auto gait = CurrentGait();
            const double stride = (gait == Run || gait >= RunBack ? kRunSpeed : kWalkSpeed) * gaitDurations_[gait];
            constexpr double period = 2.0 * std::numbers::pi;
            gaitPhase_ = std::fmod(gaitPhase_ + speed * seconds * period / stride, period);
        }
        // Dampen camera lag on the moving platform and ease it out before the
        // cutaway seam. The camera keeps its yaw, zoom, shoulder and stride phase.
        const auto follow = character_.settings.follow;
        const auto feet = CharacterFeet();
        const auto place = district_.Locate(eye_);
        const bool tight = place == crew::Location::Lift || place == crew::Location::Stairs;
        const double close = tight ? 1.0 : 0.0;
        cabinFraming_ += (close - cabinFraming_) * (1 - std::exp(-seconds * 6.));
        const double third = cabinFraming_ * (1-character_.State().firstPersonWeight);
        const double resting=lounge_.Weight()*(1-character_.State().firstPersonWeight);
        character_.settings.verticalFovDegrees = 60 + 9*third + 10*resting;
        character_.settings.targetDrop = .32 - .17 * third;
        if (place==crew::Location::Commons) {
            // Keep the lens above a nearby sofa as it tilts towards the high
            // picture. Blend the clearance in before reaching the seat.
            const double near=(1.-glm::smoothstep(3.33,5.64,std::abs(feet.x+2.371)))*
                (1.-glm::smoothstep(2.3,3.66,std::abs(std::abs(feet.z)-4.341)));
            const auto& view=CharacterState();
            const double desired=eye_.y-feet.y-1.44-.055*resting-view.distance*std::sin(view.viewPitch);
            auto& drop=character_.settings.targetDrop;
            drop=std::lerp(drop,std::min(drop,desired),near);
        }
        // Clear the center stop and workshop drawing when facing a wall display.
        const auto& pose=CharacterState();
        const double liftPanel=place==crew::Location::Lift?
            glm::smoothstep(.67,.96,-std::cos(pose.viewYaw))*glm::smoothstep(3.17,4.42,feet.z):0.;
        const double workshopWall=place==crew::Location::Workshop?
            glm::smoothstep(.66,.95,std::cos(pose.viewYaw))*glm::smoothstep(15.72,18.23,-feet.z):0.;
        // Leave a clear line through the glass beside the player's shoulder.
        // Both the user's selected shoulder and the original collision sweeps apply.
        const double mirror=place==crew::Location::Bridge?
            glm::smoothstep(.77,.97,-std::cos(pose.viewYaw))*glm::smoothstep(8.12,9.39,feet.z)*
            (1.-glm::smoothstep(.63,1.41,std::abs(feet.x-5.5))):0.;
        character_.settings.shoulderOffset = .38 + .086 * third + .72*liftPanel + .62*workshopWall + .676*mirror + .352*resting;
        if (district_.Riding()) character_.settings.follow.halfLifeSeconds = 0;
        if (district_.Enabled() && feet.z > 2.98 && feet.z < 5.81 &&
            std::min({std::abs(feet.y),std::abs(feet.y+12),std::abs(feet.y-8),std::abs(feet.y-16)}) < .32) {
            character_.settings.follow.halfLifeSeconds *= glm::smoothstep(.25,1.23,std::abs(feet.x-26.42));
        }
        character_.Resolve(CameraAnchor(viewport_), viewport_, collision_.get(), seconds, gaitPhase_, std::min(1.0, speed / kWalkSpeed));
        character_.settings.follow = follow;
        if (district_.Enabled() && place!=crew::Location::Bridge && collision_ && swim_<.01)
            boom_.Step(character_,*collision_,eye_,double(viewport_.width)/std::max(1,viewport_.height),seconds);
        else boom_.Reset();
    }

public:
    bool SetActive(bool active) {
        if (!Available()) return false;
        if (active_ == active) return true;
        active_ = active;
        if (!active_) {
            SuspendCharacter();
            freeCamera_.reset();
            StopExploration();
        }
        return true;
    }

    bool Toggle() { return SetActive(!Active()); }

    void SetSelection(std::size_t selected) {
#if defined(LUMEN_HAS_EXPORTED_CDC_BINDINGS)
        if (!Available() || selected_ == selected) return;
        selected_ = selected;
        auto& console = console_.Get<pixie::StaticModelInstance3D>();
        if (!bindings_.sockets.empty()) {
            std::string overrides = "{";
            for (const auto& socket : bindings_.sockets) {
                const auto label = ButtonLabel(socket.action);
                if (label.empty()) continue;
                if (overrides.size() > 1) overrides += ',';
                const bool chosen = socket.action == std::format("select_weapon_{}", selected + 1) ||
                                    socket.action == std::format("select_station_{}", selected + 1);
                overrides += std::format("\"{}\":{{\"occupied\":true,\"outlineVisible\":false,\"label\":\"{}\","
                                         "\"action\":\"{}\",\"tint\":{}}}", socket.id, label, socket.action,
                                         chosen ? "[0.29,0.86,0.94]" : "[0.45,0.55,0.64]");
            }
            console.slotOverrides = overrides + '}';
            return;
        }
        std::string overrides = "{";
        for (std::size_t index = 0; index < 4; ++index) {
            if (index != 0) overrides += ',';
            const auto& button = titan_asset::kCdcButtonBindings[index];
            const std::string_view tint = index == selected ? "[0.29,0.86,0.94]" : "[0.45,0.55,0.64]";
            overrides += std::format("\"{}\":{{\"occupied\":true,\"outlineVisible\":false,\"label\":\"{}\","
                                     "\"action\":\"select_weapon_{}\",\"tint\":{}}}",
                                     button.socketId, index + 1, index + 1, tint);
        }
        overrides += std::format(",\"{}\":{{\"occupied\":true,\"outlineVisible\":false,\"label\":\"VIEW\","
                                 "\"action\":\"external_view\",\"tint\":[0.42,0.64,0.8]}}}}",
                                 titan_asset::kCdcButtonBindings[4].socketId);
        console.slotOverrides = std::move(overrides);
#else
        (void)selected;
#endif
    }

    static constexpr double kMostZoom = 6.0;
    static constexpr double kZoomPerNotch = 1.25;

    // The operator leans in to read, or to press something small. What is under `toward` stays under it, and the
    // view comes back to where it was as it widens. Whatever is clicked goes through the same camera.
    void Zoom(double notches, pxPoint toward) {
        if (!Seated() || freeCamera_ || !std::isfinite(notches) || notches == 0.0) return;
        zoomTarget_ = std::clamp(zoomTarget_ * std::pow(kZoomPerNotch, notches), 1.0, kMostZoom);
        zoomToward_ = toward;
    }
    double ZoomFactor() const { return freeCamera_ ? 1.0 : zoom_; }

    void TickZoom(double seconds) {
        if (zoom_ == zoomTarget_ || seconds <= 0.0 || !std::isfinite(seconds)) return;
        const auto held = Camera(viewport_).ScreenRay(zoomToward_);
        const double next = std::lerp(std::log(zoom_), std::log(zoomTarget_), 1.0 - std::exp(-14.0 * seconds));
        zoom_ = std::exp(next);
        if (std::abs(zoom_ / zoomTarget_ - 1.0) < 0.002) zoom_ = zoomTarget_;
        if (!held) return;

        // Where to look so that the held direction falls on the same pixel. The view never rolls, so the pitch comes
        // first and the yaw after it.
        const double height = std::tan(0.5 * glm::radians(ZoomedFov()));
        const double across = (2.0 * zoomToward_.x / viewport_.width - 1.0) * height * viewport_.width / viewport_.height;
        const double up = (1.0 - 2.0 * zoomToward_.y / viewport_.height) * height;
        const double rise = held->direction.y * std::sqrt(1.0 + across * across + up * up) / std::sqrt(1.0 + up * up);
        const double pitch = std::asin(std::clamp(rise, -1.0, 1.0)) - std::atan(up);
        const double yaw = std::atan2(held->direction.x, -held->direction.z) -
                           std::atan2(across, std::cos(pitch) - up * std::sin(pitch));
        // Never past the edges of the view without zoom, which is also what brings it back.
        const double plain = std::tan(0.5 * glm::radians(Fov())), aspect = static_cast<double>(viewport_.width) / viewport_.height;
        const double sideways = std::atan(plain * aspect) - std::atan(height * aspect), upward = std::atan(plain) - std::atan(height);
        leanYaw_ = std::clamp(std::remainder(yaw - yaw_, 2.0 * std::numbers::pi), -sideways, sideways);
        leanPitch_ = std::clamp(pitch - pitch_, -upward, upward);
    }

    void Look(pxVec2 delta, double sensitivity) {
        sensitivity /= ZoomFactor();
        auto& yaw = freeCamera_ ? freeCamera_->yaw : yaw_;
        auto& pitch = freeCamera_ ? freeCamera_->pitch : pitch_;
        yaw += delta.x * sensitivity;
        pitch = std::clamp(pitch - delta.y * sensitivity, -1.48, 1.48);
    }

    pixie::WorldFrame3D Frame(pixie::FramebufferSize size) {
        if (CharacterActive() && (size.width != viewport_.width || size.height != viewport_.height)) {
            boom_.Reset();
            character_.Resolve(CameraAnchor(size), size, collision_.get(), 0.0);
        }
        viewport_ = size;
        if (district_.Enabled()) return {Camera(size).MakeView(), district_.Lighting(CameraEye())};
        pixie::Lighting3D lighting;
        // Keep the bridge uniformly lit. A lower exposure preserves the white
        // rails and the mirror frame while the overhead lamps are inactive.
        lighting.ambient = {1.16f, 1.22f, 1.29f};
        if constexpr (!kEvenLight) {
            lighting.ambient = {0.35f, 0.37f, 0.42f};
            lighting.lights = lights_;
        }
        return {Camera(size).MakeView(), lighting};
    }

    const std::vector<CdcScreenBinding>& Screens() const { return bindings_.screens; }
    pixie::FramebufferSize Viewport() const { return viewport_; }

    pxMat4 ConsoleTransform() const {
        const auto& console = console_.Get<pixie::StaticModelInstance3D>();
        pxMat4 transform = glm::mat4_cast(ModelRotation(console));
        transform[3] = pxVec4(ModelPosition(console), 1.0);
        return transform;
    }

    enum class InteractionKind { Chair, Button, Stick, Camera, Radar, Display };

    struct Interaction {
        InteractionKind kind;
        std::string action;
        pxVec2 uv{};
    };

    std::optional<Interaction> ConsoleInteraction(pxPoint cursor) const {
        if (auto button = PressedButton(cursor)) return Interaction{InteractionKind::Button, std::move(*button)};
        if (PressedStick(cursor)) return Interaction{InteractionKind::Stick, {}};
        if (const auto screen = PressedScreen(cursor)) {
            if (screen->first == "radar") return Interaction{InteractionKind::Radar, {}, screen->second};
            if (screen->first.starts_with("camera_")) return Interaction{InteractionKind::Camera, {}};
            return Interaction{InteractionKind::Display, {}};
        }
        return std::nullopt;
    }

    std::optional<Interaction> AimedInteraction() const {
        const pxPoint center{viewport_.width * 0.5, viewport_.height * 0.5};
        if (Seated()) return ConsoleInteraction(center);
        if (CanSit() && !RailMoving()) {
            const auto ray = Camera(viewport_).ScreenRay(center);
            const bool second = second_ && CloseTo(second_->stand);
            const auto chairBack = (second ? second_->eye : seatedEye_ + RailOffset()) - pxVec3{0.0, 0.35, 0.0};
            if (ray) {
                const double distance = glm::dot(chairBack - ray->origin, ray->direction);
                if (distance > 0.0 && glm::length(ray->origin + distance * ray->direction - chairBack) <= 0.42)
                    return Interaction{InteractionKind::Chair, {}};
            }
        }
        return std::nullopt;
    }

    std::optional<std::pair<std::string_view, pxVec2>> PressedScreen(pxPoint cursor) const {
        if (!Seated() || atSecond_) return std::nullopt;
        const auto ray = Camera(viewport_).ScreenRay(cursor);
        if (!ray) return std::nullopt;
        const auto placement = ConsoleTransform();
        double nearest = std::numeric_limits<double>::infinity();
        std::optional<std::pair<std::string_view, pxVec2>> hit;
        for (const auto& face : bindings_.screens) {
            const pxMat4 inverse = glm::inverse(placement * face.node.modelTransform);
            const pxVec3 origin(inverse * pxVec4(ray->origin, 1.0));
            const pxVec3 direction(inverse * pxVec4(ray->direction, 0.0));
            const pxVec3 right = Vector(face.right);
            const pxVec3 up = Vector(face.up);
            const pxVec3 normal = glm::cross(right, up);
            const double denominator = glm::dot(normal, direction);
            if (denominator >= -1e-6) continue;
            const double distance = -glm::dot(normal, origin) / denominator;
            if (distance < 0.0 || distance >= nearest) continue;
            const pxVec3 point = origin + distance * direction;
            const pxVec2 uv{0.5 + glm::dot(point, right) / face.widthMeters,
                            0.5 - glm::dot(point, up) / face.heightMeters};
            if (uv.x < 0 || uv.y < 0 || uv.x > 1 || uv.y > 1) continue;
            nearest = distance;
            hit = {face.node.id, uv};
        }
        return hit;
    }

    bool PressedStick(pxPoint cursor) const {
        if (!Seated() || atSecond_) return false;
        const auto stick = std::ranges::find_if(bindings_.controls, [](const auto& control) {
            return control.use == "turret_stick" && !control.reserved;
        });
        if (stick == bindings_.controls.end()) return false;
        const auto ray = Camera(viewport_).ScreenRay(cursor);
        if (!ray) return false;
        const pxMat4 transform = ConsoleTransform() * stick->node.modelTransform;
        const pxVec3 grip(transform * pxVec4{0, 0.18, 0, 1});
        const double distance = glm::dot(grip - ray->origin, ray->direction);
        return distance > 0.0 && glm::length(ray->origin + distance * ray->direction - grip) <= 0.065;
    }

    std::optional<std::string> PressedButton(pxPoint cursor) const {
#if defined(LUMEN_HAS_EXPORTED_CDC_BINDINGS)
        if (!Seated() || atSecond_) return std::nullopt;
        const auto ray = Camera(viewport_).ScreenRay(cursor);
        if (!ray) return std::nullopt;

        const auto& console = console_.Get<pixie::StaticModelInstance3D>();
        const auto consoleRotation = ModelRotation(console);
        const pxVec3 consolePosition = ModelPosition(console);
        if (!bindings_.sockets.empty()) {
            const pxMat4 consoleTransform = ConsoleTransform();
            std::optional<std::string> action;
            double nearest = std::numeric_limits<double>::infinity();
            for (const auto& button : bindings_.sockets) {
                if (ButtonLabel(button.action).empty()) continue;
                const pxMat4 inverse = glm::inverse(consoleTransform * button.modelTransform);
                const pxVec3 origin = pxVec3(inverse * pxVec4(ray->origin, 1));
                const pxVec3 direction = pxVec3(inverse * pxVec4(ray->direction, 0));
                if (direction.y >= -1e-6) continue;
                const double distance = (0.0115 - origin.y) / direction.y;
                if (distance < 0.0 || distance >= nearest) continue;
                const pxVec3 intersection = origin + direction * distance;
                const double halfWidth = button.shape == pixie::ButtonShape3D::Rect ? 0.030 : 0.013;
                if (std::abs(intersection.x) > halfWidth || std::abs(intersection.z) > 0.013) continue;
                action = button.action;
                nearest = distance;
            }
            return action;
        }
        std::optional<std::string> hit;
        double nearest = std::numeric_limits<double>::infinity();
        for (std::size_t index = 0; index < titan_asset::kCdcButtonBindings.size(); ++index) {
            const auto& button = titan_asset::kCdcButtonBindings[index];
            const glm::dquat basis = consoleRotation * Quaternion(button.rotation);
            const pxVec3 normal = basis * pxVec3{0.0, 1.0, 0.0};
            const pxVec3 center = consolePosition + consoleRotation * Vector(button.position) + normal * 0.0115;
            const double denominator = glm::dot(normal, ray->direction);
            if (denominator >= -1e-6) continue;
            const double distance = glm::dot(center - ray->origin, normal) / denominator;
            if (distance < 0.0 || distance >= nearest) continue;
            const pxVec3 local = glm::conjugate(basis) * (ray->origin + ray->direction * distance - center);
            if (std::abs(local.x) <= button.width * 0.5 && std::abs(local.z) <= button.depth * 0.5) {
                hit = index < 4 ? std::format("select_weapon_{}", index + 1) : "external_view";
                nearest = distance;
            }
        }
        return hit;
#else
        (void)cursor;
        return std::nullopt;
#endif
    }

private:
    bool CloseTo(const pxVec3& stand) const {
        if (!Walking()) return false;
        const pxVec3 difference = motion_.position - pxVec3{0.0, kBodyHalfHeight, 0.0} - stand;
        return std::abs(difference.y) < 0.25 && std::hypot(difference.x, difference.z) < 0.75;
    }

    // Into the chair, looking ahead.
    void Settle() {
        SuspendCharacter();
        eye_ = atSecond_ ? second_->eye : seatedEye_ + RailOffset();
        ResetLook(atSecond_ ? second_->rotation : operatorRotation_);
    }

    double Fov() const {
        if (seated_ && atSecond_) return second_->fovDegrees;
        if (!frameServiceDesk_ || !Seated() || freeCamera_ || viewport_.width<=0 ||
            viewport_.height<=0 || !HasRail()) return fovDegrees_;
        // Keep the ends of the inclined switch banks in frame on narrow
        // windows. Interpolate by actual carriage travel, never the key edge.
        const auto delta=railPosition_-railStops_[1];
        const auto range=std::abs(railStops_[delta<0.?0:2]-railStops_[1]);
        const double t=range>0.?std::clamp(std::abs(delta)/range,0.,1.):0.;
        const double aspect=double(viewport_.width)/viewport_.height;
        const double fit=std::clamp((1.79+.20*t*t*(3.-2.*t))/aspect,1.,1.62);
        return glm::degrees(2.*std::atan(fit*std::tan(glm::radians(fovDegrees_)*.5)));
    }

    pxVec3 RailOffset() const { return railAxis_ * (railPosition_ - railStops_[1]); }

    void MoveCarriage() {
        SetModelPose(carriage_.Get<pixie::StaticModelInstance3D>(), carriageHome_ + RailOffset(), carriageRotation_);
    }

    static std::string_view ButtonLabel(std::string_view action) {
        if (action.starts_with("select_weapon_") && action.size() == 15) return action.substr(14);
        if (action.starts_with("select_station_") && action.size() == 16) return action.substr(15);
        constexpr std::pair<std::string_view, std::string_view> labels[]{
            {"external_view", "VIEW"}, {"return_exterior", "VIEW"}, {"camera_weapon", "VIEW"}, {"camera_next", "NEXT"},
            {"camera_previous", "PREV"}, {"camera_main", "CAM"}, {"camera_pip", "AUX"}, {"camera_aux_toggle", "AUX"},
            {"camera_forward", "FWD"}, {"camera_aft", "AFT"}, {"camera_left", "PORT"},
            {"camera_right", "STBD"}, {"camera_dorsal", "TOP"}, {"camera_ventral", "LOW"},
            {"radar_select", "SEL"}, {"radar_clear", "CLR"}, {"radar_interrogate", "SCAN"},
            {"interrogate", "SCAN"}, {"track", "TRK"}, {"stare", "LOCK"}, {"lock_release", "REL"},
            {"weapon_deploy", "DEPLOY"}, {"weapon_install", "FIT"},
            {"weapon_extend", "EXTEND"}, {"weapon_stow", "STOW"}, {"weapon_install_dev", "DEV FIT"},
            {"systems_page_damage", "HULL"}, {"systems_page_drive", "DRIVE"},
            {"systems_page_power", "PWR"}, {"systems_page_thermal", "TEMP"}, {"thermal_quick_view", "TEMP"},
            {"alert_acknowledge", "ACK"},
        };
        for (const auto& [name, label] : labels) if (name == action) return label;
        return {};
    }

    static constexpr bool kEvenLight = true;
    static constexpr double kBodyHalfHeight = 0.90;
    static constexpr double kEyeHeight = 1.65;
    static constexpr double kWalkSpeed = crew::Pace::walk;
    static constexpr double kRunSpeed = crew::Pace::run;

    enum Gait { Walk, Run, Back, Left, Right, RunBack, RunLeft, RunRight };
    static constexpr std::array<std::string_view, 8> kGaitClips{
        "Walk", "Run", "WalkBack", "StrafeLeft", "StrafeRight", "RunBack", "RunStrafeLeft", "RunStrafeRight"};
    Gait CurrentGait() const {
        const bool fast = glm::length(walkVelocity_) > 0.5 * (kWalkSpeed + kRunSpeed);
        const bool directionalRun = fast && gaitDurations_[RunBack] > 0;
        if (std::abs(walkVelocity_.x) > std::abs(walkVelocity_.y) + 1e-5) {
            if (walkVelocity_.x < 0) return directionalRun ? RunLeft : Left;
            return directionalRun ? RunRight : Right;
        }
        if (walkVelocity_.y < 0) return directionalRun ? RunBack : Back;
        return fast ? Run : Walk;
    }

    static pxVec3 Vector(const std::array<double, 3>& values) {
        return {values[0], values[1], values[2]};
    }

    static glm::dquat Quaternion(const std::array<double, 4>& values) {
        return glm::normalize(glm::dquat{values[3], values[0], values[1], values[2]});
    }

    bool LoadCollision(pixie::World& scene) {
#if defined(LUMEN_HAS_CDC_WALKING)
        auto world = std::make_unique<pixie::CollisionWorld3D>();
        if (district_.Build(scene, *world)) {
            collision_ = std::move(world);
            return true;
        }
        std::string error;
        const auto model = pixie::DecodeStaticGlb(titan_asset::kCdcCollisionGlb, error);
        if (!model || model->parts.empty()) return false;
        for (const auto& part : model->parts) {
            if (!world->AddStaticMesh(part.mesh)) return false;
        }
        collision_ = std::move(world);
        return true;
#else
        (void)scene;
        return false;
#endif
    }

    void Spawn(const pxVec3& feet) {
        motion_ = {};
        swim_ = 0;
        motion_.position = feet + pxVec3{0.0, kBodyHalfHeight + 0.02, 0.0};
        eye_ = feet + pxVec3{0.0, kEyeHeight, 0.0};
    }

    // The capsule centre line passes through the neck. Keep the stabilized eye
    // on the face side of it as the player looks down over the chest and feet.
    pxVec3 CameraAnchor(pixie::FramebufferSize viewport) const {
        const auto& pose = character_.State();
        if (pose.firstPersonWeight <= 0) return eye_;
        const double yaw = pose.bodyYaw + pose.spineYaw + pose.headYaw;
        const pxVec3 forward{std::sin(yaw), 0, -std::cos(yaw)};
        // Lean over the neckline only in a steep downward glance. At shallower
        // angles the edge of the shirt and the moving arms stay in frame.
        const double lean = glm::smoothstep(glm::radians(66.0), glm::radians(84.0), -pose.viewPitch);
        double distance = (0.145 + 0.135 * lean) * pose.firstPersonWeight;
        if (collision_) {
            const auto& lens = character_.settings;
            const double aspect = static_cast<double>(viewport.width) / std::max(1, viewport.height);
            const double tangent = std::tan(0.5 * glm::radians(lens.verticalFovDegrees));
            const double radius = lens.nearClip * std::sqrt(1.0 + tangent * tangent * (1.0 + aspect * aspect))
                                + lens.clearance;
            if (const auto hit = collision_->SweepSphere(eye_, eye_ + distance * forward, radius))
                distance = std::max(0.0, hit->distance - 0.001);
        }
        return eye_ + distance * forward;
    }

    void RebaseCharacter() {
        boom_.Reset();
        character_.Reset(yaw_, pitch_);
        character_.Resolve(CameraAnchor(viewport_), viewport_, collision_.get(), 0.0);
        gaitPhase_ = 0.0;
    }

    double ZoomedFov() const {
        return glm::degrees(2.0 * std::atan(std::tan(0.5 * glm::radians(Fov())) / zoom_));
    }

    void ResetLook(const glm::dquat& rotation) {
        zoom_ = zoomTarget_ = 1.0;
        leanYaw_ = leanPitch_ = 0.0;
        const pxVec3 forward = rotation * pxVec3{0.0, 0.0, -1.0};
        yaw_ = std::atan2(forward.x, -forward.z);
        pitch_ = std::asin(std::clamp(forward.y, -1.0, 1.0));
    }

    struct CameraPose {
        pxVec3 eye;
        double yaw;
        double pitch;
    };

    static pxVec3 Forward(double yaw, double pitch) {
        const double horizontal = std::cos(pitch);
        return {std::sin(yaw) * horizontal, std::sin(pitch), -std::cos(yaw) * horizontal};
    }

    pixie::Camera3D Camera(pixie::FramebufferSize size) const {
        if (district_.AtDesk() && CharacterActive()) return crew::DeskLayout::Camera(size);
        const bool serviceView=CharacterActive() || (Seated() && !atSecond_ && !FreeCameraActive());
        if (district_.Lens()>=0 && serviceView) {
            const auto lens=district_.ActiveLens();
            pixie::Camera3D camera;
            camera.SetViewport(size);
            camera.LookAt(lens.eye,lens.target);
            camera.SetPerspective(lens.fov,.045,90.);
            return camera;
        }
        if (district_.Previewing() && serviceView) {
            // Leave the lower quarter clear for the wall control, including
            // on narrow viewports. Never move the character to take this shot.
            pixie::Camera3D camera;
            camera.SetViewport(size);
            const double aspect=double(size.width)/std::max(1,size.height);
            const double height=std::max(11.78,19.47/std::max(.4,aspect));
            const pxVec3 eye{4.52,-10.287-height*.119,0};
            camera.LookAt(eye,eye+pxVec3(-1,0,0));
            camera.SetPerspective(glm::degrees(2*std::atan(height/25.948)),.05,60.);
            return camera;
        }
        if (CharacterActive()) {
            auto result=character_.Camera();
            boom_.Apply(result,eye_,Forward(CharacterState().viewYaw,CharacterState().viewPitch));
            // Keep the third-person boom under low cabin fixtures and deck
            // signs as buoyancy lifts the character into the overhead space.
            if (district_.Enabled() && swim_>.001 && eye_.y<-9. && result.Position().x>14.88) {
                const auto& state=CharacterState();
                auto lens=result.Position();
                const double cabin=glm::smoothstep(.72,1.81,std::max(lens.x-29.16,-2.86-lens.z));
                const double cap=crew::Habitat::base+2.917+.272*cabin;
                const double level=district_.WaterLevel(lens);
                const double margin=eye_.y-district_.WaterLevel(eye_);
                // Keep the lens out of the thin flickering air/water boundary
                // while treading. A deliberate dive crosses it continuously.
                const double lift=std::clamp(level+.165-lens.y,0.,.32)*glm::smoothstep(-.29,.07,margin);
                const double offset=(lens.y-std::min(cap,lens.y+lift))*swim_*(1.-state.firstPersonWeight);
                if (std::abs(offset)>.0001) {
                    lens.y-=offset;
                    const auto aim=Forward(state.viewYaw,state.viewPitch)+
                        pxVec3{0.,std::clamp(offset/std::max(.65,glm::length(lens-eye_)),-.32,.74),0.};
                    result.LookAt(lens,lens+aim);
                }
            }
            // The top guard rail is below the collision sweep yet crosses the
            // lower half of the image. Retract along the already clear boom
            // inside the gallery without modifying the player's zoom setting.
            const auto boom=result.Position()-eye_;
            if (district_.Enabled() && eye_.x>12.03 && std::abs(eye_.z)<8.36 &&
                eye_.y>4.7 && eye_.y<6.98 && boom.x<-.16 && result.Position().x<12.23) {
                const double weight=glm::smoothstep(12.07,12.66,eye_.x) *
                                    (1.-glm::smoothstep(7.84,8.36,std::abs(eye_.z)));
                const double fraction=std::clamp((12.23-eye_.x)/boom.x,.05,1.);
                const auto position=eye_+boom*std::lerp(1.,fraction,weight);
                result.LookAt(position,position+Forward(CharacterState().viewYaw,CharacterState().viewPitch));
            }
            return result;
        }
        const auto pose = freeCamera_.value_or(CameraPose{eye_, yaw_ + leanYaw_, pitch_ + leanPitch_});
        pixie::Camera3D camera;
        camera.SetViewport(size);
        camera.LookAt(pose.eye, pose.eye + Forward(pose.yaw, pose.pitch));
        camera.SetPerspective(freeCamera_ ? Fov() : ZoomedFov(), 0.05, (freeCamera_ || Walking()) ? 60.0 : 30.0);
        return camera;
    }

    pixie::Entity room_;
    pixie::Entity console_;
    pixie::Entity carriage_;
    pxVec3 carriageHome_{};
    glm::dquat carriageRotation_{1, 0, 0, 0};
    pxVec3 railAxis_{};
    std::array<double, 3> railStops_{};
    int railStop_ = 1;
    bool frameServiceDesk_=false;
    double railPosition_ = 0.0;
    bool active_ = false;
    bool seated_ = true;
    bool exploring_ = false;
    std::optional<Seat> second_;
    bool atSecond_ = false;
    std::unique_ptr<pixie::CollisionWorld3D> collision_;
    crew::District district_;
    crew::Lounge lounge_;
    bool steppedDistrict_=false;
    double cabinFraming_ = 0;
    double swim_=0;
    pixie::CharacterMotor3D motor_;
    pixie::CharacterMotion3D motion_;
    pixie::CharacterCamera3D character_;
    crew::CameraBoom boom_;
    bool steppedTurning_ = false;
    pxVec2 walkVelocity_{0.0};
    crew::Pace pace_;
    std::array<double, 8> gaitDurations_{0.8, 0.6, 44.0 / 60, 44.0 / 60, 44.0 / 60};
    double gaitPhase_ = 0.0;
    bool waveStarted_ = false, pauseStudy_ = false, showcase_ = false;
    bool cupHeld_ = false;
    std::size_t selected_ = std::numeric_limits<std::size_t>::max();
    std::vector<pixie::Light3D> lights_;
    CdcModelBindings bindings_;
    pixie::FramebufferSize viewport_{1280, 720};
    pxVec3 eye_{};
    pxVec3 seatedEye_{};
    pxVec3 standPosition_{};
    glm::dquat operatorRotation_{1.0, 0.0, 0.0, 0.0};
    double fovDegrees_ = 60.0;
    double zoom_ = 1.0;
    double zoomTarget_ = 1.0;
    pxPoint zoomToward_{};
    double leanYaw_ = 0.0;
    double leanPitch_ = 0.0;
    double yaw_ = 0.0;
    double pitch_ = 0.0;
    std::optional<CameraPose> freeCamera_;
};

} // namespace titan
