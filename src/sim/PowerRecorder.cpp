#include "PowerRecorder.hpp"

namespace titan::electrical {

void PowerRecorder::Finish(std::size_t slot) {
    auto& e = live_[slot];
    if (!e.id) return;
    e.end = time_;
    e.active = false;
    if (stored_ == retained) ++lost_;
    else ++stored_;
    log_[tail_] = e;
    tail_ = (tail_ + 1) % retained;
    e = {};
    ++revision_;
}

PowerRecorder::Event& PowerRecorder::Begin(std::size_t slot, Kind kind, Rail rail, Circuit source) {
    Finish(slot);
    auto& e = live_[slot];
    e.id = ++serial_;
    e.kind = kind;
    e.rail = rail;
    e.source = source;
    e.start = time_;
    e.active = true;
    ++revision_;
    return e;
}

void PowerRecorder::Capture(Event& e, const Meters& m) {
    if (e.Local()) {
        const auto& q = m.rails[Id(e.rail)];
        e.low = std::min(e.low, q.voltage);
        e.high = std::max(e.high, q.voltage);
        e.peak = std::max(e.peak, q.watts);
    } else {
        e.peak = std::max(e.peak, m.delivered);
    }
    for (std::size_t i = 0; i < count; ++i) {
        const auto c = static_cast<Circuit>(i);
        if (e.Local() && OnRail(c) != e.rail) continue;
        const auto& b = m.circuits[i];
        if (b.fraction >= .99 || b.wanted <= 0.) continue;
        if ((e.Transient() || e.kind == Kind::Limited) && b.isolated) continue;
        e.worst = std::min(e.worst, b.fraction);
        e.affected |= 1u << i;
    }
}

void PowerRecorder::Watch(Rail rail, const Meters& m) {
    const auto slot = Id(rail);
    const auto& q = m.rails[slot];
    bool pulse = false;
    Circuit open = Circuit::Count, limited = Circuit::Count;
    for (std::size_t i = 0; i < count; ++i) {
        const auto c = static_cast<Circuit>(i);
        if (OnRail(c) != rail) continue;
        const auto& b = m.circuits[i];
        pulse |= b.test > 0.;
        if (b.isolated && open == Circuit::Count) open = c;
        if (!b.isolated && b.fraction < .99 && b.wanted > 0. && limited == Circuit::Count) limited = c;
    }
    // Only a measured step makes a transient. Reversals get distinct entries,
    // whereas a slowly changing service cannot generate one alarm per tick.
    auto& event = live_[slot];
    if (!q.live) Finish(slot);
    else if (q.rated > 0. && std::abs(q.jump) >= q.rated * trigger) {
        const auto kind = q.jump > 0. ? Kind::Surge : Kind::Swell;
        // A boundary crossing between two fixed steps can split the falling
        // edge of one test pulse. Keep its two slices under one event ID.
        if (!event.id || event.kind != kind || event.source != q.origin || time_ - event.start > .15)
            Begin(slot, kind, rail, q.origin);
        event.delta += q.jump;
        event.test |= pulse || testing_[slot];
    } else if (event.id && std::abs(q.excursion) < release) Finish(slot);
    if (event.id) Capture(event, m);
    testing_[slot] = pulse;

    // Board outages supersede local relays. A dark main link or thermal
    // shedding is already represented by a single ship-wide event.
    const auto service = slot + 2;
    if (!m.linkLive || m.shed || (q.live && open == Circuit::Count && limited == Circuit::Count)) {
        Finish(service);
        return;
    }
    const auto reason = !q.live ? Kind::Offline : limited != Circuit::Count ? Kind::Limited : Kind::Relay;
    const auto source = !q.live ? Circuit::Count : limited != Circuit::Count ? limited : open;
    auto& fault = live_[service];
    if (!fault.id || fault.kind != reason || fault.source != source) Begin(service, reason, rail, source);
    Capture(fault, m);
}

void PowerRecorder::SampleBoards(const Meters& m) {
    const auto bucket = [](double seconds) { return std::floor(seconds / interval + 1.e-8); };
    const auto passed = static_cast<std::size_t>(std::clamp(bucket(m.seconds) - bucket(time_), 0., double(points)));
    for (std::size_t i = 0; i < passed; ++i) {
        cursor_ = (cursor_ + 1) % points;
        samples_[cursor_] = {};
    }
    for (std::size_t i = 0; i < m.rails.size(); ++i) samples_[cursor_].boards[i].Observe(m.rails[i]);
}

void PowerRecorder::Observe(const Meters& m) {
    if (!m.installed || !std::isfinite(m.seconds) || m.seconds <= 0. ||
        m.rails[0].rated <= 0. || m.rails[1].rated <= 0.) return;
    if (m.seconds < time_) *this = {};
    if (m.seconds == time_) return;
    SampleBoards(m);
    time_ = m.seconds;
    Watch(Rail::AC, m);
    Watch(Rail::DC, m);
    const auto report = [&](std::size_t slot, Kind kind, bool problem) {
        if (!problem) { Finish(slot); return; }
        if (!live_[slot].id) Begin(slot, kind, Rail::DC, Circuit::Count);
        Capture(live_[slot], m);
    };
    report(4, Kind::FeedA, m.linkLive && !m.feeders[0].connected);
    report(5, Kind::FeedB, m.linkLive && !m.feeders[1].connected);
    report(6, Kind::Heat, m.shed || m.temperature >= (live_[6].id ? .67 : .70));
    report(7, Kind::Link, !m.linkLive);
}

} // namespace titan::electrical
