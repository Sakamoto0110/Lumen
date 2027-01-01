// Exercise final runtime poses from the Lumen assets, without a camera or GL context.
#include "IrisInteractions.hpp"
#include "IrisLongHair.hpp"
#include "IrisSecondaryMotion.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using Actor = pixie::ModelInstance3D;
using Asset = std::shared_ptr<const pixie::ModelAsset3D>;
using Index = std::size_t;
constexpr double tick = 1.0 / 60.0;

void Require(bool ok, std::string_view reason) {
    if (!ok) throw std::runtime_error(std::string(reason));
}

Asset Read(const std::filesystem::path& path) {
    std::string error;
    auto model = pixie::LoadModelGlb(path, error);
    if (!model) throw std::runtime_error(path.string() + " - " + error);
    return std::make_shared<pixie::ModelAsset3D>(std::move(*model));
}

Index Node(const Actor& actor, std::string_view name) {
    auto id = actor.FindNode(name);
    if (!id) throw std::runtime_error("Missing joint " + std::string(name));
    return *id;
}

Index Clip(const Actor& actor, std::string_view name) {
    auto id = actor.FindClip(name);
    if (!id) throw std::runtime_error("Missing clip " + std::string(name));
    return *id;
}

pxVec3 Point(const pxMat4& frame) { return pxVec3(frame[3]); }

double Difference(const pxMat4& a, const pxMat4& b) {
    double result = 0;
    for (int i = 0; i < 4; ++i) result = std::max(result, glm::length(a[i] - b[i]));
    return result;
}

pxMat4 Placement(double heading, pxVec3 position) {
    return glm::rotate(glm::translate(pxMat4(1.0), position), heading, pxVec3(0, 1, 0));
}

void CheckWalkingWrist(const Asset& game) {
    Actor actor(game), control(game);
    const auto walk = Clip(actor, "Walk");
    Require(actor.Play(walk) && control.Play(walk), "Cannot start the wrist comparison");
    const auto wrist = Node(actor, "hand.L"), finger = Node(actor, "middle.3.L");
    const auto other = Node(actor, "hand.R");
    auto local = *game->nodes[wrist].rest;
    local.rotation = glm::normalize(local.rotation * glm::angleAxis(0.58, pxVec3(1, 0, 0)));
    const auto start = Point(control.World(other));
    double fingerTravel = 0, otherTravel = 0, otherError = 0, releaseError = 0;
    for (int frame = 0; frame < 90; ++frame) {
        if (frame == 10) Require(actor.OverrideLocal(wrist, local), "Wrist override failed");
        if (frame == 70) actor.ReleaseLocal(wrist);
        actor.Advance(tick);
        control.Advance(tick);
        Require(actor.Time() == control.Time(), "The wrist override changed playback time");
        otherError = std::max(otherError, Difference(actor.World(other), control.World(other)));
        if (frame >= 10 && frame < 70) {
            Require(Difference(actor.Pose(wrist).local.Matrix(), local.Matrix()) < 1e-6, "Wrist lost its override");
            const auto expected = actor.World(wrist) * glm::inverse(control.World(wrist)) * control.World(finger);
            Require(Difference(actor.World(finger), expected) < 1e-6, "Finger did not follow its wrist");
            fingerTravel = std::max(fingerTravel, glm::length(Point(actor.World(finger)) - Point(control.World(finger))));
            otherTravel = std::max(otherTravel, glm::length(Point(actor.World(other)) - start));
        } else if (frame >= 70) {
            for (auto joint : {wrist, finger})
                releaseError = std::max(releaseError, Difference(actor.World(joint), control.World(joint)));
        }
    }
    Require(fingerTravel > 0.005 && otherTravel > 0.01, "The wrist comparison needs visible motion");
    Require(otherError < 1e-6 && releaseError < 1e-6, "Wrist isolation or release failed");
    std::cout << "P1-02 finger displacement " << fingerTravel << " m, opposite hand travel " << otherTravel
              << " m, maximum opposite and release matrix errors " << otherError << " / " << releaseError << '\n';
}

void CheckSeatTransitions(const Asset& game) {
    Actor actor(game);
    titan::IrisInteractions controls;
    const auto seat = glm::scale(Placement(-0.81, {1, 4, 2}), pxVec3(1.65 / 1.55690));
    // These clips use the seat origin even while standing. The standing
    // root is 36 cm forward of that point in Iris-gameplay.json.
    const auto standing = glm::translate(seat, pxVec3(0, 0, 0.36));
    Require(actor.Play(Clip(actor, "Idle")), "Missing standing pose");
    const auto original = actor.Clip();
    Require(controls.Bind(actor) && actor.Clip() == original, "Contact binding interrupted playback");
    const std::array feet{Node(actor, "foot.L"), Node(actor, "foot.R"),
                          Node(actor, "toes.L"), Node(actor, "toes.R")};
    const auto elbow = Node(actor, "fore.R"), hand = Node(actor, "hand.R"), finger = Node(actor, "middle.3.R");
    std::array<pxVec3, 4> planted{};
    for (Index i = 0; i < feet.size(); ++i) planted[i] = Point(standing * actor.World(feet[i]));
    double error = 0, trayGap = 1e6;
    for (const std::string_view name : {"SitDown", "SitIdle", "StandUp", "Idle"}) {
        const auto clip = Clip(actor, name);
        Require(actor.Play(clip, false), "Missing seat transition");
        const bool seated = name == "SitDown" || name == "SitIdle";
        const auto root = name == "Idle" ? standing : seat;
        const int count = name == "Idle" || name == "SitIdle" ? 1 :
            static_cast<int>(std::round(game->clips[clip].duration / tick));
        for (int frame = 0; frame <= count; ++frame) {
            Require(actor.Seek(frame * tick) && controls.Step(actor, root, tick, seated, false),
                    "Seat transition failed");
            for (Index i = 0; i < feet.size(); ++i)
                error = std::max(error, glm::length(Point(root * actor.World(feet[i])) - planted[i]));
            const auto tray = Point(glm::inverse(root) * controls.CupWorld()) - pxVec3(0, 0.0605, 0);
            const auto gap = [&](Index a, Index b) {
                for (int s = 0; s <= 24; ++s) {
                    const auto pos = glm::mix(Point(actor.World(a)), Point(actor.World(b)), s / 24.0);
                    const auto outside = glm::max(glm::abs(pos - tray) - pxVec3(0.085, 0.008, 0.075), pxVec3(0));
                    trayGap = std::min(trayGap, glm::length(outside) - 0.036);
                }
            };
            gap(elbow, hand);
            gap(hand, finger);
        }
    }
    std::cout << "P1-03 SitDown and StandUp maximum ankle/toe drift " << error
              << " m, minimum arm clearance from tray " << trayGap << " m\n";
    Require(error < 0.0005 && trayGap > 0, "Seat transition slid the feet or crossed the tray");
}

void CheckInteraction(const Asset& game) {
    Actor actor(game);
    titan::IrisInteractions controls;
    titan::IrisSecondaryMotion motion;
    Require(controls.Bind(actor) && motion.Bind(actor), "Cannot bind gameplay rig");
    Require(!controls.CupVisible() && !controls.HoldingCup(), "Cup appeared before seating");
    Require(!controls.Step(actor, pxMat4(0.0), tick, true, true), "Singular placement accepted");
    Require(!controls.Step(actor, pxMat4(1.0), -tick, true, true), "Negative step accepted");
    Require(!controls.PlaceCup({0, 0, std::numeric_limits<double>::infinity()}), "Infinite cup accepted");
    const Index pelvis = Node(actor, "pelvis"), hand = Node(actor, "hand.R");
    const Index upper = Node(actor, "upper.R"), fore = Node(actor, "fore.R");
    const Index finger = Node(actor, "middle.2.R");
    const std::array feet{Node(actor, "foot.L"), Node(actor, "foot.R")};
    const auto seat = Placement(0.74, {4.5, -0.28, 3.7});
    Require(actor.Play(Clip(actor, "SitIdle")), "Cannot sit");
    auto previous = Point(actor.World(hand));
    pxMat4 grip(1.0), loose(1.0);
    double worstFoot = 0, worstStep = 0, gripDrift = 0;
    for (int frame = 0; frame < 75; ++frame) {
        actor.Advance(tick);
        const auto open = actor.Pose(finger).local.rotation;
        // Deliberately move the pelvis. Playing SitIdle alone would otherwise
        // make this test pass even with both IK chains disconnected.
        actor.Edit(pelvis).local.position += pxVec3(0.020, 0.014, 0.009) * std::sin(frame * 0.18);
        actor.Rebuild();
        const bool held = controls.HoldingCup();
        const bool reach = frame >= 18;
        Require(controls.Step(actor, seat, tick, true, reach), "Seated IK failed");
        Require(motion.Step(actor, seat, tick), "Could not pose seated colliders");
        Require(controls.CupVisible(), "No reachable prop");
        if (frame == 0) loose = controls.CupWorld();
        if (frame >= 14) {
            for (Index i = 0; i < feet.size(); ++i) {
                const pxVec3 target(i == 0 ? 0.09375 : -0.11250, 0.161249, 0.345);
                worstFoot = std::max(worstFoot, glm::length(Point(actor.World(feet[i])) - target));
            }
        }
        const auto wrist = Point(actor.World(hand));
        worstStep = std::max(worstStep, glm::length(wrist - previous));
        previous = wrist;
        if (!controls.HoldingCup()) {
            Require(controls.CupWorld() == loose, "Cup drifted before contact");
        } else if (!held) {
            Require(reach && frame >= 35 && frame < 45, "Instant or delayed reach");
            Require(glm::length(Point(controls.CupWorld()) - Point(loose)) < 0.001, "Cup snapped at pickup");
            grip = glm::inverse(seat * actor.World(hand)) * controls.CupWorld();
            Require(!controls.PlaceCup(pxVec3(0.0)), "Handheld cup was teleported");
        } else {
            gripDrift = std::max(gripDrift, Difference(seat * actor.World(hand) * grip, controls.CupWorld()));
        }
        if (frame == 74)
            Require(std::abs(glm::dot(open, actor.Pose(finger).local.rotation)) < 0.98, "Fingers stayed open");
    }
    Require(controls.HoldingCup() && worstStep < 0.045 && worstFoot < 0.0001, "Reach jump or sliding ankle");
    std::cout << "P1-03 maximum seated ankle residual " << worstFoot << " m, maximum wrist step "
              << worstStep << " m at 60 Hz\n";

    Require(actor.Play(Clip(actor, "Walk"), true, 0.28), "Cannot walk");
    auto world = seat;
    for (int frame = 0; frame < 90; ++frame) {
        actor.Advance(tick);
        world = Placement(0.74 + frame * tick, {4.5 + frame * 0.018, -0.28, 3.7 + frame * 0.012});
        Require(controls.Step(actor, world, tick, false, true) && controls.HoldingCup(), "Lost walking grip");
        Require(motion.Step(actor, world, tick), "Walking secondary motion failed");
        gripDrift = std::max(gripDrift, Difference(world * actor.World(hand) * grip, controls.CupWorld()));
    }
    Require(gripDrift < 1e-7, "Cup slipped while walking and turning");
    const auto release = controls.CupWorld();
    Require(glm::length(Point(release) - Point(loose)) > 1.0, "Stationary prop during walk");
    for (int frame = 0; frame < 30; ++frame) {
        actor.Advance(tick);
        const auto fk = actor.World(hand);
        Require(controls.Step(actor, world, tick, false, false), "Cannot release");
        Require(!controls.HoldingCup() && controls.CupWorld() == release, "Release changed the cup world pose");
        if (frame == 29) Require(Difference(fk, actor.World(hand)) < 1e-8, "Hand did not return to FK");
    }
    Require(controls.PlaceCup({100, 2, -300}), "Cannot place a loose cup");
    for (int frame = 0; frame < 42; ++frame) {
        actor.Advance(tick);
        const auto lengths = [&] {
            return pxVec2(glm::length(Point(actor.World(upper)) - Point(actor.World(fore))),
                          glm::length(Point(actor.World(fore)) - Point(actor.World(hand))));
        };
        const auto before = lengths();
        Require(controls.Step(actor, world, tick, false, true), "Cannot constrain unreachable cup");
        Require(!controls.HoldingCup() && glm::length(lengths() - before) < 1e-5, "Impossible grip or stretched arm");
    }
    std::cout << "P1-06 walked and turned with a fixed grip, maximum drift " << gripDrift
              << " m, world pose preserved on release. Unreachable cup rejected.\n";
}

void CheckProbes(const Asset& game) {
    Actor actor(game);
    titan::IrisSecondaryMotion motion;
    Require(motion.Bind(actor), "Collider binding failed");
    const auto arm = Node(actor, "upper.R"), elbow = Node(actor, "fore.R"), hand = Node(actor, "hand.R");
    const auto spine = Node(actor, "spine"), neck = Node(actor, "neck"), chest = Node(actor, "chest");
    const auto wave = Clip(actor, "Wave");
    const auto world = Placement(-1.17, {-5, 1, 14});
    double maxLift = 0;
    for (const auto name : {"Idle", "SitIdle"}) {
        actor.ClearLayer(0);
        Require(actor.Play(Clip(actor, name)), "Cannot pose body");
        const double startY = Point(actor.World(hand)).y;
        for (int frame = 0; frame <= 48; ++frame) {
            Require(actor.SetLayer(0, wave, frame * 0.05, 1.0f), "Wave layer failed");
            actor.Advance(tick);
            actor.Edit(chest).local.rotation *= glm::angleAxis(0.46 * std::sin(frame * 0.1), pxVec3(0, 1, 0));
            actor.Rebuild();
            Require(motion.Step(actor, world, tick), "Live collider update failed");
            const auto probes = motion.Colliders();
            Require(probes.size() == 12, "Missing moving capsule");
            const auto joint = [&](Index i) { return Point(world * actor.World(i)); };
            const auto backA = pxVec3(world * actor.World(spine) * pxVec4(-0.044, 0, -0.006, 1));
            const auto backB = pxVec3(world * actor.World(neck) * pxVec4(-0.044, -0.042, -0.006, 1));
            const auto check = [&](Index i, pxVec3 a, pxVec3 b) {
                Require(glm::length(probes[i].start - a) < 1e-8 && glm::length(probes[i].end - b) < 1e-8,
                        "Collider lagged its joint");
                Require(std::abs(probes[i].SignedDistance((a + b) * 0.5) + probes[i].radius) < 1e-8,
                        "Probe failed to detect contact");
            };
            check(3, joint(Node(actor, "upper.L")), joint(arm));
            check(8, backA, backB);
            check(10, joint(arm), joint(elbow));
            check(11, joint(elbow), joint(hand));
            maxLift = std::max(maxLift, joint(hand).y - world[3].y - startY);
        }
    }
    Require(maxLift > 0.4, "Arm never rose");
    std::cout << "P1-04 same-tick shoulder, back and arm contacts standing and seated. Hand lift "
              << maxLift << " m\n";
}

void CheckDynamics(const Asset& asset, Index guides, Index links) {
    Actor actor(asset), control(asset);
    titan::IrisSecondaryMotion live, still;
    Require(live.Bind(actor) && still.Bind(control), "Secondary motion rig failed to bind");
    Require(live.GuideCount() == guides && live.HairJointCount() == links, "Missing hair strands");
    const auto mask = live.AnimationMask();
    Require(mask.size() == asset->nodes.size() &&
            static_cast<Index>(std::count(mask.begin(), mask.end(), 0)) == links + 11, "Wrong recorded channel mask");
    Require(actor.Play(0) && control.Play(0), "Cannot sample reference clip");
    Require(actor.Seek(0.21) && control.Seek(0.21), "Cannot seek reference clip");
    const auto first = Node(actor, guides == 23 ? "Long.01.01" : "Hair.01.A");
    Require(mask[first] == 0 && mask[Node(actor, "ear.L")] == 0 && mask[Node(actor, "tail.09")] == 0,
            "Recorded channels still drive live chains");
    const auto ear = Node(actor, "ear.L"), tail = Node(actor, "tail.09");
    Require(!live.Step(actor, pxMat4(1), tick, {0, std::numeric_limits<double>::quiet_NaN(), 0}),
            "Nonfinite wind was accepted");
    Require(!live.Step(actor, glm::scale(pxMat4(1), pxVec3(1, 1, 2)), tick), "Nonuniform placement accepted");

    std::mt19937 random(0x28012026u);
    std::uniform_real_distribution<double> gust(-8.0, 8.0);
    const pxVec3 origin{1.5, -0.2, 4.1};
    auto world = Placement(0, origin);
    double minimum = 1e6, hairResponse = 0, earResponse = 0, tailResponse = 0;
    double settledEar = 0, settledTail = 0;
    pxVec3 lastEar(0), lastTail(0);
    for (int frame = 0; frame < 240; ++frame) {
        const double yaw = std::clamp((frame - 8.0) / 24.0, 0.0, 1.0) * 1.27;
        world = Placement(yaw, origin);
        const pxVec3 wind = frame >= 15 && frame < 55 ?
            pxVec3(14.0 + gust(random), gust(random) * 0.3, gust(random)) : pxVec3(0);
        Require(live.Step(actor, world, tick, wind) && still.Step(control, world, tick), "Turn or gust failed");
        const auto tips = live.Tips();
        Require(tips.size() == links + 11 && still.Tips().size() == tips.size(), "Wrong dynamic joint count");
        const auto endOf = [&](Index id, double length) {
            return pxVec3(world * actor.World(id) * pxVec4(0, length, 0, 1));
        };
        Require(glm::length(tips[links] - endOf(ear, 0.075)) < 1e-7 &&
                glm::length(tips.back() - endOf(tail, 0.060)) < 1e-7, "Rendered pose diverged from live motion");
        for (Index link = 0; link < links; ++link) {
            Require(pixie::IsFinite3D(tips[link]), "Nonfinite hair point");
            hairResponse = std::max(hairResponse, glm::length(tips[link] - still.Tips()[link]));
            // Interpolate from this link's actual parent. The GLB stores its
            // two-joint fringe before the long strands, in scene traversal order.
            const auto start = Point(world * actor.World(live.HairJoints()[link]));
            for (int sample = 0; sample <= 4; ++sample) {
                const auto point = glm::mix(start, tips[link], sample * 0.25);
                for (const Index collider : {2u, 3u, 4u, 5u, 8u, 9u})
                    minimum = std::min(minimum, live.Colliders()[collider].SignedDistance(point));
            }
        }
        earResponse = std::max(earResponse, glm::length(tips[links] - still.Tips()[links]));
        tailResponse = std::max(tailResponse, glm::length(tips.back() - still.Tips().back()));
        if (frame > 220) {
            settledEar = std::max(settledEar, glm::length(tips[links] - lastEar));
            settledTail = std::max(settledTail, glm::length(tips.back() - lastTail));
        }
        lastEar = tips[links];
        lastTail = tips.back();
    }
    std::cout << "P1-05 " << guides << " hair guides, " << links << " hair joints. Minimum body clearance "
              << minimum << " m. Hair, ear and tail wind responses " << hairResponse << ", " << earResponse
              << ", " << tailResponse << " m. Final ear and tail drift " << settledEar << ", " << settledTail
              << " m/tick\n";
    Require(minimum > -0.0005, "Hair crossed a shoulder or the back");
    if (guides == 23) Require(minimum < 0.025, "No shoulder or back contact exercised");
    Require(hairResponse > 0.01 && earResponse > 0.001 && tailResponse > 0.01, "No independent wind response");
    Require(settledEar < 1e-5 && settledTail < 0.0005, "Ear or tail did not settle");
    live.Reset();
    still.Reset();
    Require(live.Step(actor, world, 0) && still.Step(control, world, 0), "Cannot reset after teleport");
    for (Index i = 0; i < live.Tips().size(); ++i)
        Require(glm::length(live.Tips()[i] - still.Tips()[i]) < 1e-8, "Wind leaked across reset");
}

void CheckWalkAndComparison(const Asset& asset, const Asset& gameplay) {
    Actor actor(asset), reference(asset);
    titan::IrisLongHair hair;
    Require(hair.Bind(actor, gameplay) && hair.Live(), "Long hair is not live by default");
    Require(reference.Play(Clip(reference, "Iris | 3D controls")), "Missing recorded take");
    const auto head = Node(actor, "head"), foot = Node(actor, "foot.L");
    const auto guide = Node(actor, "Long.08.09");
    Index mesh = 0;
    while (mesh < asset->nodes.size() && !asset->nodes[mesh].name.starts_with("04 ")) ++mesh;
    Require(mesh < asset->nodes.size() && asset->nodes[mesh].mesh, "Missing long hair mesh");
    pxMat4 world(1.0);
    pxVec3 previous(0);
    double walk = 0, gust = 0, swing = 0, minimum = 1e6, meshMinimum = 1e6;
    pixie::Mesh3D live, recorded;
    Index samples = 0, intersections = 0;
    for (int frame = 0; frame < 360; ++frame) {
        const bool nearby = frame >= 61 && frame < 97;
        const auto eye = nearby ? previous + pxVec3(-0.8, 1.65, 0.1) : pxVec3(4.3, 5.65, 10.0);
        Require(hair.Step(actor, world, tick, eye), "Walking hair simulation failed");
        if (nearby) Require(glm::length(Point(world) - previous) < 1e-8, "NPC failed to yield");
        if (frame > 0) walk += glm::length(Point(world) - previous);
        previous = Point(world);
        swing = std::max(swing, std::abs(Point(actor.World(foot)).z));
        gust = std::max(gust, glm::length(hair.Wind()));
        const auto& motion = hair.Motion();
        if (frame % 15 == 0) {
            // Also report the skinned lock surface against the body proxies.
            // A vertex inside a proxy is distinct from a triangle intersection.
            actor.Deform(mesh, 0, live);
            for (const auto& vertex : live.vertices) {
                const auto position = pxVec3(world * pxVec4(pxVec3(vertex.position), 1.0));
                double clearance = 1e6;
                for (const auto i : {2u, 3u, 4u, 5u, 8u, 9u})
                    clearance = std::min(clearance, motion.Colliders()[i].SignedDistance(position));
                meshMinimum = std::min(meshMinimum, clearance);
                ++samples;
                if (clearance < 0) ++intersections;
            }
        }
        for (Index j = 0; j < motion.HairJointCount(); ++j) {
            const auto a = Point(world * actor.World(motion.HairJoints()[j]));
            const auto b = motion.Tips()[j];
            for (const auto i : {2u, 3u, 4u, 5u, 8u, 9u}) {
                for (int s = 0; s <= 4; ++s)
                    minimum = std::min(minimum, motion.Colliders()[i].SignedDistance(glm::mix(a, b, s * 0.25)));
            }
        }
    }
    std::cout << "P1-05 walked " << walk << " m, foot excursion " << swing << " m, peak wind "
              << gust << " m/s^2, minimum moving shoulder and back clearance " << minimum << " m\n";
    std::cout << "P1-05 sampled skinned lock vertices inside shoulder/back proxies " << intersections
              << "/" << samples << ", minimum signed distance " << meshMinimum << " m\n";
    Require(walk > 3.0 && swing > 0.14 && gust > 3.0, "Missing walk, stride or wind");
    Require(minimum > -0.0005, "Walking hair penetrated the torso or shoulder");
    Require(samples > 0 && intersections == 0, "Skinned hair crossed a moving shoulder or back proxy");
    const auto time = actor.Time();
    const auto headPose = actor.World(head), footPose = actor.World(foot);
    actor.Deform(mesh, 0, live);
    Require(hair.SetLive(actor, false) && !hair.Live(), "Cannot select recorded hair");
    Require(reference.Seek(time), "Cannot seek recorded reference");
    const auto samePose = [&] {
        return actor.Time() == time && Difference(actor.World(head), headPose) < 1e-8 &&
               Difference(actor.World(foot), footPose) < 1e-8;
    };
    Require(samePose(), "Recorded comparison changed time or body pose");
    Require(Difference(actor.Pose(guide).local.Matrix(), reference.Pose(guide).local.Matrix()) < 1e-8,
            "Recorded comparison did not restore the authored joint channels");
    actor.Deform(mesh, 0, recorded);
    Require(recorded.vertices.size() == live.vertices.size(), "Comparison changed the hair topology");
    float delta = 0;
    for (Index i = 0; i < live.vertices.size(); ++i)
        delta = std::max(delta, glm::length(live.vertices[i].position - recorded.vertices[i].position));
    Require(delta > 0.005f, "Live and recorded hair produced the same skinned vertices");
    Require(hair.SetLive(actor, true) && hair.Live() && samePose(), "Returning to live restarted playback");
    std::cout << "P1-05 live and recorded mesh " << live.vertices.size() << " vertices at " << time
              << " s, maximum difference " << delta << " m, unchanged head and foot\n";
}

} // namespace

int main(int argc, char** argv) {
    try {
        Require(argc == 2, "Expected the Lumen project root");
        const auto root = std::filesystem::path(argv[1]) / "assets/npcs";
        const auto game = Read(root / "iris-gameplay/Iris-gameplay.glb");
        CheckWalkingWrist(game);
        CheckSeatTransitions(game);
        CheckInteraction(game);
        CheckProbes(game);
        const auto variants = root / "NPC-2.8-20261229";
        CheckDynamics(Read(variants / "Depth-Hair/Iris-game.glb"), 22, 44);
        const auto longHair = Read(variants / "Depth-Long/Iris-long.glb");
        CheckDynamics(longHair, 23, 186);
        CheckWalkAndComparison(longHair, game);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Iris motion failed. " << error.what() << '\n';
        return 1;
    }
}
