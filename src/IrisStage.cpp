#include "IrisStage.hpp"

#include "ActorMaterials.hpp"
#include "BridgePlayer.hpp"
#include "CharacterVisibility.hpp"
#include "CdcView.hpp"
#include "CrewContacts.hpp"
#include "CrewPose.hpp"
#include "CrewUniform.hpp"
#include "OutfitBatches.hpp"
#include "IrisSecondaryMotion.hpp"
#include "IrisInteractions.hpp"
#include "IrisLocomotion.hpp"
#include "IrisCrowd.hpp"
#include "IrisShowcase.hpp"
#include "pixie/runtime/ModelInstance3D.hpp"
#include "pixie/render/gl/Gl.hpp"

#include <nlohmann/json.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <atomic>
#include <thread>
#include <filesystem>
#include <exception>
#include <execution>
#include <cmath>
#include <fstream>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace titan {
namespace {

constexpr double pi = std::numbers::pi;
constexpr std::string_view study = "assets/npcs/NPC-2.8-20261229/Depth/Iris-depth.glb";

const BridgePlayer& SelectPlayer() {
#if !defined(LUMEN_SHIPPING)
    // A development player can open a pre-workshop project. Check that
    // project's files before ProjectAsset falls back to the build checkout.
    if (std::filesystem::is_regular_file(irisPlayer.model) &&
        !std::filesystem::exists(defaultPlayer.model) && !std::filesystem::exists(defaultPlayer.mapping))
        return irisPlayer;
#endif
    return defaultPlayer;
}

// A clear section of the aft wall, to the side of the entry door and its controls.
const pixie::MirrorPlane3D mirror{{5.5, 5.18, 11.91}, {0, 0, -1}, {0, 1, 0}, 1.65, 2.2};

std::shared_ptr<const pixie::ModelAsset3D> LoadActor(std::string_view path,std::string_view uniform={}) {
    std::string error;
    auto asset = pixie::LoadModelGlb(ProjectAsset(path), error);
    if (!asset) throw std::runtime_error(std::string(path) + ": " + error);
    if (!uniform.empty()) crew::Uniform::Attach(*asset,ProjectAsset(uniform));
    crew::BatchOutfits(*asset);
    return std::make_shared<pixie::ModelAsset3D>(std::move(*asset));
}

std::size_t Clip(const pixie::ModelInstance3D& instance, std::string_view name) {
    const auto index = instance.FindClip(name);
    if (!index) throw std::runtime_error("Missing character clip " + std::string(name));
    return *index;
}

std::size_t Joint(const pixie::ModelInstance3D& instance, std::string_view name) {
    const auto index = instance.FindNode(name);
    if (!index) throw std::runtime_error("Missing character joint " + std::string(name));
    return *index;
}

pxMat4 Placement(pxVec3 feet, double yaw, double scale = irisPlayer.Scale()) {
    const auto rotation = glm::angleAxis(pi - yaw, pxVec3(0, 1, 0));
    return pixie::Transform3D{feet, rotation, pxVec3(scale)}.Matrix();
}

nlohmann::json ReadMapping(const BridgePlayer& profile) {
    std::ifstream input(ProjectAsset(profile.mapping));
    if (!input) throw std::runtime_error("Missing rig mapping " + std::string(profile.mapping));
    auto config = nlohmann::json::parse(input);
    if (profile.id != irisPlayer.id &&
        (config.at("id").get<std::string>() != profile.id || config.at("model").get<std::string>() != profile.model))
        throw std::runtime_error("Player mapping does not match the selected model");
    return config;
}

std::size_t Face(const pixie::ModelAsset3D& model) {
    for (std::size_t n = 0; n < model.nodes.size(); ++n)
        if (model.nodes[n].name.starts_with("02 ")) return n;
    throw std::runtime_error("Missing character face");
}

std::vector<float> WaveMask(const pixie::ModelInstance3D& model, const nlohmann::json& config) {
    std::vector<float> mask(model.Asset().nodes.size(), 0);
    for (const auto& [name, value] : config.at("masks").at("wave").items())
        mask[Joint(model, name)] = value.get<float>();
    return mask;
}

using Clock=std::chrono::steady_clock;

double ElapsedMs(Clock::time_point start) {
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}

struct Actor {
    explicit Actor(std::shared_ptr<const pixie::ModelAsset3D> asset) : model(std::move(asset)), materials(model.Asset()) {
        const auto& nodes = model.Asset().nodes;
        for (std::size_t node = 0; node < nodes.size(); ++node) {
            if (!nodes[node].mesh) continue;
            const auto& mesh = model.Asset().meshes.at(*nodes[node].mesh);
            const auto& name = nodes[node].name;
            const bool head = name.starts_with("01 ") || name.starts_with("02 ") ||
                name.starts_with("03 ") || name.starts_with("04 ") || name.starts_with("05 ") ||
                name.starts_with("05b ") || name.starts_with("06 ");
            for (std::size_t i = 0; i < mesh.size(); ++i)
                surfaces.push_back({node, i, head, std::make_unique<pixie::MeshBuffer3D>()});
        }
    }

    ~Actor() { for (auto& part : surfaces) part.buffer->Destroy(); }

    // Only skip skinning when the full gesture envelope is outside both views.
    bool InView(const pixie::View& view) const {
        return CharacterInView(view,placement);
    }

    struct Surface {
        std::size_t node, index;
        bool head;
        std::unique_ptr<pixie::MeshBuffer3D> buffer;
        pixie::Mesh3D scratch;
        std::vector<pxVec4f> tangents;
        bool stale=true;
    };

    struct Job {
        const pixie::ModelInstance3D& model;
        Surface& target;
        IrisStage::Snapshot::Skinning& counters;
        std::exception_ptr error;
        double deformMs=0;
    };

    // One scratch mesh for each independently animated surface. CPU workers
    // read the same frozen pose. No graphics object is touched from a worker
    // and all jobs join before another update, reload or context teardown.
    static void Flush(std::vector<Job>& jobs) {
        const auto deform=[](Job& job) noexcept {
            auto& part=job.target;
            try {
                const auto start=Clock::now();
                job.model.Deform(part.node,part.index,part.scratch,&part.tangents);
                job.deformMs=ElapsedMs(start);
            } catch (...) {
                job.error=std::current_exception();
            }
        };
        // Keep the number of parallel readers below the number of logical
        // cores. Hundreds of small clothing pieces otherwise compete with
        // the renderer for the same memory bandwidth.
        static const auto lanes=std::clamp(std::thread::hardware_concurrency()/2,1u,6u);
        if (jobs.size()>3 && lanes>1) {
            std::array<unsigned,6> tickets{};
            std::atomic_size_t next{0};
            std::for_each(std::execution::par,tickets.begin(),tickets.begin()+lanes,[&](unsigned) {
                for (;;) {
                    const auto i=next.fetch_add(1,std::memory_order_relaxed);
                    if (i>=jobs.size()) break;
                    deform(jobs[i]);
                }
            });
        } else std::for_each(jobs.begin(),jobs.end(),deform);
        for (auto& job:jobs) {
            if (job.error) std::rethrow_exception(job.error);
            auto& part=job.target;
            auto& counters=job.counters;
            counters.deformMs+=job.deformMs;
            counters.vertices+=part.scratch.vertices.size();
            const auto start=Clock::now();
            if (!part.buffer->UpdateVertices(part.scratch.vertices,part.tangents))
                throw std::runtime_error("Character pose contains invalid vertices");
            part.stale=false;
            counters.submitMs+=ElapsedMs(start);
        }
        jobs.clear();
    }

    void Append(std::vector<pixie::MeshPlacement3D>& draws,std::vector<Job>& jobs,
                bool hideHead,bool reflection,bool mainView=true) {
        for (auto& part : surfaces) {
            part.stale=part.stale || dirty;
            if (!model.Visible(part.node) || (hideHead && part.head && !reflection)) continue;
            const auto& asset = model.Asset();
            const auto& source = asset.meshes[*asset.nodes[part.node].mesh][part.index];
            auto& buffer = *part.buffer;
            if (part.stale || !buffer.IsValid()) {
                if (!buffer.IsValid() && !buffer.Create(source.mesh, source.tangents))
                    throw std::runtime_error("Character mesh upload failed");
                jobs.push_back({model,part,counters,{}});
            }
            counters.triangles+=source.mesh.triangles.size();
            auto& draw = draws.emplace_back();
            draw.mesh = &buffer;
            draw.matrix = placement;
            draw.material = &materials.At(source.material);
            draw.visibleInMain = mainView && (!hideHead || !part.head);
            draw.visibleInReflection = reflection;
        }
        dirty = false;
    }

    IrisStage::Snapshot::Skinning counters;
    pixie::ModelInstance3D model;
    ActorMaterials materials;
    pxMat4 placement{1.0};
    std::vector<Surface> surfaces;
    bool dirty = true;
};

// A hollow enamel tumbler. Its socket is at the centre of the base.
pixie::Mesh3D CupMesh() {
    pixie::Mesh3D mesh;
    constexpr unsigned segments = 32;
    const auto ring = [&](float radius, float height, float radial, float up) {
        for (unsigned i = 0; i < segments; ++i) {
            const auto theta = static_cast<float>(2.0 * pi * i / segments);
            const pxVec3f out{std::cos(theta), 0, std::sin(theta)};
            mesh.vertices.push_back({out * radius + pxVec3f(0, height, 0),
                                     out * radial + pxVec3f(0, up, 0), {0, 0}});
        }
    };
    ring(0.036f, 0, 1, 0);
    ring(0.036f, 0.105f, 1, 0);
    ring(0.036f, 0.105f, 0, 1);
    ring(0.032f, 0.105f, 0, 1);
    ring(0.032f, 0.105f, -1, 0);
    ring(0.032f, 0.006f, -1, 0);
    ring(0.032f, 0.006f, 0, 1);
    ring(0.036f, 0, 0, -1);
    for (unsigned i = 0; i < segments; ++i) {
        const unsigned next = (i + 1) % segments;
        for (unsigned base : {0u, 2 * segments, 4 * segments}) {
            const auto a = base + i, b = base + next;
            mesh.triangles.push_back({a, a + segments, b});
            mesh.triangles.push_back({b, a + segments, b + segments});
        }
        if (i && next) {
            mesh.triangles.push_back({6 * segments, 6 * segments + next, 6 * segments + i});
            mesh.triangles.push_back({7 * segments, 7 * segments + i, 7 * segments + next});
        }
    }
    return mesh;
}

struct Trim {
    pxVec3 center, half;
    bool accent;
};

const std::array<Trim, 6> frameParts{{
    {{4.646, 5.18, 11.92}, {0.029, 1.15, 0.045}, false},
    {{6.354, 5.18, 11.92}, {0.029, 1.15, 0.045}, false},
    {{5.5, 4.055, 11.92}, {0.825, 0.025, 0.045}, false},
    {{5.5, 6.305, 11.92}, {0.825, 0.025, 0.045}, false},
    {{4.49, 5.62, 11.9}, {0.03, 0.22, 0.045}, true},
    {{4.42, 5.81, 11.9}, {0.055, 0.03, 0.045}, true}
}};

} // namespace

struct IrisStage::State {
    const BridgePlayer& profile = SelectPlayer();
    const bool hasUniform;
    // The capture inventory uses the same paths as the actor loader.
    std::array<Snapshot::Bystander, 2> bridgeBystanders{{
        {"companion", irisPlayer.model}, {"reference", study}
    }};
    std::shared_ptr<const pixie::ModelAsset3D> iris = LoadActor(bridgeBystanders[0].model,
        hasUniform?crew::Uniform::responder:std::string_view{});
    std::shared_ptr<const pixie::ModelAsset3D> asset = profile.id == irisPlayer.id ? iris :
        LoadActor(profile.model,hasUniform?crew::Uniform::path:std::string_view{});
    Actor player{asset}, companion{iris}, reference{LoadActor(bridgeBystanders[1].model)};
    double actorMs=0;
    std::vector<Actor::Job> jobs;
    IrisSecondaryMotion secondary;
    IrisInteractions interactions;
    IrisLocomotion locomotion;
    crew::Contacts contacts;
    crew::WaterPose swimmer, responder;
    bool responderActive=false, wearingUniform=false;
    double supportHeight = 0;
    IrisCrowd crowd;
    IrisShowcase showcase;
    pxMat4 tray{1};
    pixie::MeshBuffer3D cube, cup;
    pixie::VisualMaterial3D trim, accent;
    std::vector<pixie::MeshPlacement3D> draws;
    std::vector<float> waveMask, companionMask;
    std::size_t companionFace = 0;
    std::size_t wave = 0, neck = 0, head = 0, chest = 0, leftEye = 0, rightEye = 0, face = 0;
    double waveTime = -1.0, elapsed = 0;
    double fadeIn = 0.12, fadeOut = 0.2;
    struct EyeAxis {
        std::array<double, 2> gaze, rotation;
        double Map(double angle) const {
            const std::size_t i = angle < 0 ? 0 : 1;
            return glm::radians(rotation[i]) * std::clamp(angle / glm::radians(gaze[i]), 0.0, 1.0);
        }
    };
    EyeAxis eyePitch, eyeYaw;
    bool seated = false, paused = false;
    std::size_t wrist = 0;
    double wristBlend = 0;
    double transition = 0, seatYaw = 0, seatOffset = 0;
    pxVec3 seatFeet{0};

    State(CdcView& view, pixie::Telemetry& telemetry)
        : hasUniform(profile.id==defaultPlayer.id && view.District().Enabled()) {
        crowd.Build(telemetry);
        if (crowd.Enabled()) return;
        auto& model = player.model;
        view.District().EnableUniform(hasUniform);
        if (hasUniform) {
            wearingUniform=view.District().InUniform();
            crew::Uniform::Wear(model,wearingUniform);
            crew::Uniform::Wear(companion.model,true);
        }
        const auto config = ReadMapping(profile);
        const auto& eyes = config.at("eyes");
        const auto& names = eyes.at("joints");
        leftEye = Joint(model, names.at("left").get<std::string>());
        rightEye = Joint(model, names.at("right").get<std::string>());
        eyePitch = {eyes.at("gazePitchDegrees").get<std::array<double, 2>>(), eyes.at("pitchDegrees").get<std::array<double, 2>>()};
        eyeYaw = {eyes.at("gazeYawDegrees").get<std::array<double, 2>>(), eyes.at("yawDegrees").get<std::array<double, 2>>()};
        chest = Joint(model, "chest");
        wrist = Joint(model, "hand.L");
        neck = Joint(model, "neck");
        head = Joint(model, "head");
        face = Face(*asset);
        companionFace = Face(*iris);
        wave = Clip(model, "Wave");
        waveMask = WaveMask(model, config);
        companionMask = WaveMask(companion.model, ReadMapping(irisPlayer));
        const auto& gesture = config.at("clips").at("Wave");
        fadeIn = gesture.at("fadeInSeconds").get<double>();
        fadeOut = gesture.at("fadeOutSeconds").get<double>();
        const auto length = [&](const char* name) { return asset->clips[Clip(model, name)].duration; };
        if (!view.SetGaitDurations(length("Walk"), length("Run"), length("WalkBack"),
                                   length("StrafeLeft"), length("StrafeRight"),
                                   length("RunBack"), length("RunStrafeLeft"), length("RunStrafeRight")))
            throw std::runtime_error("Invalid gait timing");
        seatOffset = config.at("seat").at("standingRootOffset").at(2).get<double>();
        view.SetLoungeTiming(length("SitDown"),length("StandUp"),seatOffset*profile.Scale());
        // Turn support is optional. Older models keep the original gait path.
        locomotion.Bind(model, config);
        if (!interactions.Bind(model)) throw std::runtime_error("Cannot bind interaction joints");
        if (!secondary.Bind(model)) throw std::runtime_error("Cannot bind live character chains");
        swimmer.Bind(model);
        responder.Bind(companion.model);
        model.Play(Clip(model, "Idle"));
        companion.model.Play(Clip(companion.model, "Idle"));
        companion.model.Seek(1.9);
        companion.placement = Placement({7.5, 4, 10.25}, -pi / 2);
        reference.model.Play(0);
        reference.placement = Placement({-3.75, 4, 9.75}, pi / 2);
        trim.baseColor = {0.07f, 0.105f, 0.15f, 1};
        trim.metallic = 0.75f;
        trim.roughness = 0.32f;
        accent.baseColor = {0.95f, 0.3f, 0.05f, 1};
        accent.emissive = {0.85f, 0.2f, 0.02f};
    }

    ~State() { cup.Destroy(); cube.Destroy(); }

    void Turn(std::size_t node, double yaw, double pitch) {
        // Convert model-space gaze to the joint's parent frame. Bone roll varies across the rig.
        auto& pose = player.model;
        const auto parent = asset->nodes[node].parent;
        const auto basis = parent ? glm::normalize(glm::quat_cast(glm::dmat3(pose.World(*parent)))) : glm::dquat(1, 0, 0, 0);
        const auto rotation = glm::angleAxis(-yaw, pxVec3(0, 1, 0)) * glm::angleAxis(-pitch, pxVec3(1, 0, 0));
        auto& local = pose.Edit(node).local.rotation;
        local = glm::normalize(glm::inverse(basis) * rotation * basis * local);
    }

    void Update(const CdcView& view, double seconds) {
        if (crowd.Enabled()) return;
        if (view.ShowcaseStarted()) showcase.Toggle(iris, companionMask);
        if (showcase.Active()) showcase.Update(seconds);
        elapsed += seconds;
        auto& pose = player.model;
        const auto& look = view.CharacterState();
        if (view.PauseStudy()) {
            paused = !paused;
            const auto& targets = iris->nodes[companionFace].targetNames;
            for (std::size_t i = 0; i < targets.size(); ++i)
                if (targets[i].starts_with("Smile"))
                    companion.model.SetExpression(companionFace, i, paused ? std::optional<float>(0.95f) : std::nullopt);
            companion.model.Pause(paused);
            if (paused) reference.model.Seek(reference.model.Asset().clips[0].duration * 0.5);
            reference.model.Pause(paused);
            companion.dirty = reference.dirty = true;
        }
        wristBlend = std::clamp(wristBlend + (paused ? 1 : -1) * seconds * 6, 0.0, 1.0);
        if (wristBlend > 0) {
            auto local = *asset->nodes[wrist].rest;
            local.rotation = glm::normalize(local.rotation * glm::angleAxis(0.58, pxVec3(1, 0, 0)));
            pose.OverrideLocal(wrist, local, glm::smoothstep(0.0, 1.0, wristBlend));
        } else pose.ReleaseLocal(wrist);
        const auto& lounge=view.Lounge();
        const bool sitting = view.Seated() || lounge.Seated();
        const auto movement = view.GaitClip();
        const auto action = sitting ? "SitDown" : "StandUp";
        const auto transitionClip = Clip(pose, action);
        if (sitting != seated) transition = asset->clips[transitionClip].duration;
        else transition = std::max(0.0, transition - seconds);
        // Movement cancels the stand animation immediately, retaining a short gait blend.
        if (!sitting && movement != "Idle") transition = 0;
        const auto gait = transition > 0 ? std::string_view(action) :
                          (sitting ? std::string_view("SitIdle") : movement);
        const bool moving = !sitting && transition == 0 && movement != "Idle";
        const auto& limits = view.CharacterSettings();
        const auto& turn = locomotion.Plan(look, limits.followStop, moving, sitting || transition > 0, seconds);
        const auto current = turn.clip ? *turn.clip : Clip(pose, gait);
        if (pose.Clip() != current) {
            const bool leavingChair = pose.Clip() == Clip(pose, "StandUp");
            const bool rootChanged = gait == "SitDown" || (leavingChair && movement == "Idle");
            const double fade = turn.clip ? 0.08 : locomotion.BlendDuration(pose.Clip(), current);
            pose.Play(current, transition == 0 && !turn.clip, rootChanged ? 0.0 : fade);
        }
        if (view.WaveStarted() && !sitting) waveTime = 0;
        const auto duration = asset->clips[wave].duration;
        if (waveTime >= 0 && waveTime < duration) {
            const auto envelope = std::min(glm::smoothstep(0.0, fadeIn, waveTime),
                                           glm::smoothstep(0.0, fadeOut, duration - waveTime));
            pose.SetLayer(0, wave, waveTime, static_cast<float>(envelope), waveMask);
            waveTime += seconds;
        } else {
            waveTime = -1;
            pose.ClearLayer(0);
        }
        pose.Advance(seconds, !moving && !turn.clip);
        if (turn.clip) pose.Seek(asset->clips[current].duration * turn.phase);
        else if (moving) pose.Seek(asset->clips[current].duration * view.GaitPhase() / (2 * pi));
        locomotion.OrientStride(pose, moving ? view.CharacterMotion() : pxVec2(0), seconds);
        // The feet can trail the motor heading. Keep the gaze in world space
        // within the existing limits without applying a second camera turn.
        const double lag = std::remainder(look.bodyYaw - turn.yaw, 2 * pi);
        const double lap = glm::smoothstep(0.60, 1.0, lounge.Weight());
        const double spineLimit = std::lerp(limits.spineYawLimit, std::min(limits.spineYawLimit, 0.108), lap);
        const double spine = std::clamp(look.spineYaw + lag * 0.32, -spineLimit, spineLimit);
        const double skull = std::clamp(look.headYaw + lag + look.spineYaw - spine, -limits.headYawLimit, limits.headYawLimit);
        Turn(chest, spine, look.spinePitch * (1.0 - 0.62 * lap));
        Turn(neck, skull * 0.35, look.headPitch * 0.35);
        Turn(head, skull * 0.65, look.headPitch * 0.65);
        const auto blink = std::max(0.0, 1.0 - std::abs(std::fmod(elapsed, 3.7) - 2.1) / 0.085);
        const auto eyeRotation = glm::angleAxis((1 - blink) * eyeYaw.Map(-look.eyeYaw), pxVec3(0, 1, 0)) *
                                 glm::angleAxis((1 - blink) * eyePitch.Map(-look.eyePitch), pxVec3(1, 0, 0));
        for (const auto eye : {leftEye, rightEye}) pose.Edit(eye).local.rotation = eyeRotation;
        const auto& expressions = asset->nodes[face].targetNames;
        auto& weights = pose.Edit(face).weights;
        for (std::size_t i = 0; i < expressions.size(); ++i) {
            if (expressions[i].starts_with("Look")) weights[i] = 0;
            if (expressions[i].starts_with("Blink"))
                weights[i] = static_cast<float>(blink);
            if (expressions[i] == "Smile")
                weights[i] = static_cast<float>(std::clamp(std::min(waveTime, duration - waveTime) * 2.4, 0.0, 0.85));
        }
        if (sitting) {
            seatFeet = lounge.Seated() ? lounge.PoseOrigin(view.CharacterFeet()) :
                       view.CharacterEye() - pxVec3(0.0, 1.2, 0.0);
            seatYaw = lounge.Seated() ? lounge.Yaw() : view.SeatYaw();
        }
        auto feet = view.CharacterFeet();
        if (lounge.Active() && !lounge.Aligning()) feet=lounge.PoseOrigin(feet);
        else if (sitting) feet = seatFeet;
        else if (transition > 0) {
            const auto ahead = pxVec3(std::sin(seatYaw), 0, -std::cos(seatYaw));
            const auto atEnd = feet - ahead * (seatOffset * profile.Scale());
            feet = glm::mix(seatFeet, atEnd, glm::smoothstep(0.0, 1.0,
                            1.0 - transition / asset->clips[transitionClip].duration));
        }
        player.placement = Placement(feet, sitting || transition > 0 ? seatYaw : turn.yaw, profile.Scale());
        if (sitting != seated) secondary.Reset();
        seated = sitting;
        pose.Rebuild();
        // A planted sole is stationary on its support, not at a fixed ship Y.
        // Remove only vertical support travel from IK and secondary dynamics.
        // Preserve XZ plant anchors, yaw, scale and the rendered world placement.
        supportHeight = view.District().Enabled() && !sitting && transition <= 0 ? feet.y : 0;
        auto relative = player.placement;
        relative[3].y -= supportHeight;
        if (!locomotion.Apply(pose, relative, seconds))
            throw std::runtime_error("Invalid foot contact transform");
        const bool newTray = view.Seated() && !interactions.CupVisible();
        if (!interactions.Step(pose, player.placement, seconds, sitting, view.CupHeld(),view.Seated()))
            throw std::runtime_error("Invalid character reach or seat target");
        if (lap > 0 && !interactions.RestHands(pose, lap))
            throw std::runtime_error("Invalid hand contact on lounge seat");
        if (newTray) tray = glm::scale(glm::translate(interactions.CupWorld(), pxVec3(0, -0.0605, 0)),
                                       pxVec3(0.085, 0.008, 0.075));
        if (!sitting) swimmer.Swim(pose,view.SwimWeight(),view.CharacterMotion(),view.Submerged(),seconds);
        if (seconds > 0 && !secondary.Step(pose, relative, seconds))
            throw std::runtime_error("Invalid live secondary motion");
        // The two bystanders have their own clocks. Neither follows the player's controls.
        const auto& crew=view.District().Crew();
        companion.model.Advance(seconds);
        if (crew.Active()) {
            companion.placement=Placement(crew.Feet(),crew.Yaw());
            responder.Impact(companion.model,crew,seconds);
            companion.dirty=true;
        } else if (responderActive) {
            companion.placement=Placement({7.5,4,10.25},-pi/2);
            companion.dirty=true;
        }
        responderActive=crew.Active();
        reference.model.Advance(seconds);
        player.dirty = true;
        if (!paused) companion.dirty = reference.dirty = true;
    }

    void Frame(const CdcView& view, pixie::WorldFrame3D& frame, Omit omit) {
        draws.clear();
        jobs.clear();
        player.counters=companion.counters=reference.counters={};
        const bool onBridge=view.SeeBridge();
        const auto reflection=onBridge && omit!=Omit::Mirror ? pixie::MakeReflectionView3D(frame.view,mirror) : std::nullopt;
        std::optional<MirrorAperture> aperture;
        if (reflection) aperture.emplace(*reflection,mirror);
        const auto reflected=[&](const Actor& actor) {
            return aperture && actor.InView(*reflection) && aperture->Intersects(actor.placement);
        };
        contacts.Begin();
        for (auto& npc : bridgeBystanders) npc.submitted = false;
        const bool localEye = !view.District().RemoteView() &&
                              ((view.Seated() && !view.FreeCameraActive()) ||
                              (view.CharacterActive() && view.HideLocalHead()));
        if (!crowd.Enabled() && omit!=Omit::Actors) {
            if (hasUniform && wearingUniform!=view.District().InUniform()) {
                wearingUniform=view.District().InUniform();
                crew::Uniform::Wear(player.model,wearingUniform);
                player.dirty=true;
            }
            const bool playerMirror=reflected(player);
            const bool playerMain=!view.District().RemoteView() || player.InView(frame.view);
            const bool present=!view.District().AtDesk() && (playerMain || playerMirror) &&
                (!view.District().RemoteView() ||
                 view.District().Visible(crew::District::Scope(view.District().Locate(view.CharacterEye())),view.CameraEye()));
            if (present) player.Append(draws,jobs,localEye,playerMirror,playerMain);
            if (present && view.District().Enabled() && !showcase.Active() && !seated && transition<=0 && view.SwimWeight()<.05) {
                contacts.Body(pxVec3(player.placement[3]));
                if (locomotion.Enabled()) {
                    for (std::size_t i=0;i<2;++i) {
                        const auto& ankle=locomotion.Contact(i).world;
                        contacts.Shoe({ankle[0],ankle[1]+supportHeight,ankle[2]},supportHeight);
                    }
                }
            }
            // The console camera is already at seated eye height while the
            // player is still sitting down. Keep the full pose in reflections.
            if (view.Seated() && !view.FreeCameraActive() && transition > 0) {
                for (auto& draw : draws) draw.visibleInMain = false;
            }
            if (showcase.Active()) showcase.Append(draws);
            else if (onBridge && omit!=Omit::Bystanders) {
                const std::array actors{&companion, &reference};
                for (std::size_t i = 0; i < actors.size(); ++i) {
                    if (i==0 && responderActive) continue;
                    auto& actor = *actors[i];
                    const bool inMain=actor.InView(frame.view),inMirror=reflected(actor);
                    if (!inMain && !inMirror) continue;
                    const auto before = draws.size();
                    actor.Append(draws,jobs,false,inMirror,inMain);
                    if (view.District().Enabled()) contacts.Body(pxVec3(actor.placement[3]));
                    bridgeBystanders[i].submitted = draws.size() > before;
                }
            }
            if (omit!=Omit::Bystanders && responderActive && view.CameraEye().y<-3. && companion.InView(frame.view)) {
                companion.Append(draws,jobs,false,false);
                const auto& responderState=view.District().Crew();
                if(responderState.Lean()<.01 && responderState.Swim()<.01) contacts.Body(responderState.Feet());
                bridgeBystanders[0].submitted=true;
            }
        }
        Actor::Flush(jobs);
        contacts.Append(draws);
        if (!onBridge) {
            frame.characterMeshes = draws;
            return;
        }
        if (!cube.IsValid() && !cube.Create(pixie::MakeBoxMesh3D(pxVec3f(1))))
            throw std::runtime_error("Mirror frame upload failed");
        for (const auto& bar : frameParts) {
            auto& draw = draws.emplace_back();
            draw.mesh = &cube;
            draw.material = bar.accent ? &accent : &trim;
            draw.matrix = glm::scale(glm::translate(pxMat4(1.0), bar.center), bar.half);
        }
        if (interactions.CupVisible()) {
            if (!cup.IsValid() && !cup.Create(CupMesh())) throw std::runtime_error("Cup mesh upload failed");
            auto& support = draws.emplace_back();
            support.mesh = &cube;
            support.material = &trim;
            support.matrix = tray;
            auto& item = draws.emplace_back();
            item.mesh = &cup;
            item.material = &accent;
            item.matrix = glm::translate(interactions.CupWorld(), pxVec3(0, -0.0525, 0));
        }
        if (omit!=Omit::Mirror) frame.mirror = mirror;
        if (crowd.Enabled()) crowd.Frame(view.Viewport(), frame, draws);
        // The authored character palette also has an emissive contribution.
        // Balance its reflected component against the brighter bridge ambient.
        if (frame.lighting.lights.empty())
            for (auto& draw : draws) draw.tint *= pxVec3f(0.68f, 0.64f, 0.60f);
        frame.characterMeshes = draws;
    }
};

IrisStage::IrisStage() = default;
IrisStage::~IrisStage() = default;
void IrisStage::Build(CdcView& view, pixie::Telemetry& telemetry) {
    // A simulation or camera-only host may never create a graphics context.
    // Don't load the visual stage until that host can actually present it.
    telemetry_ = &telemetry;
    view.SetSteppedTurning(false);
    if (!glGetString(GL_VERSION)) return;
    state_ = std::make_unique<State>(view, telemetry);
    view.SetSteppedTurning(state_->locomotion.Enabled());
    state_->Update(view, 0);
}
void IrisStage::Update(const CdcView& view, double seconds) {
    if (state_) state_->Update(view, seconds);
}
IrisStage::Snapshot IrisStage::Read() const {
    if (!state_) return {};
    const auto& s = *state_;
    Snapshot result{s.waveTime, s.reference.model.Time(), s.player.model.Time(), s.companion.model.Time(),
                    s.interactions.HoldingCup(), s.showcase.Active(), s.paused, s.wristBlend > 0};
    result.bridgeBystanders = s.bridgeBystanders;
    result.actorMs=s.actorMs;
    result.skinning={s.player.counters,s.companion.counters,s.reference.counters};
    const auto& turn = s.locomotion.Turn();
    result.playerId = s.profile.id;
    result.playerModel = s.profile.model;
    result.playerMapping = s.profile.mapping;
    result.advancedTurn = s.locomotion.Enabled();
    result.poseYaw = turn.yaw;
    result.strideYaw = s.locomotion.StrideYaw();
    if (turn.clip) result.turnClip = s.asset->clips[*turn.clip].name;
    for (std::size_t i = 0; i < result.feet.size(); ++i) {
        const auto& foot = s.locomotion.Contact(i);
        result.feet[i] = {foot.world, foot.plantId, foot.slipMm, foot.angleError, foot.planted, foot.knee};
        result.feet[i].world[1] += s.supportHeight;
        result.feet[i].knee[1] += s.supportHeight;
    }
    return result;
}
void IrisStage::Frame(CdcView& view, pixie::WorldFrame3D& frame, Omit omit) {
    if (!telemetry_ || !glGetString(GL_VERSION)) return;
    if (!state_) Build(view, *telemetry_);
    const auto start=Clock::now();
    state_->Frame(view, frame, omit);
    state_->actorMs=ElapsedMs(start);
}

} // namespace titan
