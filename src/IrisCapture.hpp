#pragma once

#include "CdcView.hpp"
#include "IrisStage.hpp"
#include "pixie/render/Screenshot.hpp"
#include "pixie/render/3d/SceneQuality3D.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>

namespace titan {

/// Opt-in, output-only photo session. The same path works in a standalone
/// game and in the development player. No camera or input state is injected.
class IrisCapture {
public:
    void Start() {
#ifdef _WIN32
        std::size_t length = 0;
        if (_wgetenv_s(&length, nullptr, 0, L"LUMEN_CAPTURE_DIR") || length < 2) return;
        std::wstring value(length, L'\0');
        if (_wgetenv_s(&length, value.data(), length, L"LUMEN_CAPTURE_DIR") || length < 2) return;
        value.resize(length - 1);
        directory_ = value;
#else
        if (const char* path = std::getenv("LUMEN_CAPTURE_DIR")) directory_ = path;
#endif
        std::error_code ec;
        if (directory_.is_absolute() && std::filesystem::is_directory(directory_, ec) &&
            std::filesystem::is_empty(directory_, ec)) trace_.open(directory_ / "frames.jsonl");
    }

    void Update(const pixie::Input& input, double seconds, bool focused) {
        if (!started_) {
            started_ = true;
            Start();
        }
        if (!trace_.is_open()) return;
        ++tick_;
        elapsed_ += seconds;
        if (!focused) return;
        if (input.WasPressed(pixie::Key::KeypadAdd)) single_ = true;
        if (input.WasPressed(pixie::Key::KeypadSubtract)) {
            until_ = elapsed_ + 6;
            next_ = elapsed_;
        }
    }

    void Record(const CdcView& view, pixie::FramebufferSize size, const IrisStage::Snapshot& actor, bool observer, bool focused,
                const pixie::SceneQuality3D& quality, bool menu, std::optional<bool> vsync, std::string_view terminal,
                double overlayMs, std::uint64_t windowFrames, nlohmann::json probe=nullptr) {
        if (!trace_.is_open()) return;
        std::string shot;
        if (single_ || (elapsed_ < until_ && elapsed_ >= next_)) {
            single_ = false;
            next_ = elapsed_ + 1.0 / 12.0 - 1e-6;
            shot = std::format("shot-{:06}.png", ++serial_);
            const auto path = directory_ / shot;
            std::error_code ec;
            if (std::filesystem::exists(path, ec) || ec || !pixie::SaveFramebufferPng(path, size)) shot.clear();
        }
        const auto& camera = view.CharacterState();
        const auto feet = view.CharacterFeet();
        const auto lens = view.CameraEye();
        const auto& district = view.District();
        auto bystanders = nlohmann::json::array();
        for (const auto& npc : actor.bridgeBystanders) {
            if (npc.model.empty()) continue;
            bystanders.push_back({{"role", npc.role}, {"model", npc.model},
                                  {"submitted", !observer && view.Active() && npc.submitted}});
        }
        auto costs=nlohmann::json::array();
        for (const auto& a:actor.skinning)
            costs.push_back({{"deformMs",a.deformMs},{"submitMs",a.submitMs},
                             {"vertices",a.vertices},{"triangles",a.triangles}});
        const double renderMs=std::chrono::duration<double,std::milli>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        nlohmann::json record{
            {"renderMs",renderMs},
            {"work",{{"actorMs",actor.actorMs},{"actors",costs},{"overlayMs",overlayMs}}},
            {"graphics", {{"menu", menu}, {"rejected", quality.rejected}, {"samples", quality.applied.samples},
                          {"vsync", vsync ? nlohmann::json(*vsync) : nlohmann::json(nullptr)},
                          {"smaa", quality.applied.smaa}, {"scale", quality.applied.scalePercent},
                          {"internal", {quality.internal.width, quality.internal.height}},
                          {"output", {size.width, size.height}}, {"maximum", {quality.maximum.width, quality.maximum.height}},
                          {"sampleCounts", quality.sampleCounts}}},
            {"frame", ++frame_}, {"tick", tick_}, {"seconds", elapsed_}, {"feet", {feet.x, feet.y, feet.z}},
            {"pace",{{"walk",view.TravelPace().Factor(false)},{"run",view.TravelPace().Factor(true)}}},
            {"room", district.Title(district.Locate(view.CharacterEye()))}, {"cameraEye", {lens.x,lens.y,lens.z}},
            {"lift", district.Elevation()}, {"riding", district.Riding()}, {"bridgeVisible", view.SeeBridge()},
            {"terminal",terminal},{"lens",district.Lens()},
            {"uniform",district.InUniform()},{"locker",district.Locker(feet)},
            {"plant",{{"rpm",district.FanSpeed()},{"angle",district.FanRotation()},
                      {"fan",district.FanSetting()},{"lights",district.GardenSetting()},
                      {"sun",district.Sun()},{"pump",district.Systems().PumpCapacity()},
                      {"reserve",district.Systems().ReserveVolume()},
                      {"station",static_cast<int>(district.Console(feet))}}},
            {"responder",{{"state",district.Crew().Title()},
                          {"center",{district.Crew().Center().x,district.Crew().Center().y,district.Crew().Center().z}},
                          {"lean",district.Crew().Lean()},{"swim",district.Crew().Swim()},
                          {"drift",district.Crew().Travel()},{"speed",district.Crew().Speed()},
                          {"load",district.Crew().PressureDrag()},{"depth",district.Crew().Depth()}}},
            {"habitat", {{"supply",district.SupplyOn()},{"liftOn",district.LiftPowered()},
                         {"ceiling",district.Systems().ToCeiling()},{"landing",district.Systems().Landing()},
                         {"door",district.Systems().Held(district.Systems().Inlet())},
                         {"doors",{district.Open(5),district.Open(6),district.Open(7)}},
                         {"head",district.Systems().Pressure(district.Systems().Inlet())},
                         {"q",district.Systems().Transfer(district.Systems().Inlet())},
                         {"deficit",district.Systems().WaterBalance()},
                         {"full",district.Systems().FullStairs()},{"inlet",int(district.Systems().Inlet())},
                         {"linked",district.Systems().Linked()},{"test",district.Systems().LampTest()},
                         {"unread",district.Systems().Unread(district.SupplyOn())},
                         {"levels",{district.Systems().Level(crew::Habitat::Commons),district.Systems().Level(crew::Habitat::Passage),
                                    district.Systems().Level(crew::Habitat::Single),district.Systems().Level(crew::Habitat::Double)}},
                         {"drill",district.Systems().Active()},{"filling",district.Systems().Filling()},
                         {"pumping",district.Systems().Pumping()},{"armed",district.Systems().Armed()},
                         {"lighting",int(district.Systems().Lighting())},{"volume",district.Systems().Volume()},
                         {"depth",district.Depth(feet)},{"submerged",view.Submerged()},{"swim",view.SwimWeight()}}},
            {"panorama", {{"open", district.Previewing()}, {"hour", district.Outlook().Hour()},
                            {"cycle", district.Outlook().Cycling()}, {"motion",district.Outlook().Motion()},
                            {"scene", district.Outlook().Landscape()}, {"blend",district.Outlook().Blend()},
                            {"lights", district.Outlook().Linked()}, {"live",district.Outlook().Live()},
                            {"angle",district.Outlook().Angle()}, {"exteriorBlend",district.Outlook().LiveBlend()},
                            {"windowFrames",windowFrames}}},
            {"bodyYaw", camera.bodyYaw}, {"viewYaw", camera.viewYaw}, {"viewPitch", camera.viewPitch},
            {"spineYaw", camera.spineYaw}, {"headYaw", camera.headYaw}, {"eyeYaw", camera.eyeYaw},
            {"headPitch", camera.headPitch},
            {"eyePitch", camera.eyePitch}, {"distance", camera.distance}, {"obstructed", camera.obstructed},
            {"resolvedDistance", camera.resolvedDistance},
            {"lensDistance", glm::distance(lens, view.CharacterEye())}, {"firstPerson", camera.firstPerson},
            {"firstPersonWeight", camera.firstPersonWeight}, {"rightShoulder", camera.rightShoulder},
            {"freeLook", camera.freeLook}, {"following", camera.following}, {"returning", camera.returning},
            {"hideHead", view.HideLocalHead()}, {"bobAmplitude", view.BobAmplitude()}, {"focused", focused},
            {"lounge",view.Lounge().Index()},{"resting",view.Lounge().Resting()},{"seatWeight",view.Lounge().Weight()},
            {"seated", view.Seated()}, {"active", view.CharacterActive() && !observer}, {"observer", observer},
            {"waveTime", actor.waveTime}, {"holdingCup", actor.holdingCup}, {"bridgeBystanders", bystanders},
            {"showcase", actor.showcase}, {"pausedNpc", actor.pausedNpc}, {"referenceTime", actor.referenceTime},
            {"playerClock", actor.playerClock}, {"companionTime", actor.companionTime}, {"armOverride", actor.armOverride}, {"gait", view.GaitClip()}, {"phase", view.GaitPhase()},
            {"advancedTurn", actor.advancedTurn}, {"turnClip", actor.turnClip}, {"poseYaw", actor.poseYaw},
            {"playerId", actor.playerId}, {"playerModel", actor.playerModel}, {"playerMapping", actor.playerMapping},
            {"strideYaw", actor.strideYaw}, {"leftKnee", actor.feet[0].knee}, {"rightKnee", actor.feet[1].knee},
            {"leftPlant", actor.feet[0].planted}, {"rightPlant", actor.feet[1].planted},
            {"leftPlantId", actor.feet[0].plantId}, {"rightPlantId", actor.feet[1].plantId},
            {"leftSlipMm", actor.feet[0].slipMm}, {"rightSlipMm", actor.feet[1].slipMm},
            {"leftFoot", actor.feet[0].world}, {"rightFoot", actor.feet[1].world},
            {"leftSlipRadians", actor.feet[0].angleError}, {"rightSlipRadians", actor.feet[1].angleError},
            {"cupHeld", view.CupHeld()}, {"screenshot", shot}
        };
        if (!probe.is_null()) record["probe"]=std::move(probe);
        trace_ << record.dump() << '\n' << std::flush;
    }

private:
    std::filesystem::path directory_;
    std::ofstream trace_;
    double elapsed_ = 0, next_ = 0, until_ = 0;
    unsigned long long tick_ = 0, frame_ = 0, serial_ = 0;
    bool single_ = false, started_ = false;
};

} // namespace titan
