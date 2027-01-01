// Replay the bridge's camera, gait sampling and presentation order on a flat
// floor. Measure the final pose independently of the controller's diagnostics.
#include "IrisLocomotion.hpp"
#include "BridgePlayer.hpp"

#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Actor = pixie::ModelInstance3D;
using Model = pixie::ModelAsset3D;
using Asset = std::shared_ptr<const Model>;
using Json = nlohmann::json;
using Index = std::size_t;
using Controller = titan::IrisLocomotion;
constexpr double pi = std::numbers::pi;
constexpr double tick = 1.0 / 60.0;
double scale = titan::irisPlayer.Scale();
constexpr double walkSpeed = 1.6;
constexpr double runSpeed = 4.0;

void Require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

Asset Read(const std::filesystem::path& path) {
    std::string error;
    auto model = pixie::LoadModelGlb(path, error);
    if (!model) throw std::runtime_error(path.string() + " - " + error);
    return std::make_shared<Model>(std::move(*model));
}

Index Clip(const Actor& actor, std::string_view name) {
    const auto id = actor.FindClip(name);
    if (!id) throw std::runtime_error("Missing clip " + std::string(name));
    return *id;
}

double Wrap(double yaw) { return std::remainder(yaw, 2 * pi); }

pxMat4 Placement(pxVec3 feet, double yaw) {
    return pixie::Transform3D{feet, glm::angleAxis(pi - yaw, pxVec3(0, 1, 0)), pxVec3(scale)}.Matrix();
}

double SlipMm(const pxMat4& start, const pxMat4& end) {
    return 1000.0 * glm::length(pxVec3(end[3] - start[3]));
}

double RotationError(const pxMat4& a, const pxMat4& b) {
    const auto orientation = [](const pxMat4& matrix) {
        glm::dmat3 basis(matrix);
        for (int column = 0; column < 3; ++column) basis[column] = glm::normalize(basis[column]);
        return glm::normalize(glm::quat_cast(basis));
    };
    const auto q = glm::conjugate(orientation(a)) * orientation(b);
    return 2.0 * std::atan2(glm::length(pxVec3(q.x, q.y, q.z)), std::abs(q.w));
}

void CheckNegativeControl() {
    const auto initial = Placement({3.0, 4.0, -5.0}, 0.92);
    const auto moved = Placement({3.003, 4.0, -5.004}, 0.92 + glm::radians(2.0));
    Require(std::abs(SlipMm(initial, moved) - 5.0) < 1e-8 && SlipMm(initial, moved) > 1,
            "The slip metric missed a known 5 mm slide");
    Require(std::abs(glm::degrees(RotationError(initial, moved)) - 2.0) < 1e-8,
            "The angle metric missed a known 2 degree pivot");
    std::cout << "Negative control detected 5 mm of planted drift and a 2 degree pivot\n";
}

struct Probe {
    Index ankle = 0, shoe = 0, sole = 0;
    pixie::Mesh3D mesh;
    std::vector<Index> patch;
    pxVec3 patchAnchor{0};
    double patchDriftMm = 0;
    pxMat4 lock{1}, uncorrected{1}, previous{1};
    std::uint64_t id = 0;
    bool planted = false;
    int hold = 0, longest = 0, supported = 0, replants = 0;
    double lift = 0, floor = 0;

    void Bind(Actor& actor, std::string_view suffix) {
        ankle = actor.FindNode("foot." + std::string(suffix)).value();
        const auto& model = actor.Asset();
        const std::string name = "." + std::string(suffix);
        while (shoe < model.nodes.size() &&
               !(model.nodes[shoe].name.starts_with("11 ") && model.nodes[shoe].name.ends_with(name))) ++shoe;
        Require(shoe < model.nodes.size() && model.nodes[shoe].mesh, "Missing skinned shoe");
        // Pick the lowest shoe primitive using the imported mesh. During the
        // replay use its deformed vertices so toe and heel roll are observable.
        const auto& primitives = model.meshes[*model.nodes[shoe].mesh];
        float lowest = std::numeric_limits<float>::max();
        for (Index part = 0; part < primitives.size(); ++part) {
            for (const auto& vertex : primitives[part].mesh.vertices) {
                if (vertex.position.y >= lowest) continue;
                lowest = vertex.position.y;
                sole = part;
            }
        }
        Require(!primitives[sole].influences.empty(), "Unskinned sole");
        floor = Height(actor);
        Require(std::abs(floor) < 0.004, "Idle shoe is not near the flat floor");
        for (Index i = 0; i < mesh.vertices.size(); ++i)
            if (mesh.vertices[i].position.y <= floor / scale + 0.0005) patch.push_back(i);
        Require(patch.size() > 10, "Not enough sole vertices for a stable contact measurement");
    }

    // Reuse the same rubber vertices for the full route. Selecting new low
    // points after a foot rolls would measure a changing part of the shoe.
    pxVec3 Center(const pxMat4& placement) const {
        pxVec3 sum(0);
        for (const auto index : patch) sum += pxVec3(mesh.vertices[index].position);
        return pxVec3(placement * pxVec4(sum / static_cast<double>(patch.size()), 1));
    }

    double Height(const Actor& actor) {
        actor.Deform(shoe, sole, mesh);
        double result = std::numeric_limits<double>::infinity();
        for (const auto& vertex : mesh.vertices)
            result = std::min(result, scale * vertex.position.y);
        Require(std::isfinite(result), "Missing sole vertices");
        return result;
    }
};

void CheckSlidingBaseline(const Asset& game) {
    Actor actor(game);
    Require(actor.Play(Clip(actor, "Idle")), "No idle baseline");
    const pxVec3 root(5.31, 4, 9.70);
    std::array<Probe, 2> probes;
    std::array<pxVec3, 2> initial;
    for (Index side = 0; side < 2; ++side) {
        probes[side].Bind(actor, side ? "R" : "L");
        initial[side] = probes[side].Center(Placement(root, 0));
    }
    for (int i = 1; i <= 24; ++i) {
        actor.Advance(tick);
        for (Index side = 0; side < 2; ++side) {
            auto& p = probes[side];
            Require(std::abs(p.Height(actor) - p.floor) < 0.001, "Legacy foot left ground");
            const auto d = p.Center(Placement(root, glm::radians(i * 3.75))) - initial[side];
            p.patchDriftMm = std::max(p.patchDriftMm, 1000 * std::hypot(d.x, d.z));
        }
    }
    std::cout << "Legacy 90-degree idle placement sole-drift-L/R-mm=" << probes[0].patchDriftMm
              << "/" << probes[1].patchDriftMm << " vertices=" << probes[0].patch.size()
              << "/" << probes[1].patch.size() << '\n';
    for (auto& p : probes) Require(p.patchDriftMm > 100, "Metric missed legacy shoe sliding");
}

struct Peak {
    double value = 0;
    int frame = 0;
    Index side = 0;
    std::string clip;
    void Add(double sample, int at, Index leg, const std::string& name) {
        Require(std::isfinite(sample), "Nonfinite motion metric");
        if (sample > value) *this = {sample, at, leg, name};
    }
    void Print(std::string_view label) const {
        std::cout << " " << label << "=" << value;
        if (!clip.empty()) std::cout << "@" << clip << "/" << (side == 0 ? 'L' : 'R') << "/" << frame;
    }
};

struct Trial {
    pixie::CharacterCamera3D camera;
    Actor actor;
    Controller controller;
    std::array<Probe, 2> probes;
    pxVec3 feet{5.31, 4.0, 9.70};
    double gaitPhase = 0, previousYaw = 0, previousMotorYaw = 0;
    int frames = 0, turnFrames = 0, travelFrames = 0, travelLocks = 0, turnLocks = 0;
    int turnLeft = 0, turnRight = 0, airborne = 0, seamCrossings = 0;
    int previousSwing = -1, doubleSupport = 0, shortestExchange = 999, exchanges = 0;
    double swingLift = 0, weakestLift = 1000;
    Peak slip, angle, raw, jump, height, yawStep, headingLag, initialResidual, slipMismatch, angleMismatch;
    std::array<pxMat4, 2> restFeet;
    std::string firstTurn;
    std::string label;

    Trial(const Asset& asset, const Json& mapping, std::string description, double yaw = 0)
        : actor(asset), label(std::move(description)) {
        Require(controller.Bind(actor, mapping) && controller.Enabled(), "Rig refused its authored mapping");
        Require(camera.Reset(yaw) && actor.Play(Clip(actor, "Idle")), "Cannot initialize actor");
        probes[0].Bind(actor, "L");
        probes[1].Bind(actor, "R");
        Step(0); // Prime the body heading before the first mouse event.
        for (Index i = 0; i < 2; ++i) restFeet[i] = actor.World(probes[i].ankle);
    }

    void Step(double degrees, pxVec2 movement = pxVec2(0), bool run = false,
              pixie::CharacterLookInput3D input = {}) {
        input.yawDelta = glm::radians(degrees);
        Require(glm::dot(movement, movement) == 0 ? camera.UpdatePlanted(input, tick) : camera.Update(input, tick),
                "Camera rejected a valid look delta");
        const auto speedLimit = run ? runSpeed : walkSpeed;
        const auto displacement = camera.MoveDirection(movement) * (speedLimit * tick);
        feet += displacement;
        const pxVec2 velocity(glm::dot(displacement, camera.MoveDirection({1, 0})) / tick,
                              glm::dot(displacement, camera.MoveDirection({0, 1})) / tick);
        const double speed = glm::length(velocity);
        const bool moving = speed >= 0.01;
        const bool fast = speed > (walkSpeed + runSpeed) * 0.5;
        std::string_view gait = "Idle";
        if (moving) {
            if (std::abs(velocity.x) > std::abs(velocity.y) + 1e-5)
                gait = velocity.x < 0 ? (fast ? "RunStrafeLeft" : "StrafeLeft") :
                                      (fast ? "RunStrafeRight" : "StrafeRight");
            else if (velocity.y < 0) gait = fast ? "RunBack" : "WalkBack";
            else gait = fast ? "Run" : "Walk";
            const double duration = actor.Asset().clips[Clip(actor, gait)].duration;
            const double stride = (fast ? runSpeed : walkSpeed) * duration;
            gaitPhase = std::fmod(gaitPhase + speed * tick * (2 * pi) / stride, 2 * pi);
            ++travelFrames;
        }
        Require(camera.Resolve(feet + pxVec3(0, 1.65, 0), {1280, 720}, nullptr, tick,
                               gaitPhase, std::min(1.0, speed / walkSpeed)), "Cannot resolve camera");
        const auto& look = camera.State();
        const auto& turn = controller.Plan(look, camera.settings.followStop, moving, false, tick);
        Require(std::isfinite(turn.yaw) && turn.phase >= 0 && turn.phase <= 1, "Invalid turn plan");
        Require(!moving || !turn.clip, "Turn took control from the player's gait");
        const Index current = turn.clip ? *turn.clip : Clip(actor, gait);
        const auto& clip = actor.Asset().clips.at(current);
        headingLag.Add(glm::degrees(std::abs(Wrap(turn.yaw - look.bodyYaw))), frames, 0, clip.name);
        if (frames) {
            yawStep.Add(glm::degrees(std::abs(Wrap(turn.yaw - previousYaw))), frames, 0, clip.name);
            if (std::abs(look.bodyYaw - previousMotorYaw) > pi) ++seamCrossings;
        }
        previousYaw = turn.yaw;
        previousMotorYaw = look.bodyYaw;
        if (turn.clip) {
            ++turnFrames;
            if (firstTurn.empty()) firstTurn = clip.name;
            if (clip.name.starts_with("TurnLeft")) ++turnLeft;
            else if (clip.name.starts_with("TurnRight")) ++turnRight;
            else Require(false, "Turn planner chose a non-turn clip");
        }
        // Same fade, sampling and root placement as the walking stage.
        if (actor.Clip() != current) {
            const auto fade = turn.clip ? 0.08 : controller.BlendDuration(actor.Clip(), current);
            Require(actor.Play(current, !turn.clip, fade), "Cannot change gait");
        }
        actor.Advance(tick, !moving && !turn.clip);
        if (turn.clip) Require(actor.Seek(clip.duration * turn.phase), "Turn seek failed");
        else if (moving) Require(actor.Seek(clip.duration * gaitPhase / (2 * pi)), "Stride seek failed");
        const auto chest = actor.FindNode("chest").value();
        const auto before = actor.World(chest);
        controller.OrientStride(actor, velocity, tick);
        Require(RotationError(before, actor.World(chest)) < 1e-5, "Stride rotated the gaze");
        const auto placement = Placement(feet, turn.yaw);
        std::array<pxMat4, 2> sampled{};
        for (Index i = 0; i < 2; ++i) sampled[i] = placement * actor.World(probes[i].ankle);
        const double time = actor.Time();
        Require(controller.Apply(actor, placement, tick), "Foot solve failed");
        Require(actor.Time() == time && actor.Clip() == current, "Contact solve changed playback time");
        int planted = 0;
        for (Index i = 0; i < probes.size(); ++i) {
            auto& probe = probes[i];
            const auto& contact = controller.Contact(i);
            const auto world = placement * actor.World(probe.ankle);
            const auto reported = pxVec3(contact.world[0], contact.world[1], contact.world[2]);
            Require(glm::length(reported - pxVec3(world[3])) < 1e-8, "Reported position disagrees with the ankle");
            if (frames) jump.Add(SlipMm(probe.previous, world), frames, i, clip.name);
            probe.previous = world;
            if (contact.planted) {
                ++planted;
                const bool same = probe.planted && probe.id == contact.plantId;
                if (!same) {
                    Require(contact.plantId > probe.id, "Contact edge reused its plant identifier");
                    probe.id = contact.plantId;
                    probe.lock = world;
                    probe.uncorrected = sampled[i];
                    initialResidual.Add(contact.slipMm, frames, i, clip.name);
                    probe.hold = 1;
                    ++probe.replants;
                } else {
                    ++probe.hold;
                    if (moving) ++travelLocks;
                    if (turn.clip) ++turnLocks;
                    if (moving || turn.clip) {
                        ++probe.supported;
                        probe.longest = std::max(probe.longest, probe.hold);
                    }
                    const auto distance = SlipMm(probe.lock, world);
                    const auto radians = RotationError(probe.lock, world);
                    slip.Add(distance, frames, i, clip.name);
                    angle.Add(glm::degrees(radians), frames, i, clip.name);
                    if (moving || turn.clip)
                        raw.Add(SlipMm(probe.uncorrected, sampled[i]), frames, i, clip.name);
                    const double distanceError = std::abs(contact.slipMm - distance);
                    const double angleError = std::abs(contact.angleError - radians);
                    if ((distanceError >= 1e-4 || angleError >= 1e-5) &&
                        slipMismatch.value < 1e-4 && angleMismatch.value < 1e-5) {
                        std::cerr << label << " first disagreement at " << clip.name << "/" << i << "/" << frames
                                  << " plant=" << probe.id << " held-ticks=" << probe.hold
                                  << " measured/reported-mm=" << distance << "/" << contact.slipMm
                                  << " measured/reported-rad=" << radians << "/" << contact.angleError << '\n';
                    }
                    slipMismatch.Add(distanceError, frames, i, clip.name);
                    angleMismatch.Add(angleError, frames, i, clip.name);
                }
            } else probe.hold = 0;
            if (contact.planted) {
                const auto aboveFloor = probe.Height(actor) - probe.floor;
                const auto center = probe.Center(placement);
                if (probe.hold == 1) probe.patchAnchor = center;
                const auto d = center - probe.patchAnchor;
                probe.patchDriftMm = std::max(probe.patchDriftMm, 1000 * std::hypot(d.x, d.z));
                if (turn.clip) height.Add(std::abs(aboveFloor) * 1000, frames, i, clip.name);
            } else if (turn.clip) {
                const double aboveFloor = probe.Height(actor) - probe.floor;
                probe.lift = std::max(probe.lift, aboveFloor * 1000);
                if (static_cast<int>(i) != previousSwing) {
                    if (previousSwing >= 0) {
                        shortestExchange = std::min(shortestExchange, doubleSupport);
                        weakestLift = std::min(weakestLift, swingLift);
                        ++exchanges;
                    }
                    previousSwing = static_cast<int>(i);
                    swingLift = 0;
                }
                swingLift = std::max(swingLift, aboveFloor * 1000);
                doubleSupport = 0;
            }
            probe.planted = contact.planted;
        }
        if (turn.clip && !planted) ++airborne;
        if (turn.clip && planted == 2) ++doubleSupport;
        ++frames;
    }

    void Settle() {
        for (int i = 0; i < 180; ++i) {
            Step(0);
            if (i >= 11 && !camera.State().following && !controller.Turn().clip &&
                std::abs(Wrap(controller.Turn().yaw - camera.State().bodyYaw)) < 1e-6) break;
        }
        // Include the complete 160 ms stride crossfade and the next full stance.
        if (travelFrames) {
            for (int i = 0; i < 12; ++i) Step(0);
            for (auto& probe : probes) {
                Require(probe.planted && probe.hold >= 3, "Foot did not settle after travel");
                Require(std::abs(probe.Height(actor) - probe.floor) < 0.004,
                        "Sole did not return to the floor after travel");
            }
        }
    }

    void Check() const {
        double restAngle = 0, restOffset = 0;
        for (Index i = 0; i < 2; ++i) {
            const auto& actual = actor.World(probes[i].ankle);
            restAngle = std::max(restAngle, glm::degrees(RotationError(restFeet[i], actual)));
            restOffset = std::max(restOffset, scale * SlipMm(restFeet[i], actual));
        }
        std::cout << label << " ticks=" << frames << " first=" << (firstTurn.empty() ? "-" : firstTurn)
                  << " turn-L/R=" << turnLeft << "/" << turnRight << " planted-turn=" << turnLocks
                  << " planted-travel=" << travelLocks << "/" << travelFrames
                  << " longest-L/R=" << probes[0].longest << "/" << probes[1].longest
                  << " sole-lift-mm=" << probes[0].lift << "/" << probes[1].lift
                  << " sole-drift-L/R-mm=" << probes[0].patchDriftMm << "/" << probes[1].patchDriftMm;
        if (exchanges) std::cout << " exchanges=" << exchanges << " min-support-ticks=" << shortestExchange
                                 << " weakest-lift-mm=" << std::min(weakestLift, swingLift);
        slip.Print("slip-mm");
        angle.Print("rotation-deg");
        raw.Print("raw-mm");
        jump.Print("step-mm");
        height.Print("sole-error-mm");
        yawStep.Print("yaw-step-deg");
        headingLag.Print("peak-lag-deg");
        initialResidual.Print("first-contact-mm");
        slipMismatch.Print("slip-disagreement-mm");
        angleMismatch.Print("angle-disagreement-rad");
        std::cout << " final-lag-deg=" << glm::degrees(Wrap(controller.Turn().yaw - camera.State().bodyYaw));
        std::cout << " rest-angle-deg=" << restAngle << " rest-offset-mm=" << restOffset;
        std::cout << '\n';
        Require(slipMismatch.value < 1e-4 && angleMismatch.value < 1e-5,
                "Reported plant residuals disagree with independently measured slip");
        Require(slip.value <= 1.0 && angle.value <= 0.05, "Planted ankle drift exceeded 1 mm or 0.05 degree");
        Require(restAngle < 0.1 && restOffset < 0.5, "A shoe stayed twisted or displaced after settling");
        if (!travelFrames) Require(jump.value < 65, "Stationary foot jumped across the landing");
        for (const auto& p : probes) Require(p.patchDriftMm <= 1.0, "Planted rubber sole drift exceeded 1 mm");
        Require(yawStep.value <= 7.5001 && jump.value < 200, "Heading or foot teleported within one tick");
        Require(!controller.Turn().clip &&
                std::abs(Wrap(controller.Turn().yaw - camera.State().bodyYaw)) < glm::radians(0.1),
                "Presentation failed to converge on the camera's motor heading");
        if (turnFrames || travelFrames)
            for (const auto& p : probes) Require(p.longest >= 3 && p.supported >= 3, "Missing sustained support");
        if (turnFrames) {
            Require(airborne == 0 && turnLocks * 2 >= turnFrames, "Insufficient support while stepping");
            Require(height.value < 4, "Planted shoe left the flat floor");
        }
        if (travelFrames) {
            Require(travelLocks * 5 >= travelFrames, "Too few walking or running contacts");
            Require(raw.value > 1 && raw.value > slip.value, "No reduction in uncorrected sliding");
        }
    }
};

void TestFallback(const Asset& game, const Asset& reference, const Json& mapping) {
    const auto legacy = [](Controller& controller, Actor& actor) {
        Require(!controller.Enabled(), "Legacy rig unexpectedly enabled turn correction");
        const auto first = actor.World(0);
        for (const double yaw : {0.0, -pi, pi, pi + 0.0625, -13.25}) {
            pixie::CharacterCameraState3D look;
            look.bodyYaw = yaw;
            look.viewYaw = yaw + 0.7;
            look.following = true;
            const auto& plan = controller.Plan(look, 0.1, yaw < 0, false, tick);
            Require(!plan.clip && plan.phase == 0 && plan.yaw == yaw, "Fallback changed legacy yaw");
            controller.OrientStride(actor, {1, 1}, tick);
            Require(controller.StrideYaw() == 0, "Disabled rig rotated the stride");
            Require(controller.Apply(actor, Placement({1, 2, 3}, yaw), tick), "Fallback rejected the old actor");
            Require(actor.World(0) == first && !controller.Contact(0).planted && !controller.Contact(1).planted,
                    "Legacy path retained a pose correction");
        }
    };

    Actor old(reference), actor(game);
    Controller controller;
    legacy(controller, old);
    Require(!controller.Bind(old, mapping), "Reference model accepted absent clips");
    legacy(controller, old);
    int rejected = 0;
    const auto reject = [&](const Json& damaged) {
        Require(controller.Bind(actor, mapping), "Valid rebinding failed");
        Require(!controller.Bind(actor, damaged), "Invalid mapping accepted");
        legacy(controller, actor);
        ++rejected;
    };
    reject(Json::object());
    auto damaged = mapping;
    damaged.at("clips").erase("TurnRight45");
    reject(damaged);
    const auto modify = [&](const char* name, const char* field, const Json& value) {
        damaged = mapping;
        damaged.at("clips").at(name).at(field) = value;
        reject(damaged);
    };
    modify("TurnRight90", "rootYawDegrees", Json::array({0.0, 90.0}));
    modify("TurnLeft90", "rootYawDegrees", Json::array({0.0, -25.0, -15.0, -90.0}));
    modify("TurnRight45", "rootYawDegrees", Json::array({0, 20, -45}));
    modify("TurnLeft20", "rootYawDegrees", Json::array({0, nullptr, -20}));
    modify("TurnRight180", "contactPhases", Json::object());
    modify("Walk", "contactPhases", Json{{"L", {0.5, 0.5}}, {"R", {0.5, 0.08}}});
    modify("Walk", "contactPhases", Json{{"L", {1, 0}}, {"R", {0.5, 0.08}}});
    modify("TurnRight20", "contactPhases",
           Json{{"L", {{0, 0.4}, {0.6, 1}}}, {"R", {{0, 0.2}, {0.5, 1}}}});
    damaged = mapping;
    damaged.at("clips").at("TurnLeft45").at("contactPhases").at("R").at(1).at(0) = 0.05;
    reject(damaged);

    auto broken = std::make_shared<Model>(*game);
    const auto gait = Clip(actor, "Walk");
    broken->clips[gait].duration = 0;
    {
        Actor noGaitDuration(broken);
        Require(!controller.Bind(noGaitDuration, mapping), "Zero-duration gait accepted");
        legacy(controller, noGaitDuration);
    }
    broken->clips[gait].duration = game->clips[gait].duration;
    const auto missing = Clip(actor, "TurnRight90");
    broken->clips[missing].duration = 0;
    {
        Actor noDuration(broken);
        Require(!controller.Bind(noDuration, mapping), "Zero-duration turn accepted");
        legacy(controller, noDuration);
    }
    broken->clips.erase(broken->clips.begin() + static_cast<std::ptrdiff_t>(missing));
    Actor noClip(broken);
    Require(!controller.Bind(noClip, mapping), "Missing asymmetric clip accepted");
    legacy(controller, noClip);
    std::cout << "Legacy yaw unchanged for unconfigured and reference actors, " << rejected
              << " malformed mappings, zero duration and missing clip\n";
}

} // namespace

int main(int argc, char** argv) {
    try {
        const bool violet = argc == 3 && std::string_view(argv[2]) == "--violeta";
        Require(argc == 2 || violet, "Expected the Lumen project root and optional --violeta");
        const auto& profile = violet ? titan::defaultPlayer : titan::irisPlayer;
        scale = profile.Scale();
        const auto root = std::filesystem::path(argv[1]) / "assets/npcs";
        const auto game = Read(std::filesystem::path(argv[1]) / profile.model);
        const auto mapping = Json::parse(std::ifstream(std::filesystem::path(argv[1]) / profile.mapping));
        if (violet) {
            Require(mapping.at("id") == "violeta-api" && mapping.at("model").get<std::string>() == profile.model,
                    "Violeta player identity mismatch");
            Require(Actor(game).FindClip("Violeta-Api | 3D controls").has_value(), "Wrong playable model");
        }
        std::cout << "Locomotion profile " << profile.id << " model " << profile.model << " scale " << scale << '\n';
        int failed = 0;
        const auto run = [&](const std::string& label, const auto& body) {
            try {
                body();
            } catch (const std::exception& error) {
                std::cerr << "FAILED " << label << " - " << error.what() << '\n';
                ++failed;
            }
        };
        run("negative control", CheckNegativeControl);
        run("legacy slide", [&] { CheckSlidingBaseline(game); });
        run("fallback", [&] {
            TestFallback(game, Read(root / "NPC-2.8-20261229/Depth/Iris-depth.glb"), mapping);
        });
        for (const int sign : {-1, 1}) {
            for (const int degrees : {5, 11, 12, 13, 18, 20, 25, 26, 30, 35, 39, 40, 41, 43, 45, 51, 60, 73, 79, 90, 96, 135, 174, 178, 180}) {
                const auto label = "flick " + std::to_string(degrees * sign);
                run(label, [&] {
                    Trial trial(game, mapping, label);
                    trial.Step(sign * degrees);
                    trial.Settle();
                    trial.Check();
                    if (degrees < 40) {
                        Require(!trial.turnFrames && trial.camera.State().bodyYaw == 0,
                                "Subthreshold glance moved the body");
                        Require(trial.probes[0].replants == 1 && trial.probes[1].replants == 1,
                                "A glance broke standing support");
                    } else {
                        Require(trial.turnFrames > 0 && (sign > 0 ? trial.turnRight : trial.turnLeft) > 0,
                                "No matching turn animation for a body turn");
                        Require(trial.probes[0].lift > 4 && trial.probes[1].lift > 4,
                                "A foot never cleared the floor during the turn");
                        if (degrees == 45 || degrees == 90 || degrees == 178) {
                            Require(trial.exchanges && trial.shortestExchange >= 2,
                                    "The next foot lifted before a visible weight transfer");
                            Require(std::min(trial.weakestLift, trial.swingLift) > 5,
                                    "A swing did not clear the floor");
                        }
                        const auto expected = sign * (glm::radians(double(degrees)) - trial.camera.settings.followStop);
                        Require(std::abs(Wrap(trial.camera.State().bodyYaw - expected)) < 1e-6,
                                "Body heading gained a second root rotation");
                    }
                });
            }
            const std::string direction = sign < 0 ? " left" : " right";
            run("sweep then undo" + direction, [&] {
                Trial trial(game, mapping, "sweep then undo" + direction);
                for (int i = 0; i < 30; ++i) trial.Step(sign);
                Require(!trial.turnFrames && trial.camera.State().spineYaw * sign > 0,
                        "A gradual glance skipped torso preparation");
                trial.Step(-30 * sign);
                trial.Settle();
                trial.Check();
                Require(!trial.turnFrames, "A gradual glance committed a step");
            });
            run("extended half turn" + direction, [&] {
                Trial trial(game, mapping, "extended half turn" + direction);
                trial.Step(sign * 165);
                Require(trial.previousMotorYaw * sign > 0 && trial.turnFrames == 1,
                        "The half-turn did not start on its input tick");
                for (int i = 0; i < 8; ++i) trial.Step(0);
                trial.Step(sign * 19);
                trial.Settle();
                trial.Check();
                Require(std::abs(trial.previousYaw - sign * glm::radians(178.)) < 1e-6,
                        "The rear bearing was not reached");
            });
            for (const double yaw : {12.5, 20.0, 26.0, 35.0}) {
                const auto label = "undo " + std::to_string(yaw) + direction;
                run(label, [&] {
                    Trial trial(game, mapping, label);
                    trial.Step(sign * yaw);
                    for (int i = 0; i < 3; ++i) trial.Step(0);
                    trial.Step(-sign * yaw);
                    for (int i = 0; i < 60; ++i) trial.Step(0);
                    trial.Check();
                    Require(!trial.turnFrames && std::abs(trial.camera.State().viewYaw) < 1e-6 &&
                            std::abs(trial.previousYaw) < 1e-6, "Undo triggered a delayed step or residual yaw");
                    for (const auto& foot : trial.probes)
                        Require(foot.planted && foot.replants == 1, "Undo lifted or replanted a foot");
                });
            }
            run("walk from glance" + direction, [&] {
                Trial trial(game, mapping, "walk from glance" + direction);
                trial.Step(30 * sign);
                for (int i = 0; i < 15; ++i) trial.Step(0);
                Require(!trial.turnFrames && std::abs(trial.camera.State().spineYaw) > glm::radians(4.0),
                        "Torso failed to prepare the stationary turn");
                trial.Step(0, {0, 1});
                Require(trial.previousMotorYaw * sign > 0 && !trial.turnFrames,
                        "The first movement tick must steer without a stationary step");
                for (int i = 0; i < 80; ++i) trial.Step(0, {0, 1});
                trial.Settle();
                trial.Check();
            });
            run("free look and center" + direction, [&] {
                Trial trial(game, mapping, "free look and center" + direction);
                trial.Step(120 * sign, {}, false, {.freeLook = true});
                for (int i = 0; i < 20; ++i) trial.Step(0, {}, false, {.freeLook = true});
                trial.Step(0);
                trial.Step(0, {}, false, {.center = true});
                trial.Step(30 * sign, {}, false, {.switchPerspective = true});
                for (int i = 0; i < 30; ++i) trial.Step(0);
                trial.Step(0, {}, false, {.center = true});
                trial.Check();
                Require(!trial.turnFrames && trial.camera.State().firstPerson &&
                        trial.camera.State().viewYaw == 0, "Alt, X or Z changed standing support");
            });
            run("seam" + direction, [&] {
                Trial trial(game, mapping, "seam" + direction, glm::radians(174.0 * sign));
                trial.Step(45 * sign);
                trial.Settle();
                trial.Check();
                Require(trial.seamCrossings == 1 && trial.turnFrames, "Did not cross the signed yaw seam");
            });
            run("continuous" + direction, [&] {
                Trial trial(game, mapping, "continuous" + direction);
                std::mt19937 random(0x1a5eU);
                std::uniform_real_distribution<double> mouse(1.25, 2.75);
                for (int i = 0; i < 210; ++i) trial.Step(sign * mouse(random));
                trial.Settle();
                trial.Check();
                Require(trial.seamCrossings && trial.turnFrames > 120, "Continuous input did not keep stepping");
            });
            run("reversal" + direction, [&] {
                Trial trial(game, mapping, "reversal" + direction);
                trial.Step(90 * sign);
                for (int i = 0; i < 11; ++i) trial.Step(0);
                trial.Step(-150 * sign);
                trial.Settle();
                trial.Check();
                Require(trial.turnLeft && trial.turnRight, "Mouse reversal did not reverse the turn");
            });
            run("handoff" + direction, [&] {
                Trial trial(game, mapping, "handoff" + direction);
                trial.Step(174 * sign);
                for (int i = 0; i < 11; ++i) trial.Step(0);
                Require(trial.controller.Turn().clip.has_value(), "Handoff started outside an active turn");
                for (int i = 0; i < 120; ++i) trial.Step(0, {0, 1});
                trial.Settle();
                trial.Check();
            });
            for (const bool fast : {false, true}) {
                const std::string speed = fast ? "run" : "walk";
                for (const int forward : {-1, 1}) {
                    const auto label = speed + (forward > 0 ? " forward diagonal" : " back diagonal") + direction;
                    run(label, [&] {
                        Trial trial(game, mapping, label, glm::radians(-45.0));
                        const auto& actor = trial.actor;
                        const auto kneeL = actor.FindNode("calf.L").value(), kneeR = actor.FindNode("calf.R").value();
                        const auto joint = [&](Index i) { return pxVec3(actor.World(i)[3]); };
                        // Model +X is left. Reverse travel uses the same leg lanes.
                        const auto angle = glm::radians(45.0 * sign * forward);
                        double ankles = 1, knees = 1, step = 0;
                        for (int i = 0; i < 240; ++i) {
                            const bool diagonal = i >= 40 && i < 200;
                            const double prior = trial.controller.StrideYaw();
                            const auto feet = trial.feet;
                            trial.Step(0, {diagonal ? double(sign) : 0.0, double(forward)}, fast);
                            const auto current = trial.controller.StrideYaw();
                            step = std::max(step, std::abs(current - prior));
                            Require(std::abs(glm::length(trial.feet - feet) / tick - (fast ? runSpeed : walkSpeed)) < 1e-5,
                                    "Diagonal travel changed the speed");
                            if (i >= 40 && i < 210) {
                                const auto left = pxVec3(std::cos(current), 0, std::sin(current));
                                const auto feetDelta = joint(trial.probes[0].ankle) - joint(trial.probes[1].ankle);
                                Require(glm::dot(feetDelta, left) > 0 && glm::dot(joint(kneeL) - joint(kneeR), left) > 0,
                                        "Legs crossed while changing direction");
                            }
                            if (i >= 50 && diagonal) {
                                Require(std::abs(current - angle) < 1e-5, "Stride missed the travel direction");
                                const auto left = glm::normalize(pxVec3(1, 0, sign * forward));
                                const auto separation = joint(trial.probes[0].ankle) - joint(trial.probes[1].ankle);
                                ankles = std::min(ankles, scale * glm::dot(separation, left));
                                knees = std::min(knees, scale * glm::dot(joint(kneeL) - joint(kneeR), left));
                            } else if (i >= 210) Require(std::abs(current) < 1e-5, "Straight stride retained yaw");
                        }
                        for (const auto move : {pxVec2(sign, 0), pxVec2(sign, forward), pxVec2(sign, 0)}) {
                            for (int i = 0; i < 29; ++i) {
                                trial.Step(0, move, fast);
                                const auto feetDelta = joint(trial.probes[0].ankle) - joint(trial.probes[1].ankle);
                                Require(scale * glm::length(feetDelta) > 0.08 &&
                                        scale * glm::length(joint(kneeL) - joint(kneeR)) > 0.08,
                                        "Legs collided during a strafe transition");
                            }
                        }
                        trial.Settle();
                        trial.Check();
                        std::cout << label << " ankle/knee-min-mm=" << 1000 * ankles << "/" << 1000 * knees
                                  << " stride-step-deg=" << glm::degrees(step) << '\n';
                        Require(ankles > 0.03 && knees > 0.02, "Diagonal leg lanes crossed");
                        Require(glm::degrees(step) <= 6.001, "The pelvis snapped when changing direction");
                    });
                }
                run(speed + " curve" + direction, [&] {
                    Trial trial(game, mapping, speed + " curve" + direction);
                    std::mt19937 random(0x1185U);
                    std::uniform_real_distribution<double> delta(0.56, 1.14);
                    for (int i = 0; i < 180; ++i) trial.Step(sign * delta(random), {0, 1}, fast);
                    trial.Settle();
                    trial.Check();
                });
                run(speed + " reverse" + direction, [&] {
                    Trial trial(game, mapping, speed + " reverse" + direction);
                    const auto side = static_cast<double>(sign);
                    for (const auto move : {pxVec2(0, side), pxVec2(0, -side), pxVec2(side, 0), pxVec2(-side, 0)})
                        for (int i = 0; i < 61; ++i) trial.Step(0, move, fast);
                    trial.Settle();
                    trial.Check();
                    Require(trial.probes[0].replants >= 5 && trial.probes[1].replants >= 5,
                            "Reversing direction bypassed the authored support schedule");
                });
            }
        }
        std::cout << "Iris locomotion failed scenarios: " << failed << '\n';
        return failed ? 1 : 0;
    } catch (const std::exception& error) {
        std::cerr << "Iris locomotion fixture failed. " << error.what() << '\n';
        return 1;
    }
}
