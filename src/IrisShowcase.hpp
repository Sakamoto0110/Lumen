#pragma once

#include "CdcModelBindings.hpp"
#include "pixie/core/Log.hpp"
#include "pixie/render/3d/MeshRenderer3D.hpp"
#include "pixie/runtime/CharacterRig3D.hpp"
#include "pixie/runtime/CharacterVariants3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace titan {

/// Optional bridge demonstration. Assets and GPU resources live only while the
/// two walkers replace the normal bystanders. Both views borrow one pose.
class IrisShowcase {
    using Asset = std::shared_ptr<const pixie::ModelAsset3D>;
    using Rig = pixie::ModelInstance3D;
    using Body = pixie::CharacterVariants3D;
    using Resolver = std::function<std::filesystem::path(std::string_view)>;
    static constexpr std::array files{"Iris-depth.glb", "Iris-game.glb", "Iris-distance.glb", "Iris-crowd.glb"};
    static constexpr std::array<std::string_view, 3> covered{
        "07 • A09 cotton tee", "08 • Sleeve.L", "08 • Sleeve.R"
    };
    static constexpr double scale = 1.65 / 1.55690;
    static constexpr double length = 5.30, radius = 0.96, speed = 1.60;
    static constexpr double halfLap = length + std::numbers::pi * radius;

public:
    struct Report {
        std::array<unsigned, 4> visits{};
        std::size_t swaps = 0, plants = 0, reaches = 0;
        double maxPlantError = 0, maxReachError = 0, maxSwitchError = 0;
        double recordedTime = 0, walkTime = 0;
        std::size_t activeJoints = 0;
        double simulationHz = 0;
    };

private:
    static std::size_t Node(const Rig& rig, std::string_view name) {
        if (const auto id = rig.FindNode(name)) return *id;
        throw std::runtime_error("Missing required walker joint or mesh '" + std::string(name) + "'");
    }

    static pxVec3 Position(const Rig& rig, std::size_t node) { return pxVec3(rig.World(node)[3]); }

    // Leave the imported inverse binds untouched. The changed rest skeleton
    // lengthens both legs 12% and shortens both arms 18% in all four meshes.
    static Asset Shape(const Resolver& resolve, std::size_t level) {
        const auto name = std::string("assets/npcs/NPC-2.8-20261229/Depth-Hair/") + files[level];
        std::string error;
        auto model = pixie::LoadModelGlb(resolve(name), error);
        if (!model) throw std::runtime_error(name + " " + error);
        auto asset = std::make_shared<pixie::ModelAsset3D>(std::move(*model));
        const Rig rest(asset);
        const auto segment = [&](std::string_view joint) -> pixie::ModelNode3D& {
            auto& node = asset->nodes[Node(rest, joint)];
            if (!node.rest) throw std::runtime_error("Missing rest transform for " + node.name);
            return node;
        };
        const double leg = glm::length(segment("calf.L").rest->position) +
                           glm::length(segment("foot.L").rest->position);
        for (const auto joint : {"calf.R", "calf.L", "foot.R", "foot.L", "fore.R", "fore.L", "hand.R", "hand.L"}) {
            auto& node = segment(joint);
            node.rest->position *= node.name.starts_with("calf") || node.name.starts_with("foot") ? 1.12 : 0.82;
            node.local = node.rest->Matrix();
        }
        auto& pelvis = segment("pelvis");
        pelvis.rest->position.y += leg * 0.12;
        pelvis.local = pelvis.rest->Matrix();
        if (level) asset->clips.clear();
        return asset;
    }

    // Follow the actual front seam, including its skin weights, instead of
    // hanging a rigid strip off a single chest joint.
    static pixie::ModelPrimitive3D Zip(const pixie::ModelPrimitive3D& cloth) {
        pixie::ModelPrimitive3D strip;
        strip.material = 2;
        for (int row = 0; row <= 44; ++row) {
            const float y = 0.99f + static_cast<float>(row) * 0.009f;
            float best = 100;
            std::size_t index = 0;
            for (std::size_t i = 0; i < cloth.mesh.vertices.size(); ++i) {
                const auto& p = cloth.mesh.vertices[i].position;
                if (p.z <= 0) continue;
                const float distance = glm::length(pxVec2f(0.28f * p.x, p.y - y));
                if (distance < best) { best = distance; index = i; }
            }
            const auto& front = cloth.mesh.vertices[index];
            for (const auto side : {-1.0f, 1.0f}) {
                strip.mesh.vertices.push_back({{side * 0.005f, y, front.position.z + 0.006f}, {0, 0, 1}, {0, 0}});
                strip.influences.push_back(cloth.influences.at(index));
            }
            const auto end = static_cast<std::uint32_t>(strip.mesh.vertices.size());
            if (row > 0) {
                strip.mesh.triangles.push_back({end - 4, end - 3, end - 1});
                strip.mesh.triangles.push_back({end - 4, end - 1, end - 2});
            }
        }
        return strip;
    }

    static Asset Jacket(const pixie::ModelAsset3D& base, bool amber) {
        auto asset = std::make_shared<pixie::ModelAsset3D>();
        asset->nodes = base.nodes;
        asset->skins = base.skins;
        asset->materials.resize(3);
        asset->materials[0].surface.baseColor = amber ? pxVec4f(0.74f, 0.18f, 0.025f, 1) :
                                                       pxVec4f(0.09f, 0.055f, 0.52f, 1);
        asset->materials[1].surface.baseColor = amber ? pxVec4f(0.08f, 0.045f, 0.04f, 1) :
                                                       pxVec4f(0.025f, 0.028f, 0.12f, 1);
        asset->materials[2].surface.baseColor = {0.94f, 0.82f, 0.55f, 1};
        asset->materials[2].surface.metallic = 0.6f;
        for (auto& node : asset->nodes) {
            if (!node.mesh) continue;
            if (std::ranges::find(covered, node.name) == covered.end()) {
                node.mesh.reset();
                node.skin.reset();
                continue;
            }
            auto& mesh = asset->meshes.emplace_back(base.meshes.at(*node.mesh));
            node.mesh = asset->meshes.size() - 1;
            const bool torso = node.name == covered.front();
            for (std::size_t i = 0; i < mesh.size(); ++i) {
                auto& piece = mesh[i];
                piece.material = i == 0 && torso ? 0 : (i + 1 == mesh.size() ? 2 : 1);
                for (auto& vertex : piece.mesh.vertices) {
                    auto& point = vertex.position;
                    point.x *= amber ? 1.055f : 1.035f;
                    point.z *= 1.055f;
                    if (torso && point.y < 1.08f)
                        point.y -= (1.08f - point.y) * (amber ? 0.35f : 0.15f);
                    if (!torso && point.y < 1.35f) point.y -= (1.35f - point.y) * 0.48f;
                }
            }
            if (torso) mesh.push_back(Zip(mesh.front()));
        }
        return asset;
    }

    static Asset Cuff(bool amber) {
        auto asset = std::make_shared<pixie::ModelAsset3D>();
        asset->nodes.emplace_back().mesh = 0;
        auto& pieces = asset->meshes.emplace_back();
        const float width = amber ? 0.019f : 0.030f;
        pieces.emplace_back().mesh = pixie::MakeBoxMesh3D({0.034f, width, 0.034f});
        auto& band = asset->materials.emplace_back().surface;
        band.baseColor = {0.03f, 0.04f, 0.055f, 1};
        band.metallic = 0.65f;
        auto& light = asset->materials.emplace_back().surface;
        light.baseColor = amber ? pxVec4f(0.15f, 0.92f, 0.79f, 1) : pxVec4f(1, 0.48f, 0.06f, 1);
        light.emissive = pxVec3f(light.baseColor) * 0.75f;
        for (const auto y : {-0.012f, 0.012f}) {
            auto& stripe = pieces.emplace_back();
            stripe.material = 1;
            stripe.mesh = pixie::MakeBoxMesh3D({0.036f, 0.005f, 0.036f});
            for (auto& vertex : stripe.mesh.vertices) vertex.position.y += amber ? 0.0f : y;
            if (amber) break;
        }
        return asset;
    }

    // A closed path with straight passes in front of the mirror and semicircular
    // turns. Arc length gives a constant root speed and a continuous tangent.
    static pxMat4 Route(double distance) {
        double s = std::fmod(distance + 0.5 * length + 2 * halfLap, 2 * halfLap);
        const double sign = s < halfLap ? 1.0 : -1.0;
        if (s >= halfLap) s -= halfLap;
        const double arc = std::max(0.0, s - length) / radius;
        const double x = std::min(s, length) - 0.5 * length + radius * std::sin(arc);
        const pxVec3 feet{5.5 + sign * x, 4.0, 9.92 + sign * radius * std::cos(arc)};
        const auto yaw = sign * std::numbers::pi * 0.5 + arc;
        return pixie::Transform3D{feet, glm::angleAxis(yaw, pxVec3(0, 1, 0)), pxVec3(scale)}.Matrix();
    }

    struct Walker {
        Body body;
        pxMat4 placement{1.0};
        std::size_t pelvis, face;
        std::array<pixie::TwoBoneIK3D, 2> legs{};
        pixie::TwoBoneIK3D arm{};
        std::array<pxVec3, 2> ankle{};

        explicit Walker(Asset asset) : body(std::move(asset)) {
            auto& rig = body.Rig();
            pelvis = Node(rig, "pelvis");
            face = Node(rig, "02 • Eyes and speech");
            arm = {Node(rig, "upper.R"), Node(rig, "fore.R"), Node(rig, "hand.R")};
            arm.bendDirection = {0, -1, 0};
            for (std::size_t i = 0; i < legs.size(); ++i) {
                const auto side = i == 0 ? ".L" : ".R";
                legs[i] = {Node(rig, std::string("thigh") + side), Node(rig, std::string("calf") + side),
                           Node(rig, std::string("foot") + side)};
                ankle[i] = Position(rig, legs[i].tip);
                ankle[i].z = 0;
            }
        }

        void Constrain(double distance, double walkPhase, double interval, double gesture, Report& report) {
            auto& rig = body.Rig();
            double drop = 0;
            for (std::size_t i = 0; i < legs.size(); ++i) {
                auto& leg = legs[i];
                const double phase = std::fmod(walkPhase + (i == 0 ? 0.0 : 0.5), 1.0);
                leg.weight = glm::smoothstep(0.0, 0.12, phase) * (1 - glm::smoothstep(0.46, 0.58, phase));
                if (leg.weight <= 0) continue;
                const auto mid = Route(distance + (0.29 - phase) * interval * speed);
                leg.target = pxVec3(glm::inverse(placement) * mid * pxVec4(ankle[i], 1));
                const auto hip = Position(rig, leg.root);
                const auto knee = Position(rig, leg.middle);
                const auto reach = (glm::length(hip - knee) + glm::length(knee - Position(rig, leg.tip))) * 0.996;
                const auto delta = hip - leg.target;
                const double vertical = std::sqrt(std::max(0.0, reach * reach - delta.x * delta.x - delta.z * delta.z));
                drop = std::max(drop, (delta.y - vertical) * leg.weight);
            }
            if (drop > 0) {
                const auto parent = rig.Asset().nodes[pelvis].parent;
                const auto down = pxVec4(0, -drop, 0, 0);
                rig.Edit(pelvis).local.position += pxVec3(parent ? glm::inverse(rig.World(*parent)) * down : down);
                rig.Rebuild();
            }
            for (const auto& leg : legs) {
                if (leg.weight <= 0) continue;
                const auto foot = glm::normalize(glm::quat_cast(glm::dmat3(rig.World(leg.tip))));
                const auto result = pixie::SolveTwoBoneIK3D(rig, leg);
                if (!result) throw std::runtime_error("Invalid walker leg chain");
                const auto shin = glm::normalize(glm::quat_cast(glm::dmat3(rig.World(leg.middle))));
                rig.Edit(leg.tip).local.rotation = glm::normalize(glm::inverse(shin) * foot);
                rig.Rebuild();
                if (leg.weight >= 0.999999) {
                    ++report.plants;
                    report.maxPlantError = std::max(report.maxPlantError, scale * glm::length(result->reached - leg.target));
                }
            }
            arm.weight = glm::smoothstep(1.42, 1.72, gesture) * (1 - glm::smoothstep(1.98, 2.32, gesture));
            if (arm.weight > 0) {
                arm.target = Position(rig, arm.root) + pxVec3(-0.16, 0.14, 0.22);
                const auto result = pixie::SolveTwoBoneIK3D(rig, arm);
                if (!result) throw std::runtime_error("Invalid walker arm chain");
                if (arm.weight >= 0.999999) {
                    ++report.reaches;
                    report.maxReachError = std::max(report.maxReachError, scale * glm::length(result->reached - arm.target));
                }
            }
            body.Sync();
        }
    };

    struct Display {
        struct Surface {
            const pixie::ModelPrimitive3D* source = nullptr;
            std::unique_ptr<pixie::MeshBuffer3D> gpu = std::make_unique<pixie::MeshBuffer3D>();
        };
        std::vector<Surface> surfaces;
        std::uint64_t revision = 0;

        ~Display() { for (auto& part : surfaces) part.gpu->Destroy(); }

        void Append(const Walker& actor, std::vector<pixie::MeshPlacement3D>& draws,
                    pixie::Mesh3D& scratch, std::vector<pxVec4f>& tangents) {
            std::size_t index = 0;
            for (const auto& part : actor.body.Parts()) {
                const auto& asset = part.instance->Asset();
                for (std::size_t node = 0; node < asset.nodes.size(); ++node) {
                    if (!asset.nodes[node].mesh || !part.Visible(node)) continue;
                    const auto& primitives = asset.meshes[*asset.nodes[node].mesh];
                    for (std::size_t i = 0; i < primitives.size(); ++i) {
                        if (surfaces.size() == index) surfaces.emplace_back();
                        auto& slot = surfaces[index++];
                        const auto& source = primitives[i];
                        const bool newMesh = slot.source != &source;
                        if (newMesh) {
                            slot.gpu->Destroy();
                            if (!slot.gpu->Create(source.mesh, source.tangents))
                                throw std::runtime_error("Cannot upload walker geometry");
                            slot.source = &source;
                        }
                        if (newMesh || revision != actor.body.Stats().revision) {
                            part.instance->Deform(node, i, scratch, &tangents);
                            if (!slot.gpu->UpdateVertices(scratch.vertices, tangents))
                                throw std::runtime_error("Cannot update walker pose");
                        }
                        auto& draw = draws.emplace_back();
                        draw.matrix = actor.placement * part.placement;
                        draw.mesh = slot.gpu.get();
                        draw.material = &asset.materials.at(source.material).surface;
                    }
                }
            }
            revision = actor.body.Stats().revision;
        }
    };

    struct Scene {
        Walker original, alternate;
        Display first, second;
        pixie::Mesh3D scratch;
        std::vector<pxVec4f> tangents;
        pixie::RigRetarget3D transfer;
        std::array<Asset, 2> jackets, cuffs;
        std::vector<float> mask;
        std::size_t wave = 0;
        double elapsed = 0, walkDuration = 0;
        int level = -1;
        Report report;

        Scene(Asset game, const std::vector<float>& waveMask, const Resolver& resolve)
            : original(std::move(game)), alternate(Shape(resolve, 0)), mask(waveMask) {
            auto& base = original.body.Rig();
            auto& rig = alternate.body.Rig();
            const auto walk = base.FindClip("Walk"), gesture = base.FindClip("Wave");
            if (!walk || !gesture || !base.Play(*walk) || !rig.Play(0))
                throw std::runtime_error("Missing walk, wave or short-hair animation");
            walkDuration = base.Asset().clips[*walk].duration;
            wave = *gesture;
            std::string error;
            pixie::RigRetargetSettings3D settings;
            for (const auto& skin : rig.Asset().skins) {
                for (const auto node : skin.joints) {
                    const auto& name = rig.Asset().nodes[node].name;
                    if (name.starts_with("Hair.")) continue;
                    if (std::ranges::none_of(settings.joints, [&](const auto& pair) { return pair.target == name; }))
                        settings.joints.push_back({name, name});
                }
            }
            if (!transfer.Bind(base.Asset(), rig.Asset(), settings, error)) throw std::runtime_error(error);
            for (std::size_t i = 1; i < files.size(); ++i)
                if (!alternate.body.AddGeometry(Shape(resolve, i), error)) throw std::runtime_error(error);
            for (std::size_t i = 0; i < jackets.size(); ++i) {
                jackets[i] = Jacket(rig.Asset(), i == 0);
                cuffs[i] = Cuff(i == 0);
            }
            Dress(0);
            Update(0);
        }

        void Dress(std::size_t outfit) {
            auto& body = alternate.body;
            std::string error;
            pixie::Transform3D socket;
            socket.position.y = -0.033;
            if (!body.Wear("flight jacket", jackets.at(outfit), covered, error) ||
                !body.Attach("wrist", cuffs.at(outfit), "hand.R", socket, error)) throw std::runtime_error(error);
        }

        void CheckContinuity() {
            const auto& body = alternate.body;
            const auto parts = body.Parts();
            const auto& rig = body.Rig();
            if (parts.size() != 3 || original.body.Parts().size() != 1)
                throw std::runtime_error("Walker outfit visibility crossed actor boundaries");
            const auto compare = [&](const pxMat4& a, const pxMat4& b) {
                for (int i = 0; i < 4; ++i) {
                    const auto delta = glm::length(a[i] - b[i]);
                    if (!std::isfinite(delta)) throw std::runtime_error("Non-finite showcase transform");
                    report.maxSwitchError = std::max(report.maxSwitchError, delta);
                }
            };
            const auto& mesh = *parts[0].instance;
            for (const auto name : {"head", "hand.L", "hand.R", "Hair.01.B", "Hair.22.B"})
                compare(mesh.World(Node(mesh, name)), rig.World(Node(rig, name)));
            if (rig.Pose(alternate.face).weights != mesh.Pose(Node(mesh, "02 • Eyes and speech")).weights)
                throw std::runtime_error("LOD lost the facial expression");
            pixie::Transform3D socket;
            socket.position.y = -0.033;
            compare(parts[2].placement, rig.World(alternate.arm.tip) * socket.Matrix());
        }

        void Select(std::size_t density) {
            if (level == static_cast<int>(density)) return;
            auto& body = alternate.body;
            const auto& rig = body.Rig();
            const auto previousTime = rig.Time();
            const auto previousCuff = body.Parts()[2].placement;
            constexpr std::array rates{60, 40, 30, 15};
            constexpr std::array locks{22, 14, 8, 2};
            std::vector<std::string_view> keep;
            for (const auto& skin : rig.Asset().skins) {
                for (const auto joint : skin.joints) {
                    const auto& name = rig.Asset().nodes[joint].name;
                    // Retarget all body joints. Sample progressively fewer
                    // recorded hair chains, preserving the head and hand socket.
                    if (!name.starts_with("Hair.") || std::stoi(name.substr(5, 2)) <= locks[density])
                        keep.push_back(name);
                }
            }
            std::string error;
            if (!body.SelectGeometry(density) || !body.SetActiveJoints(keep, error) ||
                !body.SetSimulationRate(rates[density]))
                throw std::runtime_error("Invalid short-hair level " + error);
            if (rig.Time() != previousTime || body.Parts()[2].placement != previousCuff)
                throw std::runtime_error("LOD changed the animation clock or wrist pose");
            CheckContinuity();
            level = static_cast<int>(density);
            ++report.visits[density];
            report.activeJoints = body.Stats().activeJoints;
            report.simulationHz = body.Stats().simulationHz;
            pixie::LogInfo(std::format("Iris geometry {} ({}), joints {}/{}, simulation {} Hz, walk {:.3f} s, "
                                       "hair {:.3f} s, maximum switch deviation {:.7f}",
                                       density, files[density], report.activeJoints, body.Stats().totalJoints,
                                       report.simulationHz, original.body.Rig().Time(), rig.Time(), report.maxSwitchError));
        }

        void Update(double seconds) {
            elapsed += seconds;
            const double distance = elapsed * speed - 1.04;
            const double gesture = std::fmod(elapsed, halfLap / speed);
            const auto swaps = static_cast<std::size_t>(std::floor((distance + halfLap) / halfLap));
            original.placement = Route(distance + halfLap);
            const auto nextPlacement = Route(distance);
            const double offset = std::abs(nextPlacement[3].x - 5.5);
            Select(offset < 1.15 ? 0 : offset < 1.95 ? 1 : offset < 2.75 ? 2 : 3);

            auto& source = original.body.Rig();
            const double duration = source.Asset().clips[wave].duration;
            const auto envelope = std::min(glm::smoothstep(0.0, 0.12, gesture),
                                           glm::smoothstep(0.0, 0.2, duration - gesture));
            if (gesture >= duration) source.ClearLayer(0);
            else if (!source.SetLayer(0, wave, gesture, static_cast<float>(envelope), mask))
                throw std::runtime_error("Invalid walker wave mask");
            original.body.Advance(seconds);
            const auto& names = source.Asset().nodes[original.face].targetNames;
            auto& weights = source.Edit(original.face).weights;
            for (std::size_t i = 0; i < names.size(); ++i) {
                if (names[i].starts_with("Blink"))
                    weights[i] = static_cast<float>(std::max(0.0, 1.0 - std::abs(gesture - 1.18) / 0.08));
                if (names[i] == "Smile") weights[i] = static_cast<float>(0.75 * envelope);
            }

            auto& body = alternate.body;
            // Transfer before either person's contact correction. Each reach
            // must be solved on its own limb lengths and its own stretch limit.
            const double phase = source.Time() / walkDuration;
            if (body.Advance(seconds) || elapsed == 0) {
                // A held foot pose must keep its matching root until the next solved sample.
                alternate.placement = nextPlacement;
                if (!transfer.Apply(source, body.Rig())) throw std::runtime_error("Walker transfer failed");
                alternate.Constrain(distance, phase, walkDuration, gesture, report);
            }
            original.Constrain(distance + halfLap, phase, walkDuration, gesture, report);
            if (swaps != report.swaps) {
                const auto before = body.Rig().Time();
                const auto hand = source.World(original.arm.tip);
                Dress(swaps % 2);
                if (before != body.Rig().Time() || hand != source.World(original.arm.tip))
                    throw std::runtime_error("Replacing the outfit disturbed a walker");
                report.swaps = swaps;
                CheckContinuity();
                pixie::LogInfo(std::format("Iris jacket and cuff swap {}, walk {:.3f} s, hair {:.3f} s, "
                                           "maximum plant error {:.5f} m, reach error {:.5f} m",
                                           swaps, source.Time(), body.Rig().Time(), report.maxPlantError, report.maxReachError));
            }
            report.walkTime = source.Time();
            report.recordedTime = body.Rig().Time();
        }
    };

public:
    void Toggle(Asset gameplay, const std::vector<float>& waveMask, const Resolver& resolve = ProjectAsset) {
        if (scene_) scene_.reset();
        else scene_ = std::make_unique<Scene>(std::move(gameplay), waveMask, resolve);
    }

    bool Active() const { return static_cast<bool>(scene_); }
    const Report& Statistics() const { return scene_->report; }

    void Update(double seconds) {
        if (scene_ && seconds > 0) scene_->Update(seconds);
    }

    void Append(std::vector<pixie::MeshPlacement3D>& draws) {
        if (!scene_) return;
        auto& scene = *scene_;
        scene.first.Append(scene.original, draws, scene.scratch, scene.tangents);
        scene.second.Append(scene.alternate, draws, scene.scratch, scene.tangents);
    }

private:
    std::unique_ptr<Scene> scene_;
};

} // namespace titan
