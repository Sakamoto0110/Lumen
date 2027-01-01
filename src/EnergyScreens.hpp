#pragma once

// Three working drawings for the side screens of the next console: where the power comes from and goes, what the
// electricity becomes inside the turret's motor, and the hydraulics and the coolant. The owner asked for them on
// 2026-12-30 to understand the ship, and only for now: they take the pages of three logs that have no content yet.
// The fourth log's page has the controls of the bus, which BusPage.hpp lays out.
//
// They show what is happening at this moment, with its numbers. Power is in terawatts, so that it adds up along the
// way, and in percent where something has a rating.

#include "BenchScreens.hpp"
#include "BusPage.hpp"

#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace titan {

class EnergyScreens {
public:
    using Area = BenchScreens::Area;

    static void Power(pixie::ScreenCanvas& screen, const Area& area, const ShipSimulation& ship, Station station) {
        Pen pen(screen, area, ship.Time());
        const auto& power = ship.Power();
        const auto buses = power.Distributors();
        pen.Title("POWER FLOW", station);
        pen.Text(402, 7, "DC", 9, kDc);
        pen.Text(422, 7, "AC", 9, kAc);
        pen.Text(442, 7, "RESERVE", 9, kReserve);
        if (buses.size() < 2 || power.LoadCount() == 0) return pen.Text(10, 32, "NO POWER NETWORK", 12, kCream);

        const auto index = static_cast<std::size_t>(station);
        const bool turret = index < kMountCount;
        const std::size_t own = turret ? index : static_cast<std::size_t>(ShipLoad::Capacitors) + index - kMountCount;
        const auto& load = power.LoadAt(own);
        const auto* injection = turret ? &power.LoadAt(static_cast<std::size_t>(ShipLoad::Injection) + index) : nullptr;
        // What this station takes through one bus.
        const auto through = [&](std::size_t bus) { return Through(load, bus) + (injection ? Through(*injection, bus) : 0.0); };
        const double rated = buses[0].ratedWatts;

        double carried = 0.0;
        for (const auto& bus : buses) carried += bus.loadWatts;
        constexpr std::array busY{70.0, 184.0};
        constexpr std::array reactorY{108.0, 146.0};
        for (std::size_t bus = 0; bus < 2; ++bus) {
            pen.Flow({{56, reactorY[bus]}, {70, reactorY[bus]}, {70, busY[bus]}, {84, busY[bus]}}, buses[bus].loadWatts / rated, kDc);
            pen.Flow({{170, busY[bus]}, {206, busY[bus]}, {206, 127}}, through(bus) / rated, kDc);
        }
        // The tie: what one side is given beyond what it carries itself came from the other.
        const bool closed = !power.Ties().empty() && power.Ties()[0].closed;
        if (closed) {
            double fed = 0.0;
            for (std::size_t each = 0; each < power.LoadCount(); ++each) fed += Through(power.LoadAt(each), 0);
            const double fromB = fed - buses[0].loadWatts;
            std::vector<pxVec2> down{{127, 96}, {127, 158}};
            if (fromB > 0.0) std::ranges::reverse(down);
            pen.Flow(down, std::abs(fromB) / rated, kDc);
        } else {
            pen.Flow({{127, 96}, {127, 116}}, 0.0, kDc);
            pen.Flow({{127, 138}, {127, 158}}, 0.0, kDc);
        }
        const double total = load.suppliedWatts + (injection ? injection->suppliedWatts : 0.0);
        const double fromBuses = through(0) + through(1);
        pen.Flow({{206, 127}, {248, 127}}, fromBuses / rated, kDc);
        pen.Flow({{248, 127}, {286, 127}}, total / rated, load.reserveWatts > 0.0 ? kReserve : kDc);
        if (load.reserveWatts > 0.0) pen.Flow({{248, 160}, {248, 127}}, load.reserveWatts / rated, kReserve);
        else pen.Flow({{248, 127}, {248, 160}}, load.chargeWatts / rated, kDc);

        double turning = 0.0, raising = 0.0, guns = 0.0;
        if (turret) {
            const auto& mount = ship.MountAt(index);
            turning = mount.traverse.Telemetry().motorDraw;
            raising = mount.elevation.Telemetry().motorDraw;
            guns = std::max(0.0, total - turning - raising);
            constexpr std::array outY{62.0, 127.0, 192.0};
            const std::array out{turning, raising, guns};
            for (std::size_t each = 0; each < 3; ++each)
                pen.Flow({{330, 127}, {346, 127}, {346, outY[each]}, {362, outY[each]}}, out[each] / rated, kAc);
        } else {
            pen.Flow({{330, 127}, {362, 127}}, 0.0, kDc);
        }
        pen.Layer();

        pen.Box(8, 84, 48, 86, kDc);
        pen.Middle(32, 90, "REACTOR", 9, kDim);
        pen.Middle(32, 112, Terawatts(carried), 15, kBright);
        pen.Middle(32, 130, "TW", 9, kDim);
        pen.Middle(32, 150, "DC", 11, kDc);
        for (std::size_t bus = 0; bus < 2; ++bus) {
            const auto& each = buses[bus];
            const double top = busY[bus] - 26;
            const auto state = each.shorted ? "SHORT" : each.breaker == Breaker::Tripped ? "TRIPPED" : each.breaker == Breaker::Locked ? "OUT" :
                               each.breaker == Breaker::Off ? "OFF" : "ON";
            pen.Box(84, top, 86, 52, each.Delivering() ? kDc : kFault);
            pen.Text(90, top + 4, "BUS " + each.name, 11, kCream);
            pen.Right(164, top + 5, state, 9, each.Delivering() ? kDc : kFault);
            pen.Text(90, top + 18, std::format("{:.0f}%", 100.0 * each.LoadFraction()), 15, kBright);
            pen.Right(164, top + 18, std::format("{} TW", Terawatts(each.loadWatts)), 9, kDim);
            pen.Right(164, top + 28, std::format("{:.0f}°C", each.celsius), 9, kDim);
            // The needle's scale, as a bar: this station first, then the rest of the ship.
            const double mine = std::min(each.loadWatts, closed && carried > 0.0 ? fromBuses * each.loadWatts / carried : through(bus));
            pen.Bar(90, top + 41, 74, 5, {{mine / each.ratedWatts / kBusScale, kDc}, {(each.loadWatts - mine) / each.ratedWatts / kBusScale, kShip}});
        }
        pen.Text(133, 122, closed ? "TIE CLOSED" : "TIE OPEN", 9, closed ? kReserve : kDim);
        pen.Text(84, 29, Others(ship, own, 0), 9, kDim);
        pen.Text(84, 214, Others(ship, own, 1), 9, kDim);

        pen.Box(216, 160, 64, 46, load.reserveWatts > 0.0 ? kReserve : load.storedJoules > 0.0 ? kDc : kFault);
        pen.Fill(218, 162, 60 * load.Charge(), 42, {92, 74, 36, 255});
        pen.Layer();
        pen.Middle(248, 163, turret ? "RESERVE" : "BANK", 9, kDim);
        pen.Middle(248, 173, std::format("{:.0f}%", 100.0 * load.Charge()), 15, kBright);
        pen.Middle(248, 191, load.reserveWatts > 0.0 ? "OUT " + Terawatts(load.reserveWatts) : load.chargeWatts > 0.0 ? "IN " + Terawatts(load.chargeWatts) :
                   load.storedJoules > 0.0 ? "HOLDING" : "EMPTY", 9, load.reserveWatts > 0.0 ? kReserve : kDim);

        if (!turret) {
            pen.Box(362, 92, 142, 70, kDc);
            pen.Text(370, 98, "CANNON", 11, kCream);
            pen.Text(370, 116, "ONE SHOT TAKES", 9, kDim);
            pen.Text(370, 128, "THE WHOLE BANK", 9, kDim);
            pen.Text(370, 144, "MOVES ON HYDRAULICS", 9, kDim);
            return pen.Text(10, 227, load.Charge() >= 1.0 ? "BANK FULL" : load.chargeWatts > 0.0 ? "BANK CHARGING FROM BUS A" : "BANK NOT CHARGING", 11,
                            load.Charge() >= 1.0 || load.chargeWatts > 0.0 ? kDc : kFault);
        }
        pen.Box(286, 107, 44, 40, kAc);
        pen.Text(291, 111, "DC", 10, kDc);
        pen.Right(326, 131, "AC", 10, kAc);
        pen.Line({{290, 143}, {326, 111}}, 1.0, kDim);
        pen.Middle(308, 95, "INVERTER", 9, kDim);
        const auto& mount = ship.MountAt(index);
        pen.Consumer(37, "TURN", turning, std::format("{:.0f}% OF ITS MOTOR", 100.0 * turning / mount.traverse.RatedWatts()),
                     std::format("{:.2f} RPM", std::abs(mount.traverse.Rpm())));
        pen.Consumer(102, "RAISE", raising, "", std::format("{:.2f} RPM", std::abs(mount.elevation.Rpm())));
        pen.Consumer(167, "GUNS", guns, "SHOTS SPEND THE RESERVE", "");

        const double asked = load.demandWatts + (injection ? injection->demandWatts : 0.0);
        const bool starved = asked > 0.0 && total <= 1e-6 * asked;
        const auto [status, color] = starved ? std::pair{"NO POWER: THE MOTORS GET NOTHING", kFault} :
                                     fromBuses <= 0.0 ? std::pair{"BUSES DOWN: LIVING ON THE RESERVE", kReserve} :
                                     load.reserveWatts > 0.0 ? std::pair{"THE BUSES ARE SHORT: THE RESERVE HELPS", kReserve} :
                                     std::pair{"FED BY THE BUSES", kDc};
        pen.Text(10, 227, status, 11, color);
        pen.Right(502, 227, std::format("THIS TURRET {} TW", Terawatts(total)), 11, kBright);
    }

    // The five sliders, what each one does at this moment at the station in use, and how the two buses take it.
    static void Bus(pixie::ScreenCanvas& screen, const Area& area, const ShipSimulation& ship, const BenchWiring& wiring) {
        Pen pen(screen, area, ship.Time());
        pen.Text(10, 5, "BUS CONTROL   WHOLE SHIP", 12, kCream);
        pen.Fill(8, 22, 496, 1, kOff);
        const auto buses = ship.Power().Distributors();
        if (buses.empty()) return pen.Text(10, 32, "NO POWER NETWORK", 12, kCream);

        const auto index = static_cast<std::size_t>(wiring.Selected());
        std::array<std::string, BusPage::kRows.size()> now;
        now[0] = "EVERY PART";
        now[4] = std::format("FLOW A {:.0f}%  B {:.0f}%", 100.0 * ship.Cooling().LoopAt(0).Flow(), 100.0 * ship.Cooling().LoopAt(1).Flow());
        if (index < kMountCount) {
            const auto& guns = ship.MountAt(index).guns;
            now[1] = std::format("CHARGE {:.0f}%  {} OF {}", 100.0 * ship.Power().LoadAt(index).Charge(), ship.Clusters(wiring.Selected()), ShipSimulation::kClusters);
            now[2] = std::format("ON THE TURNTABLE {} OF {}", guns.Buffer(), guns.BufferCapacity());
            now[3] = guns.Fired() == 0 ? "NO SHOT YET" : std::format("FRICTION {:.0f}%", 100.0 * (1.0 - guns.ElectricBraking()));
        }
        // Down from the release, through the parts that follow it.
        const double release = BusPage::X(ship.Bus().Release());
        constexpr double under = BusPage::kRows.front().y + 25; // the numbers of the scale
        pen.Fill(release - 0.5, under, 1, BusPage::kRows.back().y - under, kOff);
        pen.Layer();
        for (std::size_t each = 0; each < BusPage::kRows.size(); ++each) {
            const auto& row = BusPage::kRows[each];
            const bool own = wiring.Value(row.control, ship).has_value();
            const double factor = BenchWiring::BusFactorOf(row.control, ship), x = BusPage::X(factor);
            const auto color = each == 0 ? kDc : own ? kReserve : kShip;
            pen.Text(10, row.y - 14, row.name, 13, kCream);
            pen.Text(10, row.y + 3, now[each], 9, kDim);
            pen.Bar(BusPage::kLow, row.y - 3, BusPage::kHigh - BusPage::kLow, 6, {{BenchWiring::BusPlace(factor), color}});
            pen.Layer();
            pen.Fill(x - 4, row.y - 10, 8, 20, each == 0 || own ? kBright : kDim);
            pen.Right(440, row.y - 9, std::format("{:.1f}x", factor), 15, kBright);
            if (each == 0) continue;
            pen.Box(BusPage::kBox, row.y - 11, BusPage::kBoxWidth, 22, own ? kReserve : kOff);
            pen.Layer();
            pen.Middle(BusPage::kBox + 0.5 * BusPage::kBoxWidth, row.y - 6, own ? "OWN" : "FOLLOWS", 10, own ? kReserve : kDim);
        }
        for (const int times : {0, 1, 2, 4, 8, 12, 20}) pen.Middle(BusPage::X(times), BusPage::kRows.front().y + 13, std::to_string(times), 9, kDim);

        std::string text;
        for (const auto& bus : buses)
            text += std::format("BUS {} {}   ", bus.name, bus.Delivering() ? std::format("{:.0f}% {:.0f}°C", 100.0 * bus.LoadFraction(), bus.celsius) : "OUT");
        pen.Text(10, 224, text, 11, std::ranges::all_of(buses, &Distributor::Delivering) ? kDc : kFault);
        if (index < kMountCount) pen.Right(502, 224, std::format("{:.0f} ROUNDS A MINUTE", ship.MountAt(index).guns.RoundsPerMinute()), 11, kBright);
    }

    static void Motor(pixie::ScreenCanvas& screen, const Area& area, const ShipSimulation& ship, Station station) {
        Pen pen(screen, area, ship.Time());
        pen.Title("TURNING MOTOR", station);
        const auto index = static_cast<std::size_t>(station);
        if (index >= kMountCount) return pen.Text(10, 32, "NO MOTOR: THIS GUN MOVES ON HYDRAULICS", 12, kCream);
        const auto& drive = ship.MountAt(index).traverse;
        const auto flow = drive.Flow();
        const double limit = drive.RatedTorque();
        const double electric = flow.electric / drive.RatedWatts();
        const auto [state, color] = drive.BrakeDropped() ? std::pair{"BRAKE DOWN", kFault} :
                                    flow.electric <= 0.0 ? std::pair{"NO POWER", kFault} :
                                    flow.braking > 0.0 ? std::pair{"BRAKING", kReserve} :
                                    flow.speedingUp > 0.02 * drive.RatedWatts() ? std::pair{"SPEEDING UP", kDc} :
                                    flow.turretRpm > 0.001 ? std::pair{"HOLDING SPEED", kDc} : std::pair{"STOPPED", kDim};
        pen.Right(502, 5, state, 12, color);

        // The wave the inverter makes. It moves with the motor.
        const double torque = std::clamp(flow.gear < 0 ? 0.0 : flow.turretTorque / limit, 0.0, 2.0);
        std::vector<pxVec2> wave;
        for (int step = 0; step <= 66; ++step) {
            const double x = step / 66.0, cycles = 0.6 + 7.0 * std::min(1.0, flow.motorRpm / 800.0);
            const double height = flow.electric > 0.0 ? 1.5 + 8.0 * torque : 0.0;
            wave.push_back({84 + 66 * x, 56 - height * std::sin(2.0 * std::numbers::pi * (cycles * x - 1.2 * ship.Time()))});
        }
        pen.Line(wave, 1.6, flow.electric > 0.0 ? kAc : kOff);
        pen.Flow({{246, 56}, {262, 56}}, (flow.electric - flow.motorHeat) / drive.RatedWatts(), kBright);
        pen.Flow({{356, 56}, {372, 56}}, (flow.speedingUp + flow.friction) / drive.RatedWatts(), kBright);
        pen.Layer();
        pen.Stage(8, 76, "ELECTRICITY", std::format("{} TW", Terawatts(flow.electric)), std::format("{:.0f}% OF RATED", 100.0 * electric), kAc);
        pen.Stage(150, 96, "MOTOR", std::format("{:.0f} RPM", flow.motorRpm), std::format("TORQUE {}", Newtons(flow.motorTorque)), kBright);
        pen.Stage(262, 94, flow.gear < 0 ? "NO GEAR" : std::format("GEAR {}", flow.gear + 1), flow.gear < 0 ? "OUT" : std::format("{:.0f} : 1", flow.ratio),
                  "RPM INTO TORQUE", kBright);
        pen.Stage(372, 132, "TURRET", std::format("{:.2f} RPM", flow.turretRpm), std::format("TORQUE {}  {:.0f}%", Newtons(flow.turretTorque), 100.0 * flow.turretTorque / limit), kDc);
        pen.Text(10, 88, "THE WAVE: FASTER GIVES RPM, TALLER GIVES TORQUE", 9, kDim);

        pen.Text(10, 106, "WHERE THE ELECTRICITY GOES", 9, kCream);
        const std::array<std::tuple<const char*, double, pxColorRgba>, 4> parts{{
            {"SPEEDS UP", flow.speedingUp, kDc}, {"MOTOR HEAT", flow.motorHeat, kHeat}, {"GEAR HEAT", flow.gearHeat, kHeat}, {"FRICTION", flow.friction, kShip}}};
        double y = 122;
        for (const auto& [name, watts, tint] : parts) {
            const double share = flow.electric > 0.0 ? watts / flow.electric : 0.0;
            pen.Text(10, y, name, 10, kDim);
            pen.Bar(78, y + 3, 92, 7, {{share, tint}});
            pen.Right(204, y, std::format("{:.0f}%", 100.0 * share), 11, kBright);
            pen.Right(250, y, std::format("{} TW", Terawatts(watts)), 9, kDim);
            y += 20;
        }
        if (flow.braking > 0.0) pen.Text(10, 206, std::format("THE BRAKE TAKES OUT {} TW", Terawatts(flow.braking)), 10, kReserve);
        const auto& controls = drive.Controls();
        pen.Text(10, 226, std::format("SET: POWER {:.0f}%   {:.1f} RPM   INJECTION {:.0f}%{}", 100.0 * controls.power, controls.requestedRpm,
                                      100.0 * controls.injection, controls.overload ? "   OVERLOAD" : ""), 9, kDim);

        // Torque against speed. The area under the point is the power that reaches the turntable.
        constexpr double left = 292, right = 502, top = 130, bottom = 220, fastest = TraverseDrive::kMaxRpm;
        // The gear that is in, without injection, with the injection that is set, and with all of it. The other gears stay
        // behind, without injection. With the gearbox locked, injection only holds the same torque up to a higher speed.
        constexpr std::size_t points = 49;
        const std::size_t active = flow.gear < 0 ? 0 : static_cast<std::size_t>(flow.gear);
        const auto plain = drive.TorqueCurve(active, 0.0, points), full = drive.TorqueCurve(active, 1.0, points);
        const double highest = 1.08 * std::max({1.0, full.front() / limit, flow.turretTorque / limit});
        const auto at = [&](double rpm, double share) {
            return pxVec2{left + (right - left) * std::min(1.0, rpm / fastest), bottom - (bottom - top) * std::min(1.0, share / highest)};
        };
        const auto point = at(flow.turretRpm, flow.turretTorque / limit);
        pen.Fill(left, point.y, point.x - left, bottom - point.y, {60, 128, 112, 255});
        const auto draw = [&](const std::vector<double>& torques, double width, pxColorRgba tint) {
            std::vector<pxVec2> curve;
            for (std::size_t each = 0; each < torques.size(); ++each)
                curve.push_back(at(fastest * static_cast<double>(each) / static_cast<double>(points - 1), torques[each] / limit));
            pen.Line(curve, width, tint);
        };
        for (std::size_t gear = 0; gear < kGearCount; ++gear)
            if (gear != active) draw(drive.TorqueCurve(gear, 0.0, points), 1.0, kOff);
        draw(full, 1.0, kInjectionFull);
        draw(plain, 2.0, kDc);
        if (controls.injection > 0.0) draw(drive.TorqueCurve(active, controls.injection, points), 2.0, kReserve);
        pen.Line({{left, top - 4}, {left, bottom}, {right, bottom}}, 1.0, kDim);
        pen.Layer();
        pen.Dot(point, 3.2, kBright);
        pen.Text(292, 100, "TORQUE x RPM = POWER", 9, kCream);
        for (int percent = 100; percent <= 100.0 * highest; percent += 100) pen.Right(288, at(0, 0.01 * percent).y - 5, std::format("{}%", percent), 9, kDim);
        pen.Text(292, 112, "NO INJECTION", 9, kDc);
        if (controls.injection > 0.0) pen.Text(364, 112, std::format("INJECTION {:.0f}%", 100.0 * controls.injection), 9, kReserve);
        pen.Right(502, 112, "AT 100%", 9, kInjectionFull);
        for (int rpm = 0; rpm <= 3; ++rpm) pen.Middle(at(rpm, 0).x - (rpm == 3 ? 4 : 0), 223, std::to_string(rpm), 9, kDim);
        pen.Middle(396, 232, "RPM OF THE TURRET", 8, kDim);
    }

    static void Fluids(pixie::ScreenCanvas& screen, const Area& area, const ShipSimulation& ship, Station station) {
        Pen pen(screen, area, ship.Time());
        pen.Title("FLUID FLOW", station);
        const auto index = static_cast<std::size_t>(station);
        const bool turret = index < kMountCount;
        const bool network = ship.Power().LoadCount() > 0;
        const auto supply = [&](ShipLoad load) { return network ? ship.LoadOf(load).Fraction() : 1.0; };

        // Hydraulics: pumps, the accumulator of this station, and what its pressure does.
        const double electric = supply(ShipLoad::Essential);
        const double pressure = ship.Pressure().Pressure(index);
        const bool open = ship.Pressure().Releases(index);
        constexpr std::array pumpY{76.0, 150.0};
        for (std::size_t pump = 0; pump < 2; ++pump) {
            const bool works = ship.Pressure().PumpWorks(pump) && electric > 0.0;
            pen.Flow({{84, pumpY[pump]}, {104, pumpY[pump]}, {104, 113}, {122, 113}}, works ? 0.5 * electric : 0.0, kOil);
        }
        pen.Flow({{160, 113}, {178, 113}}, open ? 0.4 : 0.0, kOil);
        // Coolant: from the pump past the guns, back through the radiators.
        for (std::size_t loop = 0; loop < 2; ++loop) {
            const auto& each = ship.Cooling().LoopAt(loop);
            const double y = 48 + 92.0 * loop, flow = each.Flow();
            pen.Flow({{334, y + 14}, {430, y + 14}}, flow, kCold);
            pen.Flow({{466, y + 32}, {466, y + 58}, {334, y + 58}}, flow, kHeat);
        }
        pen.Line({{258, 28}, {258, 236}}, 1.0, kOff);
        pen.Layer();

        pen.Text(10, 28, "HYDRAULICS", 10, kCream);
        for (std::size_t pump = 0; pump < 2; ++pump) {
            const bool works = ship.Pressure().PumpWorks(pump);
            pen.Box(10, pumpY[pump] - 20, 74, 40, works && electric > 0.0 ? kOil : kFault);
            pen.Text(16, pumpY[pump] - 15, std::format("PUMP {}", pump + 1), 10, kCream);
            pen.Text(16, pumpY[pump] + 1, !works ? "BROKEN" : electric > 0.0 ? std::format("POWER {:.0f}%", 100.0 * electric) : "NO POWER", 9,
                     works && electric > 0.0 ? kDim : kFault);
        }
        pen.Box(122, 60, 38, 106, open ? kOil : kFault);
        pen.Fill(124, 62 + 102 * (1.0 - pressure), 34, 102 * pressure, {112, 78, 40, 255});
        pen.Layer();
        pen.Middle(141, 106, std::format("{:.0f}%", 100.0 * pressure), 13, kBright);
        pen.Middle(141, 170, "PRESSURE", 9, kDim);
        pen.Box(178, 88, 72, 50, open ? kOil : kFault);
        pen.Text(184, 94, turret ? "BRAKE" : "GUN", 10, kCream);
        pen.Text(184, 110, turret ? open ? "HELD OPEN" : "DOWN" : open ? "CAN MOVE" : "SLOW", 10, open ? kBright : kFault);
        pen.Text(10, 200, turret ? "PRESSURE KEEPS THE BRAKE OPEN." : "PRESSURE TURNS AND RAISES THE GUN.", 9, kDim);
        // The pumps are essential loads, with a reserve of their own.
        const bool alone = network && ship.LoadOf(ShipLoad::Essential).reserveWatts > 0.0;
        pen.Text(10, 212, electric <= 0.0 ? "NO PUMP RUNS, SO IT ONLY FALLS." :
                 alone ? std::format("THE PUMPS LIVE ON THEIR RESERVE: {:.0f}%", 100.0 * ship.LoadOf(ShipLoad::Essential).Charge()) :
                 "THE PUMPS KEEP IT FULL.", 9, electric <= 0.0 || alone ? kReserve : kDim);

        pen.Text(268, 28, ship.Cooling().Joined() ? "COOLANT, LOOPS JOINED" : "COOLANT", 10, kCream);
        for (std::size_t loop = 0; loop < 2; ++loop) {
            const auto& each = ship.Cooling().LoopAt(loop);
            const double y = 48 + 92.0 * loop, power = supply(loop == 0 ? ShipLoad::CoolingA : ShipLoad::CoolingB);
            const bool dead = !each.pumpWorks || (power <= 0.0 && each.share > 0.0);
            const bool mine = turret && index % 2 == loop;
            pen.Box(268, y, 66, 70, dead ? kFault : kCold);
            pen.Text(274, y + 5, std::format("PUMP {}", loop == 0 ? "A" : "B"), 10, kCream);
            pen.Text(274, y + 21, std::format("FLOW {:.0f}%", 100.0 * each.Flow()), 9, kBright);
            pen.Text(274, y + 33, !each.pumpWorks ? "BROKEN" : dead ? "NO POWER" : each.share <= 0.0 ? "RESTING" : std::format("POWER {:.0f}%", 100.0 * power), 9, dead ? kFault : kDim);
            pen.Text(274, y + 50, std::format("{:.0f}°C", each.circuit.temperature), 12, kBright);
            pen.Box(430, y, 74, 32, mine ? kDc : kOff);
            pen.Text(436, y + 4, loop == 0 ? "RIGHT GUNS" : "LEFT GUNS", 9, mine ? kBright : kDim);
            pen.Text(436, y + 17, "TAKES HEAT", 9, kDim);
            pen.Middle(398, y + 63, "RADIATORS", 9, kDim);
        }
    }

private:
    static constexpr pxColorRgba kBright{232, 240, 244}, kCream{246, 230, 196}, kDim{136, 166, 176}, kOff{52, 72, 80};
    static constexpr pxColorRgba kDc{150, 232, 208}, kAc{132, 188, 255}, kReserve{255, 194, 92}, kFault{255, 112, 92};
    static constexpr pxColorRgba kHeat{244, 140, 84}, kCold{112, 206, 244}, kOil{226, 172, 104}, kShip{96, 124, 148}, kInjectionFull{176, 132, 66};
    static constexpr double kBusScale = 1.5; // where the bar of a bus ends, as its gauge does

    static std::string Terawatts(double watts) { return std::format("{:.2f}", watts / 1e12); }
    // Meganewton-metres, with a thousand of them as a giganewton-metre and so on, in three figures.
    static std::string Newtons(double torque) {
        constexpr std::array<std::pair<double, const char*>, 3> units{{{1e12, "TNm"}, {1e9, "GNm"}, {1e6, "MNm"}}};
        for (const auto& [size, name] : units) if (torque >= size) return std::format("{:.{}f} {}", torque / size, torque >= 100 * size ? 0 : 1, name);
        return "0";
    }

    static double Through(const Load& load, std::size_t bus) {
        double watts = 0.0;
        for (std::size_t feed = 0; feed < std::min(load.feeds.size(), load.feedWatts.size()); ++feed)
            if (load.feeds[feed] == bus) watts += load.feedWatts[feed];
        return watts;
    }

    // What else hangs on a bus.
    static std::string Others(const ShipSimulation& ship, std::size_t own, std::size_t bus) {
        const auto& power = ship.Power();
        std::string text;
        const auto add = [&](const char* name, double watts, bool out) {
            text += std::format("{}{} {}", text.empty() ? "" : "   ", name, out ? "OUT" : Terawatts(watts));
        };
        const auto single = [&](const char* name, ShipLoad which) {
            const auto& load = ship.LoadOf(which);
            if (std::ranges::find(load.feeds, bus) != load.feeds.end()) add(name, Through(load, bus), load.demandWatts > 0.0 && load.Fraction() <= 0.0);
        };
        single("RADAR", ShipLoad::Radar);
        single("COOLING", bus == 0 ? ShipLoad::CoolingA : ShipLoad::CoolingB);
        single("HULL", ShipLoad::HullServices);
        single("ESSENTIAL", ShipLoad::Essential);
        double guns = 0.0;
        for (std::size_t each = 0; each < power.LoadCount(); ++each) {
            const bool station = each < kMountCount || each >= static_cast<std::size_t>(ShipLoad::Injection);
            const bool injection = own < kMountCount && each == static_cast<std::size_t>(ShipLoad::Injection) + own;
            if (station && each != own && !injection) guns += Through(power.LoadAt(each), bus);
        }
        add("OTHERS", guns, false);
        return text;
    }

    // Draws on a sheet of 512 by 243, whatever the size of the screen.
    class Pen {
    public:
        Pen(pixie::ScreenCanvas& screen, const Area& area, double time)
            : screen_(screen), origin_(area.origin), scale_(std::min(area.size.x / 512.0, area.size.y / 243.0)), time_(time) {}

        void Layer() { screen_.FlushLayer(); }
        void Title(std::string_view name, Station station) {
            constexpr std::array stations{"MAIN RIGHT", "MAIN LEFT", "FRONT RIGHT", "FRONT LEFT", "REAR", "TOP"};
            Text(10, 5, std::format("{}   {}", name, stations[static_cast<std::size_t>(station)]), 12, kCream);
            Fill(8, 22, 496, 1, kOff);
        }
        void Text(double x, double y, std::string_view text, double size, pxColorRgba color) {
            screen_.Text(text, At({x, y}), Style(size, color));
        }
        void Right(double x, double y, std::string_view text, double size, pxColorRgba color) {
            const auto style = Style(size, color);
            screen_.Text(text, At({x, y}) - pxVec2{screen_.MeasureText(text, style).x, 0.0}, style);
        }
        void Middle(double x, double y, std::string_view text, double size, pxColorRgba color) {
            const auto style = Style(size, color);
            screen_.Text(text, At({x, y}) - pxVec2{0.5 * screen_.MeasureText(text, style).x, 0.0}, style);
        }
        void Fill(double x, double y, double width, double height, pxColorRgba color) {
            if (width > 0.0 && height > 0.0) screen_.Rect(At({x, y}), pxVec2{width, height} * scale_, color);
        }
        void Box(double x, double y, double width, double height, pxColorRgba edge) {
            Fill(x, y, width, height, edge);
            screen_.FlushLayer();
            Fill(x + 1.2, y + 1.2, width - 2.4, height - 2.4, {16, 28, 38, 255});
        }
        // Parts of a whole, side by side, each from 0 to 1.
        void Bar(double x, double y, double width, double height, const std::vector<std::pair<double, pxColorRgba>>& parts) {
            screen_.FlushLayer();
            Fill(x, y, width, height, {34, 50, 60, 255});
            screen_.FlushLayer();
            double left = 0.0;
            for (const auto& [share, color] : parts) {
                const double fits = std::clamp(share, 0.0, 1.0 - left);
                Fill(x + left * width, y, fits * width, height, color);
                left += fits;
            }
        }
        void Dot(pxVec2 center, double radius, pxColorRgba color) { screen_.Circle(At(center), radius * scale_, color); }
        void Line(const std::vector<pxVec2>& points, double width, pxColorRgba color) {
            std::vector<pxPoint> path;
            for (const auto& point : points) path.push_back(At(point));
            screen_.Path(path, width * scale_, color);
        }
        // A line that carries `share` of a bus, or of what its own drawing calls full. Its marks run the way the power goes.
        void Flow(const std::vector<pxVec2>& points, double share, pxColorRgba color) {
            const bool live = share > 1e-4;
            const double width = live ? 2.0 + 5.0 * std::sqrt(std::min(1.0, share)) : 1.0;
            const pxColorRgba quiet{static_cast<unsigned char>(color.r / 3), static_cast<unsigned char>(color.g / 3), static_cast<unsigned char>(color.b / 3), 255};
            Line(points, width, live ? quiet : kOff);
            if (!live) return;
            double length = 0.0;
            for (std::size_t each = 1; each < points.size(); ++each) length += glm::length(points[each] - points[each - 1]);
            constexpr double gap = 13.0, mark = 6.0, speed = 34.0;
            for (double from = std::fmod(time_ * speed, gap) - gap; from < length; from += gap) {
                const double start = std::max(0.0, from), end = std::min(length, from + mark);
                if (end - start > 0.5) Line(Cut(points, start, end), width, color);
            }
        }
        void Consumer(double y, std::string_view name, double watts, std::string_view first, std::string_view second) {
            Box(362, y, 142, 50, watts > 0.0 ? kAc : kOff);
            Text(370, y + 5, name, 11, kCream);
            Right(498, y + 4, std::format("{} TW", Terawatts(watts)), 13, kBright);
            Text(370, y + 22, first, 9, kDim);
            Text(370, y + 34, second, 9, kBright);
        }
        void Stage(double x, double width, std::string_view name, std::string_view value, std::string_view detail, pxColorRgba edge) {
            Box(x, 30, width, 52, edge);
            Middle(x + 0.5 * width, 34, name, 9, kDim);
            Middle(x + 0.5 * width, 46, value, 14, kBright);
            Middle(x + 0.5 * width, 66, detail, 9, kCream);
        }

    private:
        static std::vector<pxVec2> Cut(const std::vector<pxVec2>& points, double from, double to) {
            std::vector<pxVec2> part;
            double passed = 0.0;
            for (std::size_t each = 1; each < points.size(); ++each) {
                const auto step = points[each] - points[each - 1];
                const double length = glm::length(step);
                if (length > 0.0 && passed + length > from && passed < to) {
                    if (part.empty()) part.push_back(points[each - 1] + step * std::max(0.0, (from - passed) / length));
                    part.push_back(points[each - 1] + step * std::min(1.0, (to - passed) / length));
                }
                passed += length;
            }
            return part;
        }
        pxPoint At(pxVec2 point) const { return origin_ + point * scale_; }
        pixie::TextStyle Style(double size, pxColorRgba color) const { return {"fonts/inter-regular.ttf", std::max(7.0, size * scale_), color}; }

        pixie::ScreenCanvas& screen_;
        pxPoint origin_;
        double scale_;
        double time_;
    };
};

} // namespace titan
