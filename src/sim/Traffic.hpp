#pragma once

// Who the contacts are, and how the ship finds out. The identities, the relations and what a ship answers are
// the 2D version's (Identity.hpp), with its illustrative table.
//
// - A transponder read gives a claim: the truth, a lie, or nothing.
// - The target camera sees the hull, and that is the truth. When it contradicts the claim, the contact is in
//   conflict until the operator decides which one stands.
// - A hail is answered, or it is not.
// - Authority patrols read the ships near them, ours included.

#include "Dice.hpp"
#include "RadarSimulation.hpp"

#include "Identity.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace titan {

// The first six entries keep their original IDs and identity draws. Unknown
// ships start as Red Tallow traffic. Their affiliation is private until learned.
inline constexpr std::array kRadarExercise{
    ContactTrack{.positionKm = {6'000, 700, 8'000}, .velocityKmPerSecond = {3, 0, 2},
                 .classification = ContactClass::Escort},
    ContactTrack{.positionKm = {-36'000, -600, 81'000}, .velocityKmPerSecond = {1, 0, -3},
                 .classification = ContactClass::Cargo},
    ContactTrack{.positionKm = {824'000, 9'000, 566'000}, .velocityKmPerSecond = {-8, 0.5, 15},
                 .classification = ContactClass::Escort},
    ContactTrack{.positionKm = {300, 0, -400}, .velocityKmPerSecond = {-0.08, -0.01, -0.06}},
    ContactTrack{.positionKm = {-1'126'000, 20'000, -780'000}, .velocityKmPerSecond = {-20, 1, 12},
                 .classification = ContactClass::Cargo},
    // Both sides open with the same three distances, on separate bearings.
    ContactTrack{.positionKm = {40, 0, 30}, .velocityKmPerSecond = {0.003, 0, -0.004}},
    ContactTrack{.positionKm = {-40, 0, 30}, .velocityKmPerSecond = {-0.003, 0, -0.004}},
    ContactTrack{.positionKm = {96, -7.84, 26.88}, .velocityKmPerSecond = {-0.004, 0, 0.014}},
    ContactTrack{.positionKm = {-96, -7.84, 26.88}, .velocityKmPerSecond = {0.004, 0, 0.014}},
    ContactTrack{.positionKm = {192, 0, -56}, .velocityKmPerSecond = {0.007, 0.002, 0.024}},
    ContactTrack{.positionKm = {-192, 0, -56}, .velocityKmPerSecond = {-0.007, 0.002, 0.024}},
    ContactTrack{.positionKm = {-450, 0, -600}, .velocityKmPerSecond = {0.12, 0.01, -0.09}},
};

// Ships appear and go in place, at any range: a stand-in until they follow routes.
struct TrafficSetup {
    double secondsBetweenShips = 120.0;
    std::size_t most = 8;
    double nearestKm = 2'000.0, farthestKm = 1'800'000.0;
    double secondsInSight = 900.0;
    weapons_lab::TrafficMix mix;
};

struct ShipFile {
    weapons_lab::ShipTruth truth; // no console may show it
    // The rest is what the ship knows.
    bool read = false;
    weapons_lab::Claim claim;
    double readAt = 0.0;
    bool seen = false;
    weapons_lab::Claim sighting;
    double seenAt = 0.0;
    weapons_lab::Decision decision = weapons_lab::Decision::None;
    weapons_lab::HailMessage hail = weapons_lab::HailMessage::None;
    double hailedAt = 0.0;
    double answersAt = 0.0;
    bool answered = false, unanswered = false;
    std::string reply;
    bool readUs = false;
    std::optional<double> leavesAt;

    weapons_lab::KnownIdentity Known() const {
        return weapons_lab::ResolveKnown(read, claim, seen, sighting, decision);
    }
};

struct TrafficEvent {
    enum class Kind { Read, Seen, Conflict, Answered, Unanswered, OurTransponderRead };
    Kind kind;
    std::size_t contact;
};

class Traffic {
public:
    // The target camera frames the same height whatever the range, until its lens is at its limit. Up to there it
    // tells a hull apart.
    static constexpr double kCameraKm = 20'000.0;
    static constexpr double kFrameKm = 40.0;
    static constexpr double kPlainFieldDegrees = 40.0; // of the main cameras, without zoom
    static constexpr double kCameraSeconds = 3.0;
    static constexpr double kHailKm = 300'000.0;
    static constexpr double kAnswerSeconds = 2.0, kSilenceSeconds = 30.0;
    static constexpr double kPatrolReadKm = 110'000.0;

    void Reset(const RadarSimulation& radar, std::optional<TrafficSetup> setup, std::uint64_t seed);

    // A transponder came back, from an interrogation.
    void TransponderRead(std::size_t contact);
    bool Hail(std::size_t contact, weapons_lab::HailMessage message, const RadarSimulation& radar);
    bool Decide(std::size_t contact, weapons_lab::Decision decision);
    void PointCamera(bool on) { cameraOn_ = on; watched_ = 0.0; }

    // `engaged`: contacts with rounds on the way. They stay until those land, and so does the target.
    void Step(RadarSimulation& radar, std::optional<std::size_t> target, std::span<const std::size_t> engaged, double seconds);

    // How many times larger it shows things than a main camera does.
    static double CameraZoom(double rangeKm) {
        const double framing = 0.5 * kFrameKm / std::clamp(rangeKm, 1.0, kCameraKm);
        return std::max(1.0, std::tan(0.5 * kPlainFieldDegrees * std::numbers::pi / 180.0) / framing);
    }

    const ShipFile* File(std::size_t contact) const;
    bool CameraOn() const { return cameraOn_; }
    // Whether the target camera has the target large enough to tell what it is.
    bool CameraSees() const { return cameraSees_; }
    std::vector<TrafficEvent> TakeEvents() { return std::exchange(events_, {}); }
    static const weapons_lab::Catalog& Table() { return weapons_lab::DefaultCatalog(); }

private:
    weapons_lab::ShipTruth Someone(double role, const weapons_lab::TrafficMix& mix);
    void Arrive(RadarSimulation& radar);

    std::optional<TrafficSetup> setup_;
    Dice dice_{1};
    std::map<std::size_t, ShipFile> files_;
    std::vector<TrafficEvent> events_;
    std::optional<std::size_t> lastTarget_;
    double time_ = 0.0;
    double nextArrival_ = 0.0;
    double watched_ = 0.0;
    bool cameraOn_ = false;
    bool cameraSees_ = false;
};

} // namespace titan
