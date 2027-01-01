#include "MainSceneFixture.hpp"
#include "BenchScreens.hpp"
#include "CdcRadar.hpp"
#include "CdcModelBindings.hpp"
#include "LoadoutMenu.hpp"
#include "Projectile3D.hpp"
#include "sim/TurretAxis.hpp"
#include "WeaponBindings.hpp"
#include "WeaponMount.hpp"

#if defined(LUMEN_HAS_EXPORTED_CDC_BINDINGS)
#include "TitanCdcBindings.hpp"
#endif
#if defined(LUMEN_HAS_CDC_WALKING)
#include "CdcView.hpp"
#endif

#include "pixie/runtime/Project.hpp"
#include "pixie/runtime/StaticModel3D.hpp"
#include "pixie/runtime/World.hpp"
#include "pixie/runtime/WorldView3D.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>

void CheckProjectiles();

namespace {

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

const pixie::StaticModelInstance3D& Model(pixie::Entity entity) {
    return entity.Get<pixie::StaticModelInstance3D>();
}

pxVec3 Position(pixie::Entity entity) {
    const auto& model = Model(entity);
    return {model.x, model.y, model.z};
}

glm::dquat Rotation(pixie::Entity entity) {
    const auto& model = Model(entity);
    return glm::dquat(glm::radians(pxVec3{model.rotationX, model.rotationY, model.rotationZ}));
}

bool SameRotation(const glm::dquat& first, const glm::dquat& second) {
    return 1.0 - std::abs(glm::dot(first, second)) < 1e-8;
}

struct PosePair {
    glm::dquat traverse;
    glm::dquat elevation;
};

struct MountPair {
    pixie::Entity traverse;
    pixie::Entity elevation;
    pxVec3 traverseOffset{};
    pxVec3 elevationOffset{};
};

class Fixture {
public:
    explicit Fixture(std::size_t mounted) : mounted_(mounted) {
        // Keep the real Bridge. This fixture supplies its own Space geometry.
        titan::tests::LoadMainScene(world_, std::filesystem::current_path());
        std::vector<pixie::Entity> replace;
        titan::scenes::EachSpaceModel(world_, [&](pixie::Entity e, const auto&) { replace.push_back(e); });
        for (auto entity : replace) world_.Destroy(entity);
        const pxVec3 origin{10.0, 20.0, 30.0};
        const glm::dquat hullRotation = glm::angleAxis(0.12, pxVec3{0.0, 0.0, 1.0});
        hull_ = AddModel("Titan", "models/titan-gen2-current.glb", origin, hullRotation);
        hull_.Add<pixie::SceneId>(pixie::SceneId{titan::scenes::kHull});

        constexpr std::array<pxVec3, 4> offsets{{{1100, 0, -920}, {1100, 0, 920},
                                                {-2775, 0, -735}, {-2775, 0, 735}}};
        for (std::size_t index = 0; index < mounted_; ++index) {
            const auto& binding = titan_asset::kWeaponBindings[index];
            const pxVec3 position = origin + hullRotation * offsets[index];
            const glm::dquat traverseRotation = hullRotation * glm::angleAxis(0.07, pxVec3{1.0, 0.0, 0.0});
            const glm::dquat elevationRotation = traverseRotation * glm::angleAxis(0.09, pxVec3{0.0, 1.0, 0.0});
            auto& pair = mounts_[index];
            pair.traverseOffset = offsets[index];
            pair.elevationOffset = {0.0, 12.0, index % 2 == 0 ? -100.0 : 100.0};
            pair.traverse = AddModel(binding.name, binding.traverseModel, position, traverseRotation);
            pair.elevation = AddModel(binding.name, binding.elevationModel,
                                      position + traverseRotation * pair.elevationOffset, elevationRotation);
        }
        camera_.SetViewport({1280, 720});
        project_->Build(world_, camera_);
    }

    // With the ship that the game loads, instead of the fixture's own.
    struct RealShip {};
    explicit Fixture(RealShip) : mounted_(0) {
        titan::tests::LoadMainScene(world_, std::filesystem::current_path());
        camera_.SetViewport({1280, 720});
        project_->Build(world_, camera_);
    }

    bool Shows(const std::string& model) {
        int found = 0;
        bool shown = false;
        titan::scenes::EachSpaceModel(world_, [&](pixie::Entity, const pixie::StaticModelInstance3D& each) {
            if (each.model != "models/" + model + ".glb") return;
            ++found;
            shown = each.visible;
        });
        Check(found == 1, "The scene does not have one of each part of the ship");
        return shown;
    }

    void SetKey(pixie::Key key, bool down) { input_.SetKey(static_cast<int>(key), down); }

    void Tick(int count = 1) {
        for (int step = 0; step < count; ++step) {
            project_->BeforeStep(world_, camera_, input_);
            world_.Step(1.0 / 60.0, input_);
            input_.EndUpdate();
        }
    }

    void Tap(pixie::Key key) {
        SetKey(key, true);
        Tick();
        SetKey(key, false);
        Tick();
    }

    void Select(std::size_t index) {
        constexpr std::array keys{pixie::Key::Num1, pixie::Key::Num2, pixie::Key::Num3, pixie::Key::Num4};
        Tap(keys[index]);
    }

    void SelectFirstByMouse() {
        Click({45, 65});
    }

    void Click(pxPoint position) {
        input_.SetCursor(position);
        input_.SetMouseButton(static_cast<int>(pixie::MouseButton::Left), true);
        Tick();
        input_.SetMouseButton(static_cast<int>(pixie::MouseButton::Left), false);
        Tick();
    }

    void DragStick() {
        input_.SetCursor({640, 360});
        input_.SetMouseButton(static_cast<int>(pixie::MouseButton::Left), true);
        Tick();
        input_.SetCursor({725, 300});
        Tick(75);
        input_.SetMouseButton(static_cast<int>(pixie::MouseButton::Left), false);
        Tick();
    }

    void MoveSelected() {
        SetKey(pixie::Key::Right, true);
        SetKey(pixie::Key::Up, true);
        Tick(180);
        SetKey(pixie::Key::Right, false);
        SetKey(pixie::Key::Up, false);
        Tick(240);
    }

    PosePair RelativePose(std::size_t index) const {
        const auto& pair = mounts_[index];
        return {glm::conjugate(Rotation(hull_)) * Rotation(pair.traverse),
                glm::conjugate(Rotation(pair.traverse)) * Rotation(pair.elevation)};
    }

    void VerifyPivots() const {
        for (std::size_t index = 0; index < mounted_; ++index) {
            const auto& pair = mounts_[index];
            const pxVec3 expectedTraverse = Position(hull_) + Rotation(hull_) * pair.traverseOffset;
            const pxVec3 expectedElevation = Position(pair.traverse) + Rotation(pair.traverse) * pair.elevationOffset;
            Check(glm::length(Position(pair.traverse) - expectedTraverse) < 1e-5, "Traverse detached from hull");
            Check(glm::length(Position(pair.elevation) - expectedElevation) < 1e-5, "Elevation detached from traverse");
        }
    }

    void VerifyInspection(std::size_t index) {
        Tap(pixie::Key::T);
        const auto& view = world_.Registry().ctx().get<pixie::WorldView3D>();
        const pxMat4 inverse = glm::inverse(view.frame({1280, 720}).view.ViewMatrix());
        const pxVec3 cameraPosition(inverse[3]);
        Check(glm::length(cameraPosition - Position(mounts_[index].traverse)) < 2000.0,
              "Inspection did not frame the selected weapon");
    }

    glm::dquat HullRotation() const { return Rotation(hull_); }

    bool HasNewPulse() {
        bool found = false;
        world_.Each<titan::Projectile3D>([&](pixie::Entity, const titan::Projectile3D& pulse) {
            if (pulse.age == 0.0) found = true;
        });
        return found;
    }

    bool BridgeRoomVisible() {
        // The authored room can use a different mesh from the original layout export.
        auto room = titan::scenes::Find(world_, titan::scenes::kBridge, titan::scenes::kRoom);
        Check(static_cast<bool>(room), "Missing authored Bridge room in main.scene");
        return room.Get<pixie::StaticModelInstance3D>().visible;
    }

    bool Visible(std::string_view path) {
        bool visible = false;
        world_.Each<pixie::StaticModelInstance3D>([&](pixie::Entity, const pixie::StaticModelInstance3D& model) {
            if (model.model == path) visible = model.visible;
        });
        return visible;
    }

    pxVec3 ModelPosition(std::string_view path) {
        pxVec3 position{};
        bool found = false;
        world_.Each<pixie::StaticModelInstance3D>([&](pixie::Entity, const pixie::StaticModelInstance3D& model) {
            if (model.model == path) {
                position = {model.x, model.y, model.z};
                found = true;
            }
        });
        Check(found, "Missing model for camera position check");
        return position;
    }

    pixie::WorldFrame3D Frame() {
        return world_.Registry().ctx().get<pixie::WorldView3D>().frame({1280, 720});
    }

    bool PointerCaptured() const {
        return world_.Registry().ctx().get<pixie::WorldView3D>().capturesPointer;
    }

    pxVec3 CameraPosition() {
        return pxVec3(glm::inverse(Frame().view.ViewMatrix())[3]);
    }

    void Face(const pxVec3& point, bool aimVertically = false) {
        const pxMat4 inverse = glm::inverse(Frame().view.ViewMatrix());
        const pxVec3 forward = -pxVec3(inverse[2]);
        const pxVec3 target = point - pxVec3(inverse[3]);
        const double yaw = std::atan2(forward.x, -forward.z);
        const double targetYaw = std::atan2(target.x, -target.z);
        const double delta = std::remainder(targetYaw - yaw, 2.0 * std::acos(-1.0));
        const double pitch = std::atan2(forward.y, std::hypot(forward.x, forward.z));
        const double targetPitch = std::atan2(target.y, std::hypot(target.x, target.z));
        const double mouseY = aimVertically ? (pitch - targetPitch) / 0.0025 : 0.0;
        const auto cursor = input_.Cursor();
        input_.SetMouseButton(static_cast<int>(pixie::MouseButton::Right), true);
        Tick();
        input_.SetCursor(cursor + pxVec2{delta / 0.0025, mouseY});
        Tick();
        input_.SetMouseButton(static_cast<int>(pixie::MouseButton::Right), false);
        Tick();
    }

#if defined(LUMEN_HAS_CDC_WALKING)
    const titan::CdcView& Bridge() {
        const auto* bridge = world_.Registry().ctx().get<const titan::CdcView*>();
        Check(bridge != nullptr, "Missing bridge view");
        return *bridge;
    }

    void AlignToAisles() {
        // The authored entry faces diagonally across the deck. Turn via the
        // normal follow controller so a held key tracks the narrow stair lane.
        input_.SetCursor(input_.Cursor() + pxVec2{1, 0});
        Tick();
        Tap(pixie::Key::Z);
        const auto& camera = Bridge().CharacterState();
        const auto stop = pixie::CharacterCameraSettings3D{}.followStop;
        const double delta = -camera.bodyYaw;
        input_.SetCursor(input_.Cursor() + pxVec2{(delta + std::copysign(stop, delta)) / 0.0025, 0});
        Tick(60);
        Tap(pixie::Key::Z);
        Check(std::abs(camera.bodyYaw) < 1e-5 && std::abs(camera.viewYaw) < 1e-5,
              "The player did not align with the longitudinal bridge aisles");
    }

    void WalkToward(const pxVec3& target) {
        // Project the requested step into body space. The orbit, chair and
        // collision-clamped boom can all move independently of the feet.
        const auto& view = Bridge();
        Check(view.CharacterActive(), "Walking input lost ownership of the bridge");
        const auto yaw = view.CharacterState().bodyYaw;
        const auto delta = target - view.CharacterFeet();
        const double right = delta.x * std::cos(yaw) + delta.z * std::sin(yaw);
        const double forward = delta.x * std::sin(yaw) - delta.z * std::cos(yaw);
        // Pick the nearest of the eight keyboard directions.
        const double cutoff = std::sin(std::acos(-1.0) / 8.0) * std::hypot(right, forward);
        SetKey(pixie::Key::W, forward > cutoff);
        SetKey(pixie::Key::S, forward < -cutoff);
        SetKey(pixie::Key::D, right > cutoff);
        SetKey(pixie::Key::A, right < -cutoff);
        Tick();
    }

    void StopWalking() {
        for (const auto key : {pixie::Key::W, pixie::Key::S, pixie::Key::A, pixie::Key::D}) SetKey(key, false);
        Tick(20);
    }

    bool WalkTo(const pxVec3& feet) {
        bool reached = false;
        for (int step = 0; step < 3600; ++step) {
            const pxVec3 difference = feet - Bridge().CharacterFeet();
            if (std::hypot(difference.x, difference.z) < 0.05) {
                reached = true;
                break;
            }
            WalkToward(feet);
        }
        StopWalking();
        const auto& view = Bridge();
        return reached && glm::length(view.CharacterFeet() - feet) < 0.1 &&
               glm::length(view.CharacterEye() - view.CharacterFeet() - pxVec3{0, 1.65, 0}) < 0.05;
    }

    // From the entrance, around the corner of the ring on the console's side.
    bool WalkToConsole(const pxVec3& stand) {
        const double behind = std::copysign(8.7, stand.z);
        return WalkTo({13.0, stand.y, behind}) && WalkTo({stand.x, stand.y, behind}) && WalkTo(stand);
    }

    void AimOnFoot(const pxVec3& target) {
        // Capture intentionally discards the first stale cursor motion.
        input_.SetCursor(input_.Cursor() + pxVec2{1, 0});
        Tick();
        Face(target, true);
        Tick(60);
        // The face anchor follows the turned head. Refine from its settled position.
        Face(target, true);
        Tick(15);
    }

    void ClickReticle() { Click(input_.Cursor()); }
#endif

private:
    pixie::Entity AddModel(std::string_view name, std::string_view path, const pxVec3& position,
                           const glm::dquat& rotation) {
        auto entity = world_.Create(name);
        Check(world_.SetScope(entity, titan::scenes::kSpace), "Could not set fixture scope");
        auto& model = entity.Add<pixie::StaticModelInstance3D>();
        model.model = path;
        model.x = position.x;
        model.y = position.y;
        model.z = position.z;
        const pxVec3 degrees = glm::degrees(glm::eulerAngles(rotation));
        model.rotationX = degrees.x;
        model.rotationY = degrees.y;
        model.rotationZ = degrees.z;
        return entity;
    }

    std::unique_ptr<pixie::Project> project_ = pixie::CreateProject();
    pixie::World world_;
    pixie::Camera2D camera_;
    pixie::Input input_;
    pixie::Entity hull_;
    std::array<MountPair, 4> mounts_{};
    std::size_t mounted_;
};

// The game starts with one gun on each main turret. The turret is still the big one: its motors, its rounds and its place.
void CheckStartingTurrets() {
    for (std::size_t index = 0; index < titan_asset::kWeaponBindings.size(); ++index) {
        const auto& binding = titan_asset::kWeaponBindings[index];
        const bool main = index < 2;
        Check(binding.gunCount == 1 && binding.mostGuns == (main ? 3 : 1), "The game does not start with one gun on each mount");
        auto whole = binding;
        whole.gunCount = whole.mostGuns;
        const auto now = titan::SetupOf(binding), later = titan::SetupOf(whole);
        Check(now.guns.barrels == 1 && later.guns.barrels == binding.mostGuns, "The simulation fires another number of barrels");
        Check(now.guns.bufferRounds == later.guns.bufferRounds && now.guns.magazineRounds == later.guns.magazineRounds &&
              now.guns.magazineRounds == (main ? 1800 : 24), "A main turret with one gun became a front gun");
        Check(now.traverse.ratedPower == later.traverse.ratedPower && now.elevation.ratedPower == later.elevation.ratedPower,
              "Missing guns changed the motors");
        Check(main == (now.traverse.massKg < later.traverse.massKg && now.traverse.inertia < later.traverse.inertia &&
                       now.elevation.massKg < later.elevation.massKg) && now.traverse.inertia > 0.0, "Missing guns did not take their weight off");
        if (main) Check(later.traverse.inertia == titan_asset::kTraverseInertia, "A whole turret is not the one in the study");
    }
}

// Every button of the test menu, on the ship of the game: one click, and the hull shows that weapon and no other in its place.
void CheckLoadoutMenu() {
    using titan::LoadoutMenu;
    using Row = LoadoutMenu::Row;
    Fixture fixture{Fixture::RealShip{}};
    const auto press = [&](Row row, std::size_t option) {
        const auto at = LoadoutMenu::ButtonAt({row, option}), middle = at + 0.5 * LoadoutMenu::ButtonSize(row);
        Check(LoadoutMenu::Pick(middle) == LoadoutMenu::Choice{row, option}, "A button of the test menu is under another");
        fixture.Click(middle);
        fixture.Tick(2);
    };
    const auto guns = [&](const std::string& side) {
        return std::pair{fixture.Shows(side + "-turret-elevation"), fixture.Shows(side + "-turret-outer-guns")};
    };
    fixture.Tick(2);
    press(Row::MainStarboard, 2);
    fixture.Tap(pixie::Key::V);
    fixture.Tick(2);
    Check(guns("starboard") == std::pair{true, false} && guns("port") == std::pair{true, false},
          "The ship does not start with one gun on each main turret, or the menu works out of sight");
    for (const auto& [row, side, other] : {std::tuple{Row::MainStarboard, "starboard", "port"}, std::tuple{Row::MainPort, "port", "starboard"}}) {
        const auto before = guns(other);
        press(row, 1);
        Check(guns(side) == std::pair{false, true}, "Two guns do not take the outer places");
        press(row, 0);
        Check(guns(side) == std::pair{true, false}, "The turret did not go back to one gun");
        press(row, 2);
        Check(guns(side) == std::pair{true, true} && guns(other) == before, "Three guns do not show, or changed the other turret");
    }
    constexpr std::array<std::string_view, 4> kinds{"empty", "one", "two", "three"};
    for (const auto& [row, side] : {std::pair{Row::SideStarboard, "starboard"}, std::pair{Row::SidePort, "port"}}) {
        for (const std::size_t option : {1, 2, 3, 0}) {
            press(row, option);
            for (std::size_t kind = 0; kind < kinds.size(); ++kind)
                Check(fixture.Shows("side-guns-" + std::string(side) + "-" + std::string(kinds[kind])) == (kind == option),
                      "A flank does not show the side guns that were picked, or shows two at once");
        }
    }
#if defined(LUMEN_HAS_TITAN_RIG)
    for (const auto& [row, gun] : {std::pair{Row::RearGun, "rear-gun"}, std::pair{Row::TopGun, "top-gun"}}) {
        for (const std::size_t option : {1, 0}) {
            press(row, option);
            Check(fixture.Shows(std::string(gun) + "-mount") == (option == 1) && fixture.Shows(std::string(gun) + "-start-plate") == (option == 0),
                  "A big gun was not installed from the menu");
        }
    }
#endif
}

void CheckIndependentSelection() {
    Fixture fixture(4);
    for (std::size_t selected = 0; selected < 4; ++selected) {
        std::array<PosePair, 4> before{};
        for (std::size_t index = 0; index < 4; ++index) before[index] = fixture.RelativePose(index);
        fixture.Select(selected);
        fixture.MoveSelected();
        for (std::size_t index = 0; index < 4; ++index) {
            const auto after = fixture.RelativePose(index);
            Check(SameRotation(before[index].traverse, after.traverse) == (index != selected),
                  "Traverse selection affected the wrong weapon");
            Check(SameRotation(before[index].elevation, after.elevation) == (index != selected),
                  "Elevation selection affected the wrong weapon");
        }
        fixture.VerifyPivots();
        fixture.VerifyInspection(selected);
    }

    const glm::dquat beforePitch = fixture.HullRotation();
    fixture.Tap(pixie::Key::P);
    fixture.Tick(180);
    Check(!SameRotation(beforePitch, fixture.HullRotation()), "Ship pitch order did not move the hull");
    fixture.VerifyPivots();
}

void CheckVirtualSelection() {
    Fixture fixture(1);
#if defined(LUMEN_HAS_CDC_WALKING)
    fixture.Tick();
    fixture.Tap(pixie::Key::V);
#endif
    const auto before = fixture.RelativePose(0);
    fixture.Select(3);
    fixture.MoveSelected();
    Check(SameRotation(before.traverse, fixture.RelativePose(0).traverse), "Virtual selection moved the existing weapon");
    Check(SameRotation(before.elevation, fixture.RelativePose(0).elevation), "Virtual selection tilted the existing weapon");
    fixture.SelectFirstByMouse();
    fixture.MoveSelected();
    Check(!SameRotation(before.traverse, fixture.RelativePose(0).traverse), "Mouse selection did not move the first weapon");
    Check(!SameRotation(before.elevation, fixture.RelativePose(0).elevation), "Mouse selection did not tilt the first weapon");
    fixture.VerifyPivots();
}

void CheckBenchMagnification() {
    const pixie::View base(pxMat4{1.0}, glm::perspective(glm::radians(40.0), 2.0, 1.0, 1'020'000.0), {960, 480});
    const pxVec4 offset{0.3, -0.2, -1000.0, 1.0};
    const auto normal = base.ViewProjection() * offset;
    for (const int factor : {1, 10, 20, 180, 300}) {
        const auto zoom = titan::BenchScreens::CameraView(base, factor);
        const auto clip = zoom.ViewProjection() * offset;
        Check(std::abs(clip.x - factor * normal.x) < 1e-8 && std::abs(clip.y - factor * normal.y) < 1e-8,
              "Camera magnification does not match the physical selector");
        Check(clip.z == normal.z && clip.w == normal.w && zoom.Viewport().width == 960 && zoom.Viewport().height == 480,
              "Lens adjustment changed clipping or the display layout");
    }
}

void CheckContactRadar() {
    titan::ContactTrack track{.positionKm = {3.0, 12.0, 4.0}, .velocityKmPerSecond = {1.0, 0.0, -2.0}};
    Check(std::abs(track.RangeKm() - 13.0) < 1e-8, "Radar range did not account for altitude");
    track.Step(2.0);
    Check(track.positionKm == std::array{5.0, 12.0, 0.0}, "Contact did not advance in simulation time");
    Check(std::abs(track.BearingDegrees() - 90.0) < 1e-8, "Starboard bearing is not 90 degrees");
    using titan::RadarMapping;
    const double nearGap = RadarMapping::Radius(100'000) - RadarMapping::Radius(10'000);
    const double farGap = RadarMapping::Radius(1'000'000) - RadarMapping::Radius(100'000);
    Check(RadarMapping::Radius(0) == 0 && RadarMapping::Radius(RadarMapping::kRangeKm) == 1 &&
          std::abs(nearGap - farGap) < 0.02, "Radar did not preserve logarithmic range spacing");
    const std::array contacts{
        titan::ContactTrack{.positionKm = {10'000, 0, 0}, .velocityKmPerSecond = {10, 0, 0},
                            .classification = titan::ContactClass::Escort},
        titan::ContactTrack{.positionKm = {0, 0, -1'000'000}, .classification = titan::ContactClass::Cargo},
        titan::ContactTrack{.positionKm = {-100, 0, 5'000}},
        titan::ContactTrack{.positionKm = {-2'400'000, 0, 0}},
    };
    titan::RadarSimulation radar;
    radar.Reset(contacts);
    radar.Step(0.9);
    Check(radar.Echoes().empty(), "A contact appeared before the sweep crossed it");
    radar.Step(0.3);
    Check(radar.Echoes().size() == 1 && radar.Echoes().front().id == 1, "Sweep did not acquire the nearby starboard contact");
    const double firstMeasurement = radar.Echoes().front().measurement.RangeKm();
    radar.Step(2.7);
    Check(radar.Echoes().size() == 1 && radar.Echoes().front().measurement.RangeKm() == firstMeasurement,
          "A stored echo moved continuously or a distant echo returned too early");
    radar.Step(0.3);
    Check(radar.Echoes().size() == 2 && radar.BeamDegrees() < 20 &&
          std::ranges::any_of(radar.Echoes(), [](const auto& echo) { return echo.id == 3; }),
          "Sweep lost a contact across the zero-degree boundary");
    radar.Step(0.9);
    const auto& updated = radar.Echoes().front();
    Check(updated.measurement.RangeKm() > firstMeasurement && updated.measuredVelocity &&
          std::abs(updated.measuredVelocity->at(0) - 10.0) < 0.001,
          "The next pass did not update the contact's measured motion");
    radar.Step(3.8);
    Check(radar.Echoes().size() == 3, "The distant return was missing or an out-of-range return was shown");
    const auto far = std::ranges::find(radar.Echoes(), 2, &titan::RadarEcho::id);
    Check(far != radar.Echoes().end() && radar.MeasurementAge(*far) > 3.0,
          "The distant measurement did not retain its light delay");
    const auto [x, y] = RadarMapping::Position(far->measurement);
    Check(y > 0.8, "The aft contact is not below the radar center");
    radar.SelectAt(x, y, 0.05);
    Check(radar.Selected() && radar.Selected()->id == 2, "Click selected the wrong echo");
    radar.Interrogate();
    Check(radar.InterrogateRemaining() > titan::RadarSimulation::kInterrogateSeconds,
          "Distant interrogation did not account for response delay");
    radar.Step(12.0);
    Check(radar.Selected() && radar.Selected()->id == 2 && radar.Selected()->identified,
          "The selected echo did not survive repeated sweeps and finish interrogation");
    radar.SelectAt(0.0, 0.0, 0.02);
    Check(!radar.Selected(), "Clicking empty radar did not clear the contact");

    radar.Reset(titan::kRadarExercise);
    radar.Step(radar.SweepSeconds() + 0.1);
    const double local = titan::BenchScreens::ScaleKm(0);
    Check(local == 1'000.0, "Kestrel lost the local scale");
    const double factor = titan::CdcRadar::kRoundRadius / RadarMapping::Radius(local);
    std::array<int, 2> selectable{};
    for (const auto& echo : radar.Echoes()) {
        if (echo.measurement.RangeKm() > local) continue;
        const auto offset = RadarMapping::Position(echo.measurement);
        const auto click = titan::CdcRadar::ClickRound({0.5 + offset[0] * factor, 0.5 + offset[1] * factor}, local);
        Check(click.has_value(), "A local echo fell outside the clickable face");
        radar.SelectAt(click->x, click->y, click->tolerance);
        Check(radar.Selected() && radar.Selected()->id == echo.id, "Local screen picked the wrong neighbor");
        ++selectable[offset[0] < 0.0 ? 0 : 1];
    }
    Check(selectable == std::array{4, 4}, "Kestrel needs four selectable returns per side after one sweep");
}

void CheckDrivetrainThermalChannels() {
    titan::TurretAxis axis({1000, 6000, 4000, 1000, 2.0, 10, 20, -60, 60});
    for (int frame = 0; frame < 120; ++frame) axis.Tick(1, 1.0 / 60.0);
    Check(std::isinf(axis.Telemetry().supplyCap) && !axis.Telemetry().supplyLimited,
          "The test reactor was limiting the drivetrain supply");
    const auto motor = axis.MotorTemperature();
    const auto transmission = axis.TransmissionTemperature();
    Check(motor.celsius > motor.ambient && motor.celsius == axis.Telemetry().temperature &&
          transmission.celsius == axis.Telemetry().transmissionTemperature,
          "The thermal instruments do not read the simulated temperatures");
    Check(motor.critical > motor.hot && transmission.critical > transmission.hot,
          "Unlimited reactor supply removed the component limits");
}

void CheckAftStation() {
    Fixture fixture(4);
    fixture.Tap(pixie::Key::F);
    fixture.Select(2);
    const auto before = fixture.RelativePose(2);
    fixture.Tap(pixie::Key::Num5);
    fixture.MoveSelected();
    const auto after = fixture.RelativePose(2);
    Check(SameRotation(before.traverse, after.traverse) && SameRotation(before.elevation, after.elevation),
          "Unconfigured aft station sent commands to the previously selected mount");
    fixture.Select(2);
    fixture.MoveSelected();
    Check(!SameRotation(after.traverse, fixture.RelativePose(2).traverse), "Returning from aft did not restore control");
}

#if defined(LUMEN_HAS_EXPORTED_CDC_BINDINGS)
pxVec3 Vector(const std::array<double, 3>& value) {
    return {value[0], value[1], value[2]};
}

glm::dquat Quaternion(const std::array<double, 4>& value) {
    return glm::normalize(glm::dquat{value[3], value[0], value[1], value[2]});
}

pxVec3 ButtonCenter(std::size_t index) {
    const auto& room = titan_asset::kCdcRoomBinding;
    const auto& button = titan_asset::kCdcButtonBindings[index];
    const glm::dquat console = Quaternion(room.consoleRotation);
    const glm::dquat basis = console * Quaternion(button.rotation);
    return Vector(room.consolePosition) + console * Vector(button.position) + basis * pxVec3{0.0, 0.0115, 0.0};
}

pxPoint ButtonPixel(Fixture& fixture, std::size_t index) {
    const auto view = fixture.Frame().view;
    const pxVec4 clip = view.ViewProjection() * pxVec4(ButtonCenter(index), 1.0);
    Check(clip.w > 0.0, "Console button behind camera");
    const pxVec3 ndc = pxVec3(clip) / clip.w;
    Check(std::abs(ndc.x) < 1.0 && std::abs(ndc.y) < 1.0, "Console button outside view");
    return {(ndc.x + 1.0) * 640.0, (1.0 - ndc.y) * 360.0};
}

void CheckSpectatorRoundTrip(Fixture& fixture, bool fromBridge) {
    using pixie::Key;
    const auto& room = titan_asset::kCdcRoomBinding;
    const auto previous = glm::inverse(fixture.Frame().view.ViewMatrix());
    const bool captured = fixture.PointerCaptured();
    const auto carriage = room.rail ? fixture.ModelPosition(room.rail->carriageModel) : pxVec3{};
    const auto checkScene = [&](bool bridge) {
        Check(fixture.Visible("models/titan-gen2-current.glb") == !bridge &&
              fixture.BridgeRoomVisible() == bridge && fixture.Visible(room.consoleModel) == bridge,
              "F10 mixed exterior and bridge visibility");
        if (room.rail) {
            Check(fixture.Visible(room.rail->carriageModel) == bridge, "F10 left the chair in the wrong scene");
            Check(glm::length(fixture.ModelPosition(room.rail->carriageModel) - carriage) < 0.001,
                  "Spectator flight moved the chair along its rail");
        }
    };
    checkScene(fromBridge);
    fixture.SetKey(Key::F10, true);
    fixture.Tick();
    checkScene(false);
    Check(!fixture.PointerCaptured(), "F10 kept the exploration pointer captured during exterior flight");
    const auto outside = fixture.CameraPosition();
    Check(glm::length(outside) > 100.0, "F10 did not start well outside the bridge");
    const auto clip = fixture.Frame().view.ProjectionMatrix() * pxVec4{0, 0, -1'005'000, 1};
    Check(clip.z < clip.w, "The spectator far plane cuts off distant light streaks");
    fixture.Tick(3);
    checkScene(false);
    Check(glm::length(fixture.CameraPosition() - outside) < 0.01, "Holding F10 changed spectator mode again");
    fixture.SetKey(Key::F10, false);
    fixture.Tick();

    // D and E also operate the chair. In spectator mode they must only fly.
    fixture.SetKey(Key::D, true);
    fixture.Tick(12);
    fixture.SetKey(Key::D, false);
    checkScene(false);
    const auto beforeClimb = fixture.CameraPosition();
    Check(glm::length(beforeClimb - outside) > 100.0, "D did not strafe outside independently of the operator");
    fixture.SetKey(Key::E, true);
    fixture.Tick(30);
    fixture.SetKey(Key::E, false);
    fixture.Tick();
    const auto eye = fixture.CameraPosition();
    Check(glm::length(eye - beforeClimb - pxVec3{0.0, 650.0, 0.0}) < 0.05,
          "E did not fly at exterior cruise speed for half a second");
    const auto beforeTurn = glm::inverse(fixture.Frame().view.ViewMatrix());
    fixture.Face(eye + pxVec3(beforeTurn[0]) * 2.0 + pxVec3{0, 1, 0}, true);
    const auto turned = glm::inverse(fixture.Frame().view.ViewMatrix());
    Check(glm::length(pxVec3(turned[2] - beforeTurn[2])) > 0.5 &&
          glm::length(pxVec3(turned[3]) - eye) < 0.01, "Spectator look did not rotate independently in place");
    checkScene(false);

    fixture.Tap(Key::F10);
    checkScene(fromBridge);
    Check(fixture.PointerCaptured() == captured, "F10 did not restore the previous pointer mode");
    const auto restored = glm::inverse(fixture.Frame().view.ViewMatrix());
    Check(glm::length(pxVec3(restored[3] - previous[3])) < 0.01,
          "Spectator movement changed the previous camera position or seat");
    for (int axis = 0; axis < 3; ++axis) {
        Check(glm::length(pxVec3(restored[axis] - previous[axis])) < 0.001,
              "Spectator look changed the previous camera orientation");
    }
}

void CheckBridgeFreeCamera(Fixture& fixture) {
    const auto& room = titan_asset::kCdcRoomBinding;
    const auto normalView = fixture.Frame().view.ViewMatrix();
    const auto normalEye = fixture.CameraPosition();
    fixture.SetKey(pixie::Key::F12, true);
    fixture.Tick(3);
    fixture.SetKey(pixie::Key::E, true);
    fixture.Tick(30);
    fixture.SetKey(pixie::Key::E, false);
    fixture.SetKey(pixie::Key::F12, false);
    fixture.Tick();
    Check(std::abs(fixture.CameraPosition().y - normalEye.y - 2.0) < 0.01,
          "Bridge free camera did not fly up while F12 was held");
    const auto right = pxVec3(glm::inverse(normalView)[0]);
    fixture.Face(fixture.CameraPosition() + right * 2.0 + pxVec3{0, 1, 0}, true);
    const auto turnedView = fixture.Frame().view.ViewMatrix();
    Check(glm::length(pxVec3(turnedView[2] - normalView[2])) > 0.1, "Could not look around in bridge free camera");
    Check(fixture.BridgeRoomVisible() && fixture.Visible(room.consoleModel),
          "Bridge free camera hid the room or console");
    CheckSpectatorRoundTrip(fixture, true);
    fixture.Tap(pixie::Key::F12);
    const auto returnedView = fixture.Frame().view.ViewMatrix();
    Check(glm::length(fixture.CameraPosition() - normalEye) < 0.01 &&
          glm::length(pxVec3(returnedView[2] - normalView[2])) < 0.001,
          "F12 did not restore the normal bridge camera position and heading");
}

void CheckCdcInteraction() {
    Fixture fixture(4);
    const auto& room = titan_asset::kCdcRoomBinding;
    Check(fixture.Visible("models/titan-gen2-current.glb"), "External model initially hidden");
    Check(fixture.BridgeRoomVisible(), "Build hid the bridge from the editor before the first game step");
    const auto externalView = fixture.Frame().view.ViewMatrix();
#if defined(LUMEN_HAS_CDC_WALKING)
    fixture.Tick();
#else
    fixture.Tap(pixie::Key::V);
#endif
    Check(!fixture.Visible("models/titan-gen2-current.glb"), "External model visible in CDC");
    Check(fixture.BridgeRoomVisible() && fixture.Visible(room.consoleModel), "CDC room or console hidden");
    // The crew district supplies overhead lamps. Only the original standalone room uses flat light.
    const auto bridgeLight = fixture.Frame().lighting;
    Check(bridgeLight.ambient.r > 0.5f, "The Bridge has insufficient ambient light");
    if (fixture.Bridge().District().Enabled()) {
        Check(!bridgeLight.lights.empty(), "The Bridge is missing its authored district lighting");
    } else {
        Check(bridgeLight.lights.empty(), "The standalone room lost its even lighting");
    }
#if defined(LUMEN_HAS_CDC_WALKING)
    const auto& view = fixture.Bridge();
    const auto& entry = titan_asset::kCdcEntryBinding;
    const auto forward = Quaternion(entry.rotation) * pxVec3{0, 0, -1};
    const auto spawn = Vector(entry.position) + forward * 1.5;
    const auto anchor = spawn + pxVec3{0.0, 1.65, 0.0};
    const auto right = Quaternion(entry.rotation) * pxVec3{1, 0, 0};
    const auto& camera = view.CharacterState();
    Check(view.CharacterActive() && fixture.PointerCaptured() && !camera.firstPerson && !camera.hideHead,
          "The bridge must start with the walking player visible in third person");
    Check(glm::length(view.CharacterFeet() - spawn) < 0.05 && glm::length(view.CharacterEye() - anchor) < 0.05,
          "The door entry must leave room for the follow camera and a stable eye anchor");
    const auto expectedBoom = right * 0.38 - forward * 2.6 - pxVec3{0, 0.32, 0};
    const auto atEntry = glm::inverse(fixture.Frame().view.ViewMatrix());
    Check(camera.rightShoulder && camera.resolvedDistance > 0.5 &&
          camera.resolvedDistance <= glm::length(expectedBoom) + 0.05 &&
          glm::length(pxVec3(atEntry[3]) - anchor - glm::normalize(expectedBoom) * camera.resolvedDistance) < 0.05 &&
          glm::length(-pxVec3(atEntry[2]) - forward) < 0.001,
          "The entry camera did not follow the right shoulder along the authored heading");
    fixture.Tick(30);
    Check(glm::length(view.CharacterFeet() - spawn) < 0.05 && glm::length(view.CharacterEye() - anchor) < 0.05 &&
          glm::length(fixture.CameraPosition() - pxVec3(atEntry[3])) < 0.05, "Idle entry camera drifted");
    CheckSpectatorRoundTrip(fixture, true);
    CheckBridgeFreeCamera(fixture);
    fixture.Tap(pixie::Key::E);
    Check(view.CharacterActive() && fixture.PointerCaptured() && !camera.firstPerson &&
          glm::length(view.CharacterFeet() - spawn) < 0.05 && glm::length(view.CharacterEye() - anchor) < 0.05,
          "A camera round trip moved the player or allowed seating from the door");
    if (room.standPosition) {
        Check(fixture.WalkToConsole(Vector(*room.standPosition)), "Could not reach the authored stand marker");
    } else {
        fixture.SetKey(pixie::Key::W, true);
        fixture.Tick(156);
        fixture.SetKey(pixie::Key::W, false);
        fixture.Tick();
    }
    fixture.Tap(pixie::Key::E);
    Check(glm::length(fixture.CameraPosition() - Vector(room.operatorPosition)) < 0.1, "Could not sit at the console");
    fixture.Tap(pixie::Key::E);
    fixture.Tick(15);
    const pxVec3 stand = view.CharacterFeet();
    Check(view.CharacterActive() && fixture.PointerCaptured() && !camera.firstPerson &&
          glm::length(view.CharacterEye() - stand - pxVec3{0, 1.65, 0}) < 0.05,
          "Standing lost the on-foot camera or its stable eye anchor");
    if (room.standPosition) {
        Check(glm::length(stand - Vector(*room.standPosition)) < 0.1,
              "Standing did not return the player to the authored marker");
    } else {
        Check(std::abs(stand.y - room.consolePosition[1]) < 0.1 &&
              stand.z > room.operatorPosition[2] + 0.25, "Could not stand clear of console");
    }
    fixture.Tap(pixie::Key::E);
    Check(glm::length(fixture.CameraPosition() - Vector(room.operatorPosition)) < 0.1, "Could not return to seated view");
#endif
    CheckBridgeFreeCamera(fixture);
    const auto firstBefore = fixture.RelativePose(0);
    const auto fourthBefore = fixture.RelativePose(3);
    fixture.Face(ButtonCenter(3), true);
    CheckSpectatorRoundTrip(fixture, true);
    fixture.Click(ButtonPixel(fixture, 3));
    if (room.rail) {
        std::string error;
        const auto console = pixie::LoadModelGlb(titan::ProjectAsset(room.consoleModel), error);
        if (!console) throw std::runtime_error(error);
        const auto bindings = titan::ReadCdcModelBindings(*console, error);
        if (!bindings) throw std::runtime_error(error);
        const auto stick = std::ranges::find_if(bindings->controls, [](const auto& control) {
            return control.use == "turret_stick" && !control.reserved;
        });
        Check(stick != bindings->controls.end(), "The wide console lost its physical turret stick");
        const pxVec3 grip = Vector(room.consolePosition) + Quaternion(room.consoleRotation) *
                           pxVec3(stick->node.modelTransform * pxVec4{0, 0.18, 0, 1});
        fixture.Face(grip, true);
        fixture.DragStick();
        Check(!SameRotation(fourthBefore.traverse, fixture.RelativePose(3).traverse) &&
              !SameRotation(fourthBefore.elevation, fixture.RelativePose(3).elevation),
              "Dragging the physical stick did not aim the selected weapon");
    }
    fixture.MoveSelected();
    Check(SameRotation(firstBefore.traverse, fixture.RelativePose(0).traverse), "Console selected the wrong weapon");
    Check(!SameRotation(fourthBefore.traverse, fixture.RelativePose(3).traverse), "Console selector did not traverse");
    Check(!SameRotation(fourthBefore.elevation, fixture.RelativePose(3).elevation), "Console selector did not elevate");
    fixture.VerifyPivots();

    fixture.Face(ButtonCenter(4), true);
    fixture.Click(ButtonPixel(fixture, 4));
    Check(fixture.Visible("models/titan-gen2-current.glb") && !fixture.BridgeRoomVisible(),
          "Physical external-view button did not switch views");
    Check(fixture.Frame().view.ViewMatrix() == externalView, "External camera was not preserved");
    fixture.Click({40, 282});
    Check(fixture.BridgeRoomVisible(), "Back-to-CDC HUD button did not return to the room");
    fixture.Tap(pixie::Key::V);
    Check(fixture.Visible("models/titan-gen2-current.glb"), "V did not return to external view");
    // Make the legacy exterior view distinct from its initial framing.
    fixture.Tap(pixie::Key::Q);
    fixture.Face(fixture.CameraPosition() + pxVec3{1.0, 0.4, -2.0}, true);
    CheckSpectatorRoundTrip(fixture, false);
    fixture.Tap(pixie::Key::V);
    Check(fixture.BridgeRoomVisible(), "V could not return to the bridge after F10");
}

#if defined(LUMEN_HAS_CDC_WALKING)
void CheckCdcExploration() {
    const auto& room = titan_asset::kCdcRoomBinding;
    if (!room.standPosition) return;
    Fixture fixture(4);
    fixture.Tick(30);
    const auto& view = fixture.Bridge();
    Check(view.CharacterActive() && !view.Exploring() && fixture.PointerCaptured(),
          "The on-foot controller must own the pointer before exploration");
    fixture.Tap(pixie::Key::F11);
    Check(view.Exploring() && fixture.PointerCaptured(), "F11 did not activate reticle interaction");
    CheckSpectatorRoundTrip(fixture, true);
    Check(fixture.WalkToConsole(Vector(*room.standPosition)), "Could not walk to the chair in exploration mode");
    const auto stand = view.CharacterFeet();
    const auto anchor = view.CharacterEye();
    fixture.Tap(pixie::Key::X);
    fixture.Tick(30);
    Check(view.CharacterState().firstPerson && view.CharacterState().hideHead &&
          glm::length(view.CharacterEye() - anchor) < 0.01 && glm::length(view.CharacterFeet() - stand) < 0.01,
          "Moving into eye view displaced the player");
    fixture.AimOnFoot(anchor + pxVec3{0.0, 0.0, 1.0});
    fixture.ClickReticle();
    Check(view.CharacterActive() && glm::length(view.CharacterFeet() - stand) < 0.04,
          "Clicking away from the chair seated the player");
    fixture.AimOnFoot(Vector(room.operatorPosition) - pxVec3{0.0, 0.35, 0.0});
    fixture.ClickReticle();
    Check(glm::length(fixture.CameraPosition() - Vector(room.operatorPosition)) < 0.1 && fixture.PointerCaptured(),
          "The center reticle did not sit at the chair");

    const auto firstBefore = fixture.RelativePose(0);
    const auto fourthBefore = fixture.RelativePose(3);
    fixture.Face(ButtonCenter(3), true);
    fixture.Click({1200, 650});
    fixture.MoveSelected();
    Check(!SameRotation(fixture.RelativePose(3).traverse, fourthBefore.traverse) &&
          SameRotation(fixture.RelativePose(0).traverse, firstBefore.traverse),
          "The reticle did not select the aimed console station");

    fixture.Tap(pixie::Key::Escape);
    Check(!fixture.PointerCaptured(), "Escape did not release the exploration pointer");
    fixture.Tap(pixie::Key::F11);
    Check(!fixture.PointerCaptured() && view.Exploring() && view.Seated(),
          "Graphics passed the exploration shortcut to the seated player");
    fixture.Tap(pixie::Key::Escape);
    Check(fixture.PointerCaptured() && view.Exploring() && view.Seated(),
          "Closing Graphics lost the seated reticle");
    fixture.Tap(pixie::Key::F11);
    Check(!view.Exploring() && view.Seated(), "Could not leave the reticle after resuming");
    fixture.Tap(pixie::Key::F11);
    Check(fixture.PointerCaptured() && view.Exploring() && view.CharacterActive() &&
          glm::length(view.CharacterFeet() - stand) < 0.1 && glm::length(view.CharacterEye() - anchor) < 0.1,
          "F11 did not stand up to begin walking");
    fixture.Tap(pixie::Key::F12);
    Check(!fixture.PointerCaptured() && view.FreeCameraActive() && !view.CharacterActive(),
          "F12 did not suspend exploration while flying");
    fixture.Tap(pixie::Key::F11);
    Check(fixture.PointerCaptured() && view.Exploring(), "F11 did not return from flight to exploration");
    fixture.Tap(pixie::Key::F11);
    Check(!view.Exploring() && view.CharacterActive() && fixture.PointerCaptured(),
          "F11 should return pointer ownership to the on-foot camera");
    fixture.Tap(pixie::Key::Escape);
    Check(!fixture.PointerCaptured(), "Escape did not release the on-foot pointer");
    fixture.ClickReticle();
    Check(!fixture.PointerCaptured() && view.CharacterActive(), "A menu click reached the character");
    fixture.Tap(pixie::Key::Escape);
    Check(fixture.PointerCaptured() && view.CharacterActive(), "Reacquiring the pointer triggered an interaction");
}

void CheckCdcRail() {
    const auto& room = titan_asset::kCdcRoomBinding;
    if (!room.rail || !room.standPosition) return;
    const auto& rail = *room.rail;
    const pxVec3 axis = glm::normalize(Vector(rail.travelAxis));
    Fixture fixture(4);
    fixture.Tick();
    Check(fixture.Visible(rail.carriageModel), "The CDC carriage was hidden in the room");
    Check(fixture.WalkToConsole(Vector(*room.standPosition)), "Could not approach the center chair stop");
    fixture.Tap(pixie::Key::E);
    Check(glm::length(fixture.CameraPosition() - Vector(room.operatorPosition)) < 0.1, "Center chair stop could not be seated");
    for (const auto [key, stop] : {std::pair{pixie::Key::D, 2}, std::pair{pixie::Key::A, 1},
                                   std::pair{pixie::Key::A, 0}}) {
        fixture.Tap(key);
        fixture.Tap(pixie::Key::E);
        Check(std::abs(fixture.CameraPosition().y - room.operatorPosition[1]) < 0.1, "Player stood during chair travel");
        fixture.Tick(210);
        const pxVec3 offset = axis * (rail.stopsMeters[stop] - rail.stopsMeters[1]);
        Check(glm::length(fixture.CameraPosition() - Vector(room.operatorPosition) - offset) < 0.1,
              "The eye did not follow the chair to its authored stop");
        if (stop == 0) CheckSpectatorRoundTrip(fixture, true);
        fixture.Tap(pixie::Key::E);
        fixture.Tick(15);
        Check(fixture.Bridge().CharacterActive() &&
              glm::length(fixture.Bridge().CharacterFeet() - Vector(*room.standPosition) - offset) < 0.1 &&
              glm::length(fixture.Bridge().CharacterEye() - Vector(*room.standPosition) - offset - pxVec3{0, 1.65, 0}) < 0.1,
              "The player did not stand at the current chair stop");
        fixture.Tap(pixie::Key::E);
        Check(glm::length(fixture.CameraPosition() - Vector(room.operatorPosition) - offset) < 0.1,
              "Could not sit again at the current chair stop");
    }
}

#if defined(LUMEN_HAS_TITAN_RIG)
void CheckExteriorPreview() {
    using pixie::Key;
    Fixture fixture(4);
    fixture.Tick();
    const auto onFoot = fixture.CameraPosition();
    fixture.Tap(Key::F10);
    fixture.Select(1);
    Check(!fixture.HasNewPulse(), "Exterior camera fired before input");
    fixture.SetKey(Key::Space, true);
    fixture.Tick();
    Check(fixture.HasNewPulse(), "On-foot F10 input did not create a 3D pulse");
    fixture.SetKey(Key::Space, false);
    fixture.Tick();
    fixture.Select(2);
    fixture.SetKey(Key::F9, true);
    fixture.Tick();
    Check(fixture.HasNewPulse(), "Preview did not start on the selected station");
    fixture.SetKey(Key::F9, false);
    fixture.Tick();
    fixture.Tap(Key::F10);
    Check(glm::length(fixture.CameraPosition() - onFoot) < 0.01, "Preview lost the on-foot view");
    for (int i = 0; i < 160; ++i) {
        fixture.Tick();
        Check(!fixture.HasNewPulse(), "Preview continued after returning to the corridor");
    }
}
#endif

// The next console, against the wall across the room: from the entrance to its chair, in, over to the first one, and out.
void CheckSecondConsoleOnFoot() {
    if (!std::filesystem::is_regular_file(titan::ProjectAsset("models/kestrel.glb"))) return;
    Fixture fixture(4);
    fixture.Tick();
    Check(fixture.WalkToConsole({-0.842, 4.0, 9.171}), "Could not walk to the next console");
    fixture.Tap(pixie::Key::E);
    Check(fixture.Bridge().AtSecondSeat(), "Could not sit at the next console");
    Check(fixture.CameraPosition().z > 9.7 && std::abs(fixture.CameraPosition().x) < 0.1, "The next console's seat is not at the right wall");
    fixture.Tap(pixie::Key::Backspace);
    Check(fixture.Bridge().Seated() && !fixture.Bridge().AtSecondSeat() && fixture.CameraPosition().z < -9.7,
          "The first console's seat is not at the left wall");
    fixture.Tap(pixie::Key::E);
    fixture.Tick(15);
    Check(fixture.Bridge().CharacterActive() && fixture.Bridge().CharacterFeet().z < -8.5, "Could not stand up from the first console");
}

void CheckCdcWalkingRoute() {
    for (const double side : {1.0, -1.0}) {
        Fixture fixture(0);
        fixture.Tick();
        fixture.AlignToAisles();
        for (int frame = 0; frame < 180; ++frame) fixture.WalkToward({20.0, 4.0, 0.0});
        fixture.StopWalking();
        const auto atDoor = fixture.Bridge().CharacterFeet();
        Check(atDoor.x > 15.25 && atDoor.x < 16.0, "Player did not stop at the closed entrance");

        // Up the diagonal stairs to the third floor, down to the second and on to the first, and back up. The ones at
        // the front on the right (side 1) and at the back on the left are the same, turned half around the room.
        std::vector<pxVec3> route{{14.0, 4.0, 0.0}};
        if (side < 0) route.insert(route.end(), {{13.0, 4.0, 8.7}, {-13.0, 4.0, 8.7}, {-15.2, 4.0, 5.0}, {-15.2, 4.0, -6.0}});
        for (const pxVec3 point : {pxVec3{14.0, 4.0, 7.3}, {5.48, 8.0, 7.3}, {5.48, 8.0, 8.7}, {5.48, 8.0, 7.3},
                                   {14.0, 4.0, 7.3}, {13.0, 4.0, 8.7}, {5.48, 4.0, 8.7}, {5.48, 4.0, 7.3},
                                   {12.9, 0.0, 7.3}, {5.48, 4.0, 7.3}, {5.48, 4.0, 8.7}})
            route.push_back({point.x * side, point.y, point.z * side});
        for (const auto& feet : route) {
            if (!fixture.WalkTo(feet)) {
                const auto actual = fixture.Bridge().CharacterFeet();
                std::cerr << "CDC route failed at " << feet.x << ", " << feet.y << ", " << feet.z
                          << " with feet at " << actual.x << ", " << actual.y << ", " << actual.z << '\n';
                Check(false, "Runtime could not navigate the diagonal stairs");
            }
        }
    }
}
#endif
#endif

} // namespace

int main() {
    try {
        CheckProjectiles();
        CheckStartingTurrets();
        CheckLoadoutMenu();
        CheckIndependentSelection();
        CheckVirtualSelection();
        CheckBenchMagnification();
        CheckContactRadar();
        CheckDrivetrainThermalChannels();
        CheckAftStation();
        std::cout << "Radar contact motion, picking and aft station command isolation passed.\n";
#if defined(LUMEN_HAS_EXPORTED_CDC_BINDINGS)
        CheckCdcInteraction();
#if defined(LUMEN_HAS_CDC_WALKING)
        CheckCdcExploration();
        CheckCdcRail();
#if defined(LUMEN_HAS_TITAN_RIG)
        CheckExteriorPreview();
#endif
        CheckSecondConsoleOnFoot();
        CheckCdcWalkingRoute();
        std::cout << "CDC entry, seated transitions, door collision, and both stair towers passed.\n";
#endif
        std::cout << "CDC camera toggle, light markers, physical selectors, and view buttons passed.\n";
#endif
        std::cout << "Four independent weapon selectors, camera inspection, inherited joint transforms, and virtual selection passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
