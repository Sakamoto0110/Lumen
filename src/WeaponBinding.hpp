#pragma once

#include <array>
#include <string_view>

namespace titan {

// Exported model paths identify scene placements. Both joint axes are unit
// vectors in the traverse model's local rest frame (glTF coordinates).
struct WeaponBinding {
    std::string_view id;
    std::string_view name;
    std::string_view traverseModel;
    std::string_view elevationModel;
    std::array<double, 3> traverseAxis;
    std::array<double, 3> elevationAxis;
    double nominalElevationDegrees;
    int gunCount; // on it now
    int mostGuns; // that fit on it
    std::string_view outerGunsModel; // the two on the sides of the first one, when the game can install them
};

} // namespace titan
