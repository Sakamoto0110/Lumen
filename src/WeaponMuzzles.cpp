#include "WeaponMuzzles.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cmath>
#include <stdexcept>

namespace titan {

std::vector<WeaponMuzzle> ReadWeaponMuzzles(std::string_view document) {
    const auto parsed = nlohmann::json::parse(document);
    std::vector<WeaponMuzzle> muzzles;
    if (!parsed.contains("muzzles")) return muzzles;
    for (const auto& entry : parsed.at("muzzles")) {
        const auto [x, y, z] = entry.at("position_m").get<std::array<double, 3>>();
        const auto [dx, dy, dz] = entry.at("direction").get<std::array<double, 3>>();
        const pxVec3 direction{dx, dy, dz};
        if (std::abs(glm::length(direction) - 1.0) > 1e-4) throw std::runtime_error("Invalid Titan muzzle direction");
        muzzles.push_back({entry.at("station").get<std::string>(), entry.at("partModel").get<std::string>(),
                          {x, y, z}, glm::normalize(direction)});
    }
    return muzzles;
}

} // namespace titan
