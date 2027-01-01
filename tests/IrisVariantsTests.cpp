// Standalone consumer regression against the unmodified Lumen GLBs.
// The alternate proportions, garment and prop live only in process memory.
#include "pixie/runtime/CharacterRig3D.hpp"
#include "pixie/runtime/CharacterVariants3D.hpp"
#include "../src/IrisShowcase.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace pixie;
using Asset = std::shared_ptr<const ModelAsset3D>;
namespace fs = std::filesystem;

void Require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

Asset Read(const fs::path& path) {
    std::string error;
    auto model = LoadModelGlb(path, error);
    Require(model.has_value(), path.filename().string() + " failed to load. " + error);
    return std::make_shared<ModelAsset3D>(std::move(*model));
}

std::size_t Node(const ModelInstance3D& actor, std::string_view name) {
    const auto index = actor.FindNode(name);
    Require(index.has_value(), "Missing node " + std::string(name));
    return *index;
}

pxVec3 Position(const ModelInstance3D& actor, std::size_t node) {
    return pxVec3(actor.World(node)[3]);
}

double Difference(const pxMat4& a, const pxMat4& b) {
    double error = 0;
    for (int i = 0; i < 4; ++i) {
        const double difference = glm::length(a[i] - b[i]);
        Require(std::isfinite(difference), "Non-finite transform");
        error = std::max(error, difference);
    }
    return error;
}

std::size_t Triangles(const ModelAsset3D& model) {
    std::size_t count = 0;
    for (const auto& mesh : model.meshes)
        for (const auto& part : mesh) count += part.mesh.triangles.size();
    return count;
}

Asset Accessory(float size) {
    auto asset = std::make_shared<ModelAsset3D>();
    asset->nodes.emplace_back().mesh = 0;
    asset->meshes.emplace_back().emplace_back().mesh = MakeBoxMesh3D({size, size, size});
    asset->materials.emplace_back();
    return asset;
}

// Isolate the actual tee and sleeves and vary their outline. Keep the original
// per-vertex joint assignments and inverse bind matrices for a deformation check.
Asset Jacket(const ModelAsset3D& body, float width) {
    auto coat = std::make_shared<ModelAsset3D>();
    coat->nodes = body.nodes;
    coat->skins = body.skins;
    coat->materials.emplace_back();
    for (auto& node : coat->nodes) {
        if (!node.mesh) continue;
        if (!node.name.starts_with("07 ") && !node.name.starts_with("08 ")) {
            node.mesh.reset();
            node.skin.reset();
            continue;
        }
        auto& mesh = coat->meshes.emplace_back(body.meshes[*node.mesh]);
        for (auto& primitive : mesh) {
            primitive.material = 0;
            for (auto& vertex : primitive.mesh.vertices) vertex.position.x *= width;
        }
        node.mesh = coat->meshes.size() - 1;
    }
    Require(coat->meshes.size() == 3, "Expected the tee and two sleeves");
    return coat;
}

void CheckOutfit(const Asset& base) {
    CharacterVariants3D a(base), b(base);
    const auto walk = a.Rig().FindClip("Walk");
    Require(walk && a.Rig().Play(*walk) && b.Rig().Play(*walk), "Cannot start independent walk clips");
    Require(a.Advance(0.25) && b.Advance(0.15), "Initial sampling failed");
    a.Sync();
    b.Sync();
    const auto hand = Node(a.Rig(), "hand.R");
    const auto originalA = a.Rig().World(hand), originalB = b.Rig().World(hand);
    constexpr std::array<std::string_view, 3> covered{"07 • A09 cotton tee", "08 • Sleeve.L", "08 • Sleeve.R"};
    const auto shirt = Node(a.Rig(), covered.front());
    Transform3D offset;
    offset.position = {0.01, 0.045, -0.01};
    Mesh3D before, after;
    std::string error;
    for (int variant = 0; variant < 2; ++variant) {
        const auto coat = Jacket(*base, variant == 0 ? 1.05f : 1.14f);
        const auto prop = Accessory(variant == 0 ? 0.02f : 0.035f);
        Require(a.Wear("jacket", coat, covered, error), error);
        Require(a.Attach("wrist", prop, "hand.R", offset, error), error);
        const auto parts = a.Parts();
        Require(parts.size() == 3 && parts[1].slot == "jacket" && parts[2].slot == "wrist", "Duplicate slot");
        Require(!parts[0].Visible(shirt) && parts[1].Visible(shirt) && b.Parts()[0].Visible(shirt),
                "Garment visibility leaked to another actor");
        Require(&parts[1].instance->Asset() == coat.get() && &parts[2].instance->Asset() == prop.get(),
                "The old outfit survived replacement");
        Require(Difference(parts[2].placement, originalA * offset.Matrix()) < 1e-7, "Accessory shifted");
        Require(Difference(a.Rig().World(hand), originalA) < 1e-7 && a.Rig().Time() == 0.25,
                "Outfit changes reset the actor");
        parts[1].instance->Deform(shirt, 0, variant == 0 ? before : after);
    }
    Require(before.vertices.size() == after.vertices.size() && !before.vertices.empty(), "Missing skinned garment");
    float changed = 0;
    for (std::size_t i = 0; i < before.vertices.size(); ++i)
        changed = std::max(changed, glm::length(before.vertices[i].position - after.vertices[i].position));
    Require(changed > 0.001f, "Jacket replacement left all vertices unchanged");
    Require(a.Advance(0.13), "Cannot advance dressed actor");
    a.Sync();
    Require(Difference(a.Parts()[1].instance->World(hand), a.Rig().World(hand)) < 1e-6, "Garment desynchronized");
    Require(Difference(a.Parts()[2].placement, a.Rig().World(hand) * offset.Matrix()) < 1e-7, "Lost wrist prop");
    Require(Difference(b.Rig().World(hand), originalB) < 1e-7 && b.Rig().Time() == 0.15 && b.Parts().size() == 1,
            "An independent actor changed");
    Require(a.Remove("jacket") && a.Parts()[0].Visible(shirt), "Base garment visibility did not recover");
    std::cout << "P2-01 two walking actors, two outfits, maximum vertex change " << changed << " m\n";
}

struct Limb {
    std::size_t root, middle, tip;

    double Length(const ModelInstance3D& model) const {
        return glm::length(Position(model, root) - Position(model, middle)) +
               glm::length(Position(model, middle) - Position(model, tip));
    }

    double Reach(ModelInstance3D& model, pxVec3 target, pxVec3 pole) const {
        const auto result = SolveTwoBoneIK3D(model, {root, middle, tip, target, pole});
        Require(result && !result->limited, "Reachable calibration point was clamped");
        const double distance = glm::length(Position(model, tip) - target);
        Require(std::isfinite(distance), "Invalid endpoint");
        return distance;
    }
};

void CheckRetarget(const Asset& game) {
    ModelInstance3D actor(game);
    const auto walk = actor.FindClip("Walk"), wave = actor.FindClip("Wave");
    Require(walk && wave, "Walk and Wave must be present");
    const Limb leg{Node(actor, "thigh.L"), Node(actor, "calf.L"), Node(actor, "foot.L")};
    const Limb arm{Node(actor, "upper.R"), Node(actor, "fore.R"), Node(actor, "hand.R")};
    const auto pelvis = Node(actor, "pelvis");
    // The original vertex bind remains the common reference shape. The new
    // skeleton changes the length of each segment on both sides of the body.
    auto shape = std::make_shared<ModelAsset3D>(*game);
    for (const auto name : {"calf.R", "calf.L", "foot.R", "foot.L", "fore.R", "fore.L", "hand.R", "hand.L"}) {
        auto& node = shape->nodes[Node(actor, name)];
        Require(node.rest.has_value(), "Missing limb rest transform");
        node.rest->position *= node.name.starts_with("calf") || node.name.starts_with("foot") ? 1.12 : 0.82;
        node.local = node.rest->Matrix();
    }
    const double ankleHeight = Position(actor, leg.tip).y;
    auto& hips = shape->nodes[pelvis];
    hips.rest->position.y += leg.Length(actor) * 0.12;
    hips.local = hips.rest->Matrix();
    shape->clips.clear(); // The destination must obtain motion from the source rig.
    ModelInstance3D other(shape);
    const double legRatio = leg.Length(other) / leg.Length(actor);
    const double armRatio = arm.Length(other) / arm.Length(actor);
    Require(std::abs(legRatio - 1.12) < 1e-5 && std::abs(armRatio - 0.82) < 1e-5, "Wrong limb proportions");

    RigRetarget3D transfer;
    RigRetargetSettings3D settings;
    settings.requireAllSkinJoints = true;
    settings.joints.push_back({"absent", "hand.R"});
    std::string error;
    Require(!transfer.Bind(*game, *shape, settings, error) && error.find("absent") != std::string::npos,
            "Missing required joint went undiagnosed");
    settings.joints.clear();
    Require(transfer.Bind(*game, *shape, settings, error), error);
    Require(actor.Play(*walk), "Cannot start walk");
    const auto startingHand = Position(other, arm.tip);
    const auto plant = pxVec3(Position(actor, leg.tip).x, ankleHeight, Position(actor, leg.tip).z);
    double maxPlantError = 0, maxReachError = 0, waveTravel = 0;
    std::size_t contacts = 0;
    for (int frame = 0; frame < 144; ++frame) {
        const double seconds = frame / 60.0;
        Require(actor.SetLayer(0, *wave, seconds, 1), "Cannot apply wave");
        actor.Advance(1.0 / 60);
        Require(transfer.Apply(actor, other), "Retarget rejected the playable pair");
        waveTravel = std::max(waveTravel, glm::length(Position(other, arm.tip) - startingHand));
        const double phase = actor.Time() / game->clips[*walk].duration;
        // A short stance window within the authored left-foot contact. Compensate
        // for forward travel in actor space and lower the hips for bent-knee clearance.
        if (phase >= 0.20 && phase <= 0.38) {
            const auto target = plant - pxVec3(0, 0, (phase - 0.29) * game->clips[*walk].duration * 1.6);
            for (auto* figure : {&actor, &other}) {
                const auto displacement = Position(*figure, leg.root) - target;
                const double reach = leg.Length(*figure) * 0.99;
                const double horizontal = displacement.x * displacement.x + displacement.z * displacement.z;
                Require(horizontal < reach * reach, "Plant is outside the walking envelope");
                const double lower = std::max(0.0, displacement.y - std::sqrt(reach * reach - horizontal));
                const auto parent = figure->Asset().nodes[pelvis].parent;
                const auto down = pxVec4(0, -lower, 0, 0);
                figure->Edit(pelvis).local.position += pxVec3(parent ? glm::inverse(figure->World(*parent)) * down : down);
                figure->Rebuild();
                maxPlantError = std::max(maxPlantError, leg.Reach(*figure, target, {0, 0, 1}));
                ++contacts;
            }
        }
        if (frame == 143) {
            for (auto* figure : {&actor, &other}) {
                const auto point = Position(*figure, arm.root) + pxVec3(-0.16, 0.14, 0.22);
                maxReachError = std::max(maxReachError, arm.Reach(*figure, point, {0, -1, 0}));
            }
        }
    }
    Require(contacts > 0 && maxPlantError < 0.001 && maxReachError < 0.001 && waveTravel > 0.2,
            "Retargeted movement or endpoint tolerance failed");
    std::cout << "P2-02 leg ratio " << legRatio << ", arm ratio " << armRatio
              << ", wave travel " << waveTravel << " m, " << contacts << " plant samples, max error "
              << maxPlantError << " m, hand error " << maxReachError << " m\n";
}

void CheckLevels(const fs::path& folder) {
    constexpr std::array files{"Iris-depth.glb", "Iris-game.glb", "Iris-distance.glb", "Iris-crowd.glb"};
    const auto base = Read(folder / files[0]);
    CharacterVariants3D actor(base);
    auto& rig = actor.Rig();
    Require(actor.Stats().totalJoints == 106 && !base->clips.empty(), "Wrong short-hair reference");
    std::string error;
    std::array<std::size_t, 4> triangles{Triangles(*base)};
    for (std::size_t i = 1; i < files.size(); ++i) {
        const auto level = Read(folder / files[i]);
        triangles[i] = Triangles(*level);
        Require(triangles[i] < triangles[i - 1], "Expected a lower geometric density");
        Require(actor.AddGeometry(level, error), error);
    }

    const auto face = Node(rig, "02 • Eyes and speech");
    const auto& labels = base->nodes[face].targetNames;
    const auto smile = std::ranges::find(labels, "Smile");
    Require(smile != labels.end(), "A facial channel is missing");
    Require(rig.Play(0) && rig.SetExpression(face, static_cast<std::size_t>(smile - labels.begin()), 0.6f),
            "Cannot set a persistent face expression");
    Transform3D grip;
    grip.position = {0.015, 0.05, 0};
    Require(actor.Attach("held", Accessory(0.03f), "hand.R", grip, error), error);
    constexpr std::array<std::string_view, 6> retained{"head", "foot.L", "foot.R", "hand.L", "Hair.01.B", "tail.01"};
    constexpr std::array<std::size_t, 7> route{0, 1, 2, 3, 2, 1, 0};
    constexpr std::array rates{60, 60, 30, 15, 15, 30, 60};
    double maxError = 0;
    for (std::size_t i = 0; i < route.size(); ++i) {
        const auto level = route[i];
        const auto time = rig.Time();
        const auto previousProp = actor.Parts()[1].placement;
        Require(actor.SelectGeometry(level), "Cannot select a registered level");
        Require(actor.SetActiveJoints(level < 2 ? std::span<const std::string_view>{} :
                                                 std::span<const std::string_view>(retained), error), error);
        Require(actor.SetSimulationRate(rates[i]), "Invalid sample rate");
        Require(rig.Time() == time && Difference(actor.Parts()[1].placement, previousProp) < 1e-7,
                "Changing level moved the clock or the held prop");
        const auto& stats = actor.Stats();
        Require(stats.geometryLevel == level && Triangles(actor.Parts()[0].instance->Asset()) == triangles[level],
                "Geometry selection did not change the rendered model");
        Require(level < 2 ? stats.activeJoints == 106 : stats.activeJoints < 106, "Joint selection failed");

        const auto start = stats.samples;
        for (int frame = 0; frame < 60; ++frame) {
            if (actor.Advance(1.0 / 60)) actor.Sync();
            const auto& body = *actor.Parts()[0].instance;
            for (const auto name : {"head", "hand.L", "hand.R", "Hair.01.B", "Hair.22.A"}) {
                maxError = std::max(maxError, Difference(body.World(Node(body, name)), rig.World(Node(rig, name))));
            }
            Require(body.Pose(Node(body, "02 • Eyes and speech")).weights == rig.Pose(face).weights,
                    "Facial channels diverged across levels");
            maxError = std::max(maxError, Difference(actor.Parts()[1].placement,
                                                      rig.World(Node(rig, "hand.R")) * grip.Matrix()));
        }
        Require(stats.samples - start == static_cast<std::uint64_t>(rates[i]), "Actual sample count differs");
        Require(std::abs(rig.Time() - (time + 1)) < 1e-7, "Simulation LOD changed clip speed");
        std::cout << "P2-03 level " << level << ", triangles " << triangles[level] << ", active joints "
                  << stats.activeJoints << "/" << stats.totalJoints << ", pose samples/s " << stats.samples - start
                  << ", clip time " << rig.Time() << " s, maximum pose/prop difference " << maxError << '\n';
    }
    Require(maxError < 1e-5, "Pose or attachment changed across levels");
}

void CheckShowcase(const fs::path& root, const Asset& game) {
    std::ifstream stream(root / "assets/npcs/iris-gameplay/Iris-gameplay.json");
    const auto config = nlohmann::json::parse(stream);
    const ModelInstance3D source(game);
    std::vector<float> mask(game->nodes.size());
    for (const auto& [name, weight] : config.at("masks").at("wave").items())
        mask.at(Node(source, name)) = weight.get<float>();
    titan::IrisShowcase scene;
    const auto path = [&](std::string_view name) { return root / name; };
    Require(!scene.Active(), "Optional walkers loaded at startup");
    scene.Toggle(game, mask, path);
    Require(scene.Active(), "Showcase did not activate");
    const auto duration = game->clips.at(source.FindClip("Walk").value()).duration;
    std::array<std::size_t, 4> active{};
    std::array<double, 4> rates{};
    std::array<unsigned, 4> visits{};
    for (int frame = 1; frame <= 660; ++frame) {
        scene.Update(1.0 / 60);
        const auto& stats = scene.Statistics();
        Require(std::abs(stats.recordedTime - frame / 60.0) < 1e-7 &&
                std::abs(std::remainder(stats.walkTime - frame / 60.0, duration)) < 1e-7,
                "LOD changed walk or hair clock speed");
        for (std::size_t i = 0; i < visits.size(); ++i) {
            if (stats.visits[i] == visits[i]) continue;
            visits[i] = stats.visits[i];
            active[i] = stats.activeJoints;
            rates[i] = stats.simulationHz;
        }
    }
    const auto& stats = scene.Statistics();
    Require(stats.swaps >= 2 && stats.plants > 100 && stats.reaches > 10, "Incomplete walking showcase");
    Require(stats.maxPlantError < 0.001 && stats.maxReachError < 0.001 && stats.maxSwitchError < 1e-5,
            "Walking showcase contact or pose discontinuity");
    Require(active[0] == 106 && active[3] > 0 && rates[3] == 15, "Missing showcase skeleton or simulation rate");
    for (std::size_t i = 1; i < visits.size(); ++i)
        Require(visits[i] >= 2 && active[i] < active[i - 1] && rates[i] < rates[i - 1],
                "Showcase did not independently reduce the active skeleton and animation frequency");
    std::cout << "Playable walking showcase, " << stats.swaps << " swaps, " << stats.plants
              << " planted foot samples and " << stats.reaches << " reaches, maximum errors "
              << stats.maxPlantError << " / " << stats.maxReachError << " m\n";
    scene.Toggle(game, mask, path);
    Require(!scene.Active(), "Optional walkers did not unload");
}

} // namespace

int main(int argc, char** argv) {
    try {
        Require(argc == 2, "Expected the Lumen project root");
        const auto folder = fs::path(argv[1]) / "assets/npcs";
        const auto game = Read(folder / "iris-gameplay/Iris-gameplay.glb");
        CheckOutfit(game);
        CheckRetarget(game);
        CheckLevels(folder / "NPC-2.8-20261229/Depth-Hair");
        CheckShowcase(fs::path(argv[1]), game);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Iris variants failed. " << error.what() << '\n';
        return 1;
    }
}
