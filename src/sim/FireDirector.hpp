#pragma once

// From a contact on the radar to the result of a shot, by the rules of the design document (4.1 and 4.2).
//
// - TRACK lights the target up: its course in a few seconds, and it notices after 15 s in all.
// - STARE only listens: far slower, only within its range, and never noticed.
// - What was read stays. With neither on it, the solution ages: sure for 10 s, unsure for 10 more, then expired.
//   The age counts time, not truth: if the target changed course, the console does not know.
// - LOCK TARGET holds the weapon on the target. LOCK SOLUTION holds it where it has to point to hit.
// - A salvo has one draw that decides when the target notices it. The more rounds and the closer they are, the
//   sooner. A target that notices in time may get away.

#include "Dice.hpp"
#include "GunBattery.hpp"
#include "Intercept.hpp"
#include "RadarSimulation.hpp"
#include "WeaponGeometry.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace titan {

enum class LockMode { Off, Target, Solution };
enum class SolutionState { None, Valid, Sure, Unsure, Expired };
const char* SolutionStateName(SolutionState state);

struct ContactReading {
    Vector3 positionKm{};        // hull axes, when it was read
    Vector3 velocityKmPerSecond{};
    double readAt = 0.0;         // when the target was there: light takes its time to come back
    double refreshedAt = 0.0;    // when the ship last had a sensor on it
    bool Known() const { return refreshedAt > 0.0; }
};

// A solution for one weapon.
struct AimSolution {
    Vector3 direction{};    // where the barrel has to point
    Vector3 toTarget{};     // where the target is now, as far as the ship knows
    double distanceKm = 0.0; // to the point where they meet
    double flightSeconds = 0.0;
};

struct RoundInFlight {
    std::size_t station;
    std::optional<std::size_t> contact; // none: it was fired at nothing, or wide of the solution
    double firedAt;
    double flightSeconds;
    Vector3 direction;
    double distanceKm;
    double chance;       // of hitting a target that does not move away
    std::uint64_t salvo;
    bool wide = false;
    bool outdated = false; // the target had already changed course
    bool evaded = false;
};

struct Impact {
    enum class Result { Hit, Wide, Outdated, Evaded, Scattered };
    std::size_t station;
    std::size_t contact;
    Result result;
};
const char* ImpactName(Impact::Result result);

class FireDirector {
public:
    static constexpr double kProjectileKmPerSecond = 100.0;
    static constexpr double kLinearRangeKm = 240.0;  // beyond it, game time runs by the logarithm of the distance
    static constexpr double kTrackSeconds = 2.5;
    static constexpr double kNoticeTrackSeconds = 15.0;
    static constexpr double kSureSeconds = 10.0, kExpiredSeconds = 20.0;
    static constexpr double kStareRangeKm = 500'000.0;
    static constexpr double kStareBestKm = 200'000.0; // from here out it takes the least
    static constexpr double kStareSeconds = 25.0;
    static constexpr double kSalvoGapSeconds = 7.0;
    static constexpr double kNoticing = 0.1;         // k of the design document
    static constexpr double kEscapeSeconds = 7.0;    // noticing later than this is too late
    static constexpr double kAccuracy = 0.95;        // a sound barrel, well pointed
    static constexpr double kAlignedDegrees = 0.3;

    void Reset(std::uint64_t seed);

    void Aim(std::optional<std::size_t> contact);
    bool Track(bool on);
    bool Stare(bool on);
    // The target was pinged by an interrogation.
    void Pinged(std::size_t contact) { Alert(contact); }

    void StepSensors(const RadarSimulation& radar, bool radarPowered, double seconds);
    // Rounds leave with the solution of that moment.
    void Launch(std::size_t station, const Shot& shot, const Vector3& barrel, const Vector3& pivotKm, double speed,
                const RadarSimulation& radar);
    void StepRounds(RadarSimulation& radar, double seconds);

    std::optional<std::size_t> Target() const { return target_; }
    bool Tracking() const { return tracking_; }
    bool Staring() const { return staring_; }
    double StareProgress() const { return staring_ ? stared_ : 0.0; }
    const ContactReading* Reading() const;
    SolutionState State() const;
    double Age() const; // of the solution: since the last sensor left it
    std::optional<AimSolution> Solve(const Vector3& pivotKm, double speed) const;
    bool Alerted(std::size_t contact) const;
    double TrackedSeconds(std::size_t contact) const;
    const std::vector<RoundInFlight>& Rounds() const { return rounds_; }
    double Remaining(const RoundInFlight& round) const { return round.firedAt + round.flightSeconds - time_; }
    const std::vector<Impact>& Impacts() const { return impacts_; } // of the last step
    const std::optional<Impact>& LastImpact() const { return last_; }
    std::vector<std::size_t> TakeAlerts() { return std::exchange(alerts_, {}); }

    static double FlightSeconds(double distanceKm, double speed);
    // Seconds before impact at which a salvo of `rounds` is noticed, for a draw between 0 and 1.
    static double NoticedBefore(double flightSeconds, int rounds, double draw);

private:
    struct Knowledge {
        ContactReading reading;
        double tracked = 0.0;
        bool alerted = false;
    };
    struct Salvo {
        std::uint64_t id = 0;
        std::size_t contact = 0;
        int rounds = 0;
        double lastShot = 0.0;
        double draw = 0.0;
        bool noticed = false;
    };

    void Alert(std::size_t contact);
    void Read(std::size_t contact, const RadarSimulation& radar);
    void Notice(Salvo& salvo, RadarSimulation& radar);

    Dice dice_;
    double time_ = 0.0;
    std::optional<std::size_t> target_;
    bool tracking_ = false;
    bool staring_ = false;
    double onTarget_ = 0.0; // s of TRACK on this target since it was switched on
    double stared_ = 0.0;   // 0 to 1
    std::map<std::size_t, Knowledge> known_;
    std::vector<RoundInFlight> rounds_;
    std::vector<Salvo> salvos_;
    std::vector<Impact> impacts_;
    std::vector<std::size_t> alerts_;
    std::optional<Impact> last_;
    std::uint64_t nextSalvo_ = 1;
};

} // namespace titan
