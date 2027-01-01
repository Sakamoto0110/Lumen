#pragma once

#include <algorithm>

namespace titan {

// The left stick: it pushes against what the right one does, axis by axis, from 0 to 1. On its own it moves nothing.
//
// It weighs far more than the right one, to make up for the weight of the weapon: a small pull already takes most of
// the movement away, and the harder it is pulled, the harder the weapon is slowed down.
struct Counterweight {
    static constexpr double kExtraForce = 1.5; // at a full pull, over the force that stops the weapon without it

    double traverse = 0.0;
    double elevation = 0.0;

    // The share of the movement that is left.
    static double Left(double pull) {
        const double free = 1.0 - std::clamp(pull, 0.0, 1.0);
        return free * free * free;
    }
    // How many times harder the weapon is slowed down.
    static double Force(double pull) { return 1.0 + kExtraForce * std::clamp(pull, 0.0, 1.0); }
};

} // namespace titan
