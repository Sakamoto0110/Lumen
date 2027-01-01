// Who the contacts are and how the ship finds out. No engine here either.

#include "TitanAssetData.hpp"
#include "sim/ShipSimulation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using titan::ContactClass;
using titan::ContactTrack;
using titan::RadarSimulation;
using titan::ShipEvent;
using titan::Traffic;
using titan::TrafficSetup;
using weapons_lab::Decision;
using weapons_lab::HailMessage;
using weapons_lab::Known;
using weapons_lab::Standing;

constexpr double kStep = 1.0 / 60.0;

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

ContactTrack At(double rangeKm, ContactClass type) {
    return {.positionKm = {0.6 * rangeKm, 0.0, 0.8 * rangeKm}, .velocityKmPerSecond = {1, 0, 1}, .classification = type};
}

class Ship {
public:
    explicit Ship(const ContactTrack& contact) {
        const titan::AxisSetup axis{titan_asset::kTraverseMassKg, titan_asset::kTraverseInertia, titan_asset::kTraversePowerWatts,
                                    titan_asset::kTraverseTorque, 188.0, titan_asset::kTurretReduction, 0.8, -180, 180};
        const titan::MountSetup main{axis, axis, {}, {}};
        titan::ShipSetup setup{{main, main, main, main}, 0.007};
        titan::AddTwoDistributors(setup);
        const std::vector contacts{contact};
        simulation.Reset(setup, contacts);
        Run(14.0);
        Do(titan::SelectNextContact{});
        Run(kStep);
        Check(simulation.Director().Target() == 1, "The radar found nothing to pick");
    }
    void Run(double seconds) {
        for (int step = 0; step < std::lround(seconds / kStep); ++step) {
            simulation.Step({}, kStep);
            log.insert(log.end(), simulation.Events().begin(), simulation.Events().end());
        }
    }
    template<class Command> void Do(const Command& command) { simulation.Submit(command); }
    const titan::ShipFile& File() const { return *simulation.Contacts().File(1); }
    int Count(ShipEvent::Kind kind) const { return static_cast<int>(std::ranges::count(log, kind, &ShipEvent::kind)); }

    titan::ShipSimulation simulation;
    std::vector<ShipEvent> log;
};

void CheckALieIsExposed() {
    // A ship that claims to be someone else's freight. Its transponder is believed until a camera sees the hull.
    Ship ship(At(15'000, ContactClass::Unknown));
    Check(ship.File().Known().how == Known::Radar, "The ship knew the contact before reading it");
    ship.Do(titan::InterrogateContact{});
    ship.Run(6.0);
    const auto claimed = ship.File().Known();
    Check(ship.Count(ShipEvent::Kind::TransponderRead) == 1 && claimed.how == Known::Claimed &&
          claimed.identity.name == ship.File().truth.falseName && claimed.standing.standing != Standing::Hostile,
          "The false transponder was not believed");
    Check(ship.simulation.Director().Alerted(1), "The target did not notice that it was read");

    ship.Do(titan::DecideIdentity{Decision::Confirmed});
    ship.Run(kStep);
    Check(ship.Count(ShipEvent::Kind::SensorOrderRefused) == 1, "There was nothing to decide yet");

    ship.Do(titan::PointTargetCamera{true});
    ship.Run(2.0);
    Check(!ship.File().seen, "The camera needed no time");
    ship.Run(2.0);
    const auto conflict = ship.File().Known();
    Check(ship.Count(ShipEvent::Kind::ContactSeen) == 1 && ship.Count(ShipEvent::Kind::IdentityConflict) == 1 &&
          conflict.how == Known::Conflict && conflict.standing.standing == Standing::Unknown, "The camera did not expose the lie");

    ship.Do(titan::DecideIdentity{Decision::Confirmed});
    ship.Run(kStep);
    const auto known = ship.File().Known();
    Check(known.how == Known::Seen && known.identity.name == ship.File().truth.name && known.standing.standing == Standing::Hostile,
          "The sighting did not stand");
}

void CheckTheOperatorMayBelieveIt() {
    Ship ship(At(15'000, ContactClass::Unknown));
    ship.Do(titan::PointTargetCamera{true});
    ship.Do(titan::InterrogateContact{});
    ship.Run(6.0);
    Check(ship.Count(ShipEvent::Kind::IdentityConflict) == 1, "Seen first and read later is not a conflict");
    ship.Do(titan::DecideIdentity{Decision::ClaimAccepted});
    ship.Run(kStep);
    Check(ship.File().Known().how == Known::Claimed && ship.File().Known().standing.standing != Standing::Hostile,
          "The claim could not be accepted");
}

void CheckTooFarToSee() {
    Ship ship(At(100'000, ContactClass::Cargo));
    ship.Do(titan::PointTargetCamera{true});
    ship.Run(20.0);
    Check(!ship.File().seen && !ship.simulation.Contacts().CameraSees() && ship.simulation.InSight().empty(),
          "The camera told a hull apart at 100,000 km");
    Check(std::abs(Traffic::CameraZoom(10'107.4) - 183.9) < 0.1 && Traffic::CameraZoom(20'000) == Traffic::CameraZoom(500'000) &&
          Traffic::CameraZoom(10) == 1.0, "The zoom shown is not the zoom applied");
    ship.Do(titan::InterrogateContact{});
    ship.Run(7.0);
    Check(ship.File().Known().how == Known::Claimed && ship.File().claim.name == ship.File().truth.name, "An honest ship was not read");
}

void CheckHails() {
    Ship honest(At(100'000, ContactClass::Cargo));
    honest.Do(titan::HailTarget{HailMessage::AskIntent});
    honest.Run(2.0);
    Check(!honest.File().answered, "The answer came back faster than light");
    honest.Run(1.0);
    Check(honest.File().answered && !honest.File().reply.empty() && honest.Count(ShipEvent::Kind::HailAnswered) == 1,
          "A freighter did not answer");
    honest.Do(titan::HailTarget{HailMessage::WarnZone});
    honest.Run(3.0);
    Check(honest.Count(ShipEvent::Kind::HailAnswered) == 2, "A second hail got no answer");

    Ship silent(At(100'000, ContactClass::Unknown));
    silent.Do(titan::HailTarget{HailMessage::AskIntent});
    silent.Run(29.0);
    Check(!silent.File().unanswered, "It gave up too soon");
    silent.Run(2.0);
    Check(silent.File().unanswered && silent.Count(ShipEvent::Kind::HailUnanswered) == 1, "Silence was not reported");

    Ship far(At(1'000'000, ContactClass::Cargo));
    far.Do(titan::HailTarget{HailMessage::AskIntent});
    far.Run(kStep);
    Check(far.Count(ShipEvent::Kind::SensorOrderRefused) == 1, "A hail reached a million km");
}

void CheckPatrolsReadUs() {
    Check(Ship(At(100'000, ContactClass::Escort)).Count(ShipEvent::Kind::OurTransponderRead) == 1, "A patrol passed without reading us");
    Check(Ship(At(200'000, ContactClass::Escort)).Count(ShipEvent::Kind::OurTransponderRead) == 0, "A patrol read us from too far");
    Check(Ship(At(100'000, ContactClass::Cargo)).Count(ShipEvent::Kind::OurTransponderRead) == 0, "A freighter read us");
}

void CheckExerciseTraffic() {
    RadarSimulation radar;
    radar.Reset(titan::kRadarExercise);
    Traffic traffic;
    traffic.Reset(radar, std::nullopt, 2); // Same initial identities as ShipSimulation::Reset.
    Check(radar.Contacts().size() == 12, "Unexpected opening traffic count");
    Check(traffic.File(6)->truth.transponder == weapons_lab::Transponder::False,
          "The sixth ship lost its false identity");
    std::set<std::string> names;
    std::set<std::array<double, 3>> positions;
    std::array<std::vector<double>, 2> ranges;
    for (const auto id : radar.Contacts()) {
        const auto& truth = traffic.File(id)->truth;
        const auto& track = *radar.Truth(id);
        Check(names.insert(truth.name).second && positions.insert(track.positionKm).second,
              "Duplicate ship or starting position in exercise traffic");
        if (weapons_lab::ResolveStanding(weapons_lab::SightOf(truth)).standing != Standing::Hostile) continue;
        Check(track.positionKm[0] != 0, "An enemy appeared on the centerline");
        const std::size_t side = track.positionKm[0] < 0 ? 0 : 1;
        ranges[side].push_back(track.RangeKm());
        Check(traffic.File(id)->Known().how == Known::Radar, "Starting traffic revealed a hidden identity");
    }
    for (auto& side : ranges) {
        std::ranges::sort(side);
        Check(side.size() == 4 && std::abs(side[0] - 50.0) < 1e-6 && std::abs(side[1] - 100.0) < 1e-6 &&
              std::abs(side[2] - 200.0) < 1e-6 && side[3] >= 400.0 && side[3] <= 800.0,
              "Each side needs enemies at 50, 100, 200 and 400-800 km");
    }
}

// Four hours of traffic, with `engaged` held by a round that never lands.
std::map<std::size_t, std::string> Traffics(std::uint64_t seed, std::vector<std::size_t> engaged, std::size_t& most) {
    RadarSimulation radar;
    radar.Reset({});
    Traffic traffic;
    traffic.Reset(radar, TrafficSetup{}, seed);
    std::map<std::size_t, std::string> met;
    most = 0;
    for (int step = 0; step < 4 * 36'000; ++step) {
        traffic.Step(radar, std::nullopt, engaged, 0.1);
        const auto present = radar.Contacts();
        most = std::max(most, present.size());
        for (const auto id : present) {
            const auto* file = traffic.File(id);
            Check(file != nullptr, "A contact has no file");
            const auto [entry, first] = met.try_emplace(id, file->truth.name);
            Check(first || entry->second == file->truth.name, "A number was used for two ships");
        }
        if (step == 4 * 36'000 - 1) for (const auto id : engaged) Check(radar.Truth(id) != nullptr, "A ship left with a round on its way to it");
    }
    return met;
}

void CheckShipsComeAndGo() {
    std::size_t most = 0, again = 0;
    const auto met = Traffics(5, {1}, most);
    Check(met.size() > 60 && most <= TrafficSetup{}.most && most > 3, "The traffic does not come and go");
    Check(std::ranges::none_of(met, [](const auto& ship) { return ship.second.find("LUMEN") != std::string::npos; }), "We met ourselves");
    Check(Traffics(5, {1}, again) == met && Traffics(6, {1}, again) != met, "The same seed did not give the same traffic");

    // The mix, over many first contacts of the same kind.
    std::set<std::string> prefixes;
    for (const auto& [id, name] : met) prefixes.insert(name.substr(0, 2));
    Check(prefixes.size() >= 4, "The traffic is all of one kind");
}

} // namespace

void CheckTraffic() {
    CheckExerciseTraffic();
    CheckALieIsExposed();
    CheckTheOperatorMayBelieveIt();
    CheckTooFarToSee();
    CheckHails();
    CheckPatrolsReadUs();
    CheckShipsComeAndGo();
}
