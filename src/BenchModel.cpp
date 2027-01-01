#include "BenchModel.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <unordered_set>

namespace titan {

namespace {

using Json = nlohmann::json;

pxVec3 Direction(const Json& extras) {
    const auto values = extras.at("axis").get<std::array<double, 3>>();
    const pxVec3 direction{values[0], values[1], values[2]};
    const double length = glm::length(direction);
    if (!std::isfinite(length) || length < 1e-6) throw std::runtime_error("its axis has no direction");
    return direction / length;
}

BenchModel::Axis ReadAxis(const Json& extras) {
    const auto range = extras.at("range").get<std::array<double, 2>>();
    return {extras.value("name", std::string{}), Direction(extras), range[0], range[1], extras.value("unit", std::string("deg")) != "m"};
}

std::vector<BenchModel::Position> ReadPositions(const Json& extras) {
    std::vector<BenchModel::Position> positions;
    for (const auto& entry : extras.value("positions", Json::array()))
        positions.push_back({entry.at("name").get<std::string>(), entry.at("at").get<double>()});
    std::ranges::sort(positions, {}, &BenchModel::Position::at);
    return positions;
}

BenchModel::Kind ReadKind(const std::string& name) {
    using Kind = BenchModel::Kind;
    constexpr std::array<std::pair<std::string_view, Kind>, 8> kinds{{
        {"stick", Kind::Stick}, {"switch", Kind::Switch}, {"dial", Kind::Dial}, {"push", Kind::Push},
        {"hat", Kind::Hat}, {"roller", Kind::Roller}, {"cover", Kind::Cover}, {"trigger", Kind::Trigger}}};
    for (const auto& [text, kind] : kinds) if (text == name) return kind;
    throw std::runtime_error("its kind is unknown: " + name);
}

BenchModel::Place PlaceOf(const pxMat4& transform) {
    return {pxVec3(transform[3]), glm::normalize(glm::quat_cast(glm::dmat3(transform)))};
}

} // namespace

std::optional<BenchModel> BenchModel::Load(const std::filesystem::path& path, std::string& error) {
    std::ifstream stream(path, std::ios::binary);
    const std::vector<std::uint8_t> file{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    auto asset = pixie::DecodeModelGlb(file, error);
    if (!asset) return std::nullopt;
    auto model = Read(std::move(*asset), error);
    if (model) model->ReadShades(file);
    return model;
}

// COLOR_0 of each mesh, found by the name of a node that uses it. The file was read whole before, so its shape holds.
void BenchModel::ReadShades(std::span<const std::uint8_t> file) {
    const auto number = [&](std::size_t at) { std::uint32_t value; std::memcpy(&value, file.data() + at, 4); return value; };
    const auto length = number(12);
    const auto gltf = Json::parse(file.begin() + 20, file.begin() + 20 + length);
    const std::size_t start = 20 + length + 8;
    shades_.assign(asset_.meshes.size(), {});
    for (const auto& node : gltf.at("nodes")) {
        if (!node.contains("mesh")) continue;
        const auto ours = std::ranges::find(asset_.nodes, node.value("name", std::string{}), &pixie::ModelNode3D::name);
        if (ours == asset_.nodes.end() || !ours->mesh || !shades_[*ours->mesh].empty()) continue;
        for (const auto& primitive : gltf["meshes"][node["mesh"].get<std::size_t>()]["primitives"]) {
            auto& shades = shades_[*ours->mesh].emplace_back();
            const auto& attributes = primitive.at("attributes");
            if (!attributes.contains("COLOR_0")) continue;
            const auto& accessor = gltf["accessors"][attributes["COLOR_0"].get<std::size_t>()];
            const auto& view = gltf["bufferViews"][accessor.at("bufferView").get<std::size_t>()];
            const int type = accessor.at("componentType");
            const std::size_t width = type == 5121 ? 1 : type == 5123 ? 2 : 4, channels = accessor.at("type") == "VEC4" ? 4 : 3;
            const std::size_t stride = view.value("byteStride", width * channels);
            const std::size_t first = start + view.value("byteOffset", std::size_t{0}) + accessor.value("byteOffset", std::size_t{0});
            const auto count = accessor.at("count").get<std::size_t>();
            if (first + (count - 1) * stride + width > file.size()) continue;
            for (std::size_t index = 0; index < count; ++index) {
                const auto* at = file.data() + first + index * stride;
                float value = 1.0f;
                if (width == 1) value = *at / 255.0f;
                else if (width == 2) { std::uint16_t raw; std::memcpy(&raw, at, 2); value = raw / 65535.0f; }
                else std::memcpy(&value, at, 4);
                shades.push_back(std::clamp(value, 0.0f, 1.0f));
            }
        }
    }
}

std::span<const float> BenchModel::Shades(std::size_t mesh, std::size_t part) const {
    if (mesh >= shades_.size() || part >= shades_[mesh].size()) return {};
    return shades_[mesh][part];
}

std::optional<BenchModel> BenchModel::Read(pixie::ModelAsset3D asset, std::string& error) {
    BenchModel model;
    model.asset_ = std::move(asset);
    const auto& nodes = model.asset_.nodes;
    model.motion_.assign(nodes.size(), pxMat4{1.0});
    model.hidden_.assign(nodes.size(), false);
    model.hiddenBranch_.assign(nodes.size(), false);
    model.named_.assign(nodes.size(), false);
    model.Update();
    std::unordered_set<std::string> names;
    std::vector<std::pair<std::size_t, std::string>> lit;
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        const auto& node = nodes[index];
        if (node.extras.empty()) continue;
        std::string id;
        try {
            const auto extras = Json::parse(node.extras);
            if (!extras.is_object()) continue;
            const auto role = extras.value("pixie_role", std::string{});
            if (role.empty()) continue;
            if (role == "lamp_lit") {
                lit.emplace_back(index, extras.at("state").get<std::string>());
                continue;
            }
            id = extras.value("pixie_id", std::string{});
            if (id.empty()) continue;
            if (!names.insert(id).second) throw std::runtime_error("its name is used twice");
            if (role == "control") {
                Control control{id, ReadKind(extras.at("kind").get<std::string>()), index, {}, ReadPositions(extras), {}, extras.value("guard", std::string{})};
                for (const auto& axis : extras.at("axes")) control.axes.push_back(ReadAxis(axis));
                if (control.axes.empty()) throw std::runtime_error("it has no axis");
                if (extras.contains("auto_at")) control.autoAt = extras["auto_at"].get<double>();
                model.named_[index] = true;
                model.controls_.push_back(std::move(control));
            } else if (role == "needle") {
                const auto angles = extras.at("angles").get<std::array<double, 2>>();
                model.needles_.push_back({id, index, {"", Direction(extras), angles[0], angles[1], true}, extras.at("values").get<std::array<double, 2>>()});
            } else if (role == "drum") {
                model.drum_ = Drum{index, {"", Direction(extras), 0.0, 0.0, extras.value("unit", std::string("deg")) != "m"}, ReadPositions(extras)};
            } else if (role == "lamp") {
                model.lamps_.push_back({id, index, {}});
            } else if (role == "screen") {
                model.screens_.push_back(ReadCdcScreen(model.asset_, index, id, model.world_[index]));
                model.screens_.back().round = id == "radar";
            } else if (role == "view") {
                model.eye_ = PlaceOf(model.world_[index]);
                model.eyeField_ = extras.value("vertical_fov_deg", 60.0);
            } else if (role == "stand") {
                model.stand_ = PlaceOf(model.world_[index]);
            }
        } catch (const std::exception& failure) {
            error = (id.empty() ? node.name : id) + ": " + failure.what();
            return std::nullopt;
        }
    }
    // What lights belongs to the lamp, or to the push button, right above it.
    for (const auto& [index, state] : lit) {
        const auto parent = nodes[index].parent;
        auto lamp = std::ranges::find_if(model.lamps_, [&](const Lamp& entry) { return parent && entry.node == *parent; });
        if (lamp == model.lamps_.end()) {
            const auto button = std::ranges::find_if(model.controls_, [&](const Control& entry) { return parent && entry.node == *parent; });
            if (button == model.controls_.end()) {
                error = nodes[index].name + ": there is no lamp above it";
                return std::nullopt;
            }
            lamp = model.lamps_.insert(model.lamps_.end(), {button->id, button->node, {}});
        }
        lamp->lit.emplace_back(state, index);
    }
    for (const auto& lamp : model.lamps_) model.Light(lamp, {});
    for (const auto& control : model.controls_) model.boxes_.push_back(model.BoxesOf(control.node, control.kind == Kind::Stick));
    model.Update();
    error.clear();
    return model;
}

const BenchModel::Control* BenchModel::Find(std::string_view id) const {
    const auto found = std::ranges::find(controls_, id, &Control::id);
    return found == controls_.end() ? nullptr : &*found;
}

void BenchModel::Move(std::size_t node, const Axis& axis, double offset) {
    motion_[node] = axis.turns ? glm::rotate(pxMat4{1.0}, glm::radians(offset), axis.direction)
                               : glm::translate(pxMat4{1.0}, axis.direction * offset);
}

void BenchModel::Move(const Control& control, double first, double second) {
    Move(control.node, control.axes[0], first);
    if (control.axes.size() < 2) return;
    const auto one = motion_[control.node];
    Move(control.node, control.axes[1], second);
    motion_[control.node] = one * motion_[control.node];
}

// A small turn moves the part's near side, and that has to go the way the operator expects.
double BenchModel::Sense(const Control& control, std::size_t axis, const pxVec3& wanted) const {
    const auto& way = control.axes.at(axis);
    const auto parent = asset_.nodes[control.node].parent;
    const auto rest = (parent ? world_[*parent] : pxMat4{1.0}) * asset_.nodes[control.node].local;
    const pxVec3 direction = glm::normalize(pxVec3(rest * pxVec4(way.direction, 0.0)));
    if (!way.turns) return glm::dot(direction, wanted) < 0.0 ? -1.0 : 1.0;
    // From the origin to where the part sticks out: up for a stick, and toward the operator for the rest.
    const pxVec3 out = control.kind == Kind::Stick ? pxVec3{0, 1, 0}
                                                   : eye_ ? glm::normalize(eye_->position - pxVec3(rest[3])) : pxVec3{0, 0, 1};
    return glm::dot(glm::cross(direction, out), wanted) < 0.0 ? -1.0 : 1.0;
}

double BenchModel::Rightward(const Control& control, std::size_t axis) const { return Sense(control, axis, {1, 0, 0}); }

// A stick goes up by leaning away, as the mouse does.
double BenchModel::Upward(const Control& control, std::size_t axis) const {
    return Sense(control, axis, control.kind == Kind::Stick ? pxVec3{0, 0, -1} : glm::normalize(pxVec3{0, 1, -0.6}));
}

void BenchModel::Light(const Lamp& lamp, std::string_view state) {
    bool any = false;
    for (const auto& [name, node] : lamp.lit) {
        hiddenBranch_[node] = name != state;
        any = any || name == state;
    }
    hidden_[lamp.node] = any;
}

void BenchModel::Update() {
    const auto& nodes = asset_.nodes;
    world_.resize(nodes.size());
    shown_.resize(nodes.size());
    std::vector<bool> branch(nodes.size());
    for (std::size_t index = 0; index < nodes.size(); ++index) { // parents come first
        const auto parent = nodes[index].parent;
        const auto here = nodes[index].local * motion_[index];
        world_[index] = parent ? world_[*parent] * here : here;
        branch[index] = !hiddenBranch_[index] && (!parent || branch[*parent]);
        shown_[index] = branch[index] && !hidden_[index];
    }
}

bool BenchModel::PartOf(std::size_t node, std::size_t ancestor) const {
    for (std::optional<std::size_t> at = node; at; at = asset_.nodes[*at].parent) {
        if (*at == ancestor) return true;
        if (named_[*at]) return false; // it belongs to another control
    }
    return false;
}

std::vector<BenchModel::Box> BenchModel::BoxesOf(std::size_t node, bool exact) const {
    std::vector<Box> boxes;
    for (std::size_t index = node; index < asset_.nodes.size(); ++index) {
        const auto mesh = asset_.nodes[index].mesh;
        if (!mesh || !PartOf(index, node)) continue;
        Box box{index, pxVec3{std::numeric_limits<double>::infinity()}, pxVec3{-std::numeric_limits<double>::infinity()}, exact};
        for (const auto& part : asset_.meshes[*mesh]) {
            for (const auto& vertex : part.mesh.vertices) {
                box.low = glm::min(box.low, pxVec3(vertex.position));
                box.high = glm::max(box.high, pxVec3(vertex.position));
            }
        }
        if (box.low.x > box.high.x) continue;
        box.low -= kReach;
        box.high += kReach;
        boxes.push_back(box);
    }
    return boxes;
}

std::optional<double> BenchModel::Distance(const Box& box, const pixie::Ray3D& ray) const {
    const auto inverse = glm::inverse(world_[box.node]);
    const pxVec3 origin(inverse * pxVec4(ray.origin, 1.0)), direction(inverse * pxVec4(ray.direction, 0.0));
    double enter = 0.0, leave = std::numeric_limits<double>::infinity();
    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(direction[axis]) < 1e-12) {
            if (origin[axis] < box.low[axis] || origin[axis] > box.high[axis]) return std::nullopt;
            continue;
        }
        const double a = (box.low[axis] - origin[axis]) / direction[axis], b = (box.high[axis] - origin[axis]) / direction[axis];
        enter = std::max(enter, std::min(a, b));
        leave = std::min(leave, std::max(a, b));
    }
    if (enter > leave) return std::nullopt;
    if (!box.exact) return enter;

    std::optional<double> nearest;
    for (const auto& part : asset_.meshes[*asset_.nodes[box.node].mesh]) {
        const auto& vertices = part.mesh.vertices;
        for (const auto& triangle : part.mesh.triangles) {
            const pxVec3 a(vertices[triangle.a].position), ab = pxVec3(vertices[triangle.b].position) - a, ac = pxVec3(vertices[triangle.c].position) - a;
            const pxVec3 p = glm::cross(direction, ac);
            const double determinant = glm::dot(ab, p);
            if (std::abs(determinant) < 1e-18) continue;
            const pxVec3 t = origin - a, q = glm::cross(t, ab);
            const double u = glm::dot(t, p) / determinant, v = glm::dot(direction, q) / determinant, distance = glm::dot(ac, q) / determinant;
            if (u < 0.0 || v < 0.0 || u + v > 1.0 || distance < 0.0 || (nearest && distance >= *nearest)) continue;
            nearest = distance;
        }
    }
    return nearest;
}

std::optional<BenchModel::Hit> BenchModel::Pick(const pixie::Ray3D& ray) const {
    std::optional<Hit> hit;
    const auto closer = [&](double distance) { return !hit || distance < hit->distance; };
    for (std::size_t index = 0; index < boxes_.size(); ++index) {
        for (const auto& box : boxes_[index]) {
            if (!shown_[box.node]) continue;
            const auto distance = Distance(box, ray);
            if (!distance || !closer(*distance)) continue;
            hit = Hit{Touch::Control, index, *distance, ray.origin + ray.direction * *distance - pxVec3(world_[controls_[index].node][3])};
        }
    }
    for (std::size_t index = 0; index < screens_.size(); ++index) {
        const auto& screen = screens_[index];
        const auto inverse = glm::inverse(world_[screen.node.index]);
        const pxVec3 origin(inverse * pxVec4(ray.origin, 1.0)), direction(inverse * pxVec4(ray.direction, 0.0));
        const pxVec3 right{screen.right[0], screen.right[1], screen.right[2]}, up{screen.up[0], screen.up[1], screen.up[2]};
        const pxVec3 out = glm::cross(right, up);
        const double facing = glm::dot(out, direction);
        if (facing >= -1e-9) continue;
        const double distance = -glm::dot(out, origin) / facing;
        if (distance < 0.0 || !closer(distance)) continue;
        const pxVec3 point = origin + direction * distance;
        const pxVec2 uv{0.5 + glm::dot(point, right) / screen.widthMeters, 0.5 - glm::dot(point, up) / screen.heightMeters};
        if (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0) continue;
        hit = Hit{Touch::Screen, index, distance, {}, uv};
    }
    return hit;
}

} // namespace titan
