# The project API does not expose the runtime asset directory to game code.
# Embed the small metadata sidecars when the matching rig is staged for the build.
file(GLOB titan_rig_inputs CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/models/titan-big-guns.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/models/titan-weapon-cameras.json")
list(LENGTH titan_rig_inputs titan_rig_input_count)
if(NOT titan_rig_input_count EQUAL 2)
    return()
endif()

set(titan_scene "${CMAKE_CURRENT_SOURCE_DIR}/scenes/main.scene")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${titan_rig_inputs} "${titan_scene}")
file(STRINGS "${titan_scene}" titan_deployable_placement REGEX "models/rear-gun-mount\\.glb" LIMIT_COUNT 1)
if(NOT titan_deployable_placement)
    return()
endif()
set(lumen_gen27_rig_configured TRUE)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/models/titan-big-guns.json" big_guns)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/models/titan-weapon-cameras.json" weapon_cameras)
file(GLOB titan_muzzle_asset CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/models/titan-muzzles.json")
set(weapon_muzzles "{}")
if(titan_muzzle_asset)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${titan_muzzle_asset}")
    file(READ "${titan_muzzle_asset}" weapon_muzzles)
endif()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/TitanRigData.hpp" CONTENT
    "#pragma once
#include <string_view>
namespace titan_asset {
inline constexpr std::string_view kDeployableWeapons = R\"rig(@big_guns@)rig\";
inline constexpr std::string_view kWeaponCameras = R\"rig(@weapon_cameras@)rig\";
inline constexpr std::string_view kWeaponMuzzles = R\"rig(@weapon_muzzles@)rig\";
}
"
    @ONLY)
target_include_directories(Lumen-game PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(Lumen-game PRIVATE LUMEN_HAS_TITAN_RIG)
