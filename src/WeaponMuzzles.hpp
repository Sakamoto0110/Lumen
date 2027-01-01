#pragma once

#include "pixie/runtime/World.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace titan {

// Where each weapon's barrel ends and points, in the frame of the part that raises it.
struct WeaponMuzzle {
    std::string station;
    std::string partModel;
    pxVec3 positionMeters{};
    pxVec3 direction{};
};

std::vector<WeaponMuzzle> ReadWeaponMuzzles(std::string_view document);

} // namespace titan
