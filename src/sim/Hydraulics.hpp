#pragma once

// The hydraulic pressure at each station. Two pumps fill it, and an accumulator in the station's node holds it
// for a while without them. It keeps the brakes of the mounts released, and it moves the big guns.

#include <algorithm>
#include <array>
#include <cstddef>

namespace titan {

template<std::size_t Stations>
class Hydraulics {
public:
    static constexpr double kHoldSeconds = 120.0;    // a full accumulator keeps a brake released this long
    static constexpr double kMovingSeconds = 25.0;   // and moves a big gun at full speed this long
    static constexpr double kFillSeconds = 20.0;     // one pump, from empty
    static constexpr double kReleasePressure = 0.2;  // below it the brakes drop

    Hydraulics() { pressure_.fill(1.0); }

    void SetPump(std::size_t pump, bool works) { pumps_.at(pump) = works; }
    bool PumpWorks(std::size_t pump) const { return pumps_.at(pump); }

    // `powered`: the share of their power the pumps receive. `moving`: how fast each station's gun moves, 0 to 1.
    void Step(double powered, const std::array<double, Stations>& moving, double seconds) {
        const double pumping = std::clamp(powered, 0.0, 1.0) * static_cast<double>(std::ranges::count(pumps_, true)) / kFillSeconds;
        for (std::size_t index = 0; index < Stations; ++index) {
            const double used = 1.0 / kHoldSeconds + std::clamp(moving[index], 0.0, 1.0) / kMovingSeconds;
            pressure_[index] = std::clamp(pressure_[index] + (pumping - used) * seconds, 0.0, 1.0);
        }
    }

    double Pressure(std::size_t station) const { return pressure_.at(station); }
    bool Releases(std::size_t station) const { return pressure_.at(station) >= kReleasePressure; }

private:
    std::array<double, Stations> pressure_{};
    std::array<bool, 2> pumps_{true, true};
};

} // namespace titan
