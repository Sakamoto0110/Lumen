#pragma once

#include <array>
#include <optional>
#include <string_view>

namespace titan {

struct CdcRailBinding {
    std::string_view carriageModel;
    std::array<double, 3> carriagePosition;
    std::array<double, 4> carriageRotation;
    std::array<double, 3> travelAxis;
    std::array<double, 3> stopsMeters;
};

// All poses use glTF coordinates in metres. Marker quaternions are xyzw.
struct CdcRoomBinding {
    std::string_view roomModel;
    std::string_view consoleModel;
    std::array<double, 3> consolePosition;
    std::array<double, 4> consoleRotation;
    std::array<double, 3> operatorPosition;
    std::array<double, 4> operatorRotation;
    double verticalFovDegrees;
    std::optional<std::array<double, 3>> standPosition = std::nullopt;
    std::optional<CdcRailBinding> rail = std::nullopt;
};

// Floor-level spawn pose in room space. The runtime adds the player height.
struct CdcEntryBinding {
    std::array<double, 3> position;
    std::array<double, 4> rotation;
};

struct CdcLightBinding {
    std::array<double, 3> position;
    std::array<double, 3> direction;
    std::array<double, 3> color;
    double intensity;
    double outerAngleDegrees;
    double rangeMeters;
};

// Pose of the socket in console-local coordinates. The rectangle is defined by
// its local X/Z axes, with +Y normal. Entries 0-3 select, entry 4 changes view.
struct CdcButtonBinding {
    std::string_view socketId;
    std::array<double, 3> position;
    std::array<double, 4> rotation;
    double width;
    double depth;
};

} // namespace titan
