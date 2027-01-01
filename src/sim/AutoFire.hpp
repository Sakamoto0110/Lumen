#pragma once

// Automatic fire, an option the owner may take out. It only holds the trigger, as a player would: nothing in the
// simulation knows it exists. To remove it, delete this file, its switch and the lines that name AutoFire.

#include "ShipSimulation.hpp"

#include <array>

namespace titan {

class AutoFire {
public:
    enum class Mode { Off, Visible, VisibleAndRadar };
    static constexpr double kVisibleKm = Traffic::kCameraKm; // as far as a camera tells a hull apart

    void Set(Station station, Mode mode) { modes_.at(static_cast<std::size_t>(station)) = mode; }
    Mode Of(Station station) const { return modes_.at(static_cast<std::size_t>(station)); }

    void Hold(const ShipSimulation& ship, ShipOrders& orders) const {
        for (std::size_t index = 0; index < modes_.size(); ++index) {
            if (modes_[index] == Mode::Off) continue;
            const auto aim = ship.AimOf(static_cast<Station>(index));
            const auto state = ship.Director().State();
            if (!aim || state == SolutionState::None || state == SolutionState::Expired) continue;
            if (modes_[index] == Mode::Visible && aim->solution.distanceKm > kVisibleKm) continue;
            if (aim->errorDegrees < FireDirector::kAlignedDegrees) orders.fire[index] = true;
        }
    }

private:
    std::array<Mode, kStationCount> modes_{};
};

} // namespace titan
