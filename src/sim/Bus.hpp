#pragma once

// How the operator has the power bus configured: how much more than its nominal share each part of the guns may take.
//
// The reactor is unlimited for now, so the bus is what decides how fast the guns can work. Releasing more energy
// raises every part at once. Any part can leave that and keep a setting of its own, higher or lower.
//
// Nothing here protects the distributors. What the parts then draw heats them, and past their rating they trip.

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

namespace titan {

enum class BusPart : std::size_t {
    Clusters,   // how fast the main guns' capacitor clusters charge
    Ammunition, // the feeders and the loaders
    Recoil,     // how much of the recoil the electric brake can take, the rest being friction
    Cooling     // the coolant pumps
};
inline constexpr std::size_t kBusPartCount = 4;

class BusControl {
public:
    static constexpr double kMaxRelease = 20.0; // times nominal: far past what the distributors hold for long

    void Release(double factor) { release_ = std::clamp(factor, 1.0, kMaxRelease); }
    // Nothing: the part follows the release again.
    void Tune(BusPart part, std::optional<double> factor) {
        if (factor) factor = std::clamp(*factor, 0.0, kMaxRelease);
        tuned_.at(static_cast<std::size_t>(part)) = factor;
    }

    double Release() const { return release_; }
    std::optional<double> Tuned(BusPart part) const { return tuned_.at(static_cast<std::size_t>(part)); }
    double Factor(BusPart part) const { return Tuned(part).value_or(release_); }

private:
    double release_ = 1.0;
    std::array<std::optional<double>, kBusPartCount> tuned_{};
};

} // namespace titan
