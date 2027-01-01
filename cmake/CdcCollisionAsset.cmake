# The project API does not expose the session's asset folder to game code.
# Embed the exported collision asset so player and Editor modules use identical data.
set(cdc_collision_glb "${CMAKE_CURRENT_SOURCE_DIR}/models/cdc-room-collision.glb")
if(NOT cdc_bindings OR NOT EXISTS "${cdc_collision_glb}")
    return()
endif()

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${cdc_collision_glb}" "${cdc_bindings}")
file(STRINGS "${cdc_bindings}" cdc_entry_binding REGEX "kCdcEntryBinding" LIMIT_COUNT 1)
if(NOT cdc_entry_binding)
    return()
endif()

file(READ "${cdc_collision_glb}" cdc_collision_hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," cdc_collision_bytes "${cdc_collision_hex}")
string(REPEAT "0x[0-9a-f][0-9a-f]," 16 cdc_collision_row)
string(REGEX REPLACE "(${cdc_collision_row})" "\\1\n" cdc_collision_bytes "${cdc_collision_bytes}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/CdcCollisionAsset.hpp" CONTENT
    "#pragma once\n#include <cstdint>\nnamespace titan_asset {\ninline constexpr std::uint8_t kCdcCollisionGlb[] = {\n@cdc_collision_bytes@\n};\n}\n"
    @ONLY)
target_include_directories(Lumen-game PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(Lumen-game PUBLIC LUMEN_HAS_CDC_WALKING)
