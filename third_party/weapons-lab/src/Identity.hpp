#pragma once

// Who a ship is, what it claims, and how our captain stands with it. Plain game code, no engine types
// (docs/proposals/cdc-sensors.md, step 2).
//
// A ship's truth is set when it is born: a name, a faction, a corporation or an independent group
// (legal or illegal), whether it is an authority and at what level, its transponder (on, off, or
// false) and whether it answers a hail. The console never reads the truth directly: a transponder
// read gives a claim (the truth, a false identity, or nothing), and the standing shown is resolved
// from the claim, layer by layer: the corporation or group, then the captain's personal relation
// (it overrides the faction, never the corporation), then the faction.
//
// The relations table (factions, organisations, the captain's relations) is authored on the
// TurretController and the traffic mix on the TargetSpawner; DefaultCatalog is the neutral corridor's
// (illustrative). Ship names stay in code.

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace weapons_lab {

enum class Standing { Unknown, Hostile, Neutral, Friendly };
inline const char* StandingName(Standing s) {
    switch (s) {
    case Standing::Hostile: return "HOSTILE";
    case Standing::Neutral: return "NEUTRAL";
    case Standing::Friendly: return "FRIENDLY";
    default: return "UNKNOWN";
    }
}

enum class OrgKind { Corporation, LegalGroup, IllegalGroup };
enum class Transponder { Off, On, False };

// The relations table (authored on the TurretController, the console's own): factions, corporations
// and groups with their standing to us, and the captain's personal relations (only the captain's).
struct Faction {
    std::string name;
    Standing standing = Standing::Neutral;
    bool patrols = false;      // the zone's authority patrols fly under it
};
struct Organisation {
    std::string name;
    OrgKind kind = OrgKind::Corporation;
    Standing standing = Standing::Neutral;
};
struct PersonalRelation {
    std::string ship;          // a ship's name, as its transponder or hull gives it
    Standing standing = Standing::Neutral;
};
struct Catalog {
    std::vector<Faction> factions;
    std::vector<Organisation> organisations;
    std::vector<PersonalRelation> captain;
    const Faction* FactionAt(int i) const { return i >= 0 && i < static_cast<int>(factions.size()) ? &factions[static_cast<std::size_t>(i)] : nullptr; }
    const Organisation* OrgAt(int i) const { return i >= 0 && i < static_cast<int>(organisations.size()) ? &organisations[static_cast<std::size_t>(i)] : nullptr; }
    std::string FactionName(int i) const { const auto* f = FactionAt(i); return f ? f->name : "-"; }
    std::string OrgName(int i) const { const auto* o = OrgAt(i); return o ? o->name : "-"; }
    int Patrols() const { for (std::size_t i = 0; i < factions.size(); ++i) if (factions[i].patrols) return static_cast<int>(i); return -1; }
    std::vector<int> OrgsOf(OrgKind kind) const {
        std::vector<int> out;
        for (std::size_t i = 0; i < organisations.size(); ++i) if (organisations[i].kind == kind) out.push_back(static_cast<int>(i));
        return out;
    }
};
// The neutral corridor's table (illustrative): what a new TurretController starts with.
inline const Catalog& DefaultCatalog() {
    static const Catalog c{
        {{"DOMINION", Standing::Hostile, false}, {"LIGA", Standing::Neutral, true}, {"KESS CONCORD", Standing::Friendly, false}},
        {{"ORRIN FREIGHT", OrgKind::Corporation, Standing::Neutral},
         {"VARRO MINING", OrgKind::Corporation, Standing::Friendly}, // a contract with us
         {"HALDEN LINES", OrgKind::Corporation, Standing::Neutral},
         {"FREE TRADERS", OrgKind::LegalGroup, Standing::Neutral},
         {"RED TALLOW", OrgKind::IllegalGroup, Standing::Hostile}},
        {{"TV MERIDIAN", Standing::Hostile},   // an old debt
         {"HV CALDERA", Standing::Friendly},   // its skipper is the captain's friend
         {"FV KESTREL", Standing::Friendly}}};
    return c;
}
// Indices in the default table.
inline constexpr int kOrgCorporations = 3;  // the first three organisations
inline constexpr int kOrgFreeTraders = 3;
inline constexpr int kOrgRedTallow = 4;
inline constexpr int kFactionPatrol = 1;    // the corridor's authority flies under LIGA

inline constexpr std::array<const char*, 16> kShipNames{{
    "CALDERA", "LUMEN", "ORSOLA", "KESTREL", "MERIDIAN", "HALCYON", "BRISA", "TOLLAN",
    "SERAPH", "MARROW", "VESTA", "ARGENT", "CORVINA", "PELLA", "NADIR", "OSPREY"}};

inline const char* OrgKindName(OrgKind kind) { return kind == OrgKind::Corporation ? "CORP" : "GROUP"; }

// What a ship is.
struct ShipTruth {
    std::string name;          // empty: a ship with no identity at all (the test range's drones)
    int faction = -1, org = -1;
    int authority = 0;         // 0: not an authority; 1..3 its level
    Transponder transponder = Transponder::Off;
    std::string falseName;     // with a false transponder: what it claims instead
    int falseFaction = -1, falseOrg = -1;
    bool answers = false;      // replies to a hail
};

// What a transponder read gives: a claim, never an identification.
struct Claim {
    bool present = false;      // false: NO TRANSPONDER
    std::string name;
    int faction = -1, org = -1, authority = 0;
};
inline Claim ReadTransponder(const ShipTruth& t) {
    Claim c;
    if (t.transponder == Transponder::Off || t.name.empty()) return c;
    c.present = true;
    const bool lie = t.transponder == Transponder::False;
    c.name = lie ? t.falseName : t.name;
    c.faction = lie ? t.falseFaction : t.faction;
    c.org = lie ? t.falseOrg : t.org;
    c.authority = lie ? 0 : t.authority;
    return c;
}

inline Standing PersonalStanding(const std::string& ship, const Catalog& table = DefaultCatalog()) {
    for (const auto& r : table.captain) if (ship == r.ship) return r.standing;
    return Standing::Unknown;
}

// The standing shown for a claim and the layer that decided it: the corporation or group, then the
// captain's personal relation, then the faction.
struct StandingResult {
    Standing standing = Standing::Unknown;
    const char* layer = "";    // "CORP", "GROUP", "PERSONAL", "FACTION" or ""
};
inline StandingResult ResolveStanding(const Claim& c, const Catalog& table = DefaultCatalog()) {
    if (!c.present) return {};
    if (const auto* o = table.OrgAt(c.org)) return {o->standing, OrgKindName(o->kind)};
    if (const Standing p = PersonalStanding(c.name, table); p != Standing::Unknown) return {p, "PERSONAL"};
    if (const auto* f = table.FactionAt(c.faction)) return {f->standing, "FACTION"};
    return {};
}

// A zone's traffic: the shares of each role (they need not add up to 1) and how many illegal ships
// fly a false transponder rather than none. Authored on the TargetSpawner.
struct TrafficMix {
    double corporate = 0.75, independent = 0.15, patrol = 0.05, illegal = 0.05;
    double falseTransponders = 0.4;
};

// A ship of the zone, from four numbers in [0, 1): its role by the mix (corporate freight,
// independent legal traders, authority patrols, illegal groups), then its name, faction and details.
// Organisations are picked by kind from the table; patrols fly under its patrolling faction. An
// illegal ship flies with its transponder off, or false (claiming a corporation).
inline ShipTruth CorridorShip(double role, double name, double faction, double detail, const Catalog& table = DefaultCatalog(),
                              const TrafficMix& mix = {}) {
    const auto pick = [](double u, std::size_t n) { return static_cast<std::size_t>(std::min(0.999999, std::max(0.0, u)) * static_cast<double>(n)); };
    const auto pickOf = [&](const std::vector<int>& set, double u) { return set.empty() ? -1 : set[pick(u, set.size())]; };
    const std::string base = kShipNames[pick(name, kShipNames.size())];
    const double total = std::max(1e-9, std::max(0.0, mix.corporate) + std::max(0.0, mix.independent) + std::max(0.0, mix.patrol) + std::max(0.0, mix.illegal));
    const double r = std::clamp(role, 0.0, 1.0) * total;
    const double c1 = std::max(0.0, mix.corporate), c2 = c1 + std::max(0.0, mix.independent), c3 = c2 + std::max(0.0, mix.patrol);
    ShipTruth t;
    t.faction = table.factions.empty() ? -1 : static_cast<int>(pick(faction, table.factions.size()));
    t.transponder = Transponder::On;
    t.answers = true;
    if (r < c1) {
        t.org = pickOf(table.OrgsOf(OrgKind::Corporation), detail);
        t.name = (detail < 0.5 ? "HV " : "MV ") + base;
    } else if (r < c2) {
        t.org = pickOf(table.OrgsOf(OrgKind::LegalGroup), detail);
        t.name = (detail < 0.5 ? "TV " : "FV ") + base;
    } else if (r < c3) {
        if (const int patrols = table.Patrols(); patrols >= 0) t.faction = patrols;
        t.authority = 1 + static_cast<int>(pick(detail, 3));
        t.name = "PB " + base;
    } else {
        t.org = pickOf(table.OrgsOf(OrgKind::IllegalGroup), detail);
        t.name = "RT " + base;
        t.answers = false;
        const double lies = std::clamp(mix.falseTransponders, 0.0, 1.0);
        if (detail < 1.0 - lies) {
            t.transponder = Transponder::Off;
        } else {
            t.transponder = Transponder::False;
            t.falseName = "MV " + base;
            t.falseFaction = t.faction;
            t.falseOrg = pickOf(table.OrgsOf(OrgKind::Corporation), (detail - (1.0 - lies)) / std::max(1e-9, lies));
        }
    }
    return t;
}

// The two hail messages, and what an answering ship says to each.
enum class HailMessage { None, AskIntent, WarnZone };
inline const char* HailMessageName(HailMessage m) { return m == HailMessage::WarnZone ? "WARN RESTRICTED ZONE" : "ASK INTENT"; }
inline std::string HailReply(const ShipTruth& t, HailMessage m, const Catalog& table = DefaultCatalog()) {
    if (m == HailMessage::WarnZone) return t.authority > 0 ? "\"PATROL. NOTED, CARRY ON\"" : "\"ACKNOWLEDGED, KEEPING CLEAR\"";
    if (t.authority > 0) return "\"CORRIDOR PATROL, ROUTINE\"";
    if (const auto* o = table.OrgAt(t.org); o && o->kind == OrgKind::LegalGroup) return "\"TRADING RUN, BOUND FOR TOLLAN\"";
    return "\"TRANSIT, BOUND FOR KESS\"";
}

// ---- Sight (step 3): what a camera sees, and what the console makes of it ----
//
// A camera sees the hull, its livery and markings: the truth (an unmarked hull shows nothing). When
// what it sees contradicts the transponder's claim (another name or organisation), the track is in
// CONFLICT until the operator decides: CONFIRM (the sighting stands) or ACCEPT CLAIM. Both stay in the
// record. Identity by sight outranks a claim; an undecided conflict shows no standing.
inline Claim SightOf(const ShipTruth& t) {
    Claim c;
    if (t.name.empty()) return c;
    c.present = true;
    c.name = t.name;
    c.faction = t.faction;
    c.org = t.org;
    c.authority = t.authority;
    return c;
}
inline bool Conflicts(const Claim& claim, const Claim& seen) {
    return claim.present && seen.present && (claim.name != seen.name || claim.org != seen.org);
}
enum class Known { Radar, Claimed, Seen, Conflict };  // how the identity shown is known
enum class Decision { None, Confirmed, ClaimAccepted }; // the operator's, on a conflict
struct KnownIdentity {
    Known how = Known::Radar;
    Claim identity;            // the identity the standing comes from (the claim in a conflict)
    StandingResult standing;
};
inline KnownIdentity ResolveKnown(bool read, const Claim& claim, bool seen, const Claim& sighting, Decision decision,
                                  const Catalog& table = DefaultCatalog()) {
    KnownIdentity k;
    const bool conflict = read && seen && Conflicts(claim, sighting);
    if (conflict && decision == Decision::None) {
        k.how = Known::Conflict;
        k.identity = claim;
        return k;
    }
    if (seen && !(conflict && decision == Decision::ClaimAccepted)) {
        k.how = Known::Seen;
        k.identity = sighting;
        k.standing = ResolveStanding(sighting, table);
        return k;
    }
    if (read && claim.present) {
        k.how = Known::Claimed;
        k.identity = claim;
        k.standing = ResolveStanding(claim, table);
    }
    return k;
}

// The cameras: CAM 1 the turret's sight (the view; anything in it is identified), CAM 2 a wide view
// on the same centre, 4 R0 across, identifying out to 2 R0, CAM 3 a long lens on the radar cursor's
// track (4 R0 to starboard without one), identifying it out to 8 R0. CAM 4 is not fitted.
inline constexpr int kCameraCount = 4, kCamerasFitted = 3;
inline constexpr double kWideAcross = 4.0, kWideIdentifies = 2.0, kTargetIdentifies = 8.0; // R0
inline const char* CameraRole(int camera) { return camera == 1 ? "TURRET" : camera == 2 ? "WIDE" : camera == 3 ? "TARGET" : "-"; }

// Ranges, in R0: the comms reach of a hail, and how far a transponder is read without a sensor lock.
inline constexpr double kHailReach = 30.0;
inline constexpr double kReadWithoutLock = 150.0;
inline constexpr double kPatrolReadReach = 500.0;  // authority patrols read every ship this close
inline constexpr double kReadTime = 1.5;           // s for a transponder read
inline constexpr double kNoReplyAfter = 30.0;      // s
// A sensor lock's dwell before a blob resolves: 2 s plus 1 s per 300 R0 (8 s at 1800 R0).
inline double LockDwell(double distanceInR0) { return 2.0 + std::max(0.0, distanceInR0) / 300.0; }

} // namespace weapons_lab
