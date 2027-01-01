#pragma once

#include "pixie/runtime/ModelAsset3D.hpp"

#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace titan {

struct CdcModelNode {
    std::string id;
    std::string name;
    std::size_t index;
    std::optional<std::size_t> parent;
    pxMat4 localTransform;
    pxMat4 modelTransform;
};

struct CdcScreenBinding {
    CdcModelNode node;
    double widthMeters;
    double heightMeters;
    double aspect;
    std::array<double, 2> uvTopLeft;
    std::array<double, 2> uvBottomRight;
    std::array<double, 3> right;
    std::array<double, 3> up;
    bool round = false; // drawn as a disc, inside a round bezel
};

enum class CdcControlTravel { RotationDegrees, TranslationMeters };

struct CdcControlAxisBinding {
    std::string name;
    std::array<double, 3> axis;
    std::array<double, 2> range;
    CdcControlTravel travel;
};

struct CdcControlBinding {
    CdcModelNode node;
    std::array<double, 4> restRotation; // glTF xyzw
    std::array<double, 3> pivotMeters;
    std::string kind;
    std::string use;
    bool reserved = false;
    std::vector<CdcControlAxisBinding> axes;
    std::vector<double> detents;
    std::vector<std::string> positions;
};

struct CdcLampBinding {
    CdcModelNode node;
};

struct CdcSocketBinding {
    std::string id;
    std::string action;
    pixie::ButtonShape3D shape;
    pxMat4 modelTransform;
};

enum class CdcCameraAvailability { Always, Extended };

struct CdcCameraFeedBinding {
    CdcModelNode node;
    std::string station;
    double verticalFovDegrees;
    CdcCameraAvailability availability;
};

struct CdcModelBindings {
    std::vector<CdcScreenBinding> screens;
    std::vector<CdcControlBinding> controls;
    std::vector<CdcLampBinding> lamps;
    std::vector<CdcCameraFeedBinding> cameras;
    std::vector<CdcSocketBinding> sockets;
};

// Read recognized roles from the default GLB scene in Pixie's parent-first node order.
// Legacy nodes and unrelated extras stay available through the original asset.
std::optional<CdcModelBindings> ReadCdcModelBindings(const pixie::ModelAsset3D& asset, std::string& error);
// One screen of a model, from its node's extras and its glass.
CdcScreenBinding ReadCdcScreen(const pixie::ModelAsset3D& asset, std::size_t node, std::string id, const pxMat4& modelTransform);
std::filesystem::path ProjectAsset(std::string_view path);

} // namespace titan
