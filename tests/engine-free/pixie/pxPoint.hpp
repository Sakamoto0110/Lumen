#pragma once

// Stands in for the engine's 2D point, the one engine type the 2D version's headers name. Only the tests that
// run the simulation without the engine see it.
struct pxPoint {
    double x = 0.0;
    double y = 0.0;
};
