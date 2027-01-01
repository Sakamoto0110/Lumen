#include "CdcModelBindings.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace titan {
namespace {

using Json = nlohmann::json;

std::string ReadText(const Json& extras, const char* name) {
    const auto& value = extras.at(name);
    if (!value.is_string() || value.get_ref<const std::string&>().empty()) {
        throw std::runtime_error(std::string(name) + " must be a non-empty string");
    }
    return value.get<std::string>();
}

double ReadNumber(const Json& value, const char* name) {
    if (!value.is_number()) throw std::runtime_error(std::string(name) + " must contain numbers");
    const double number = value.get<double>();
    if (!std::isfinite(number)) throw std::runtime_error(std::string(name) + " must be finite");
    return number;
}

double ReadPositive(const Json& extras, const char* name) {
    const double number = ReadNumber(extras.at(name), name);
    if (number <= 0.0) throw std::runtime_error(std::string(name) + " must be positive");
    return number;
}

template<std::size_t Size>
std::array<double, Size> ReadArray(const Json& extras, const char* name) {
    const auto& values = extras.at(name);
    if (!values.is_array() || values.size() != Size) {
        throw std::runtime_error(std::string(name) + " has an invalid array size");
    }
    std::array<double, Size> result{};
    for (std::size_t index = 0; index < Size; ++index) result[index] = ReadNumber(values[index], name);
    return result;
}

template<std::size_t Size>
std::array<double, Size> ReadDirection(const Json& extras, const char* name) {
    auto values = ReadArray<Size>(extras, name);
    double length = 0.0;
    for (const double value : values) length = std::hypot(length, value);
    if (!std::isfinite(length) || length < 1e-8) {
        throw std::runtime_error(std::string(name) + " must have a valid direction");
    }
    for (double& value : values) value /= length;
    return values;
}

CdcScreenBinding ReadScreen(CdcModelNode node, const Json& extras, const pixie::ModelAsset3D& asset) {
    CdcScreenBinding screen{
        std::move(node), ReadPositive(extras, "width_m"), ReadPositive(extras, "height_m"),
        ReadPositive(extras, "aspect"), {}, {},
        extras.contains("right") ? ReadDirection<3>(extras, "right") : std::array{1.0, 0.0, 0.0},
        extras.contains("up") ? ReadDirection<3>(extras, "up") : std::array{0.0, 0.0, -1.0},
    };
    const pxVec3 right{screen.right[0], screen.right[1], screen.right[2]};
    const pxVec3 up{screen.up[0], screen.up[1], screen.up[2]};
    if (std::abs(glm::dot(right, up)) > 0.001) throw std::runtime_error("Screen right and up must be perpendicular");

    if (extras.contains("uv_top_left") || extras.contains("uv_bottom_right")) {
        screen.uvTopLeft = ReadArray<2>(extras, "uv_top_left");
        screen.uvBottomRight = ReadArray<2>(extras, "uv_bottom_right");
    } else {
        const auto mesh = asset.nodes[screen.node.index].mesh;
        if (!mesh || *mesh >= asset.meshes.size()) throw std::runtime_error("Screen must have a display mesh");

        struct Vertex {
            double x, y, depth;
            std::array<double, 2> uv;
        };
        const pxVec3 out = glm::cross(right, up);
        std::vector<Vertex> vertices;
        for (const auto& part : asset.meshes[*mesh]) {
            for (const auto& vertex : part.mesh.vertices) {
                const pxVec3 position{vertex.position};
                vertices.push_back({glm::dot(position, right), glm::dot(position, up), glm::dot(position, out),
                                    {vertex.uv.x, vertex.uv.y}});
            }
        }
        if (vertices.empty()) throw std::runtime_error("Screen display mesh is empty");
        constexpr double tolerance = 1e-5;
        const double front = std::ranges::max(vertices, {}, &Vertex::depth).depth;
        std::erase_if(vertices, [front](const Vertex& vertex) { return front - vertex.depth > tolerance; });
        const auto horizontal = std::ranges::minmax(vertices, {}, &Vertex::x);
        const auto vertical = std::ranges::minmax(vertices, {}, &Vertex::y);
        const auto cornerUv = [&vertices](double x, double y) {
            const auto corner = std::ranges::find_if(vertices, [x, y](const Vertex& vertex) {
                return std::abs(vertex.x - x) <= tolerance && std::abs(vertex.y - y) <= tolerance;
            });
            if (corner == vertices.end()) throw std::runtime_error("Screen face is missing a rectangular UV corner");
            return corner->uv;
        };
        screen.uvTopLeft = cornerUv(horizontal.min.x, vertical.max.y);
        screen.uvBottomRight = cornerUv(horizontal.max.x, vertical.min.y);
    }
    if (screen.uvTopLeft[0] == screen.uvBottomRight[0] || screen.uvTopLeft[1] == screen.uvBottomRight[1]) {
        throw std::runtime_error("Screen UV corners must span both axes");
    }
    return screen;
}

CdcControlAxisBinding ReadControlAxis(const Json& extras, std::string name, CdcControlTravel travel) {
    CdcControlAxisBinding axis{std::move(name), ReadDirection<3>(extras, "axis"), ReadArray<2>(extras, "range"), travel};
    if (axis.range[0] >= axis.range[1]) throw std::runtime_error("Control range must be ordered from minimum to maximum");
    return axis;
}

CdcControlBinding ReadControl(CdcModelNode node, const Json& extras) {
    CdcControlBinding control{
        std::move(node), ReadDirection<4>(extras, "rest"), ReadArray<3>(extras, "pivot"),
        extras.value("control_kind", std::string{}), extras.value("use", std::string{}), extras.value("reserved", false),
    };
    const auto travel = control.kind == "trigger" ? CdcControlTravel::TranslationMeters : CdcControlTravel::RotationDegrees;
    if (const auto axes = extras.find("axes"); axes != extras.end()) {
        if (!axes->is_array() || axes->empty()) throw std::runtime_error("Control axes must be a non-empty array");
        for (const auto& axis : *axes) control.axes.push_back(ReadControlAxis(axis, ReadText(axis, "name"), travel));
    } else {
        control.axes.push_back(ReadControlAxis(extras, {}, travel));
    }
    if (const auto detents = extras.find("detents"); detents != extras.end()) {
        if (!detents->is_array()) throw std::runtime_error("Control detents must be an array");
        for (const auto& detent : *detents) control.detents.push_back(ReadNumber(detent, "detents"));
    }
    control.positions = extras.value("positions", std::vector<std::string>{});
    return control;
}

CdcCameraFeedBinding ReadCamera(CdcModelNode node, const Json& extras) {
    const auto visibleWhen = ReadText(extras, "visible_when");
    if (visibleWhen != "always" && visibleWhen != "extended") {
        throw std::runtime_error("Camera visible_when must be always or extended");
    }
    const double fieldOfView = ReadPositive(extras, "fov_deg");
    if (fieldOfView >= 180.0) throw std::runtime_error("Camera fov_deg must be less than 180");
    return {std::move(node), ReadText(extras, "station"), fieldOfView,
            visibleWhen == "extended" ? CdcCameraAvailability::Extended : CdcCameraAvailability::Always};
}

} // namespace

CdcScreenBinding ReadCdcScreen(const pixie::ModelAsset3D& asset, std::size_t node, std::string id, const pxMat4& modelTransform) {
    const auto& entry = asset.nodes.at(node);
    return ReadScreen({std::move(id), entry.name, node, entry.parent, entry.local, modelTransform}, Json::parse(entry.extras), asset);
}

std::optional<CdcModelBindings> ReadCdcModelBindings(const pixie::ModelAsset3D& asset, std::string& error) {
    CdcModelBindings bindings;
    std::vector<pxMat4> modelTransforms;
    modelTransforms.reserve(asset.nodes.size());
    std::unordered_set<std::string> ids;
    for (std::size_t index = 0; index < asset.nodes.size(); ++index) {
        const auto& node = asset.nodes[index];
        try {
            if (node.parent && *node.parent >= index) throw std::runtime_error("Invalid parent in the GLB node order");
            modelTransforms.push_back(node.parent ? modelTransforms[*node.parent] * node.local : node.local);
            if (node.extras.empty()) continue;
            const auto extras = Json::parse(node.extras);
            if (!extras.is_object()) continue;
            const auto roleValue = extras.find("pixie_role");
            if (roleValue == extras.end() || !roleValue->is_string()) continue;
            const auto& role = roleValue->get_ref<const std::string&>();
            if (role != "screen" && role != "control" && role != "lamp" && role != "camera") continue;

            auto id = ReadText(extras, "pixie_id");
            if (!ids.insert(id).second) throw std::runtime_error("Duplicate CDC binding ID " + id);
            CdcModelNode binding{std::move(id), node.name, index, node.parent, node.local, modelTransforms.back()};
            if (role == "screen") bindings.screens.push_back(ReadScreen(std::move(binding), extras, asset));
            else if (role == "control") bindings.controls.push_back(ReadControl(std::move(binding), extras));
            else if (role == "lamp") bindings.lamps.push_back({std::move(binding)});
            else bindings.cameras.push_back(ReadCamera(std::move(binding), extras));
        } catch (const std::exception& failure) {
            error = "CDC node " + (node.name.empty() ? std::to_string(index) : node.name) + ": " + failure.what();
            return std::nullopt;
        }
    }
    for (const auto& socket : asset.sockets) {
        if (socket.node >= asset.nodes.size()) continue;
        const auto extras = Json::parse(asset.nodes[socket.node].extras, nullptr, false);
        if (!extras.is_object()) continue;
        if (extras.value("reserved", false) || extras.value("status", std::string{}) == "reserved") continue;
        const auto use = extras.find("suggested_use");
        if (use == extras.end() || !use->is_string()) continue;
        bindings.sockets.push_back({socket.id, use->get<std::string>(), socket.shape, modelTransforms[socket.node]});
    }
    error.clear();
    return bindings;
}

} // namespace titan
