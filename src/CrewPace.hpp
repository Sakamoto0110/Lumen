#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

namespace titan::crew {

// Developer travel overrides are in quarter steps. The motion controller still
// integrates the original fixed timestep, including collision and water forces.
struct Pace {
    static constexpr int minimum=2, standard=4, maximum=16;
    static constexpr double walk=1.6, run=4.0;
    std::array<int,2> steps{standard,standard};
    bool operator==(const Pace&) const=default;
    double Factor(bool running) const {
        return double(std::clamp(steps[running ? 1 : 0],minimum,maximum))/standard;
    }
    double Speed(bool running) const { return Factor(running)*(running ? run : walk); }
};

} // namespace titan::crew
