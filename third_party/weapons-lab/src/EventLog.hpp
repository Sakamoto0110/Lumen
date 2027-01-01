#pragma once

// The console's event log: what the turret did and what the console showed, with the time of Play it
// happened at, so the record says what the operator could have known when a decision was made
// (docs/proposals/cdc-console.md). Plain game code (no engine types), fed once per step with a
// snapshot of the readings and covered by the model tests.
//
// Events, from one snapshot to the next:
// - the transmission: ENGAGING Gn, SHIFT Gn > Gm, Gn ENGAGED, DISCONNECT (with the turret's speed),
//   RECONNECT, TRANSMISSION JAMMED, REPAIR STARTED / DONE, a gear's condition band (DEGRADED,
//   INOPERATIVE);
// - firing: FIRING (request and salvo), CEASE FIRE (achieved rate), each annunciator's onset
//   (CAUTION ...) and, while still firing, its clearing; a barrel's LOCK, UNLOCK and JAM; a barrel's
//   DEGRADED band (CONDITION < 60 %, and back), WORN and BACK IN SALVO; LIMIT when the line settles
//   on a new limit.
// Condition bands change with a small hysteresis and the LIMIT line must hold for half a second, so
// a sawtooth around a threshold or a limit that changes every salvo does not flood the log.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <deque>
#include <string>
#include <vector>

namespace weapons_lab {

struct ConsoleSnapshot {
    // Transmission: gear ids (0: none), state, and each gear's condition (health, 0..1).
    int activeGear = 0, pendingGear = 0;
    bool disconnected = false, jammed = false, repairing = false;
    double turretRpm = 0.0;
    std::vector<int> gearIds;
    std::vector<double> gearCondition;
    // Firing.
    bool firing = false, all = true;
    std::string target;        // what firing acts on: its track, standing and the age of that knowledge (empty: none)
    double requested = 0.0, achieved = 0.0;
    std::array<bool, 4> cautions{}; // POWER, HEAT, WEAR, COOLANT
    std::vector<std::string> barrelNames;
    std::vector<bool> locked, jammedBarrels, worn;
    std::vector<double> barrelCondition, baseTemperature; // condition = 1 - wear
    std::string limit;              // the LIMIT line's limit, empty when none
    // The bands every condition bar uses (the drive's wear configuration).
    double degradedBelow = 0.6, inoperativeBelow = 0.15;
    double barrelDegradedBelow = 0.6; // the barrels' own DEGRADED threshold (WORN comes from `worn`)
};

class EventLog {
public:
    struct Entry {
        double time = 0.0; // s of Play
        std::string text;
        bool warn = false;
    };
    static constexpr std::size_t kCapacity = 64;
    static constexpr double kBandHysteresis = 0.03; // condition a band needs to recover past its threshold
    static constexpr double kLimitSettle = 0.5;     // s the LIMIT line must hold before it is logged

    void Reset() { *this = EventLog{}; }
    const std::deque<Entry>& Entries() const { return entries_; }

    void Add(double time, std::string text, bool warn = false) {
        entries_.push_back({time, std::move(text), warn});
        while (entries_.size() > kCapacity) entries_.pop_front();
    }

    // A time of Play: MM:SS.S, and H:MM:SS.S from the first hour (the corridor runs for hours).
    static std::string Clock(double time) {
        char text[32];
        const double t = std::max(0.0, time);
        const int hours = static_cast<int>(t / 3600.0);
        const int minutes = static_cast<int>((t - hours * 3600.0) / 60.0);
        const double seconds = t - hours * 3600.0 - minutes * 60.0;
        if (hours > 0) std::snprintf(text, sizeof text, "%d:%02d:%04.1f", hours, minutes, seconds);
        else std::snprintf(text, sizeof text, "%02d:%04.1f", minutes, seconds);
        return text;
    }
    // The last `count` entries, one "MM:SS.S  TEXT" line each, oldest first.
    std::string Text(std::size_t count = 20) const {
        std::string out;
        const std::size_t first = entries_.size() > count ? entries_.size() - count : 0;
        for (std::size_t i = first; i < entries_.size(); ++i) {
            if (!out.empty()) out += '\n';
            out += Clock(entries_[i].time) + "  " + entries_[i].text;
        }
        return out;
    }

    // A band for a condition: 0 within limits, 1 below degradedBelow, 2 below inoperativeBelow. It
    // falls as soon as a threshold is crossed and recovers only past it by the hysteresis.
    static int Band(double condition, int previous, double degradedBelow, double inoperativeBelow) {
        int band = condition < inoperativeBelow ? 2 : condition < degradedBelow ? 1 : 0;
        if (band < previous) {
            const double recover = previous == 2 ? inoperativeBelow : degradedBelow;
            if (condition < recover + kBandHysteresis) band = previous;
        }
        return band;
    }

    void Observe(double time, double dt, const ConsoleSnapshot& now) {
        if (!primed_) {
            // The first step compares with a turret at rest: no gear engaged, not firing, nothing
            // locked; conditions start in the bands they are in, without an event.
            primed_ = true;
            prev_ = now;
            prev_.activeGear = prev_.pendingGear = 0;
            prev_.disconnected = prev_.jammed = prev_.repairing = prev_.firing = false;
            prev_.cautions = {};
            prev_.locked.assign(now.locked.size(), false);
            prev_.jammedBarrels.assign(now.jammedBarrels.size(), false);
            prev_.worn.assign(now.worn.size(), false);
            prev_.limit.clear();
            gearBands_.assign(now.gearCondition.size(), 0);
            for (std::size_t i = 0; i < now.gearCondition.size(); ++i)
                gearBands_[i] = Band(now.gearCondition[i], 0, now.degradedBelow, now.inoperativeBelow);
            barrelBands_.assign(now.barrelCondition.size(), 0);
            for (std::size_t i = 0; i < now.barrelCondition.size(); ++i)
                barrelBands_[i] = Band(now.barrelCondition[i], 0, now.barrelDegradedBelow, -1.0);
        }
        char text[160];
        const auto pct = [](double v) { return static_cast<int>(std::lround(v * 100.0)); };
        // The transmission.
        if (now.disconnected && !prev_.disconnected) {
            std::snprintf(text, sizeof text, "DISCONNECT  TURRET %.1f RPM", now.turretRpm);
            Add(time, text);
        } else if (!now.disconnected && prev_.disconnected) {
            Add(time, "RECONNECT");
        }
        if (now.pendingGear != 0 && now.pendingGear != prev_.pendingGear) {
            if (now.activeGear != 0) std::snprintf(text, sizeof text, "SHIFT G%d > G%d", now.activeGear, now.pendingGear);
            else std::snprintf(text, sizeof text, "ENGAGING G%d", now.pendingGear);
            Add(time, text);
        }
        if (now.activeGear != 0 && now.pendingGear == 0 && (now.activeGear != prev_.activeGear || prev_.pendingGear != 0)) {
            std::snprintf(text, sizeof text, "G%d ENGAGED", now.activeGear);
            Add(time, text);
        }
        if (now.jammed && !prev_.jammed) Add(time, "TRANSMISSION JAMMED", true);
        if (now.repairing && !prev_.repairing) Add(time, "REPAIR STARTED");
        if (!now.repairing && prev_.repairing) Add(time, "REPAIR DONE");
        gearBands_.resize(now.gearCondition.size(), 0);
        for (std::size_t i = 0; i < now.gearCondition.size(); ++i) {
            const int band = Band(now.gearCondition[i], gearBands_[i], now.degradedBelow, now.inoperativeBelow);
            const int id = i < now.gearIds.size() ? now.gearIds[i] : static_cast<int>(i) + 1;
            if (band > gearBands_[i]) {
                std::snprintf(text, sizeof text, "G%d %s", id, band == 2 ? "INOPERATIVE" : "DEGRADED");
                Add(time, text, true);
            } else if (band < gearBands_[i]) {
                std::snprintf(text, sizeof text, "G%d CONDITION RESTORED", id);
                Add(time, text);
            }
            gearBands_[i] = band;
        }

        // Firing.
        if (now.firing && !prev_.firing) {
            if (now.target.empty()) std::snprintf(text, sizeof text, "FIRING  REQ %.0f/MIN  %s", now.requested, now.all ? "ALL" : "ALT");
            else std::snprintf(text, sizeof text, "FIRING  %s  REQ %.0f/MIN  %s", now.target.c_str(), now.requested, now.all ? "ALL" : "ALT");
            Add(time, text);
        } else if (!now.firing && prev_.firing) {
            std::snprintf(text, sizeof text, "CEASE FIRE  ACH %.0f/MIN", now.achieved);
            Add(time, text);
        }
        static const char* cautionNames[] = {"POWER", "HEAT", "WEAR", "COOLANT"};
        std::string onset, cleared;
        for (std::size_t i = 0; i < now.cautions.size(); ++i) {
            if (now.cautions[i] && !prev_.cautions[i]) onset += std::string(" ") + cautionNames[i];
            if (!now.cautions[i] && prev_.cautions[i] && now.firing) cleared += std::string(" ") + cautionNames[i];
        }
        if (!onset.empty()) Add(time, "CAUTION" + onset, true);
        if (!cleared.empty()) Add(time, "CLEAR" + cleared);
        const std::size_t barrels = now.barrelNames.size();
        const auto at = [](const std::vector<bool>& v, std::size_t i) { return i < v.size() && v[i]; };
        std::string locked, unlocked, jammed, worn, back;
        double hottest = 0.0;
        for (std::size_t i = 0; i < barrels; ++i) {
            if (at(now.locked, i) && !at(prev_.locked, i)) {
                locked += " " + now.barrelNames[i];
                if (i < now.baseTemperature.size()) hottest = std::max(hottest, now.baseTemperature[i]);
            }
            if (!at(now.locked, i) && at(prev_.locked, i)) unlocked += " " + now.barrelNames[i];
            if (at(now.jammedBarrels, i) && !at(prev_.jammedBarrels, i)) jammed += " " + now.barrelNames[i];
            if (at(now.worn, i) && !at(prev_.worn, i)) worn += " " + now.barrelNames[i];
            if (!at(now.worn, i) && at(prev_.worn, i)) back += " " + now.barrelNames[i];
        }
        if (!locked.empty()) {
            std::snprintf(text, sizeof text, "LOCK%s  BASE %.0f \xC2\xB0" "C", locked.c_str(), hottest);
            Add(time, text, true);
        }
        if (!unlocked.empty()) Add(time, "UNLOCK" + unlocked);
        if (!jammed.empty()) Add(time, "JAM" + jammed, true);
        if (!worn.empty()) Add(time, "WORN" + worn + "  OUT OF SALVO", true);
        if (!back.empty()) Add(time, "BACK IN SALVO" + back);
        barrelBands_.resize(now.barrelCondition.size(), 0);
        for (std::size_t i = 0; i < now.barrelCondition.size() && i < barrels; ++i) {
            // The DEGRADED band only: WORN is the barrel's own state, logged above.
            const int band = Band(now.barrelCondition[i], barrelBands_[i], now.barrelDegradedBelow, -1.0);
            if (band > barrelBands_[i]) {
                std::snprintf(text, sizeof text, "BARREL %s CONDITION < %d %%", now.barrelNames[i].c_str(), pct(now.barrelDegradedBelow));
                Add(time, text, true);
            } else if (band < barrelBands_[i]) {
                std::snprintf(text, sizeof text, "BARREL %s CONDITION >= %d %%", now.barrelNames[i].c_str(), pct(now.barrelDegradedBelow));
                Add(time, text);
            }
            barrelBands_[i] = band;
        }
        // LIMIT: logged once the line has held a new limit for half a second.
        if (now.limit != candidate_) {
            candidate_ = now.limit;
            candidateFor_ = 0.0;
        } else {
            candidateFor_ += dt;
        }
        if (!candidate_.empty() && candidate_ != logged_ && candidateFor_ >= kLimitSettle) {
            std::string upper = candidate_;
            for (auto& c : upper) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            Add(time, "LIMIT  " + upper);
            logged_ = candidate_;
        }
        if (!now.firing) logged_.clear();
        prev_ = now;
    }

private:
    std::deque<Entry> entries_;
    ConsoleSnapshot prev_;
    bool primed_ = false;
    std::vector<int> gearBands_, barrelBands_;
    std::string candidate_, logged_;
    double candidateFor_ = 0.0;
};

} // namespace weapons_lab
