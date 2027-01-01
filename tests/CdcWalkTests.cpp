// Walks a person-sized capsule through the CDC's collision mesh with the SDK's character motor.
// It checks the export from assets/cdc_room, not the game's own walking code.
// Coordinates are the room's: metres, +Y up, the front of the ship at +X and its right side at +Z. Points give the height of the feet.

#include "pixie/runtime/CharacterMotor3D.hpp"
#include "pixie/runtime/StaticModel3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace pixie;

namespace {

constexpr double kRadius = 0.30; // the size agreed for the game's player
constexpr double kHeight = 1.80;
constexpr double kFrame = 1.0 / 60;
const pxVec3 kEntry{15.25, 4, 0};

int failures = 0;

void Report(bool passed, const std::string& name, pxVec3 feet) {
    std::printf("%s %s: feet at (%.2f %.2f %.2f)\n", passed ? "ok  " : "FAIL", name.c_str(), feet.x, feet.y, feet.z);
    failures += !passed;
}

class Walker {
public:
    Walker(const CollisionWorld3D& world, pxVec3 feet) : world_(world) {
        motor_.capsule.radius = kRadius;
        motor_.capsule.halfSegment = kHeight / 2 - kRadius;
        state_.position = feet + pxVec3(0, kHeight / 2 + 0.02, 0);
        Walk({0, 0, 0}, 1);
    }

    pxVec3 Feet() const { return state_.position - pxVec3(0, kHeight / 2, 0); }
    double HighestInTheAir() const { return highest_; }

    void Walk(pxVec3 velocity, double seconds) {
        for (int i = 0; i < seconds / kFrame; ++i) Step(velocity);
    }

    bool To(pxVec3 point) {
        for (int i = 0; i < 60 / kFrame; ++i) {
            const pxVec3 way(point.x - state_.position.x, 0, point.z - state_.position.z);
            const double left = std::hypot(way.x, way.z);
            if (left < 0.05) return std::abs(Feet().y - point.y) < 0.06;
            Step(way * (std::min(1.6, left / kFrame) / left));
        }
        return false;
    }

private:
    void Step(pxVec3 velocity) {
        state_ = MoveCharacter3D(world_, motor_, state_, velocity, kFrame);
        Ray3D down;
        down.origin = state_.position;
        down.direction = {0, -1, 0};
        const auto floor = world_.Raycast(down, 20);
        const double gap = (floor ? floor->distance : 20) - kHeight / 2;
        frames_ = gap > 0.3 ? frames_ + 1 : 0;
        if (frames_ > 6) highest_ = std::max(highest_, gap);
    }

    const CollisionWorld3D& world_;
    CharacterMotor3D motor_;
    CharacterMotion3D state_;
    double highest_ = 0;
    int frames_ = 0;
};

void Route(const CollisionWorld3D& world, const std::string& name, const std::vector<pxVec3>& points) {
    Walker walker(world, kEntry);
    bool passed = true;
    for (const auto& point : points) passed = passed && walker.To(point);
    Report(passed && walker.HighestInTheAir() == 0, name, walker.Feet());
}

// Walks against something for five seconds and must end inside the given rectangle, on the same floor.
void Blocked(const CollisionWorld3D& world, const std::string& name, pxVec3 start, pxVec3 direction,
             double minX, double maxX, double minZ, double maxZ) {
    Walker walker(world, start);
    walker.Walk(direction * 4.0, 5);
    const auto feet = walker.Feet();
    Report(feet.x > minX && feet.x < maxX && feet.z > minZ && feet.z < maxZ && std::abs(feet.y - start.y) < 0.06,
           name, feet);
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::puts("Usage: LumenCdcWalkTests cdc-room-collision.glb");
        return 2;
    }
    std::string error;
    const auto model = LoadStaticGlb(argv[1], error);
    if (!model) {
        std::printf("Could not load the collision mesh: %s\n", error.c_str());
        return 2;
    }
    CollisionWorld3D world;
    for (const auto& part : model->parts) {
        if (!world.AddStaticMesh(part.mesh)) {
            std::puts("Invalid collision mesh");
            return 2;
        }
    }

    // The diagonal stairs, at the front on the right (side 1) and at the back on the left (side -1). The two are the same, turned half
    // around the room. From the second floor up, around the whole third floor, down past the second to the first, and back up.
    const std::vector<pxVec3> alongTheRight{{14, 4, 0}, {13, 4, 8.7}, {-13, 4, 8.7}};
    for (const double side : {1.0, -1.0}) {
        auto route = side > 0 ? std::vector<pxVec3>{{14, 4, 0}} : alongTheRight;
        if (side < 0) route.insert(route.end(), {{-15.2, 4, 5}, {-15.2, 4, -6}});
        for (const pxVec3 point : {
                 pxVec3{14, 4, 7.3}, {5.48, 8, 7.3}, {5.48, 8, 8.7}, {2.3, 8, 8.7}, {2, 8, 7.2}, {-2, 8, 7.2}, {-2.3, 8, 8.7},
                 {-12.9, 8, 8.7}, {-13.2, 8, 9.8}, {-12.9, 8, 8.7}, {-12.9, 8, -8.7}, {-2.3, 8, -8.7}, {-2, 8, -7.2}, {2, 8, -7.2},
                 {2.3, 8, -8.7}, {12.9, 8, -8.7}, {12.9, 8, 8.7}, {5.48, 8, 8.7}, {5.48, 8, 7.3}, {14, 4, 7.3}, {13, 4, 8.7},
                 {5.48, 4, 8.7}, {5.48, 4, 7.3}, {12.9, 0, 7.3}, {12.9, 0, 5}, {12.9, 0, 7.3}, {5.48, 4, 7.3}, {5.48, 4, 8.7}})
            route.push_back({point.x * side, point.y, point.z * side});
        Route(world, side > 0 ? "front stairs, every floor and back" : "back stairs, every floor and back", route);
    }
    Route(world, "around the second floor",
          {{14, 4, 0}, {13, 4, 8.7}, {-13, 4, 8.7}, {-15.2, 4, 5}, {-15.2, 4, -6}, {-13, 4, -8.7}, {13, 4, -8.7}, {14, 4, 0}});

    auto stair = alongTheRight;
    stair.insert(stair.end(), {{-12.8, 4, 4.5}, {-12.8, 4, 0}, {-6.2, 0, 0}, {-6.2, 0, 2.4}, {0, 0, 2.4}, {2.4, 0, 0}, {12, 0, 0},
                                   {2.4, 0, 0}, {0, 0, 2.4}, {-6.2, 0, 2.4}, {-6.2, 0, 0}, {-12.8, 4, 0}});
    Route(world, "down the captain's stair, past the map and back", stair);

    // Over a footbridge onto the glass ring, all the way around the map, out along his walkway, into his room and out.
    std::vector<pxVec3> ring{{14, 4, 0}, {13, 4, 8.7}, {0, 4, 8.7}, {0, 4, 6}};
    for (int i = 0; i <= 8; ++i) ring.push_back({-3.9 * std::sin(i * 0.785398163), 4, 3.9 * std::cos(i * 0.785398163)});
    ring.insert(ring.end(), {{-2.76, 4, 2.76}, {-3.35, 4, 2.02}, {-12.8, 4, 2.02}, {-15.2, 4, 2.05}, {-17.6, 4, 2.05}, {-18.2, 4, 10},
                             {-17.6, 4, 2.05}, {-15.2, 4, 2.05}});
    Route(world, "around the glass ring, into the captain's room and out", ring);
    Route(world, "across both footbridges",
          {{14, 4, 0}, {13, 4, 8.7}, {0, 4, 8.7}, {0, 4, 3.9}, {2.76, 4, 2.76}, {3.9, 4, 0}, {2.76, 4, -2.76}, {0, 4, -3.9}, {0, 4, -8.7}, {0, 4, -9.4}});

    Blocked(world, "closed entrance", kEntry, {1, 0, 0}, 15, 16, -1, 1);
    Blocked(world, "captain's window", {-14.8, 4, 7}, {-1, 0, 0}, -16, -15, 6, 8);
    Blocked(world, "second-floor railing", {14, 4, 3}, {-1, 0, 0}, 12, 13, 2, 4);
    Blocked(world, "third-floor railing", {13, 8, 0}, {-1, 0, 0}, 12, 13, -1, 1);
    Blocked(world, "outer railing of the glass ring", {2.76, 4, 2.76}, {0.7, 0, 0.7}, 2.7, 3.3, 2.7, 3.3);
    Blocked(world, "where the chair crosses over the map", {0, 4, 3.9}, {0, 0, -1}, -1, 1, 3.3, 3.9);
    Blocked(world, "firing globe", {0, 8, 7.2}, {0, 0, 1}, -1, 1, 7.7, 8.3);
    Blocked(world, "console", {0, 4, -9}, {0, 0, -1}, -0.7, 0.7, -10.4, -10);

    // Six people run at random for two minutes each. Nobody may leave the rooms or fall between floors.
    std::mt19937 random(7);
    std::uniform_real_distribution<double> angle(0, 6.283185307), hold(0.2, 3);
    const pxVec3 starts[] = {{6.5, 0, 0}, {14, 4, 0}, {-12.9, 8, 0}};
    for (int i = 0; i < 6; ++i) {
        Walker walker(world, starts[i % 3]);
        for (double time = 0; time < 120;) {
            const double heading = angle(random), seconds = hold(random);
            walker.Walk({std::cos(heading) * 4, 0, std::sin(heading) * 4}, seconds);
            time += seconds;
        }
        const auto feet = walker.Feet();
        const bool hall = std::abs(feet.x) < 16 && std::abs(feet.z) < 12;
        const bool captain = feet.x > -19.2 && feet.x < -15.9 && feet.z > 0.9 && feet.z < 11.6;
        Report((hall || captain) && feet.y > -0.05 && feet.y < 8.1 && walker.HighestInTheAir() == 0,
               "random walk " + std::to_string(i + 1), feet);
    }

    std::printf("%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
