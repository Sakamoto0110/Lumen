// The delivered console, in the operator's hands: every part of it is found with a ray, used, and has to move and reach
// the ship. It needs the model, and no window.

#include "Bench.hpp"
#include "ScreenStatic.hpp"
#include "TitanAssetData.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using titan::Bench;
using titan::BenchModel;
using titan::BenchWiring;
using titan::Station;
using Kind = BenchModel::Kind;

constexpr double kStep = 1.0 / 60.0;
int failures = 0;

void Check(bool condition, const std::string& message) {
    if (condition) return;
    std::cout << "FAIL " << message << '\n';
    ++failures;
}

struct Console {
    explicit Console(const BenchModel& model) {
        const titan::AxisSetup axis{titan_asset::kTraverseMassKg, titan_asset::kTraverseInertia, titan_asset::kTraversePowerWatts,
                                    titan_asset::kTraverseTorque, 188.0, titan_asset::kTurretReduction, 0.8, -180, 180};
        const titan::MountSetup main{axis, axis, {}, {3, 6, 1800}};
        titan::ShipSetup setup{{main, main, main, main}, 0.007};
        titan::AddTwoDistributors(setup);
        ship.Reset(setup, {});
        for (const auto gun : {Station::RearGun, Station::TopGun}) {
            ship.ConfigureGun(gun, {-30, 30, 2, 40, 5, -5, 50});
            ship.Submit(titan::ToggleGunInstallation{gun});
        }
        bench.Load(model);
        Run(1.0);
    }
    void Run(double seconds, const BenchWiring::Hand& hand = {}) {
        for (int step = 0; step < std::max(1L, std::lround(seconds / kStep)); ++step) {
            ship.Step(bench.Wiring().Orders(hand, ship), kStep);
            bench.Wiring().Watch(ship);
            bench.Update(ship, hand, kStep);
        }
    }
    // From the operator's eye to the part, wherever the part is now.
    pixie::Ray3D RayTo(const pxVec3& point) const {
        const auto eye = bench.Model().Eye()->position;
        return {eye, glm::normalize(point - eye)};
    }
    // Points at a control: at its middle, and at places around it when something else is in front.
    bool Aim(const BenchModel::Control& control) {
        const auto& model = bench.Model();
        for (std::size_t node = 0; node < model.Asset().nodes.size(); ++node) {
            const auto mesh = model.Asset().nodes[node].mesh;
            if (!mesh || !model.Shown(node) || !model.PartOf(node, control.node)) continue;
            for (const auto& part : model.Asset().meshes[*mesh]) {
                const auto count = part.mesh.vertices.size();
                for (std::size_t index = 0; index < count; index += std::max<std::size_t>(1, count / 60)) {
                    bench.Point(RayTo(pxVec3(model.Transform(node) * pxVec4(pxVec3(part.mesh.vertices[index].position), 1.0))));
                    if (bench.Pointed(control.node) && bench.OnControl()) return true;
                }
            }
        }
        return false;
    }

    titan::ShipSimulation ship;
    Bench bench;
};

double Moved(const pxMat4& a, const pxMat4& b) {
    double most = 0.0;
    for (int column = 0; column < 4; ++column) for (int row = 0; row < 4; ++row) most = std::max(most, std::abs(a[column][row] - b[column][row]));
    return most;
}

void CheckNames(const BenchModel& model) {
    std::set<std::string_view> known;
    for (const auto& names : {BenchWiring::Switches(), BenchWiring::Dials(), BenchWiring::Pushes()}) known.insert(names.begin(), names.end());
    for (const auto* name : {"aim", "aim_counter", "fire", "hat_contact", "hat_camera"}) known.insert(name);
    std::set<std::string_view> found;
    for (const auto& control : model.Controls()) {
        const auto plain = std::string_view(control.id).substr(0, control.id.find("__"));
        Check(known.contains(plain), control.id + " is on the model and does nothing");
        found.insert(plain);
        const auto positions = BenchWiring::Positions(control.id);
        for (const auto& position : control.positions)
            Check(std::ranges::find(positions, position.name) != positions.end(), control.id + " has an unknown position " + position.name);
        Check(control.positions.size() == positions.size(), control.id + " has too few positions");
    }
    for (const auto name : known) Check(found.contains(name), std::string(name) + " is not on the model");
    for (const auto name : BenchWiring::Gauges())
        Check(std::ranges::find(model.Needles(), name, &BenchModel::Needle::id) != model.Needles().end(), std::string(name) + " has no needle");
    for (const auto name : BenchWiring::Lamps())
        Check(std::ranges::find(model.Lamps(), name, &BenchModel::Lamp::id) != model.Lamps().end(), std::string(name) + " has no lamp");
}

// What a part turns must stay where its axis is, and the part has to be drawn where the ray finds it.
void CheckEveryControl(const BenchModel& model) {
    int seen = 0;
    for (const auto& control : model.Controls()) {
        Console console(model);
        auto& bench = console.bench;
        const auto& own = *bench.Model().Find(control.id);
        if (control.id == "weapon_extend") console.bench.Wiring().Select(Station::TopGun);
        console.Run(1.0);
        // A cover over it is opened first, as a player would.
        if (!control.guard.empty()) {
            const auto* cover = bench.Model().Find(control.guard);
            Check(cover != nullptr, control.id + " has a cover that is not there");
            if (cover) {
                Check(console.Aim(*cover), control.guard + " cannot be reached from the seat");
                bench.Press(console.ship);
                bench.Release();
                console.Run(1.0);
                Check(!bench.Wiring().Covered(control.id), control.guard + " did not open");
            }
        }
        const bool reached = console.Aim(own);
        // The trigger is behind the grip: a finger finds it, and the space bar.
        if (control.id == "fire") {
            const auto rest = bench.Model().Transform(own.node);
            console.Run(1.0, {.fire = true});
            Check(Moved(rest, bench.Model().Transform(own.node)) > 1e-4, "the trigger does not move");
            continue;
        }
        Check(reached, control.id + " cannot be reached from the seat");
        if (!reached) continue;
        ++seen;
        const auto rest = bench.Model().Transform(own.node);
        const auto before = std::string(bench.Wiring().Position(control.id, console.ship));
        const auto value = bench.Wiring().Value(control.id, console.ship);
        Check(!bench.Label(console.ship).empty(), control.id + " has no label");
        const bool works = bench.Wiring().Works(control.id, console.ship);

        if (control.kind == Kind::Dial || control.kind == Kind::Roller) {
            const bool top = value && *value > 0.5;
            for (int notch = 0; notch < 4; ++notch) {
                Check(bench.Wheel(top ? -1.0 : 1.0, false, console.ship), control.id + " does not take the wheel");
                console.Run(kStep);
            }
            console.Run(1.0);
            Check(bench.Wiring().Value(control.id, console.ship) != value, control.id + " did not change with the wheel");
            Check(Moved(rest, bench.Model().Transform(own.node)) > 1e-3, control.id + " did not turn");
        } else if (control.kind == Kind::Stick) {
            bench.Press(console.ship);
            bench.Drag({120, -80}, console.ship);
            const auto hand = bench.Hand();
            console.Run(1.0, hand);
            const auto tip = [&](const pxMat4& at) { return pxVec3(at * pxVec4(0, 0.15, 0, 1)); };
            const auto lean = tip(bench.Model().Transform(own.node)) - tip(rest);
            Check(lean.x > 0.005 && lean.z < -0.005, control.id + " does not lean right and away with the mouse");
            if (control.id == "aim") Check(hand.traverse == 1 && hand.elevation == 1, "the right stick does not aim");
            else Check(bench.Wiring().Counter().traverse > 0.5 && bench.Wiring().Counter().elevation > 0.3, "the left stick does not push");
            bench.Release();
            console.Run(1.0);
            const double left = Moved(rest, bench.Model().Transform(own.node));
            Check(control.id == "aim" ? left < 1e-3 : left > 1e-2, control.id + " does not come back, or did not stay");
        } else {
            bench.Press(console.ship);
            console.Run(0.6);
            const double moved = Moved(rest, bench.Model().Transform(own.node));
            const bool lever = control.kind == Kind::Switch || control.kind == Kind::Cover;
            if (works && !(control.id == "lock_mode")) Check(moved > 1e-4, control.id + " did not move when used");
            if (lever && works && control.id != "lock_mode")
                Check(bench.Wiring().Position(control.id, console.ship) != before, control.id + " did not change with a click");
            if (control.id == "camera_mag")
                Check(before == "mag_1" && bench.Wiring().CameraMag() == 10, "The first MAG click did not advance from 1x to 10x");
            bench.Release();
            console.Run(0.6);
            if (!lever) Check(Moved(rest, bench.Model().Transform(own.node)) < 1e-4, control.id + " did not come back");
            // The wheel steps through a switch, one place at a time, and stops at its ends.
            if (control.kind == Kind::Switch && works && control.id != "lock_mode") {
                std::set<std::string> places;
                for (const double way : {1.0, -1.0}) {
                    for (std::size_t notch = 0; notch <= control.positions.size(); ++notch) {
                        if (!console.Aim(own)) break;
                        Check(bench.Wheel(way, false, console.ship), control.id + " did not take the wheel");
                        // Out of the station it was on, a control may stop working. It has made its point.
                        if (!bench.Wiring().Works(control.id, console.ship)) break;
                        console.Run(0.4);
                        places.insert(std::string(bench.Wiring().Position(control.id, console.ship)));
                    }
                    if (control.id == "camera_mag")
                        Check(bench.Wiring().CameraMag() == (way > 0.0 ? 300 : 1), "The MAG wheel did not stop at its end");
                }
                const bool resets = control.id.starts_with("distributor_");
                Check(places.size() == control.positions.size() - (resets ? 1 : 0), control.id + " does not reach every place with the wheel");
            }
        }
    }
    std::cout << seen << " controls reached and used from the seat\n";
}

void CheckNeedlesAndLamps(const BenchModel& model) {
    Console console(model);
    auto& bench = console.bench;
    std::vector<pxMat4> rest;
    for (const auto& needle : bench.Model().Needles()) rest.push_back(bench.Model().Transform(needle.node));
    // A needle at the top of its scale is not where it is at the bottom, and it turns around its own origin.
    for (std::size_t index = 0; index < model.Needles().size(); ++index) {
        auto copy = model;
        const auto& needle = copy.Needles()[index];
        copy.Move(needle.node, needle.axis, needle.axis.low);
        copy.Update();
        const auto low = copy.Transform(needle.node);
        copy.Move(needle.node, needle.axis, needle.axis.high);
        copy.Update();
        const auto high = copy.Transform(needle.node);
        Check(glm::length(pxVec3(low[3]) - pxVec3(high[3])) < 1e-9 && Moved(low, high) > 0.5, needle.id + " does not swing around its axis");
    }
    console.ship.Submit(titan::FailDistributor{0});
    console.Run(3.0, {.traverse = 1});
    const auto lit = [&](std::string_view id) {
        const auto& lamps = bench.Model().Lamps();
        const auto lamp = std::ranges::find(lamps, id, &BenchModel::Lamp::id);
        return lamp != lamps.end() && std::ranges::any_of(lamp->lit, [&](const auto& way) { return bench.Model().Shown(way.second); });
    };
    Check(lit("lamp_tripped_a") && !lit("lamp_tripped_b") && lit("lamp_tie_closed") && lit("master_caution"), "the lamps do not show the fault");
    int moved = 0;
    for (std::size_t index = 0; index < rest.size(); ++index)
        moved += Moved(rest[index], bench.Model().Transform(bench.Model().Needles()[index].node)) > 1e-3;
    Check(moved >= 5, "the needles do not follow the ship");
}

void CheckScreens(const BenchModel& model) {
    Console console(model);
    for (const auto& screen : console.bench.Model().Screens()) {
        const auto& at = screen.node.modelTransform;
        const pxVec3 center(at[3]);
        const pxVec3 out = glm::normalize(pxVec3(at * pxVec4(0, 1, 0, 0))), up = glm::normalize(pxVec3(at * pxVec4(0, 0, -1, 0)));
        const pxVec3 right = glm::normalize(pxVec3(at * pxVec4(1, 0, 0, 0)));
        const auto toEye = glm::normalize(console.bench.Model().Eye()->position - center);
        Check(glm::dot(out, toEye) > 0.25, screen.node.id + " does not face the operator");
        Check(up.y > 0.3, screen.node.id + " is upside down");
        // Left and right as the operator sees them.
        Check(glm::dot(right, glm::cross(pxVec3{0, 1, 0}, toEye)) > 0.5, screen.node.id + " is mirrored");
        console.bench.Point(console.RayTo(center + right * screen.widthMeters * 0.25));
        const auto touched = console.bench.OnScreen();
        Check(touched && touched->first == screen.node.id && std::abs(touched->second.x - 0.75) < 0.01, screen.node.id + " cannot be pointed at");
    }
}

// The bus's page, on a side screen and on a quarter of the main one: every slider under a cursor, a crosshair and the wheel.
void CheckBusPage(const BenchModel& model) {
    using titan::BusPage;
    const auto dials = BenchWiring::ScreenDials();
    Check(dials.size() == BusPage::kRows.size(), "a dial of the bus has no slider");
    for (const auto& row : BusPage::kRows) Check(std::ranges::find(dials, row.control) != dials.end(), std::string(row.control) + " does nothing");
    for (const bool split : {false, true}) {
        Console console(model);
        auto& bench = console.bench;
        const std::string where = split ? " on the main screen" : " on the side screen";
        if (split) {
            bench.Wiring().Push("display_main_layout", console.ship);
            for (int quarter = 0; quarter < 3; ++quarter) bench.Wiring().Push("display_main_quarter", console.ship);
            bench.Wiring().Put("display_page_main", "log_weapons", console.ship);
        }
        const auto screen = std::ranges::find(bench.Model().Screens(), std::string(split ? "display_main" : "display_2"),
                                              [](const auto& each) { return each.node.id; });
        const auto& at = screen->node.modelTransform;
        const pxVec3 right = glm::normalize(pxVec3(at * pxVec4(1, 0, 0, 0))), up = glm::normalize(pxVec3(at * pxVec4(0, 0, -1, 0)));
        const auto point = [&](double x, double y) {
            const double aspect = screen->widthMeters / screen->heightMeters;
            const auto whole = BusPage::OnSheet({1.0, 1.0}, aspect);
            pxVec2 uv{x / whole.x, y / whole.y};
            if (split) uv = 0.5 * uv + pxVec2{0.5, 0.5};
            bench.Point(console.RayTo(pxVec3(at[3]) + right * ((uv.x - 0.5) * screen->widthMeters) + up * ((0.5 - uv.y) * screen->heightMeters)));
        };
        const auto factor = [&](std::string_view control) { return BenchWiring::BusFactorOf(control, console.ship); };
        for (const auto& row : BusPage::kRows) {
            const auto name = std::string(row.control) + where;
            point(BusPage::X(4.0), row.y);
            Check(bench.OnControl() && !bench.Label(console.ship).empty(), name + " cannot be pointed at");
            bench.Press(console.ship);
            console.Run(kStep);
            Check(std::abs(factor(row.control) - 4.0) < 0.01, name + " did not go where it was clicked");
            // The cursor moves over the glass.
            point(BusPage::X(9.0), row.y + (row.y < 120.0 ? 60.0 : -60.0));
            bench.Drag({40, 0}, console.ship);
            console.Run(kStep);
            Check(std::abs(factor(row.control) - 9.0) < 0.01, name + " did not follow the cursor");
            // The crosshair stays where it is, and the mouse moves.
            bench.Drag({10, 0}, console.ship);
            console.Run(kStep);
            Check(factor(row.control) < 8.5, name + " did not follow the mouse under the crosshair");
            // Off the glass, it stays where it was left.
            const double left = factor(row.control);
            bench.Point(std::nullopt);
            bench.Drag({90, 0}, console.ship);
            console.Run(kStep);
            Check(factor(row.control) == left, name + " moved with the cursor off the screen");
            bench.Release();
            point(BusPage::X(9.0), row.y);
            const double before = factor(row.control);
            Check(bench.Wheel(1.0, false, console.ship), name + " does not take the wheel");
            console.Run(kStep);
            Check(factor(row.control) > before, name + " did not turn with the wheel");
            if (&row == &BusPage::kRows.front()) continue;
            // Its box sends it back to follow the release, and takes it out again without a jump.
            point(BusPage::kBox + 10.0, row.y);
            bench.Press(console.ship);
            bench.Release();
            console.Run(kStep);
            Check(!bench.Wiring().Value(row.control, console.ship) && factor(row.control) == factor("bus_release"), name + " does not follow the release");
            bench.Press(console.ship);
            bench.Release();
            console.Run(kStep);
            Check(bench.Wiring().Value(row.control, console.ship) && std::abs(factor(row.control) - factor("bus_release")) < 1e-9, name + " jumped");
            // One notch below nothing it follows again.
            for (int notch = 0; notch < 30 && bench.Wiring().Value(row.control, console.ship); ++notch) {
                bench.Wheel(-1.0, false, console.ship);
                console.Run(kStep);
            }
            Check(!bench.Wiring().Value(row.control, console.ship), name + " never follows again with the wheel");
        }
        // Off the sliders, and on another page, there is nothing to hold.
        point(60.0, 70.0);
        Check(!bench.OnControl(), "an empty place of the bus's page can be held");
        point(BusPage::X(4.0), BusPage::kRows[0].y);
        bench.Wiring().Put(split ? "display_page_main" : "display_page_2", "log_power", console.ship);
        Check(!bench.OnControl(), "the sliders are still there under another page");
    }
}

// Without the buses the screens fail now and then, each at its own time, and always come back.
void CheckStatic() {
    constexpr std::array<std::string_view, 9> faces{"radar", "thermal", "limit_line", "display_main", "display_1", "display_2",
                                                    "display_3", "display_4", "display_5"};
    titan::ScreenStatic screens;
    const auto clear = [&] { return std::ranges::all_of(faces, [&](std::string_view face) { return screens.Of(face).Clear(); }); };
    bool quiet = true;
    for (int step = 0; step < 60 * 120; ++step) { screens.Step(true, 1.0, kStep); quiet = quiet && clear(); }
    Check(quiet, "A screen failed with the buses alive");
    for (int step = 0; step < 60 * 5; ++step) { screens.Step(false, 1.0, kStep); quiet = quiet && clear(); }
    Check(quiet, "A screen failed as soon as the buses went");

    std::array<std::vector<double>, faces.size()> began;
    std::array<double, faces.size()> shown{};
    std::array<bool, faces.size()> failing{}, noisy{};
    constexpr double watched = 600.0;
    for (int step = 0; step < std::lround(watched / kStep); ++step) {
        screens.Step(false, 1.0, kStep);
        for (std::size_t face = 0; face < faces.size(); ++face) {
            const auto look = screens.Of(faces[face]);
            if (look.Clear()) shown[face] += kStep;
            else if (!failing[face] && (began[face].empty() || step * kStep - began[face].back() > 2.0)) began[face].push_back(step * kStep);
            failing[face] = !look.Clear();
            noisy[face] = noisy[face] || look.noise > 0.0;
        }
    }
    std::set<double> first;
    for (std::size_t face = 0; face < faces.size(); ++face) {
        Check(noisy[face] && began[face].size() >= 10, "A screen without the buses never shows static");
        Check(shown[face] > 0.9 * watched, "A screen fails for too long to be read");
        first.insert(began[face].front());
        double shortest = watched, longest = 0.0;
        for (std::size_t each = 1; each < began[face].size(); ++each) {
            const double gap = began[face][each] - began[face][each - 1];
            shortest = std::min(shortest, gap);
            longest = std::max(longest, gap);
        }
        Check(longest > 1.5 * shortest, "The screens fail at a fixed pace");
    }
    Check(first.size() == faces.size(), "Two screens fail together");
    screens.Step(true, 1.0, kStep);
    Check(clear(), "The buses came back and a screen is still failing");
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::string error;
    const auto model = BenchModel::Load(argv[1], error);
    if (!model) {
        std::cout << "Could not read the console: " << error << '\n';
        return 1;
    }
    Check(model->Eye() && model->Stand(), "there is no seat");
    if (!model->Eye()) return 1;
    std::size_t painted = 0, points = 0;
    for (std::size_t mesh = 0; mesh < model->Asset().meshes.size(); ++mesh) {
        for (std::size_t part = 0; part < model->Asset().meshes[mesh].size(); ++part) {
            const auto shades = model->Shades(mesh, part);
            const auto count = model->Asset().meshes[mesh][part].mesh.vertices.size();
            Check(shades.empty() || shades.size() == count, "the painted shading does not match its mesh");
            painted += shades.size();
            points += count;
        }
    }
    Check(painted > points / 2, "most of the console has no painted shading");
    CheckNames(*model);
    CheckScreens(*model);
    CheckBusPage(*model);
    CheckNeedlesAndLamps(*model);
    CheckEveryControl(*model);
    CheckStatic();
    std::cout << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
