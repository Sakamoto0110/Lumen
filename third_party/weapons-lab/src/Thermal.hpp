#pragma once

// A lumped thermal reservoir: one temperature, one heat capacity, passive cooling toward ambient.
// Heating and cooling stay separate terms:  C dT/dt = heat - C k (T - ambient).
// The step uses the exact solution for heat held constant over the step,
//   T(t + dt) = Teq + (T - Teq) e^(-k dt),   Teq = ambient + heat / (C k),
// so the result does not depend on the timestep (a large step cannot overshoot or oscillate).

#include <algorithm>
#include <array>
#include <cmath>

namespace weapons_lab {

// A construction's thermal coefficient relative to its reference material.
// Density belongs to the mass model and is an independent input.
struct ThermalMaterial {
    double capacityScale = 1.0;

    double Capacity(double referenceCapacity, double geometryRatio) const {
        return std::max(1.0, referenceCapacity * std::max(0.0, capacityScale) * std::max(0.0, geometryRatio));
    }
};

inline double LumpedThermalStep(double temperature, double ambient, double heatWatts, double heatCapacity, double cooling, double dt) {
    if (dt <= 0.0) return temperature;
    const double c = std::max(1e-6, heatCapacity);
    const double k = std::max(0.0, cooling);
    if (k <= 1e-12) return temperature + heatWatts / c * dt;
    const double equilibrium = ambient + heatWatts / (c * k);
    return equilibrium + (temperature - equilibrium) * std::exp(-k * dt);
}

// The Turntable's reservoir (the rotating platform). Prototype defaults: 8000 J/K, passive cooling
// 0.004/s, so 100 W settles about 3 K above ambient after a few minutes.
struct TurntableThermalConfig {
    double heatCapacity = 8000.0; // J/K
    double cooling = 0.004;       // 1/s toward ambient, passive
    double hot = 60.0, critical = 90.0; // °C, display bands
};

// The shared absorber's anchor inside the Turntable: a large heat capacity (the slowest to heat), weak
// passive cooling and the highest bands (it can get the hottest). It takes heat down the stem from
// the absorber and from the Turntable.
struct AnchorThermalConfig {
    double heatCapacity = 40000.0; // J/K
    double cooling = 0.0005;       // 1/s toward ambient, passive
    double conductance = 10.0;     // W/K from the Turntable, per K of difference
    double hot = 150.0, critical = 300.0; // °C, display bands
};

// Three coupled reservoirs: 0 the shared absorber, 1 the Turntable, 2 the anchor. Each has a heat
// capacity C (J/K), a passive loss L (W/K toward ambient) and a steady heat input P (W); `link[i][j]`
// is the conductance between i and j (W/K, symmetric). The heat equation
//   C dx/dt = P - L x - sum_j link (x_i - x_j),   x = T - ambient,
// is solved exactly for inputs held over the step: with y = sqrt(C) x it is dy/dt = b - A y with A
// symmetric, so A = Q diag(lambda) Q^T and y(t) = y + Q diag((1 - e^(-lambda dt)) / lambda) Q^T (b - A y).
// The result does not depend on the timestep, and a large step cannot overshoot.
struct ThermalNetwork3 {
    std::array<double, 3> capacity{1.0, 1.0, 1.0}, loss{}, input{};
    std::array<std::array<double, 3>, 3> link{};
};

inline void ThermalNetworkStep(std::array<double, 3>& temperature, const ThermalNetwork3& n, double ambient, double dt) {
    if (dt <= 0.0) return;
    std::array<double, 3> root{}, y{}, b{};
    double a[3][3]{};
    for (int i = 0; i < 3; ++i) {
        root[i] = std::sqrt(std::max(1e-6, n.capacity[i]));
        y[i] = root[i] * (temperature[i] - ambient);
        b[i] = n.input[i] / root[i];
    }
    for (int i = 0; i < 3; ++i) {
        double diagonal = std::max(0.0, n.loss[i]);
        for (int j = 0; j < 3; ++j) {
            if (j == i) continue;
            const double g = std::max(0.0, 0.5 * (n.link[i][j] + n.link[j][i]));
            diagonal += g;
            a[i][j] = -g / (root[i] * root[j]);
        }
        a[i][i] = diagonal / (root[i] * root[i]);
    }
    // Jacobi eigen-decomposition of the symmetric 3x3 A: v holds the eigenvectors as columns.
    double v[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (int sweep = 0; sweep < 50; ++sweep) {
        const double off = std::abs(a[0][1]) + std::abs(a[0][2]) + std::abs(a[1][2]);
        if (off < 1e-15) break;
        for (int p = 0; p < 2; ++p)
            for (int q = p + 1; q < 3; ++q) {
                if (std::abs(a[p][q]) < 1e-300) continue;
                const double theta = (a[q][q] - a[p][p]) / (2.0 * a[p][q]);
                const double t = (theta >= 0.0 ? 1.0 : -1.0) / (std::abs(theta) + std::sqrt(theta * theta + 1.0));
                const double c = 1.0 / std::sqrt(t * t + 1.0), s = t * c;
                for (int k = 0; k < 3; ++k) { // A <- A J (columns p, q)
                    const double akp = a[k][p], akq = a[k][q];
                    a[k][p] = c * akp - s * akq;
                    a[k][q] = s * akp + c * akq;
                }
                for (int k = 0; k < 3; ++k) { // A <- J^T A (rows p, q)
                    const double apk = a[p][k], aqk = a[q][k];
                    a[p][k] = c * apk - s * aqk;
                    a[q][k] = s * apk + c * aqk;
                }
                for (int k = 0; k < 3; ++k) {
                    const double vkp = v[k][p], vkq = v[k][q];
                    v[k][p] = c * vkp - s * vkq;
                    v[k][q] = s * vkp + c * vkq;
                }
            }
    }
    // r = b - A y with the original A (rebuilt from the eigenpairs: A = V diag V^T).
    std::array<double, 3> lambda{a[0][0], a[1][1], a[2][2]}, r{};
    for (int i = 0; i < 3; ++i) {
        double ay = 0.0;
        for (int j = 0; j < 3; ++j) {
            double aij = 0.0;
            for (int k = 0; k < 3; ++k) aij += v[i][k] * lambda[k] * v[j][k];
            ay += aij * y[j];
        }
        r[i] = b[i] - ay;
    }
    std::array<double, 3> z{}; // Q^T r, scaled per mode
    for (int k = 0; k < 3; ++k) {
        double proj = 0.0;
        for (int i = 0; i < 3; ++i) proj += v[i][k] * r[i];
        const double l = std::max(0.0, lambda[k]);
        const double factor = l * dt < 1e-12 ? dt : -std::expm1(-l * dt) / l;
        z[k] = proj * factor;
    }
    for (int i = 0; i < 3; ++i) {
        double dy = 0.0;
        for (int k = 0; k < 3; ++k) dy += v[i][k] * z[k];
        temperature[i] = ambient + (y[i] + dy) / root[i];
    }
}

// The shared absorber, the Turntable and the anchor for one step: the absorber passes heat on through
// `conductance` (W/K), `turntableShare` of it into the Turntable and the rest down the stem into the
// anchor; the Turntable passes heat to the anchor through the anchor's conductance. `turntableHeat`
// (W) is what enters the Turntable directly (the radar). Shot heat enters the absorber as it fires.
struct AnchorHeatFlow {
    double fromAbsorber = 0.0; // W, positive into the anchor
    double fromTurntable = 0.0;
};

inline AnchorHeatFlow AbsorberThermalStep(double& absorber, double& turntable, double& anchor, double absorberCapacity,
                                         double absorberCooling, double conductance, double turntableShare, const TurntableThermalConfig& table,
                                         const AnchorThermalConfig& anchorConfig, double turntableHeat, double ambient, double dt) {
    ThermalNetwork3 n;
    n.capacity = {std::max(1.0, absorberCapacity), std::max(1.0, table.heatCapacity), std::max(1.0, anchorConfig.heatCapacity)};
    n.loss = {std::max(0.0, absorberCooling) * n.capacity[0], std::max(0.0, table.cooling) * n.capacity[1],
              std::max(0.0, anchorConfig.cooling) * n.capacity[2]};
    n.input = {0.0, std::max(0.0, turntableHeat), 0.0};
    const double g = std::max(0.0, conductance), share = std::clamp(turntableShare, 0.0, 1.0);
    n.link[0][1] = n.link[1][0] = g * share;
    n.link[0][2] = n.link[2][0] = g * (1.0 - share);
    n.link[1][2] = n.link[2][1] = std::max(0.0, anchorConfig.conductance);
    std::array<double, 3> t{absorber, turntable, anchor};
    ThermalNetworkStep(t, n, ambient, dt);
    absorber = t[0];
    turntable = t[1];
    anchor = t[2];
    return {n.link[0][2] * (absorber - anchor), n.link[1][2] * (turntable - anchor)};
}

} // namespace weapons_lab
