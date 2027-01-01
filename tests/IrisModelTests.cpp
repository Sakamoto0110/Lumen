// A consumer-side oracle. Read the original GLB streams independently of
// Pixie, compare model-space results, and never rewrite a reference asset.
#include "pixie/runtime/ModelInstance3D.hpp"

#include <nlohmann/json.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
using Bytes = std::vector<std::uint8_t>;
using Asset = std::shared_ptr<const pixie::ModelAsset3D>;
using Instance = pixie::ModelInstance3D;
using Index = std::size_t;

void Require(bool passed, std::string_view message) {
    if (!passed) throw std::runtime_error(std::string(message));
}

template<class T>
T Read(const Bytes& data, Index offset) {
    Require(offset <= data.size() && data.size() - offset >= sizeof(T), "Truncated source stream");
    T value;
    std::memcpy(&value, data.data() + offset, sizeof(T));
    return value;
}

struct Glb {
    Json document;
    Bytes binary;

    static Glb Open(const fs::path& path) {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        const std::streamoff size = file.tellg();
        Require(size >= 28 && size < 32 * 1024 * 1024, "Missing, truncated or oversized reference GLB");
        Bytes raw(static_cast<Index>(size));
        file.seekg(0);
        Require(bool(file.read(reinterpret_cast<char*>(raw.data()), size)), "Cannot read GLB");
        Require(Read<std::uint32_t>(raw, 0) == 0x46546c67 && Read<std::uint32_t>(raw, 4) == 2 &&
                Read<std::uint32_t>(raw, 8) == raw.size(), "Expected a complete GLB 2.0, not an LFS pointer");
        const Index end = 20 + Index(Read<std::uint32_t>(raw, 12));
        Require(Read<std::uint32_t>(raw, 16) == 0x4e4f534a && Read<std::uint32_t>(raw, end + 4) == 0x004e4942 &&
                end + 8 + Read<std::uint32_t>(raw, end) == raw.size(), "Unexpected GLB chunk structure");
        return {Json::parse(raw.data() + 20, raw.data() + end), Bytes(raw.data() + end + 8, raw.data() + raw.size())};
    }

    Bytes Pack() const {
        auto text = document.dump();
        while (text.size() % 4) text.push_back(' ');
        Require(binary.size() % 4 == 0, "Unaligned fixture");
        Bytes bytes;
        const auto word = [&](Index value) {
            for (unsigned int shift : {0u, 8u, 16u, 24u})
                bytes.push_back(static_cast<std::uint8_t>(value >> shift));
        };
        word(0x46546c67); word(2); word(28 + text.size() + binary.size());
        word(text.size()); word(0x4e4f534a);
        bytes.insert(bytes.end(), text.begin(), text.end());
        word(binary.size()); word(0x004e4942);
        bytes.insert(bytes.end(), binary.begin(), binary.end());
        return bytes;
    }

    Index Offset(const Json& descriptor) const {
        const auto& view = document.at("bufferViews").at(descriptor.at("bufferView").get<Index>());
        Require(!view.contains("byteStride"), "The reference expects tightly packed streams");
        return view.value("byteOffset", Index{0}) + descriptor.value("byteOffset", Index{0});
    }

    const Json& Accessor(const Json& id) const { return document.at("accessors").at(id.get<Index>()); }

    // All 408 sparse streams in this fixture are float POSITION deltas with
    // implicit zero bases. Expand the raw buffer independent of the SDK reader.
    void ExpandSparse() {
        Index expanded = 0;
        auto& views = document.at("bufferViews");
        for (auto& a : document.at("accessors")) {
            if (!a.contains("sparse")) continue;
            const auto& s = a.at("sparse");
            Require(!a.contains("bufferView") && a.at("type") == "VEC3" && a.at("componentType") == 5126,
                    "Unexpected sparse format");
            const int code = s.at("indices").at("componentType").get<int>();
            Require(code == 5121 || code == 5123, "Unexpected sparse index width");
            const auto count = a.at("count").get<Index>();
            const auto changes = s.at("count").get<Index>();
            const auto ix = Offset(s.at("indices"));
            const auto values = Offset(s.at("values"));
            constexpr Index width = 3 * sizeof(float);
            const auto base = binary.size();
            Require(changes <= count && count < 1'000'000 && values + width * changes <= base,
                    "Invalid reference sparse range");
            binary.resize(base + width * count, 0);
            for (Index j = 0; j < changes; ++j) {
                const Index vertex = code == 5121 ? Read<std::uint8_t>(binary, ix + j) :
                                                    Read<std::uint16_t>(binary, ix + 2 * j);
                Require(vertex < count, "Reference sparse index out of bounds");
                std::memcpy(binary.data() + base + width * vertex, binary.data() + values + width * j, width);
            }
            a.erase("sparse");
            a["bufferView"] = views.size();
            views.push_back({{"buffer", 0}, {"byteOffset", base}, {"byteLength", width * count}});
            ++expanded;
        }
        document.at("buffers").at(0)["byteLength"] = binary.size();
        Require(expanded == 408, "Wrong sparse accessor count");
    }
};

// Float streams are addressed by scalar, including SCALAR morph-weight tracks.
struct Stream {
    const Bytes& data;
    Index start, count;
    Stream(const Glb& file, const Json& id)
        : data(file.binary), start(file.Offset(file.Accessor(id))), count(file.Accessor(id).at("count").get<Index>()) {
        Require(file.Accessor(id).at("componentType") == 5126, "Expected floating-point data");
    }
    double operator[](Index i) const { return Read<float>(data, start + sizeof(float) * i); }
    pxVec3 Vector(Index i) const { return {(*this)[3*i], (*this)[3*i+1], (*this)[3*i+2]}; }
    glm::dquat Rotation(Index i) const {
        return glm::normalize(glm::dquat{(*this)[4*i+3], (*this)[4*i], (*this)[4*i+1], (*this)[4*i+2]});
    }
    pxMat4 Matrix(Index i) const {
        pxMat4 m(1.0);
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r) m[c][r] = (*this)[16*i + 4*c + r];
        return m;
    }
};

Asset Imported(std::optional<pixie::ModelAsset3D> model, const std::string& error) {
    if (!model) throw std::runtime_error("Import failed: " + error);
    return std::make_shared<const pixie::ModelAsset3D>(std::move(*model));
}

Asset Load(const fs::path& path) {
    std::string error;
    return Imported(pixie::LoadModelGlb(path, error), error);
}

Asset Decode(const Glb& glb) {
    std::string error;
    return Imported(pixie::DecodeModelGlb(glb.Pack(), error), error);
}

Index Find(const Instance& actor, const std::string& name) {
    const auto node = actor.FindNode(name);
    if (!node) throw std::runtime_error("Missing node: " + name);
    return *node;
}

double MatrixError(const pxMat4& a, const pxMat4& b) {
    double result = 0;
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r) {
            Require(std::isfinite(a[c][r]) && std::isfinite(b[c][r]), "Non-finite matrix");
            result = std::max(result, std::abs(a[c][r] - b[c][r]));
        }
    return result;
}

struct ReferenceNode {
    pxVec3 translation{0.0}, scale{1.0};
    glm::dquat rotation{1, 0, 0, 0};
    std::vector<double> weights;
    pxMat4 world{1.0};
};

using Reference = std::vector<ReferenceNode>;

Reference Sample(const Glb& file, std::optional<double> time) {
    const auto& nodes = file.document.at("nodes");
    Reference ref(nodes.size());
    for (Index i = 0; i < nodes.size(); ++i) {
        const auto& n = nodes.at(i);
        auto& item = ref[i];
        Require(!n.contains("matrix"), "Unexpected matrix node in the source fixture");
        const auto vector = [&](const char* name, pxVec3& out) {
            if (n.contains(name)) for (int j = 0; j < 3; ++j) out[j] = n.at(name).at(j).get<double>();
        };
        vector("translation", item.translation);
        vector("scale", item.scale);
        if (n.contains("rotation")) {
            const auto q = n.at("rotation").get<std::array<double, 4>>();
            item.rotation = glm::normalize(glm::dquat{q[3], q[0], q[1], q[2]});
        }
        if (n.contains("mesh")) {
            const auto& mesh = file.document.at("meshes").at(n.at("mesh").get<Index>());
            item.weights = n.value("weights", mesh.value("weights", std::vector<double>{}));
        }
    }
    if (time) {
        const auto& clip = file.document.at("animations").at(0);
        for (const auto& channel : clip.at("channels")) {
            const auto& sampler = clip.at("samplers").at(channel.at("sampler").get<Index>());
            const auto& target = channel.at("target");
            auto& dst = ref.at(target.at("node").get<Index>());
            const auto& path = target.at("path");
            Stream keys(file, sampler.at("input")), values(file, sampler.at("output"));
            Index left = 0;
            while (left + 1 < keys.count && keys[left + 1] <= *time) ++left;
            const Index right = std::min(left + 1, keys.count - 1);
            const double fraction = right == left || sampler.at("interpolation") == "STEP" ? 0.0 :
                std::clamp((*time - keys[left]) / (keys[right] - keys[left]), 0.0, 1.0);
            if (path == "rotation") {
                dst.rotation = glm::normalize(glm::slerp(values.Rotation(left), values.Rotation(right), fraction));
            } else if (path == "weights") {
                const auto width = dst.weights.size();
                Require(values.count == keys.count * width, "Reference expression count");
                for (Index i = 0; i < width; ++i)
                    dst.weights[i] = std::lerp(values[left * width + i], values[right * width + i], fraction);
            } else {
                Require(path == "translation" || path == "scale", "Unknown reference animation channel");
                auto& v = path == "translation" ? dst.translation : dst.scale;
                v = values.Vector(left) * (1 - fraction) + values.Vector(right) * fraction;
            }
        }
    }
    // Raw node order is child-first in these Blender files. Traverse the actual
    // scene rather than walking the engine's remapped parent-first order.
    const auto visit = [&](auto&& self, Index i, const pxMat4& parent) -> void {
        auto& node = ref.at(i);
        const auto translation = glm::translate(pxMat4(1.0), node.translation);
        node.world = parent * translation * glm::mat4_cast(node.rotation) * glm::scale(pxMat4(1.0), node.scale);
        const auto& n = nodes.at(i);
        if (n.contains("children"))
            for (const auto& child : n.at("children")) self(self, child.get<Index>(), node.world);
    };
    for (const auto& root : file.document.at("scenes").at(0).at("nodes"))
        visit(visit, root.get<Index>(), pxMat4(1.0));
    return ref;
}

struct Errors {
    double transform = 0, position = 0, normal = 0;
    Index probes = 0, blended = 0, denseVertices = 0;
};

// Evaluate the reference in double precision, using glTF's original vertex
// indices and the inverse transpose of the blended matrix for normals.
void CompareFrame(const Glb& file, const Instance& actor, const Reference& ref, Errors& result,
                  const Instance* dense = nullptr) {
    const auto& source = file.document;
    const auto& data = actor.Asset();
    const auto& nodes = source.at("nodes");
    const auto& rawSkin = source.at("skins").at(0);
    const auto& skin = data.skins.at(0);
    Stream bind(file, rawSkin.at("inverseBindMatrices"));
    std::vector<pxMat4> palette;
    std::vector<Index> mapped;
    for (const auto& node : nodes) mapped.push_back(Find(actor, node.at("name").get<std::string>()));
    for (Index j = 0; j < bind.count; ++j) {
        const auto sourceNode = rawSkin.at("joints").at(j).get<Index>();
        Require(skin.joints.at(j) == mapped.at(sourceNode), "Joint palette order changed");
        const auto inverseBind = bind.Matrix(j);
        Require(MatrixError(inverseBind, skin.inverseBind.at(j)) < 1e-7, "Inverse bind changed");
        palette.push_back(ref.at(sourceNode).world * inverseBind);
    }
    pixie::Mesh3D mesh, expanded;
    for (Index n = 0; n < ref.size(); ++n) {
        const auto node = mapped[n];
        const auto& raw = nodes.at(n);
        result.transform = std::max(result.transform, MatrixError(ref[n].world, actor.World(node)));
        if (raw.contains("children")) {
            for (const auto& child : raw.at("children"))
                Require(data.nodes.at(mapped.at(child.get<Index>())).parent == node, "GLB hierarchy changed");
        }
        if (!raw.contains("mesh")) continue;
        const auto& geometry = source.at("meshes").at(raw.at("mesh").get<Index>());
        const auto& prims = geometry.at("primitives");
        const auto& modelNode = data.nodes.at(node);
        Require(modelNode.skin == 0 && modelNode.mesh && data.meshes.at(*modelNode.mesh).size() == prims.size(),
                "Lost a skinned node or primitive");
        const auto& weights = ref[n].weights;
        Require(actor.Pose(node).weights.size() == weights.size(), "Missing default morph weights");
        if (!weights.empty())
            Require(geometry.at("extras").at("targetNames") == modelNode.targetNames,
                    "Expression names or order changed");
        for (Index m = 0; m < weights.size(); ++m)
            Require(std::abs(actor.Pose(node).weights[m] - weights[m]) < 2e-5, "Incorrect expression weight");
        for (Index part = 0; part < prims.size(); ++part) {
            const auto& primitive = prims.at(part);
            const auto& attr = primitive.at("attributes");
            Stream positions(file, attr.at("POSITION")), normals(file, attr.at("NORMAL")), influence(file, attr.at("WEIGHTS_0"));
            const auto& ids = file.Accessor(attr.at("JOINTS_0"));
            Require(ids.at("componentType") == 5121, "Unexpected joint format in original fixture");
            const auto joints = file.Offset(ids);
            std::vector<Stream> targets;
            for (Index m = 0; m < weights.size(); ++m)
                targets.emplace_back(file, primitive.at("targets").at(m).at("POSITION"));

            actor.Deform(node, part, mesh);
            Require(mesh.vertices.size() == positions.count, "Deformed vertex count changed");
            if (dense && !targets.empty()) {
                dense->Deform(node, part, expanded);
                Require(expanded.vertices.size() == mesh.vertices.size(), "Dense mesh changed size");
                for (Index v = 0; v < mesh.vertices.size(); ++v) {
                    Require(glm::distance(mesh.vertices[v].position, expanded.vertices[v].position) < 1e-6f &&
                            glm::distance(mesh.vertices[v].normal, expanded.vertices[v].normal) < 1e-6f,
                            "Sparse and dense shape results differ");
                    ++result.denseVertices;
                }
            }
            for (Index v = 0; v < mesh.vertices.size(); v += 13) {
                auto rest = positions.Vector(v);
                for (Index m = 0; m < weights.size(); ++m) rest += targets[m].Vector(v) * weights[m];
                pxMat4 transform(0.0);
                double total = 0;
                int influences = 0;
                for (Index lane = 0; lane < 4; ++lane) {
                    const auto joint = file.binary.at(joints + 4 * v + lane);
                    const double weight = influence[4 * v + lane];
                    transform += palette.at(joint) * weight;
                    total += weight;
                    if (weight > 1e-4) ++influences;
                }
                Require(total > 0, "No reference joint influence");
                transform /= total;
                const auto position = pxVec3(transform * pxVec4(rest, 1.0));
                const auto normal = glm::normalize(glm::transpose(glm::inverse(glm::dmat3(transform))) * normals.Vector(v));
                const auto& vertex = mesh.vertices[v];
                const auto dp = glm::distance(position, pxVec3(vertex.position));
                const auto dn = glm::distance(normal, pxVec3(vertex.normal));
                Require(std::isfinite(dp) && std::isfinite(dn), "Non-finite deformation");
                result.position = std::max(result.position, dp);
                result.normal = std::max(result.normal, dn);
                ++result.probes;
                if (influences > 1) ++result.blended;
            }
        }
    }
}

void CheckInventory(const Asset& data, Index joints, Index frames) {
    Require(data->skins.size() == 1 && data->skins.front().joints.size() == joints &&
            data->skins.front().inverseBind.size() == joints, "Joint count mismatch");
    Index skinned = 0, targets = 0, vertices = 0;
    for (const auto& node : data->nodes) {
        if (!node.skin) continue;
        ++skinned;
        targets += node.weights.size();
        Require(node.targetNames.size() == node.weights.size(), "Unnamed or missing morph targets");
        for (const auto& part : data->meshes.at(node.mesh.value())) {
            Require(!part.influences.empty() && part.influences.size() == part.mesh.vertices.size(),
                    "Missing skin weights");
            vertices += part.mesh.vertices.size();
        }
    }
    Require(skinned == 16 && targets == 21, "Expected 16 skinned nodes and 21 facial expressions");
    Require(data->clips.size() == 1, "Expected the original fixture clip");
    const auto& clip = data->clips.front();
    Index maxFrames = 0, step = 0;
    for (const auto& track : clip.tracks) {
        maxFrames = std::max(maxFrames, track.times.size());
        step += track.step;
    }
    Require(maxFrames == frames && step > 0 && step < clip.tracks.size(), "Clip frame count or interpolation changed");
    std::cout << joints << " joints, " << vertices << " vertices, " << maxFrames << " keys, "
              << step << " STEP + " << clip.tracks.size() - step << " LINEAR tracks\n";
}

void CheckPlayback(const Glb& expanded, const Asset& original) {
    Instance actor(original), dense(Decode(expanded));
    Errors error;
    const auto rest = Sample(expanded, std::nullopt);
    CompareFrame(expanded, actor, rest, error, &dense);
    const auto elbow = Find(actor, "fore.L"), knee = Find(actor, "calf.L");
    const auto straightArm = actor.World(elbow), straightLeg = actor.World(knee);
    const auto clip = actor.FindClip("Iris | 3D controls").value();
    const double duration = original->clips.at(clip).duration;
    Require(actor.Play(clip) && dense.Play(clip), "Cannot start reference motion");
    for (const double t : {0.0, 1.0 / 24, 146.0 / 24, 146.5 / 24, duration}) {
        Require(actor.Seek(t) && dense.Seek(t), "Seek failed");
        CompareFrame(expanded, actor, Sample(expanded, t), error, &dense);
        if (t == 146.0 / 24) {
            Require(MatrixError(straightArm, actor.World(elbow)) > 0.05 &&
                    MatrixError(straightLeg, actor.World(knee)) > 0.05, "Bend fixture did not exercise both limbs");
        }
    }
    actor.Advance(0.375);
    Require(actor.Playing() && std::abs(actor.Time() - 0.375) < 1e-6, "Loop failed");
    CompareFrame(expanded, actor, Sample(expanded, 0.375), error);
    actor.Stop();
    Require(!actor.Playing() && !actor.Clip(), "Clip stayed active");
    CompareFrame(expanded, actor, rest, error);

    // Drive every shape independently of its recorded track during a head turn.
    constexpr double turn = 146.0 / 24;
    auto blink = Sample(expanded, turn);
    Require(actor.Play(clip, false) && actor.Seek(turn) && dense.Seek(turn), "Cannot sample expressions");
    const auto& nodes = expanded.document.at("nodes");
    Index overrides = 0;
    for (Index i = 0; i < blink.size(); ++i) {
        auto& weights = blink[i].weights;
        if (weights.empty()) continue;
        const auto id = Find(actor, nodes.at(i).at("name").get<std::string>());
        const auto& names = original->nodes.at(id).targetNames;
        for (Index j = 0; j < names.size(); ++j) {
            const float value = names[j].starts_with("Blink.") || names[j] == "Smile" ? 1.0f :
                static_cast<float>(j + 1) / 40.0f;
            weights[j] = value;
            Require(actor.SetExpression(id, j, value) && dense.SetExpression(id, j, value), "Expression rejected");
            ++overrides;
        }
    }
    actor.Advance(0);
    dense.Advance(0);
    CompareFrame(expanded, actor, blink, error, &dense);
    Require(overrides == 21 && error.denseVertices > 100'000 && error.blended > 100,
            "Insufficient expression or blended geometry coverage");
    std::cout << error.probes << " independent position/normal probes, " << error.blended
              << " with multiple influences, " << error.denseVertices << " dense comparisons. Max transform / position / normal errors "
              << error.transform << " / " << error.position << " / " << error.normal << '\n';
    Require(error.transform < 2e-5 && error.position < 3e-5 && error.normal < 3e-4,
            "Independent GLB reference comparison failed");
    actor.Advance(duration);
    Require(!actor.Playing() && actor.Time() == duration, "Non-looping animation failed to stop at its last key");
}

// tools/iris/reference.py records the evaluated Blender pose in glTF axes,
// retaining each source index. No Pixie API contributes to this reference.
void CheckBlender(const fs::path& directory, const Glb& file, const Asset& asset) {
    std::ifstream stream(directory / "reference/Iris-depth.reference.json");
    Require(bool(stream), "Missing Blender reference");
    const auto data = Json::parse(stream);
    const auto& order = data.at("jointOrder");
    const auto& samples = data.at("samples");
    const auto& joints = asset->skins.at(0).joints;
    // The generator's test hashes the GLB itself. Pin the matching reference
    // here as well, to catch an unrelated pose export or a gameplay derivative.
    Require(data.at("source").at("sha256") == "e40ec6d5ae77778b405bad5fb471e8d5fb2cb168021ce5116c25b93f60933bc0" &&
            data.at("evaluator").get<std::string>().starts_with("Blender ") && data.at("clip") == "Iris | 3D controls",
            "Wrong Blender reference source or clip");
    Require(order.size() == 62 && order.size() == joints.size() && samples.size() >= 500,
            "Insufficient Blender reference coverage");
    for (Index i = 0; i < joints.size(); ++i)
        Require(asset->nodes.at(joints[i]).name == order.at(i).get<std::string>(),
                "Blender joint order differs from the loaded skin");

    Instance actor(asset);
    const auto clip = actor.FindClip(data.at("clip").get<std::string>()).value();
    const auto& rawNodes = file.document.at("nodes");
    struct Probe { Index node, part, vertex; };
    std::vector<Probe> probes;
    std::set<std::pair<Index, Index>> covered;
    for (const auto& s : samples) {
        const auto name = s.at("node").get<std::string>();
        const auto raw = std::ranges::find_if(rawNodes, [&](const auto& n) { return n.at("name") == name; });
        Require(raw != rawNodes.end() && raw->at("mesh") == s.at("mesh"), "Blender source mesh lookup failed");
        const Probe probe{Find(actor, name), s.at("primitive").get<Index>(), s.at("vertex").get<Index>()};
        covered.emplace(probe.node, probe.part);
        probes.push_back(probe);
    }
    Require(covered.size() == 90, "Blender samples must cover all source primitives");

    std::set<std::string> required{"rest", "first", "middle", "final", "blink", "smile", "betweenKeys"};
    for (const auto& frame : data.at("frames")) {
        const auto label = frame.at("label").get<std::string>();
        Require(required.erase(label) == 1, "Unexpected or duplicate Blender pose");
        const auto& seconds = frame.at("seconds");
        if (label == "rest") {
            Require(seconds.is_null(), "Rest must be sampled without a clip");
            actor.Stop();
        } else {
            Require(actor.Play(clip, false) && actor.Seek(seconds.get<double>()), "Cannot sample Blender time");
        }
        const auto& matrices = frame.at("jointMatrices");
        const auto& expressions = frame.at("expressions");
        const auto& positions = frame.at("positions");
        const auto& normals = frame.at("normals");
        Require(matrices.size() == joints.size() && expressions.size() == 21 &&
                positions.size() == probes.size() && normals.size() == probes.size(), "Incomplete Blender pose");
        Errors error;
        for (Index i = 0; i < joints.size(); ++i) {
            const auto values = matrices.at(i).get<std::array<double, 16>>();
            pxMat4 expected(1.0);
            for (int c = 0; c < 4; ++c)
                for (int r = 0; r < 4; ++r) expected[c][r] = values[4 * c + r];
            error.transform = std::max(error.transform, MatrixError(expected, actor.World(joints[i])));
        }
        for (Index i = 0; i < asset->nodes.size(); ++i) {
            const auto& names = asset->nodes[i].targetNames;
            for (Index j = 0; j < names.size(); ++j) {
                const auto expected = expressions.at(names[j]).get<double>();
                Require(std::abs(actor.Pose(i).weights.at(j) - expected) < 1e-5, "Blender expression mismatch");
            }
        }
        const auto vector = [](const Json& value) {
            const auto v = value.get<std::array<double, 3>>();
            return pxVec3(v[0], v[1], v[2]);
        };
        pixie::Mesh3D mesh;
        for (Index i = 0; i < probes.size(); ++i) {
            const auto& probe = probes[i];
            if (i == 0 || probe.node != probes[i-1].node || probe.part != probes[i-1].part)
                actor.Deform(probe.node, probe.part, mesh);
            const auto& v = mesh.vertices.at(probe.vertex);
            const auto dp = glm::distance(pxVec3(v.position), vector(positions.at(i)));
            const auto dn = glm::distance(pxVec3(v.normal), vector(normals.at(i)));
            Require(std::isfinite(dp) && std::isfinite(dn), "Non-finite Blender sample");
            error.position = std::max(error.position, dp);
            error.normal = std::max(error.normal, dn);
        }
        std::cout << "Blender " << label << ", " << probes.size() << " samples. Max joint / metres / unit normal errors "
                  << error.transform << " / " << error.position << " / " << error.normal << '\n';
        Require(error.transform < 2e-4 && error.position < 1e-4 && error.normal < 3e-4,
                "Blender reference comparison failed");
    }
    Require(required.empty(), "Missing mandatory Blender pose");
}

void CheckIndependentActors(const Asset& original) {
    Instance player(original), npc(original);
    const auto head = Find(player, "head");
    const auto face = std::ranges::find_if(original->nodes, [](const auto& n) { return n.targetNames.size() == 20; });
    Require(face != original->nodes.end(), "No expression node");
    const auto id = static_cast<Index>(face - original->nodes.begin());
    const auto target = std::ranges::find(face->targetNames, "Smile");
    Require(target != face->targetNames.end(), "No smile control");
    const auto smile = static_cast<Index>(target - face->targetNames.begin());
    Require(&player.Asset() == &npc.Asset() && player.Play(0) && npc.Play(0), "Could not share the source");
    player.Pause();
    const auto paused = player.World(head);
    player.SetVisible(head, false);
    Require(player.SetExpression(id, smile, 1.0f) && npc.SetExpression(id, smile, 0.1f), "Expression control failed");
    player.Advance(146.0 / 24);
    npc.Advance(146.0 / 24);
    Require(!player.Playing() && npc.Playing() && player.Time() == 0 && npc.Time() > 6 &&
            MatrixError(paused, player.World(head)) == 0 && MatrixError(paused, npc.World(head)) > 0.01,
            "Pausing an actor changed shared playback state");
    Require(!player.Visible(head) && npc.Visible(head) && player.Pose(id).weights.at(smile) == 1.0f &&
            npc.Pose(id).weights.at(smile) == 0.1f && face->weights.at(smile) != 1.0f,
            "Visibility or expression state leaked between instances");
    const auto current = npc.World(head);
    player.Pause(false);
    player.Advance(0.5);
    Require(player.Time() == 0.5 && MatrixError(current, npc.World(head)) == 0, "Resuming changed another actor");
}

void CheckStepAndErrors(const Glb& source) {
    // All original STEP channels have equal endpoints. Perturb one endpoint in
    // memory so an implementation that silently interpolates it will fail.
    auto changed = source;
    auto& clip = changed.document.at("animations").at(0);
    bool sampled = false;
    for (const auto& channel : clip.at("channels")) {
        const auto& target = channel.at("target");
        const auto& bone = changed.document.at("nodes").at(target.at("node").get<Index>());
        if (bone.at("name") != "fore.L" || target.at("path") != "translation") continue;
        const auto& sampler = clip.at("samplers").at(channel.at("sampler").get<Index>());
        Stream values(changed, sampler.at("output")), keys(changed, sampler.at("input"));
        Require(sampler.at("interpolation") == "STEP" && keys.count == 2 && values.count == 2,
                "Unexpected STEP fixture");
        const auto initial = values[0];
        const auto endpoint = static_cast<float>(initial + 0.125);
        std::memcpy(changed.binary.data() + values.start + 3 * sizeof(float), &endpoint, sizeof(float));
        Instance actor(Decode(changed));
        const auto node = Find(actor, "fore.L");
        Require(actor.Play(0) && actor.Seek((keys[0] + keys[1]) * 0.5) &&
                std::abs(actor.Pose(node).local.position.x - initial) < 1e-6 &&
                actor.Seek(keys[1]) && std::abs(actor.Pose(node).local.position.x - endpoint) < 1e-6,
                "STEP interpolation changed before its boundary or missed the final key");
        sampled = true;
        break;
    }
    Require(sampled, "No STEP channel was exercised");

    const auto reject = [&](const char* label) {
        std::string error;
        Require(!pixie::DecodeModelGlb(changed.Pack(), error) && !error.empty(),
                "Malformed fixture was accepted or had no diagnostic");
        std::cout << "Rejected " << label << " -> " << error << '\n';
    };
    changed.document.at("skins").at(0).at("joints").at(0) = changed.document.at("nodes").size();
    reject("out-of-range skeleton node");
    changed = source;
    const auto& first = changed.document.at("meshes").at(0).at("primitives").at(0).at("attributes");
    const auto& joints = changed.Accessor(first.at("JOINTS_0"));
    Require(joints.at("componentType") == 5121, "Unexpected fixture joint format");
    changed.binary.at(changed.Offset(joints)) = 255;
    reject("out-of-range vertex joint");
    changed = source;
    changed.document.at("animations").at(0).at("samplers").at(0)["interpolation"] = "INVALID";
    reject("invalid interpolation");
    changed = source;
    for (auto& accessor : changed.document.at("accessors")) {
        if (!accessor.contains("sparse")) continue;
        accessor["sparse"]["count"] = accessor.at("count").get<Index>() + 1;
        reject("oversized sparse stream");
        return;
    }
    throw std::runtime_error("Missing sparse test input");
}

void CheckGameplay(const fs::path& directory) {
    const auto asset = Load(directory / "Iris-gameplay.glb");
    Instance actor(asset);
    std::ifstream manifest(directory / "Iris-gameplay.json");
    const auto spec = Json::parse(manifest);
    Require(asset->skins.at(0).joints.size() == 64 && spec.at("clips").size() >= 8, "Incomplete gameplay rig");
    for (const auto& [name, info] : spec.at("clips").items()) {
        const auto id = actor.FindClip(name);
        Require(id && actor.Play(*id, info.at("loop").get<bool>()), "Cannot play a declared gameplay clip");
        const auto seconds = info.at("seconds").get<double>();
        Require(std::abs(asset->clips.at(*id).duration - seconds) < 1e-5, "Unexpected gameplay clip duration");
        actor.Advance(seconds * 0.5);
        Require(actor.Playing() && std::isfinite(actor.World(Find(actor, "head"))[3].y), "Invalid gameplay pose");
    }
    actor.Stop();
    const auto head = Find(actor, "head");
    const auto& skin = asset->skins.at(0);
    const auto face = std::ranges::find_if(asset->nodes, [](const auto& n) { return n.targetNames.size() == 20; });
    Require(face != asset->nodes.end(), "Missing gameplay face");
    const auto id = static_cast<Index>(face - asset->nodes.begin());
    const auto& parts = asset->meshes.at(face->mesh.value());
    for (const auto* name : {"eye.L", "eye.R"}) {
        const auto eye = Find(actor, name);
        Require(asset->nodes.at(eye).parent == head, "Eye disconnected from head");
        auto pose = actor.Pose(eye).local;
        pose.rotation = glm::angleAxis(glm::radians(4.0), pxVec3{0, 1, 0}) * pose.rotation;
        Require(actor.OverrideLocal(eye, pose), "No ocular joint control");
        actor.Advance(0);
        const Instance neutral(asset);
        Index moved = 0;
        for (Index p = 0; p < parts.size(); ++p) {
            pixie::Mesh3D rest, active;
            neutral.Deform(id, p, rest);
            actor.Deform(id, p, active);
            for (Index v = 0; v < rest.vertices.size(); ++v) {
                if (glm::distance(rest.vertices[v].position, active.vertices.at(v).position) <= 1e-6f) continue;
                const auto& influence = parts[p].influences.at(v);
                bool applies = false;
                for (int lane = 0; lane < 4; ++lane)
                    if (influence.weights[lane] > 0 && skin.joints.at(influence.joints[lane]) == eye) applies = true;
                Require(applies, "Eye control moved unrelated vertices");
                ++moved;
            }
        }
        Require(moved > 100, "Ocular joint did not affect visible geometry");
        std::cout << name << " independently moved " << moved << " vertices\n";
        actor.ReleaseLocal(eye);
        actor.Advance(0);
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc > 2) throw std::runtime_error("Usage: LumenIrisModelTests [project-root]");
        const fs::path project = argc == 2 ? fs::path(argv[1]) : fs::current_path();
        const auto npcs = project / "assets/npcs";
        const auto originals = npcs / "NPC-2.8-20261229";
        const auto body = originals / "Depth/Iris-depth.glb";
        const auto model = Load(body);
        CheckInventory(model, 62, 292);
        auto glb = Glb::Open(body);
        CheckStepAndErrors(glb);
        CheckBlender(npcs / "iris-gameplay", glb, model);
        glb.ExpandSparse();
        CheckPlayback(glb, model);
        CheckIndependentActors(model);
        CheckInventory(Load(originals / "Depth-Long/Iris-long.glb"), 248, 900);
        for (const auto* name : {"Iris-depth.glb", "Iris-game.glb", "Iris-distance.glb", "Iris-crowd.glb"}) {
            std::cout << "Depth-Hair/" << name << ": ";
            CheckInventory(Load(originals / "Depth-Hair" / name), 106, 292);
        }
        CheckGameplay(npcs / "iris-gameplay");
        std::string error;
        const auto room = pixie::LoadStaticGlb(project / "models/cdc-room.glb", error);
        Require(room && !room->parts.empty(), "Bridge static GLB regression");
        std::cout << "Originals, dense reference, independently animated actors and bridge import passed.\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << "Lumen Iris model regression failed: " << failure.what() << '\n';
        return 1;
    }
}
