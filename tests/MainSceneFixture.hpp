#pragma once

#include "LumenScenes.hpp"

#include "pixie/runtime/ComponentTypes.hpp"
#include "pixie/runtime/Scene.hpp"

#include <filesystem>
#include <stdexcept>

namespace titan::tests {

inline void LoadMainScene(pixie::World& world, const std::filesystem::path& root) {
    pixie::ComponentTypes types;
    pixie::DescribeRuntimeComponents(types);
    titan::scenes::Describe(types);
    const auto report = pixie::LoadSceneFile(world, types, root / "scenes/main.scene");
    if (!report.ok) throw std::runtime_error("Could not load scenes/main.scene: " + report.error);
    if (pixie::SceneFormatVersion(world) != 2) throw std::runtime_error("Expected a scoped v2 main.scene");
}

} // namespace titan::tests
