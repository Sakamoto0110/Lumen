#pragma once

#include "Engineering.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <string_view>

namespace titan::electrical {

// Flight recorder for the crew services. It consumes one completed dispatch
// at a time. Neither rendering nor opening a station samples or ages the log.
class PowerRecorder {
public:
    using IdType = std::uint64_t;
    enum class Kind { Surge, Swell, Offline, Limited, Relay, FeedA, FeedB, Link, Heat };
    static constexpr std::size_t points = 150;
    static constexpr std::size_t retained = 32;
    static constexpr double interval = .1;
    static constexpr double trigger = .12; // fraction of the board's rated service load
    static constexpr double release = .009;
    static constexpr std::size_t liveSlots = 8;
    static_assert(count <= 32);

    struct Event {
        IdType id = 0;
        Kind kind{};
        Rail rail{};
        Circuit source = Circuit::Count;
        double start = 0., end = 0.;
        double delta = 0., peak = 0.;
        double low = 1., high = 1.;
        double worst = 1.;
        unsigned affected = 0;
        bool test = false, acknowledged = false, active = false;
        bool Transient() const { return kind == Kind::Surge || kind == Kind::Swell; }
        bool Local() const { return Transient() || kind == Kind::Offline || kind == Kind::Limited || kind == Kind::Relay; }
        double Duration(double now) const { return std::max(0., (active ? now : end) - start); }
        bool Affects(Circuit c) const { return c != Circuit::Count && (affected & (1u << Id(c))) != 0; }
    };

    struct Band {
        double low = 2., high = 0., peak = 0.;
        void Observe(const Quality& q) {
            low = std::min(low, q.voltage);
            high = std::max(high, q.voltage);
            peak = std::max(peak, q.watts / q.rated);
        }
    };
    struct Sample {
        std::array<Band, 2> boards{};
        bool Valid() const { return boards.front().low <= boards.front().high; }
    };

    struct Index {
        std::array<const Event*, retained + liveSlots> items{};
        std::size_t size = 0;
        const Event* At(std::size_t i) const { return i < size ? items[i] : nullptr; }
        std::size_t Find(IdType id) const {
            for (std::size_t i = 0; i < size; ++i) if (items[i]->id == id) return i;
            return size;
        }
    };

    double Now() const { return time_; }
    IdType Serial() const { return serial_; }
    IdType Revision() const { return revision_; }
    std::size_t Lost() const { return lost_; }
    const Sample& Ago(std::size_t steps) const { return samples_[(cursor_ + points - steps % points) % points]; }
    const Event* Active(Rail rail) const {
        const auto& e = live_[Id(rail)];
        return e.id ? &e : nullptr;
    }
    std::size_t ActiveCount() const {
        return std::ranges::count_if(live_, [](const Event& e) { return e.id != 0; });
    }
    std::size_t Unread() const {
        const auto pending = [](const Event& e) { return e.id && !e.acknowledged; };
        return std::ranges::count_if(live_, pending) + std::ranges::count_if(log_, pending);
    }
    const Event* Latest() const {
        const Event* newest = nullptr;
        const auto pick = [&](const Event& e) { if (e.id && (!newest || e.id > newest->id)) newest = &e; };
        for (const auto& e : live_) pick(e);
        for (const auto& e : log_) pick(e);
        return newest;
    }
    Index Entries() const {
        Index out;
        for (const auto& e : live_) if (e.id) out.items[out.size++] = &e;
        for (const auto& e : log_) if (e.id) out.items[out.size++] = &e;
        std::ranges::sort(std::span(out.items).first(out.size), [](const Event* a, const Event* b) { return a->id > b->id; });
        return out;
    }
    // Acknowledgement silences an indication, never clears a live condition.
    bool Acknowledge(IdType id) {
        if (!id) return false;
        for (auto* list : {live_.data(), log_.data()}) {
            const auto size = list == live_.data() ? liveSlots : retained;
            for (auto& e : std::span(list, size))
                if (e.id == id && !e.acknowledged) {
                    e.acknowledged = true;
                    ++revision_;
                    return true;
                }
        }
        return false;
    }
    void AcknowledgeThrough(IdType lastSeen) {
        for (auto& e : live_) if (e.id && e.id <= lastSeen) e.acknowledged = true;
        for (auto& e : log_) if (e.id && e.id <= lastSeen) e.acknowledged = true;
        ++revision_;
    }
    void Observe(const Meters& m);

    static constexpr std::string_view Label(Kind kind) {
        switch (kind) {
        case Kind::Surge: return "Power surge";
        case Kind::Swell: return "Voltage swell";
        case Kind::Offline: return "Board offline";
        case Kind::Limited: return "Load limited";
        case Kind::Relay: return "Relay open";
        case Kind::FeedA: return "Feed A offline";
        case Kind::FeedB: return "Feed B offline";
        case Kind::Link: return "Link offline";
        case Kind::Heat: return "Core hot";
        }
        return {};
    }

private:
    void Finish(std::size_t slot);
    Event& Begin(std::size_t slot, Kind kind, Rail rail, Circuit source);
    void Capture(Event& e, const Meters& m);
    void Watch(Rail rail, const Meters& m);
    void SampleBoards(const Meters& m);

    double time_ = 0.;
    IdType serial_ = 0, revision_ = 0;
    std::size_t tail_ = 0, stored_ = 0, lost_ = 0, cursor_ = 0;
    std::array<Event, liveSlots> live_{};
    std::array<Event, retained> log_{};
    std::array<Sample, points> samples_{};
    std::array<bool, 2> testing_{};
};

} // namespace titan::electrical
