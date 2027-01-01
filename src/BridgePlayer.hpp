#pragma once

#include <string_view>

namespace titan {

// Paths are relative to the game root. Match the standing eye line of each
// authored rig to the bridge camera without rescaling the companion.
struct BridgePlayer {
    std::string_view id, model, mapping;
    double eyeHeight;

    constexpr double Scale() const { return 1.65 / eyeHeight; }
};

inline constexpr BridgePlayer irisPlayer{"iris", "assets/npcs/iris-gameplay/Iris-gameplay.glb",
                                       "assets/npcs/iris-gameplay/Iris-gameplay.json", 1.55690};
inline constexpr BridgePlayer defaultPlayer{"violeta-api", "assets/npcs/violeta-api/gameplay.glb",
                                          "assets/npcs/violeta-api/gameplay.json", 1.56904231605};

} // namespace titan
