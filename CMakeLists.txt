cmake_minimum_required(VERSION 3.25)

set(lumen_power_quality_sources tests/PowerQualityTests.cpp
    src/sim/Engineering.cpp src/sim/Power.cpp src/sim/PowerRecorder.cpp)

# A contributor can exercise the real simulation before acquiring Pixie.
# Use a separate build directory so a checks-only cache cannot replace a player.
option(LUMEN_CHECKS_ONLY "Build standalone content and power checks without Pixie" OFF)
if(LUMEN_CHECKS_ONLY)
    project(LumenChecks LANGUAGES CXX)
    enable_testing()
    add_executable(LumenPowerQualityTests ${lumen_power_quality_sources})
    target_include_directories(LumenPowerQualityTests PRIVATE src)
    target_compile_features(LumenPowerQualityTests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(LumenPowerQualityTests PRIVATE /utf-8)
    endif()
    add_test(NAME LumenPowerQuality COMMAND LumenPowerQualityTests)
    add_test(NAME LumenRuntimeAssets
        COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/RuntimeAssets.cmake"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    return()
endif()

if(LUMEN_DEVOPS_STORE AND NOT PIXIE_SDK_ROOT)
    include(cmake/DevOpsSdk.cmake)
    lumen_resolve_devops_sdk(PIXIE_SDK_ROOT)
endif()

if(NOT IS_ABSOLUTE "${PIXIE_SDK_ROOT}" OR NOT EXISTS "${PIXIE_SDK_ROOT}/sdk.json")
    message(FATAL_ERROR "Select an installed PIXIE_SDK_ROOT before configuring Lumen.")
endif()

project(Lumen LANGUAGES C CXX)
if(NOT CMAKE_SOURCE_DIR STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/cmake/public")
    set(PIXIE_ENGINE_MODE PACKAGE)
    include("${PIXIE_SDK_ROOT}/cmake/PixieProject.cmake")
endif()

# Keep the selected package separate from the optional user override. The
# preset leaves PIXIE_SDK_ROOT empty in the cache during automatic discovery.
set(LUMEN_RESOLVED_SDK_ROOT "${PIXIE_SDK_ROOT}" CACHE INTERNAL "SDK selected for Lumen export")

if(LUMEN_DEVOPS_STORE AND PIXIE_SDK_PROFILE STREQUAL "local-development")
    # Preview the selected SDK's portable requirements without adopting it.
    pixie_sdk_requirement(lumen_sdk_requirement)
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/candidate-sdk.json"
         CONTENT "${lumen_sdk_requirement}")
endif()

file(GLOB weapon_bindings CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/TitanWeaponBindings.hpp")
file(GLOB cdc_bindings CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/TitanCdcBindings.hpp")
set(LUMEN_LOCAL_CDC_BINDINGS_DIR "" CACHE PATH "Optional local CDC binding directory for prototype validation")
if(NOT cdc_bindings AND LUMEN_LOCAL_CDC_BINDINGS_DIR)
    set(cdc_bindings "${LUMEN_LOCAL_CDC_BINDINGS_DIR}/TitanCdcBindings.hpp")
    if(NOT EXISTS "${cdc_bindings}")
        message(FATAL_ERROR "The local CDC binding header does not exist.")
    endif()
endif()
set(lumen_assets LICENSE fonts/inter-regular.ttf fonts/inter-license.txt third_party/nlohmann-json/LICENSE.MIT models/titan-pulse.glb)
if(cdc_bindings)
    list(APPEND lumen_assets models/cdc-room.glb
         models/cdc-button-round.glb models/cdc-button-square.glb models/cdc-button-rect.glb)
    # The reviewed export baseline checks the discovered desk models on a fresh checkout.
    file(GLOB cdc_bench_assets CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/models/cdc-console-bench.glb"
        "${CMAKE_CURRENT_SOURCE_DIR}/models/cdc-console-v2.glb"
        "${CMAKE_CURRENT_SOURCE_DIR}/models/cdc-console-v2-chair.glb"
        "${CMAKE_CURRENT_SOURCE_DIR}/models/kestrel.glb"
        "${CMAKE_CURRENT_SOURCE_DIR}/models/kestrel-collision.glb")
    list(APPEND lumen_assets ${cdc_bench_assets})
endif()

set(iris_assets
    assets/npcs/NPC-2.8-20261229/Depth/Iris-depth.glb
    assets/npcs/NPC-2.8-20261229/Depth-Hair/Iris-depth.glb
    assets/npcs/NPC-2.8-20261229/Depth-Hair/Iris-game.glb
    assets/npcs/NPC-2.8-20261229/Depth-Hair/Iris-distance.glb
    assets/npcs/NPC-2.8-20261229/Depth-Hair/Iris-crowd.glb
    assets/npcs/iris-gameplay/Iris-gameplay.glb
    assets/npcs/iris-gameplay/Iris-gameplay.json)
list(APPEND lumen_assets ${iris_assets})

if(cdc_bindings)
    file(GLOB crew_models CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
         "${CMAKE_CURRENT_SOURCE_DIR}/models/crew/*.glb"
         "${CMAKE_CURRENT_SOURCE_DIR}/models/crew/*.png")
    list(APPEND lumen_assets ${crew_models})
endif()

set(LUMEN_IRIS_ACTORS "" CACHE STRING "Additional workshop actor IDs, separated by semicolons")
include(cmake/IrisActors.cmake)
iris_append_actors(lumen_assets violeta-api ${LUMEN_IRIS_ACTORS})

pixie_game(Lumen CANDIDATE_AUTHORING
    ASSETS ${lumen_assets}
    SOURCES src/LumenProject.cpp src/GraphicsMenu.cpp src/CrewDistrict.cpp src/CrewHabitat.cpp src/CrewPanel.cpp src/CrewDesk.cpp src/CrewElectrical.cpp src/CrewSky.cpp src/CrewWater.cpp
            src/sim/PowerRecorder.cpp src/BridgeConsole.cpp src/BridgeWatch.cpp
            src/IrisStage.cpp src/CdcModelBindings.cpp src/CdcDisplays.cpp src/TitanDeployable.cpp src/WeaponMuzzles.cpp src/BenchWiring.cpp
            src/BenchModel.cpp src/Bench.cpp src/BenchRenderer.cpp src/ExteriorEffects.cpp src/Projectile3D.cpp
            src/sim/ShipSimulation.cpp src/sim/Power.cpp src/sim/Engineering.cpp src/sim/GunBattery.cpp src/sim/FireDirector.cpp src/sim/Traffic.cpp
)
target_include_directories(Lumen-game SYSTEM PRIVATE third_party/weapons-lab/src third_party/nlohmann-json)
if(PIXIE_PROJECT_BUILD_ROLE STREQUAL "shipping-export")
    target_compile_definitions(Lumen-game PRIVATE LUMEN_SHIPPING)
else()
    target_compile_definitions(Lumen-game PRIVATE LUMEN_ASSET_FALLBACK="${CMAKE_CURRENT_SOURCE_DIR}")
endif()

if(weapon_bindings)
    target_compile_definitions(Lumen-game PUBLIC LUMEN_HAS_EXPORTED_WEAPON_BINDINGS)
endif()
if(cdc_bindings)
    get_filename_component(cdc_binding_directory "${cdc_bindings}" DIRECTORY)
    target_include_directories(Lumen-game PUBLIC "${cdc_binding_directory}")
    target_compile_definitions(Lumen-game PUBLIC LUMEN_HAS_EXPORTED_CDC_BINDINGS)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/CdcCollisionAsset.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/TitanRigData.cmake")

enable_testing()
add_executable(LumenCrewBake EXCLUDE_FROM_ALL assets/crew_district/bake.cpp)
target_compile_features(LumenCrewBake PRIVATE cxx_std_20)
set_target_properties(LumenCrewBake PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
add_test(NAME LumenIrisPackaging
    COMMAND "${CMAKE_COMMAND}" "-DLUMEN_ASSETS=${lumen_assets}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/IrisPackagingTests.cmake"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(LumenWeaponSelectionTests tests/WeaponSelectionTests.cpp tests/ProjectileTests.cpp)
target_link_libraries(LumenWeaponSelectionTests PRIVATE Lumen-game)
target_include_directories(LumenWeaponSelectionTests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(LumenWeaponSelectionTests SYSTEM PRIVATE third_party/weapons-lab/src)
pixie_target_defaults(LumenWeaponSelectionTests)
pixie_stage_runtime(LumenWeaponSelectionTests)
add_test(NAME LumenWeaponSelection COMMAND LumenWeaponSelectionTests
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(LumenCdcBindingTests tests/CdcBindingTests.cpp)
target_link_libraries(LumenCdcBindingTests PRIVATE Lumen-game)
pixie_target_defaults(LumenCdcBindingTests)
pixie_stage_runtime(LumenCdcBindingTests)
add_test(NAME LumenCdcBindings COMMAND LumenCdcBindingTests)
set(console_greybox "${CMAKE_CURRENT_SOURCE_DIR}/assets/cdc_console_v2/cdc-console-v2.glb")
if(EXISTS "${console_greybox}")
    add_test(NAME LumenCdcConsoleGreybox COMMAND LumenCdcBindingTests "${console_greybox}")
endif()
set(titan_cameras_fixture "${CMAKE_CURRENT_SOURCE_DIR}/assets/titan/renders/weapon-cameras-fixture.glb")
if(EXISTS "${titan_cameras_fixture}")
    add_test(NAME LumenTitanCameraFixture COMMAND LumenCdcBindingTests --titan-cameras "${titan_cameras_fixture}")
endif()
if(lumen_gen27_rig_configured)
    target_compile_definitions(LumenWeaponSelectionTests PRIVATE LUMEN_HAS_TITAN_RIG)
    add_executable(LumenTitanDeployableTests tests/TitanDeployableTests.cpp)
    target_link_libraries(LumenTitanDeployableTests PRIVATE Lumen-game)
    pixie_target_defaults(LumenTitanDeployableTests)
    pixie_stage_runtime(LumenTitanDeployableTests)
    add_test(NAME LumenTitanDeployable COMMAND LumenTitanDeployableTests ${titan_rig_inputs})
endif()

# The ship's simulation on its own: the engine is left out of the include path on purpose.
add_executable(LumenShipSimulationTests tests/ShipSimulationTests.cpp tests/PowerTests.cpp tests/DriveTests.cpp
               tests/GunTests.cpp tests/ShotTests.cpp tests/BigGunTests.cpp tests/TrafficTests.cpp
               tests/BenchWiringTests.cpp src/BenchWiring.cpp src/sim/ShipSimulation.cpp src/sim/Power.cpp src/sim/Engineering.cpp src/sim/GunBattery.cpp src/sim/FireDirector.cpp src/sim/Traffic.cpp)
target_include_directories(LumenShipSimulationTests PRIVATE src)
target_include_directories(LumenShipSimulationTests SYSTEM PRIVATE third_party/weapons-lab/src tests/engine-free)
pixie_target_defaults(LumenShipSimulationTests)
add_test(NAME LumenShipSimulation COMMAND LumenShipSimulationTests)

add_executable(LumenPowerQualityTests ${lumen_power_quality_sources})
target_include_directories(LumenPowerQualityTests PRIVATE src)
pixie_target_defaults(LumenPowerQualityTests)
add_test(NAME LumenPowerQuality COMMAND LumenPowerQualityTests)

# The 2D version's own model tests, unchanged. They say whether its models still behave as they did there.
add_executable(LumenWeaponsLabModelTests third_party/weapons-lab/tests/ModelTests.cpp)
target_include_directories(LumenWeaponsLabModelTests SYSTEM PRIVATE "${PIXIE_SDK_ROOT}/include" "${PIXIE_SDK_ROOT}/third-party/include")
target_compile_features(LumenWeaponsLabModelTests PRIVATE cxx_std_20)
set_target_properties(LumenWeaponsLabModelTests PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
if(MSVC)
    target_compile_options(LumenWeaponsLabModelTests PRIVATE /utf-8)
endif()
add_test(NAME LumenWeaponsLabModels COMMAND LumenWeaponsLabModelTests)

# Walks through the exported collision mesh of the CDC with the SDK's character motor.
add_executable(LumenCdcWalkTests tests/CdcWalkTests.cpp)
target_link_libraries(LumenCdcWalkTests PRIVATE Lumen-game)
pixie_target_defaults(LumenCdcWalkTests)
pixie_stage_runtime(LumenCdcWalkTests)
add_test(NAME LumenCdcWalk COMMAND LumenCdcWalkTests "${CMAKE_CURRENT_SOURCE_DIR}/models/cdc-room-collision.glb")

# Every part of the next console, found and used from its seat.
set(kestrel_model "${CMAKE_CURRENT_SOURCE_DIR}/models/kestrel.glb")
if(EXISTS "${kestrel_model}")
    add_executable(LumenBenchTests tests/BenchTests.cpp)
    target_link_libraries(LumenBenchTests PRIVATE Lumen-game)
    target_include_directories(LumenBenchTests SYSTEM PRIVATE third_party/weapons-lab/src)
    pixie_target_defaults(LumenBenchTests)
    pixie_stage_runtime(LumenBenchTests)
    add_test(NAME LumenBench COMMAND LumenBenchTests "${kestrel_model}")
endif()

# The operator's zoom, on the exported console.
if(cdc_bindings)
    add_executable(LumenCdcZoomTests tests/CdcZoomTests.cpp)
    target_link_libraries(LumenCdcZoomTests PRIVATE Lumen-game)
    target_include_directories(LumenCdcZoomTests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    pixie_target_defaults(LumenCdcZoomTests)
    pixie_stage_runtime(LumenCdcZoomTests)
    add_test(NAME LumenCdcZoom COMMAND LumenCdcZoomTests "${CMAKE_CURRENT_SOURCE_DIR}")

    foreach(check IN ITEMS SceneViews CharacterControls GraphicsMenu Engineering BridgeServices BridgeWatch CrewDistrict CrewWater CrewUniform IrisModel IrisVariants IrisMotion IrisLocomotion)
        set(target "Lumen${check}Tests")
        add_executable(${target} tests/${check}Tests.cpp)
        target_link_libraries(${target} PRIVATE Lumen-game)
        target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
        target_include_directories(${target} SYSTEM PRIVATE third_party/nlohmann-json)
        pixie_target_defaults(${target})
        pixie_stage_runtime(${target})
        add_test(NAME Lumen${check} COMMAND ${target} "${CMAKE_CURRENT_SOURCE_DIR}")
    endforeach()
    add_test(NAME LumenVioletaLocomotion COMMAND LumenIrisLocomotionTests "${CMAKE_CURRENT_SOURCE_DIR}" --violeta)
endif()
