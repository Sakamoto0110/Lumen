cmake_minimum_required(VERSION 3.25)
project(LumenPublic LANGUAGES C CXX)
enable_testing()

# Pixie reads the project requirement beside its caller. Load the public tuple
# here so the development project's SDK requirement and output stay untouched.
if(NOT IS_ABSOLUTE "${PIXIE_SDK_ROOT}" OR NOT EXISTS "${PIXIE_SDK_ROOT}/sdk.json")
    message(FATAL_ERROR "Run tools/Build-Public.ps1 or specify the absolute public PIXIE_SDK_ROOT.")
endif()
set(PIXIE_ENGINE_MODE PACKAGE)
set(PIXIE_SDK_PROFILE authoring)
set(PIXIE_PROJECT_BUILD_ROLE authoring)
set(PIXIE_OUTPUT_ROOT "${CMAKE_BINARY_DIR}/bin")
include("${PIXIE_SDK_ROOT}/cmake/PixieProject.cmake")
add_subdirectory(../.. game)
