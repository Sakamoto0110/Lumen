cmake_minimum_required(VERSION 3.25)

# CTest supplies the exact asset list passed to pixie_game. For a previously
# exported game run this script from the checkout with -DLUMEN_PACKAGE=<root>.
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/IrisActors.cmake")
set(pair assets/npcs/violeta-api/gameplay.glb assets/npcs/violeta-api/gameplay.json)
set(probe sentinel)
iris_append_actors(probe violeta-api violeta-api)
if(NOT "${probe}" STREQUAL "sentinel;${pair}")
    message(FATAL_ERROR "A duplicate workshop selection changed the Violeta runtime inventory")
endif()

if(DEFINED LUMEN_PACKAGE)
    file(GLOB_RECURSE inventory LIST_DIRECTORIES false RELATIVE "${LUMEN_PACKAGE}"
        "${LUMEN_PACKAGE}/assets/npcs/*")
elseif(DEFINED LUMEN_ASSETS)
    set(inventory "${LUMEN_ASSETS}")
else()
    message(FATAL_ERROR "Provide LUMEN_ASSETS or an exported LUMEN_PACKAGE")
endif()
set(retained
    assets/npcs/iris-gameplay/Iris-gameplay.glb
    assets/npcs/iris-gameplay/Iris-gameplay.json
    assets/npcs/NPC-2.8-20261229/Depth/Iris-depth.glb
    assets/npcs/NPC-2.8-20261229/Depth-Hair/Iris-depth.glb
    assets/npcs/NPC-2.8-20261229/Depth-Hair/Iris-game.glb
    assets/npcs/NPC-2.8-20261229/Depth-Hair/Iris-distance.glb
    assets/npcs/NPC-2.8-20261229/Depth-Hair/Iris-crowd.glb)
foreach(asset IN LISTS inventory)
    string(TOLOWER "${asset}" path)
    if(path MATCHES "(^|/)iris-long[.]glb$")
        message(FATAL_ERROR "The 1536-strand study belongs in the lab only")
    endif()
endforeach()
foreach(asset IN LISTS retained)
    if(NOT asset IN_LIST inventory)
        message(FATAL_ERROR "Missing retained Iris asset: ${asset}")
    endif()
endforeach()
list(FILTER inventory INCLUDE REGEX "^assets/npcs/violeta-api/")
list(SORT inventory)
if(NOT "${inventory}" STREQUAL "${pair}")
    message(FATAL_ERROR "Expected exactly the Violeta gameplay model and mapping, got '${inventory}'")
endif()

file(READ "assets/npcs/violeta-api/gameplay.json" mapping)
string(JSON expected_bytes GET "${mapping}" runtime bytes)
file(SIZE "assets/npcs/violeta-api/gameplay.glb" actual_bytes)
if(NOT actual_bytes EQUAL expected_bytes)
    message(FATAL_ERROR "Violeta model size differs from its mapping")
endif()
if(DEFINED LUMEN_PACKAGE)
    foreach(asset IN LISTS pair retained)
        file(SHA256 "${asset}" expected)
        file(SHA256 "${LUMEN_PACKAGE}/${asset}" actual)
        if(NOT actual STREQUAL expected)
            message(FATAL_ERROR "Stale exported asset: ${asset}")
        endif()
    endforeach()
endif()
message(STATUS "Verified Violeta and retained Iris assets, with the long-hair study excluded")
