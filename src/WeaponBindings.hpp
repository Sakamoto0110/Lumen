#pragma once

#include "TitanAssetData.hpp"
#include "WeaponBinding.hpp"

#if defined(LUMEN_HAS_EXPORTED_WEAPON_BINDINGS)
#include "TitanWeaponBindings.hpp"
#else
namespace titan_asset {

// The existing starboard pair is usable before the remaining assets arrive.
// Provisional model paths and axes also keep all four selector states testable.
inline constexpr std::array<titan::WeaponBinding, 4> kWeaponBindings{{
    {"main_starboard", "Main Starboard", "models/starboard-turret-traverse.glb",
     "models/starboard-turret-elevation.glb", {0.0, 0.0, -1.0}, {0.0, -1.0, 0.0},
     kNominalElevationDegrees, 1, 3, ""},
    {"main_port", "Main Port", "models/port-turret-traverse.glb",
     "models/port-turret-elevation.glb", {0.0, 0.0, 1.0}, {0.0, 1.0, 0.0},
     kNominalElevationDegrees, 1, 3, ""},
    {"front_starboard", "Front Starboard", "models/front-starboard-gun-traverse.glb",
     "models/front-starboard-gun-elevation.glb", {-0.099503719, 0.0, -0.995037190}, {0.0, -1.0, 0.0},
     60.0, 1, 1, ""},
    {"front_port", "Front Port", "models/front-port-gun-traverse.glb",
     "models/front-port-gun-elevation.glb", {-0.099503719, 0.0, 0.995037190}, {0.0, 1.0, 0.0},
     60.0, 1, 1, ""},
}};

} // namespace titan_asset
#endif
