#pragma once

#include "pixie/core/Telemetry.hpp"
#include "pixie/runtime/WorldView3D.hpp"

#include <vector>

#if defined(PIXIE_DEV_CHANNEL) && !defined(LUMEN_SHIPPING)
#include "CdcModelBindings.hpp"
#include "pixie/render/3d/Camera3D.hpp"
#include "pixie/runtime/CharacterVariants3D.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#endif

namespace titan {

#if defined(PIXIE_DEV_CHANNEL) && !defined(LUMEN_SHIPPING)

/// A private development replay. Use tools/iris-crowd/run.py to drive one fixed
/// update and one render per step. Both camera passes borrow the same buffers.
class IrisCrowd {
    using Clock = std::chrono::steady_clock;
    using Asset = std::shared_ptr<const pixie::ModelAsset3D>;
    static constexpr double step = 1.0 / 60.0;
    static constexpr std::array names{"head", "hand.L", "hand.R", "foot.L", "foot.R", "Hair.01.B"};
    static constexpr std::array files{"Iris-depth.glb", "Iris-game.glb", "Iris-distance.glb", "Iris-crowd.glb"};
    static constexpr std::array periods{1, 2, 3, 4};

    struct Mark { double x, z; std::size_t level; };
    // Positions on the aft deck. Preserve the aisle and the sight line to the mirror.
    // Fixed marks allow each actor to load just its assigned density for this route.
    static constexpr std::array<Mark, 12> marks{{
        {3.25, 9.25, 1}, {6.00, 9.55, 2}, {3.95, 10.85, 2}, {6.90, 11.05, 3},
        {2.10, 10.60, 3}, {7.75, 9.35, 3}, {2.15, 8.65, 2}, {8.45, 10.95, 3},
        {1.10, 9.45, 3}, {9.35, 9.55, 3}, {0.55, 11.10, 3}, {10.30, 11.05, 3}
    }};

    struct Sample {
        double frameMs = 0, animationMs = 0, skinUploadMs = 0;
        double reflectionCpuMs = -1, reflectionGpuMs = -1;
        int updates = 0;
        pxVec3 eye{0};
    };
    struct Pose {
        double time;
        std::array<pxVec3, names.size()> positions;
    };

    struct Actor {
        struct Surface {
            std::size_t node, primitive;
            std::unique_ptr<pixie::MeshBuffer3D> mesh;
        };

        pixie::CharacterVariants3D model;
        std::size_t level;
        pxMat4 matrix;
        std::array<std::size_t, names.size()> joints{};
        std::vector<Surface> surfaces;
        std::size_t triangles = 0;
        bool dirty = true;

        Actor(Asset asset, std::size_t index, std::size_t density)
            : model(std::move(asset)), level(density) {
            const auto& mark = marks[index];
            const auto rotation = std::atan2(3.85 - mark.x, 6.8 - mark.z);
            matrix = pixie::Transform3D{{mark.x, 4.0, mark.z}, glm::angleAxis(rotation, pxVec3(0, 1, 0)),
                                        pxVec3(1.65 / 1.55690)}.Matrix();
            auto& rig = model.Rig();
            const auto& data = rig.Asset();
            if (data.clips.empty() || data.clips[0].duration <= 0 || !rig.Play(0))
                throw std::runtime_error("Iris crowd requires the recorded motion clip");
            if (model.Stats().totalJoints != 106) throw std::runtime_error("Unexpected short-hair skeleton");
            for (std::size_t i = 0; i < names.size(); ++i) joints[i] = rig.FindNode(names[i]).value();
            for (std::size_t node = 0; node < data.nodes.size(); ++node) {
                if (!data.nodes[node].mesh) continue;
                const auto& parts = data.meshes.at(*data.nodes[node].mesh);
                for (std::size_t primitive = 0; primitive < parts.size(); ++primitive) {
                    triangles += parts[primitive].mesh.triangles.size();
                    surfaces.push_back({node, primitive, std::make_unique<pixie::MeshBuffer3D>()});
                }
            }
            const auto period = periods[level];
            // Stagger the expensive deformation passes without offsetting clip clocks.
            const auto phase = index % static_cast<std::size_t>(period);
            const double start = std::fmod(0.47 + 1.37 * static_cast<double>(index), data.clips[0].duration);
            if (!rig.Seek(start) || !model.SetSimulationRate(60.0 / period))
                throw std::runtime_error("Could not initialize Iris crowd clocks");
            if (level >= 2) {
                constexpr std::array<std::string_view, 10> retained{
                    "head", "ear.L", "ear.R", "hand.L", "hand.R", "toes.L", "toes.R",
                    "Hair.01.B", "Hair.22.B", "tail.09"
                };
                std::string error;
                if (!model.SetActiveJoints(retained, error)) throw std::runtime_error(error);
            }
            if (phase) {
                model.Advance(static_cast<double>(phase) * step);
                if (!rig.Seek(start)) throw std::runtime_error("Could not align Iris crowd clocks");
            }
            model.Sync();
        }

        ~Actor() { for (auto& part : surfaces) part.mesh->Destroy(); }

        bool Advance() {
            if (!model.Advance(step)) return false;
            model.Sync();
            dirty = true;
            return true;
        }

        Pose Inspect() const {
            const auto& rig = model.Rig();
            Pose pose{};
            pose.time = rig.Time();
            for (std::size_t i = 0; i < joints.size(); ++i)
                pose.positions[i] = pxVec3(matrix * rig.World(joints[i])[3]);
            return pose;
        }

        void Append(std::vector<pixie::MeshPlacement3D>& draws, pixie::Mesh3D& scratch,
                    std::vector<pxVec4f>& tangents) {
            const auto& part = model.Parts().front();
            const auto& data = part.instance->Asset();
            for (const auto& surface : surfaces) {
                if (!part.Visible(surface.node)) continue;
                const auto& primitive = data.meshes[*data.nodes[surface.node].mesh][surface.primitive];
                auto& mesh = *surface.mesh;
                if (dirty) {
                    if (!mesh.IsValid() && !mesh.Create(primitive.mesh, primitive.tangents))
                        throw std::runtime_error("Iris crowd mesh creation failed");
                    part.instance->Deform(surface.node, surface.primitive, scratch, &tangents);
                    if (!mesh.UpdateVertices(scratch.vertices, tangents))
                        throw std::runtime_error("Iris crowd pose upload failed");
                }
                auto& draw = draws.emplace_back();
                draw.material = &data.materials[primitive.material].surface;
                draw.mesh = &mesh;
                draw.matrix = matrix;
            }
            dirty = false;
        }
    };

public:
    void Build(pixie::Telemetry& telemetry) {
        const auto path = Configuration();
        if (path.empty()) return;
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot read the Iris crowd case");
        const auto config = nlohmann::json::parse(input);
        const int count = config.at("count").get<int>();
        optimized_ = config.at("optimized").get<bool>();
        mirror_ = config.at("mirror").get<bool>();
        warmup_ = config.at("warmup").get<int>();
        frames_ = config.at("frames").get<int>();
        if (count < 1 || count > static_cast<int>(marks.size()) || warmup_ < 4 || warmup_ > 3600 ||
            frames_ < 2 || frames_ > 3600)
            throw std::runtime_error("Invalid Iris crowd case size");
        folder_ = path.parent_path();
        samples_.reserve(static_cast<std::size_t>(frames_));
        poses_.reserve(static_cast<std::size_t>(count) * static_cast<std::size_t>(frames_));
        telemetry_ = &telemetry;
        telemetry.SetEnabled(true);
        cpu_ = telemetry.RegisterTiming("PlanarReflectionCpuMs");
        gpu_ = telemetry.RegisterTiming("PlanarReflectionGpuMs");
        std::array<Asset, files.size()> assets;
        for (std::size_t i = 0; i < static_cast<std::size_t>(count); ++i) {
            const auto level = optimized_ ? marks[i].level : 0;
            if (!assets[level]) {
                std::string error;
                const auto name = std::string("assets/npcs/NPC-2.8-20261229/Depth-Hair/") + files[level];
                auto asset = pixie::LoadModelGlb(ProjectAsset(name), error);
                if (!asset) throw std::runtime_error(name + " " + error);
                assets[level] = std::make_shared<pixie::ModelAsset3D>(std::move(*asset));
            }
            actors_.push_back(std::make_unique<Actor>(assets[level], i, level));
        }
    }

    bool Enabled() const { return !actors_.empty(); }

    void Frame(pixie::FramebufferSize size, pixie::WorldFrame3D& frame, std::vector<pixie::MeshPlacement3D>& draws) {
        if (!Enabled()) return;
        const auto now = Clock::now();
        // The previous frame has finished both passes and presented. GPU query
        // samples may arrive later, so retain their counts and never repeat stale values.
        if (tick_ > warmup_ && tick_ <= warmup_ + frames_) {
            auto& sample = samples_.back();
            sample.frameMs = Milliseconds(now - previous_);
            sample.reflectionCpuMs = ReadSample(cpu_, cpuCount_);
            sample.reflectionGpuMs = ReadSample(gpu_, gpuCount_);
        } else {
            cpuCount_ = telemetry_->Timing(cpu_).samples;
            gpuCount_ = telemetry_->Timing(gpu_).samples;
        }
        previous_ = now;
        if (!frame.mirror) throw std::runtime_error("Iris crowd requires the bridge mirror");
        if (!mirror_) frame.mirror.reset();
        if (tick_ >= warmup_ + frames_) {
            // Capture the last measured pose. No extra simulation step, sampling,
            // GPU upload or timed JSON serialization on this final screenshot.
            if (tick_ == warmup_ + frames_) Write(size);
            frame.view = camera_.MakeView();
            for (auto& actor : actors_) actor->Append(draws, scratch_, tangents_);
            ++tick_;
            return;
        }

        Sample sample;
        const double t = std::max(0, tick_ - warmup_) / static_cast<double>(frames_ - 1);
        const double angle = 2.0 * std::numbers::pi * t;
        sample.eye = {3.85 + 0.67 * std::sin(angle), 5.48, 6.98 + 0.40 * std::cos(angle)};
        camera_.SetViewport(size);
        if (!camera_.LookAt(sample.eye, {5.5, 4.98, 11.91}) || !camera_.SetPerspective(57, 0.045, 1000))
            throw std::runtime_error("Invalid crowd route camera");
        frame.view = camera_.MakeView();
        const auto begin = Clock::now();
        for (auto& actor : actors_) if (actor->Advance()) ++sample.updates;
        const auto sampled = Clock::now();
        for (auto& actor : actors_) actor->Append(draws, scratch_, tangents_);
        const auto uploaded = Clock::now();
        if (tick_ >= warmup_) {
            sample.animationMs = Milliseconds(sampled - begin);
            sample.skinUploadMs = Milliseconds(uploaded - sampled);
            samples_.push_back(sample);
            for (const auto& actor : actors_) poses_.push_back(actor->Inspect());
        }
        ++tick_;
    }

private:
    static std::filesystem::path Configuration() {
#ifdef _WIN32
        std::size_t count = 0;
        if (_wgetenv_s(&count, nullptr, 0, L"LUMEN_IRIS_CROWD") != 0 || count < 2) return {};
        std::wstring path(count, L'\0');
        if (_wgetenv_s(&count, path.data(), path.size(), L"LUMEN_IRIS_CROWD") != 0 || count < 2)
            throw std::runtime_error("Could not read Iris crowd configuration path");
        path.resize(count - 1);
        return path;
#else
        const char* path = std::getenv("LUMEN_IRIS_CROWD");
        return path ? path : "";
#endif
    }

    static double Milliseconds(Clock::duration duration) {
        return std::chrono::duration<double, std::milli>(duration).count();
    }

    double ReadSample(pixie::MetricHandle handle, std::uint64_t& seen) const {
        const auto& value = telemetry_->Timing(handle);
        const double result = value.samples > seen ? value.lastMs : -1;
        seen = value.samples;
        return result;
    }

    void Write(pixie::FramebufferSize size) const {
        const auto output = [&](const char* name) {
            const auto path = folder_ / name;
            if (std::filesystem::exists(path)) throw std::runtime_error("Iris crowd output already exists");
            std::ofstream file(path);
            file.exceptions(std::ios::failbit | std::ios::badbit);
            file << std::setprecision(16);
            return file;
        };
        nlohmann::json metadata{
            {"resolution", {size.width, size.height}}, {"joints", names}, {"step", step},
            {"optimized", optimized_}, {"mirror", mirror_}, {"warmup", warmup_}, {"frames", frames_}
        };
        for (const auto& actor : actors_) {
            const auto& stats = actor->model.Stats();
            const auto& clip = actor->model.Rig().Asset().clips[0];
            metadata["actors"].push_back({
                {"asset", files[actor->level]}, {"triangles", actor->triangles}, {"joints", stats.activeJoints},
                {"hz", stats.simulationHz}, {"duration", clip.duration}, {"samplesIncludingWarmup", stats.samples}
            });
        }
        output("scene.json") << metadata.dump(2) << '\n';
        auto samples = output("frames.csv");
        samples << "frame,eyeX,eyeY,eyeZ,frameMs,animationMs,skinUploadMs,reflectionCpuMs,reflectionGpuMs,updates\n";
        auto poses = output("poses.csv");
        poses << "frame,actor,clock";
        for (const auto* name : names) poses << ',' << name << ".x," << name << ".y," << name << ".z";
        poses << '\n';
        for (std::size_t i = 0; i < samples_.size(); ++i) {
            const auto& s = samples_[i];
            samples << i << ',' << s.eye.x << ',' << s.eye.y << ',' << s.eye.z << ',' << s.frameMs << ','
                    << s.animationMs << ',' << s.skinUploadMs << ',' << s.reflectionCpuMs << ','
                    << s.reflectionGpuMs << ',' << s.updates << '\n';
            for (std::size_t j = 0; j < actors_.size(); ++j) {
                const auto& pose = poses_[i * actors_.size() + j];
                poses << i << ',' << j << ',' << pose.time;
                for (const auto& point : pose.positions) poses << ',' << point.x << ',' << point.y << ',' << point.z;
                poses << '\n';
            }
        }
    }

    std::filesystem::path folder_;
    std::vector<std::unique_ptr<Actor>> actors_;
    pixie::Camera3D camera_;
    pixie::Mesh3D scratch_;
    std::vector<pxVec4f> tangents_;
    pixie::Telemetry* telemetry_ = nullptr;
    pixie::MetricHandle cpu_, gpu_;
    std::uint64_t cpuCount_ = 0, gpuCount_ = 0;
    Clock::time_point previous_;
    int tick_ = 0, warmup_ = 0, frames_ = 0;
    bool mirror_ = false, optimized_ = false;
    std::vector<Sample> samples_;
    std::vector<Pose> poses_;
};

#else

class IrisCrowd {
public:
    void Build(pixie::Telemetry&) {}
    bool Enabled() const { return false; }
    void Frame(pixie::FramebufferSize, pixie::WorldFrame3D&, std::vector<pixie::MeshPlacement3D>&) {}
};

#endif

} // namespace titan
