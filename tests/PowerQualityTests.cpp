// No renderer or player is needed for a board commissioning test.
#include "sim/PowerRecorder.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace titan;
using namespace titan::electrical;
using Kind = PowerRecorder::Kind;
constexpr double unit = 1'000'000.;
constexpr double step = 1. / 60.;

void Check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void Close(double x, double y, double eps, const char* why) { Check(std::abs(x - y) < eps, why); }

struct Stand {
    PowerNetwork plant;
    Engineering supply;
    Policy order;
    Demand demand;
    PowerRecorder events;
    Stand() {
        PowerSetup setup;
        setup.distributors = {{"Port", unit}, {"Starboard", unit}};
        setup.ties = {{0, 1}};
        supply.Install(setup, unit * .1);
        plant.Reset(setup);
    }
    const Meters& Read() const { return supply.Read(); }
    void Tick(int n = 1, double dt = step) {
        for (int i = 0; i < n; ++i) {
            supply.SetInputs(order, demand);
            order.request = Command::None;
            supply.Step(plant, {}, dt);
            const auto& m = Read();
            events.Observe(m);
            const double accounted = m.rails[0].watts + m.rails[1].watts + m.driveWatts + m.conversionLoss;
            Close(accounted, m.output + m.StorageWatts(), 1.e-4, "Energy created at service board");
            for (const auto& rail : m.rails) {
                Check(rail.watts <= rail.rated + 1.e-5, "Local capacity exceeded");
                Check(rail.voltage >= 0. && rail.voltage <= 1.3, "Quality trace out of range");
            }
        }
    }
};

void NoFalseStart() {
    Stand s;
    s.Tick(3600);
    Check(s.events.Entries().size == 0 && !s.events.Latest(), "Quiet ship generated alarms");
    Check(s.Read().DisplaysOn(), "Displays not commissioned");
    for (std::size_t i = 0; i < PowerRecorder::points; ++i)
        Check(s.events.Ago(i).Valid(), "Missing steady sample");
    s.demand.use[Id(Circuit::Pumps)] = 1.;
    s.Tick();
    const auto& r = s.Read();
    const auto& b = r.circuits[Id(Circuit::Pumps)];
    Check(b.startup > 0. && b.delivered > .048 * unit, "Pump start has no energy cost");
    const auto* e = s.events.Active(Rail::AC);
    Check(e && e->kind == Kind::Surge && e->source == Circuit::Pumps && e->low < .88 && !e->test,
          "Missing pump origin or voltage dip");
    Check(!s.events.Active(Rail::DC) && r.rails[1].voltage == 1., "AC transient leaked across boards");
    const auto id = e->id;
    for (int j = 0; j < 50; ++j) s.events.Observe(r);
    Check(s.events.Serial() == id, "Reading the same dispatch duplicated an event");
    Check(s.events.Acknowledge(id) && !s.events.Acknowledge(id) && !s.events.Unread(), "Bad acknowledgement");
    Check(s.events.ActiveCount() == 1, "Acknowledgement hid a live condition");
    s.Tick(180);
    const auto* latest = s.events.Latest();
    Check(latest && !latest->active && latest->acknowledged && latest->Duration(s.events.Now()) > .1,
          "No measured recovery on a quiet board");
    s.demand.use[Id(Circuit::Pumps)] = 0.;
    s.Tick();
    const auto* off = s.events.Latest();
    Check(off && off->kind == Kind::Swell && off->high > 1.1 && off->delta < 0., "Load rejection not measured");
    Check(s.events.Unread() == 1 && !off->test, "Recent events silently acknowledged");
    s.Tick(150);
    Check(s.events.Entries().size == 2 && s.events.ActiveCount() == 0, "Pump chatter in log");
}

void Pulse(Rail rail, double dt) {
    Stand s;
    s.Tick(120);
    const auto command = rail == Rail::AC ? Command::TestAC : Command::TestDC;
    const auto tap = rail == Rail::AC ? Circuit::Air : Circuit::Bridge;
    s.order.request = command;
    double billed = 0., low = 1., high = 1.;
    for (int i = 0; i < std::ceil(3. / dt); ++i) {
        if (i == 4) s.order.request = command;
        s.Tick(1, dt);
        const auto& m = s.Read();
        billed += m.circuits[Id(tap)].test * dt;
        low = std::min(low, m.rails[Id(rail)].voltage);
        high = std::max(high, m.rails[Id(rail)].voltage);
    }
    Close(billed, (rail == Rail::AC ? .042 : .016) * unit * Engineering::testSeconds, .001, "Test load debit");
    Check(!s.Read().TestReady(rail) && high > 1.05 && low < .94, "Test pulse needs both edges and lockout");
    const auto rows = s.events.Entries();
    if (rows.size != 2) {
        std::cerr << "Board " << Id(rail) << " at dt=" << dt << " stored " << rows.size << " entries\n";
        for (std::size_t j = 0; j < rows.size; ++j)
            std::cerr << PowerRecorder::Label(rows.At(j)->kind) << " @" << rows.At(j)->start << '\n';
    }
    Check(rows.size == 2 && rows.At(0)->kind == Kind::Swell && rows.At(1)->kind == Kind::Surge &&
          rows.At(0)->test && rows.At(1)->test && rows.At(1)->source == tap, "Calibration log incorrect");
    double savedLow = 1., savedHigh = 1.;
    for (std::size_t i = 0; i < PowerRecorder::points; ++i) {
        const auto& band = s.events.Ago(i).boards[Id(rail)];
        savedLow = std::min(savedLow, band.low);
        savedHigh = std::max(savedHigh, band.high);
    }
    Close(low, savedLow, 1.e-6, "Missed trough");
    Close(high, savedHigh, 1.e-6, "Missed crest");
    s.Tick(101);
    Check(s.Read().TestReady(rail), "Load test stuck");
}

void ServiceFaults() {
    Stand s;
    s.Tick();
    s.demand.use[Id(Circuit::Air)] = 2.;
    s.demand.use[Id(Circuit::Pumps)] = 1.5;
    s.demand.use[Id(Circuit::Lift)] = 1.;
    s.Tick();
    const auto* start = s.events.Active(Rail::AC);
    Check(start && start->Affects(Circuit::Lift) && start->worst < .5, "Missing downstream effect");
    s.Tick(150);
    const auto* latest = s.events.Latest();
    Check(latest && latest->kind == Kind::Limited && latest->active, "Limits not persistent");
    s.demand = {};
    s.Tick(180);
    Check(s.events.ActiveCount() == 0, "Limit did not clear");
    s.order.dc = Route::Isolated;
    s.Tick();
    latest = s.events.Latest();
    Check(latest && latest->kind == Kind::Offline && latest->Affects(Circuit::Bridge) &&
          !s.Read().DisplaysOn(), "Isolated board reported as a swell");
    Check(!s.Read().TestReady(Rail::DC), "Load test offered on isolated branch");
    s.order.request = Command::TestDC;
    s.Tick();
    Check(!s.Read().testCooldown, "Offline test was accepted");
    s.order.dc = Route::Auto;
    s.Tick(90);
    s.order.open[Id(Circuit::Bridge)] = true;
    s.Tick();
    Check(!s.Read().DisplaysOn() && s.Read().Service(Circuit::Air) == 1. && s.Read().Service(Circuit::Lights) == 1.,
          "Display relay crossed into other services");
    s.order = {};
    s.Tick(90);
    Check(s.Read().DisplaysOn(), "Display power did not return");
    s.plant.SetTie(0, TieMode::Open);
    s.plant.Switch(1, false);
    s.Tick();
    latest = s.events.Latest();
    Check(latest && latest->kind == Kind::FeedB && latest->Affects(Circuit::Air) && latest->Affects(Circuit::Bridge),
          "Failed to record partial supply during automatic transfer");
    const auto incident = latest->id;
    s.Tick(8 * 60);
    const auto rows = s.events.Entries();
    const auto* fault = rows.At(rows.Find(incident));
    Check(s.Read().DisplaysOn() && s.Read().Service(Circuit::Air) > .99 && fault && fault->active &&
          fault->Affects(Circuit::Bridge), "Recovered load erased earlier symptoms of an open feed");
    s.order.request = Command::Standby;
    s.order.bank.fill(BankMode::Isolated);
    s.Tick();
    Check(s.events.ActiveCount() == 1 && s.events.Latest()->kind == Kind::Link, "Outage alarm storm");
    s.order = {};
    s.Tick(120);
    Check(s.Read().DisplaysOn(), "Bank did not power the displays");
}

void BoundedHistory() {
    Stand s;
    s.Tick();
    s.order.open[Id(Circuit::Bridge)] = true;
    s.Tick();
    const auto standing = s.events.Latest()->id;
    for (int i = 0; i < 80; ++i) {
        s.demand.use[Id(Circuit::Pumps)] = (i + 1) % 2;
        s.Tick(9);
    }
    s.Tick(120);
    const auto rows = s.events.Entries();
    Check(s.events.Lost() && rows.size == PowerRecorder::retained + 1, "Wrong circular history size");
    Check(rows.At(rows.Find(standing)) && rows.At(rows.Find(standing))->active, "History evicted an ongoing fault");
    for (std::size_t i = 1; i < rows.size; ++i) Check(rows.At(i-1)->id > rows.At(i)->id, "Event sorting");
    const auto seen = s.events.Serial();
    s.demand.use[Id(Circuit::Pumps)] = 1.;
    s.Tick();
    s.events.AcknowledgeThrough(seen);
    Check(s.events.Unread() == 1 && s.events.ActiveCount() == 2, "Bulk acknowledge touched a newer event");
    s.Tick(1, 17.);
    Check(!s.events.Ago(1).Valid() && s.events.Ago(0).Valid(), "Clock gap invented history");
    Stand fresh;
    fresh.Tick();
    s.events.Observe(fresh.Read());
    Check(s.events.Entries().size == 0 && !s.events.Lost(), "Commissioning kept an old log");
}
} // namespace

int main() try {
    NoFalseStart();
    for (const auto rail : {Rail::AC, Rail::DC})
        for (const double dt : {1. / 15., 1. / 37., 1. / 60., 1. / 144.}) Pulse(rail, dt);
    ServiceFaults();
    BoundedHistory();
    std::cout << "AC/DC surge, recovery, energy, acknowledgements, service faults and recorder bounds passed.\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
