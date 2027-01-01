#include "Bench.hpp"
#include "BenchRenderer.hpp"
#include "BenchScreens.hpp"
#include "EnergyScreens.hpp"
#include "ScreenStatic.hpp"
#include "CdcDisplays.hpp"
#include "CdcRadar.hpp"
#include "CdcThermalView.hpp"
#include "CdcView.hpp"
#include "CrewHud.hpp"
#include "CrewSky.hpp"
#include "CrewWindow.hpp"
#include "CrewWater.hpp"
#include "CrewFrameProbe.hpp"
#include "CrewFrameMeter.hpp"
#include "CrewTerminal.hpp"
#include "LumenScenes.hpp"
#include "IrisStage.hpp"
#include "LoadoutMenu.hpp"
#include "IrisCapture.hpp"
#include "GraphicsMenu.hpp"
#include "ContactPanel.hpp"
#include "GunPanel.hpp"
#include "DrivePanel.hpp"
#include "ExteriorEffects.hpp"
#include "PowerPanel.hpp"
#include "SideGuns.hpp"
#include "TargetPanel.hpp"
#include "TitanDeployable.hpp"
#include "WeaponMount.hpp"
#include "sim/ShipSimulation.hpp"

#if defined(LUMEN_HAS_TITAN_RIG)
#include "TitanRigData.hpp"
#endif

#include "pixie/platform/Input.hpp"
#include "pixie/render/3d/Camera3D.hpp"
#include "pixie/runtime/SceneProject.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"
#include "pixie/runtime/StaticModel3D.hpp"
#include "pixie/runtime/World.hpp"
#include "pixie/runtime/WorldView3D.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <iostream>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace {

constexpr pxVec3 kUp{0.0, 1.0, 0.0};
constexpr pxVec3 kStart{7200.0, 3700.0, 11000.0};
constexpr double kLookSensitivity = 0.0025;
constexpr double kPitchLimit = 1.55;
constexpr double kCruiseSpeed = 1300.0;
constexpr double kBridgeFlightSpeed = 4.0;
constexpr pxVec3 kShipPitchAxis{0.0, 0.0, -1.0};
constexpr double kPitchTestRadians = 20.0 * std::numbers::pi / 180.0;
constexpr std::array kSelectorKeys{
    pixie::Key::Num1, pixie::Key::Num2, pixie::Key::Num3, pixie::Key::Num4,
};
static_assert(kSelectorKeys.size() == titan_asset::kWeaponBindings.size());
constexpr pxVec2 kSelectorSize{206.0, 36.0};
constexpr pxPoint kViewButtonPosition{28.0, 270.0};
constexpr pxVec2 kViewButtonSize{206.0, 28.0};
constexpr pxPoint kAftButtonPosition{240.0, 270.0};
constexpr std::size_t kAftStation = titan_asset::kWeaponBindings.size();
constexpr std::size_t kTopStation = kAftStation + 1;
static_assert(kAftStation == titan::kMountCount && kTopStation + 1 == titan::kStationCount);
using titan::kRadarExercise;

pxPoint SelectorPosition(std::size_t index) {
    return {28.0 + static_cast<double>(index % 2) * 212.0,
            51.0 + static_cast<double>(index / 2) * 42.0};
}

std::string_view ModelStatus(const titan::WeaponMount& weapon) {
    if (weapon.Invalid()) return "Binding error";
    if (weapon.Bound()) return "Model linked";
    return "Virtual / export pending";
}

titan::ShipSetup TitanSetup() {
    const auto& weapons = titan_asset::kWeaponBindings;
    titan::ShipSetup setup{{titan::SetupOf(weapons[0]), titan::SetupOf(weapons[1]), titan::SetupOf(weapons[2]), titan::SetupOf(weapons[3])},
                           titan_asset::kShipPitchAcceleration};
    titan::AddTwoDistributors(setup);
    setup.electricalPlant = true;
    // Keep the same two slots for passing traffic after the exercise expands.
    setup.traffic = titan::TrafficSetup{.most = kRadarExercise.size() + 2};
    return setup;
}

bool Contains(pxPoint cursor, pxPoint position, pxVec2 size) {
    return cursor.x >= position.x && cursor.x < position.x + size.x &&
           cursor.y >= position.y && cursor.y < position.y + size.y;
}

struct ExteriorCamera {
    pxVec3 position{};
    double yaw = 0.0, pitch = 0.0;

    void LookFrom(const pxVec3& eye, const pxVec3& target) {
        position = eye;
        const auto forward = glm::normalize(target - eye);
        yaw = std::atan2(forward.x, -forward.z);
        pitch = std::asin(forward.y);
    }

    pxVec3 Forward() const {
        const double horizontal = std::cos(pitch);
        return {std::sin(yaw) * horizontal, std::sin(pitch), -std::cos(yaw) * horizontal};
    }
};

// Only a launch explicitly requesting the interactive preview changes the start view.
bool StartExteriorDemo() {
#if defined(PIXIE_DEV_CHANNEL)
    char value[8]{};
    std::size_t count{};
    return getenv_s(&count, value, sizeof(value), "LUMEN_F10_DEMO") == 0 && std::string_view(value) == "1";
#else
    return false;
#endif
}

// The session retires each World while its GL context is current.
// A Project can outlive that context and must not own any of these handles.
using Probe=titan::crew::FrameProbe;
struct BridgeGraphics {
    std::unique_ptr<Probe> probe=Probe::Create();
    titan::CdcDisplays displays_;
    titan::BenchRenderer benchRenderer_;
    titan::ExteriorEffects effects_;
    titan::IrisStage characters;
    titan::IrisCapture capture;
    double overlayMs=0;
    titan::GraphicsMenu menu;
    titan::crew::FrameMeter meter;
    titan::LaunchQuality launchQuality;
    titan::crew::Hud districtHud;
    titan::crew::Sky sky;
    titan::crew::Window window;
    titan::crew::WaterPass water;
    titan::crew::Terminal terminal;
    titan::crew::DeskDisplays instruments;
    double skyTime=0;
};

class LumenProject final : public pixie::SceneProject {
public:
    std::string_view Name() const override { return "Lumen"; }

    void Describe(pixie::ComponentTypes& types) const override {
        titan::scenes::Describe(types);
    }

    // ProjectSession::Reset serializes the live World after Capture. Never
    // carry the current camera mask into the next world as authored visibility.
    void Capture(pixie::World&) override { views_.Restore(); }

    void Build(pixie::World& world, pixie::Camera2D& camera) override {
        SceneProject::Build(world, camera);
        graphics_ = &world.Registry().ctx().emplace<BridgeGraphics>();
        views_ = {};
        observing_ = false;
        demo_ = false;
        demoStart_ = 0.0;
        observedStation_.reset();
        graphics_->effects_.Reset();
        selected_ = 0;
        ship_.Reset(TitanSetup(), kRadarExercise);
        static_ = {};
        cdcViewNotice_ = false;
        cameraFeed_ = std::nullopt;
        displayOffset_ = 0;
        displayStation_.reset();
        auxiliaryDisplays_ = true;
        systemsPage_ = SystemsPage::Drive;
        stickOrigin_.reset();
        bigGuns_ = {};
        sideGuns_ = {};
        weaponCameras_.clear();
        for (std::size_t index = 0; index < weapons_.size(); ++index)
            weapons_[index] = titan::WeaponMount(titan_asset::kWeaponBindings[index]);
        BindModels(world);
        graphics_->effects_.BindExterior(world);
        cdcView_.Build(world, selected_);
        if (auto& probe=graphics_->probe) {
            probe->console=titan::scenes::Find(world,titan::scenes::kBridge,titan::scenes::kConsole);
            cdcView_.District().Systems().MeasureWork();
        }
        // Other bridge systems can read the actor's anchor independently of the rendered camera.
        world.Registry().ctx().emplace<const titan::CdcView*>(&cdcView_);
        if (cdcView_.WalkAvailable()) graphics_->characters.Build(cdcView_, world.GetTelemetry());
        LoadBench(world);
        characterControls_ = {};
        discardLook_ = true;
        enterCdcOnUpdate_ = true;
        pitchTarget_ = 0.0;
        shipRotation_ = hullRest_;
        FollowShip();
        world.Registry().ctx().emplace<pixie::WorldView3D>(
            pixie::WorldView3D{[this](pixie::FramebufferSize size) { return Frame(size); }});
        auto& quality = world.Registry().ctx().emplace<pixie::SceneQuality3D>();
        quality.reserveMirror = true;
        quality.drawWorldOverlay = [this, &world](const pixie::View& view) {
            if (graphics_->probe) graphics_->probe->Stamp(Probe::Scene);
            const auto start=std::chrono::steady_clock::now();
            DrawWorldOverlay(world, view);
            graphics_->overlayMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            if (graphics_->probe) graphics_->probe->Stamp(Probe::Overlay);
        };
        world.AddSystem(pixie::SystemPhase::PreUpdate, "Titan rig and camera",
                        [this](pixie::World& current, const pixie::FrameTime& time, const pixie::Input& input) {
                            auto& view = current.Registry().ctx().get<pixie::WorldView3D>();
                            views_.Restore();
                            if (enterCdcOnUpdate_) {
                                enterCdcOnUpdate_ = false;
                                if (cdcView_.WalkAvailable()) cdcView_.SetActive(true);
                                if (StartExteriorDemo()) {
                                    if (bench_.Loaded()) cdcView_.SwitchSeat();
                                    ToggleObserver();
                                    demo_ = true;
                                    demoStart_ = 0.6;
                                    bench_.Wiring().Put("radar_scale", "scale_1", ship_);
                                    for (const auto station : {titan::Station::MainStarboard, titan::Station::MainPort})
                                        ship_.Submit(titan::SetSalvoMode{station, weapons_lab::SalvoMode::Alt});
                                }
                            }
                            const bool onFoot = !observing_ && cdcView_.CharacterActive();
                            const bool seated = !observing_ && cdcView_.Seated() && !cdcView_.FreeCameraActive();
                            const auto command = characterControls_.Sample(input, onFoot, kLookSensitivity, seated);
                            auto& rendering = current.Registry().ctx().get<pixie::SceneQuality3D>();
                            graphics_->launchQuality.Update(rendering);
                            if (graphics_->probe) graphics_->probe->Update(input);
                            graphics_->skyTime+=time.delta;
                            cdcView_.BeginDistrictStep(time.delta);
                            const bool panel = graphics_->terminal.Update(input,cdcView_,rendering.output,
                                (onFoot || (seated && !cdcView_.AtSecondSeat())) && !graphics_->menu.Open(),
                                characterControls_.Focused(),time.delta);
                            const bool menu = panel || graphics_->menu.Update(input, rendering, characterControls_.Focused());
                            cdcView_.SetPace(graphics_->menu.TravelPace());
                            if (menu) characterControls_.Suspend();
                            const bool blocked = menu || !characterControls_.Focused() || characterControls_.Released();
                            graphics_->districtHud.Update(input, onFoot && !blocked);
                            graphics_->capture.Update(input, time.delta, characterControls_.Focused());
                            const bool watchSeat=seated && !cdcView_.AtSecondSeat() && graphics_->terminal.Modular(cdcView_);
                            if (!blocked && seated && !cdcView_.AtSecondSeat() && !watchSeat && input.WasPressed(pixie::Key::Q))
                                graphics_->instruments.NextReport();
                            const bool toggledObserver = !blocked && input.WasPressed(pixie::Key::F10);
                            if (toggledObserver) ToggleObserver();
                            const bool bridgeKeys = !blocked && !toggledObserver && !observing_;
                            const bool toggledFreeCamera = bridgeKeys && input.WasPressed(pixie::Key::F12) &&
                                                           cdcView_.ToggleFreeCamera();
                            const bool toggledExploration = bridgeKeys && !toggledFreeCamera && input.WasPressed(pixie::Key::F11) &&
                                                            cdcView_.ToggleExploration();
                            const bool changedCamera = toggledObserver || toggledFreeCamera || toggledExploration;
                            if (blocked || changedCamera) {
                                bench_.Release();
                                bench_.Point(std::nullopt);
                                stickOrigin_.reset();
                                if (blocked && !menu) cdcView_.StopExploration();
                                if (changedCamera) characterControls_.Suspend();
                                view.capturesPointer = !blocked && !observing_ && (cdcView_.CharacterActive() || cdcView_.Exploring());
                                discardLook_ = true;
                            } else if (observing_) {
                                SelectObserverStation(input);
                            } else if (!cdcView_.FreeCameraActive()) {
                                if (watchSeat) {
                                    if (input.WasPressed(pixie::Key::V)) ToggleView(view);
                                } else SelectWeapon(view, input);
                                if (cdcView_.Seated()) UpdateZoom(view, input, time.delta);
                            }
                            static const pixie::Input noInput;
                            TickShip(time.delta, blocked || watchSeat ? noInput : input);
                            if (!blocked && !changedCamera) UpdateCamera(view, time.delta, input, command);
                            if (panel && onFoot) cdcView_.DriveCharacter({},time.delta);
                            cdcView_.FinishDistrictStep(time.delta);
                            if (blocked || changedCamera || observing_ || !cdcView_.CharacterActive()) {
                                cdcView_.SuspendCharacter();
                                if (!blocked) characterControls_.Suspend();
                            }
                            cdcView_.SetCupHeld(command.cup && !blocked && !changedCamera && !observing_);
                            if (BridgeCamera() || cdcView_.NeedsPassiveMotion())
                                graphics_->characters.Update(cdcView_, time.delta);
                            if (BridgeCamera()) {
                                const auto eye = cdcView_.CameraEye();
                                const auto& probe=graphics_->probe;
                                views_.PresentWhere(current, [&](pixie::ScopeId scope) {
                                    if (probe && probe->mode==Probe::LocalOnly)
                                        return scope==titan::crew::District::Scope(cdcView_.District().Locate(eye));
                                    return cdcView_.District().Visible(scope, eye);
                                }, bench_.Loaded() ? kestrel_ : pixie::Entity{},
                                   probe && (probe->mode==Probe::NoConsole || probe->mode==Probe::NoPrimary) ? probe->console : pixie::Entity{});
                                if (probe) probe->CountModels(current);
                            } else views_.Present(current, titan::scenes::kSpace);
                        });
        world.AddSystem(pixie::SystemPhase::Physics, "Exterior projectiles",
                        [this](pixie::World& current, const pixie::FrameTime& time, const pixie::Input&) {
                            const bool outside = !BridgeCamera();
                            graphics_->effects_.Update(current, time.delta, ship_.Shots(), outside,
                                [this, outside](pixie::Entity entity, const auto& model) {
                                    return outside ? model.visible : SeenOutside(entity, model);
                                });
                        });
    }

    void DrawScreen(pixie::World& world, pixie::ScreenCanvas& screen) override {
        constexpr pixie::TextStyle normal{"fonts/inter-regular.ttf", 14.0, {224, 235, 246}};
        constexpr pixie::TextStyle subdued{"fonts/inter-regular.ttf", 12.0, {153, 175, 193}};
        constexpr pixie::TextStyle title{"fonts/inter-regular.ttf", 16.0, {111, 224, 235}};
        constexpr pixie::TextStyle pending{"fonts/inter-regular.ttf", 12.0, {238, 192, 108}};
        constexpr pixie::TextStyle error{"fonts/inter-regular.ttf", 12.0, {255, 126, 126}};
        const auto size = screen.Size();
        flightLabel_ = graphics_->effects_.FlightLabel(world, selected_);
        const auto& quality = world.Registry().ctx().get<pixie::SceneQuality3D>();
        graphics_->menu.SyncDisplay();
        auto& meter=graphics_->meter;
        if (!graphics_->menu.MeterEnabled()) {
            meter.Reset();
        } else if (graphics_->menu.Open() || graphics_->terminal.Open() || observing_ ||
                   !characterControls_.Focused() || characterControls_.Released() ||
                   !cdcView_.Walking() || cdcView_.FreeCameraActive() || graphics_->districtHud.Map() ||
                   cdcView_.District().RemoteView()) {
            meter.Suspend();
        } else {
            const auto& camera=cdcView_.CharacterState();
            if (std::abs(camera.firstPersonWeight-double(camera.firstPerson))>.005) meter.Suspend();
            else {
                const auto feet=cdcView_.CharacterFeet();
                const auto room=cdcView_.District().Locate(cdcView_.CharacterEye());
                meter.Sample(titan::crew::FrameMeter::Clock::now(),camera.firstPerson,
                             {cdcView_.District().Title(room),feet.x,feet.z,glm::degrees(camera.viewYaw)});
            }
        }
        auto& probe=graphics_->probe;
        if (probe) probe->Stamp(Probe::Screen);
        graphics_->capture.Record(cdcView_, {static_cast<int>(size.x), static_cast<int>(size.y)},
                                  graphics_->characters.Read(), observing_, characterControls_.Focused(), quality,
                                  graphics_->menu.Open(), graphics_->menu.ActiveVsync(), graphics_->terminal.Name(),
                                  graphics_->overlayMs, graphics_->window.Renders(),
                                  probe ? probe->Read(cdcView_.District().Systems()) : nlohmann::json(nullptr));
        if (graphics_->menu.Open()) {
            graphics_->menu.Draw(screen, quality);
            return;
        }
        if (graphics_->terminal.Open()) {
            graphics_->terminal.Draw(screen,cdcView_.District());
            return;
        }
        if (observing_) {
            screen.Rect({16, 16}, {455, 85}, {10, 20, 30, 216});
            screen.Text(std::format("F10  /  Exterior     {}     {}", StationName(), demo_ ? "DEMO" : "MANUAL"),
                        {28, 24}, title);
            screen.Text("WASD Fly   Q/E Down/Up   RMB Look   Shift/Ctrl Speed", {28, 50}, normal);
            screen.Text(demo_ ? "Space Take over    1-4 Station    F9 Stop    F10 Return" :
                                "Space Fire    1-4 Station    F9 Demo    F10 Return", {28, 73}, normal);
            if (!flightLabel_.empty()) {
                screen.Rect({16, 102}, {238, 28}, {10, 20, 30, 216});
                screen.Text(flightLabel_, {28, 107}, pending);
            }
            return;
        }
        if (demo_ && !cdcView_.AtSecondSeat()) {
            screen.Rect({16, 30}, {286, 26}, {10, 20, 30, 216});
            screen.Text("DEMO    F9 Stop    Space Take over", {26, 34}, normal);
        }
        if (cdcView_.AtSecondSeat() && !cdcView_.FreeCameraActive()) {
            DrawBenchHelp(screen);
            return;
        }
        if (cdcView_.Seated() && !cdcView_.FreeCameraActive() && graphics_->terminal.Modular(cdcView_)) {
            titan::crew::BridgeWatchFace::Help(screen,cdcView_,graphics_->terminal.Watch());
            return;
        }
        if (cdcView_.Exploring()) {
            const auto target = cdcView_.AimedInteraction();
            const bool usable = target && target->kind != titan::CdcView::InteractionKind::Display;
            const pxPoint center{size.x * 0.5, size.y * 0.5};
            screen.Circle(center, 3.5, {13, 22, 31, 220});
            screen.Circle(center, 2.0, usable ? pxColorRgba{111, 230, 214} : normal.color);
            const pxPoint bottom{16, size.y - 40};
            screen.Rect(bottom, {std::min(535.0, size.x - 32), 28}, {10, 20, 30, 220});
            screen.Text(cdcView_.Seated() ? "LMB Use   Wheel Zoom   E Stand   A/D Chair rail   F11 Exit" :
                                           "WASD Walk   Alt Free look   LMB Use   X View   L Wave   F11 Exit",
                        {26, size.y - 33}, normal);
            return;
        }
        if (cdcView_.Seated() && !cdcView_.Screens().empty() && !cdcView_.FreeCameraActive()) {
            const pxPoint bottom{16, size.y - 40};
            screen.Rect(bottom, {std::min(840.0, size.x - 32), 28}, {10, 20, 30, 220});
            const std::string_view help = cdcView_.RailMoving() ? "Chair moving · E Stand at a stop" :
                cdcView_.HasRail() ? "X Bridge   F11 Walk   F12 Free camera   Wheel Zoom   A/D Rail   RMB Look   E Stand   V Exterior" :
                "F11 Walk   F12 Free camera   RMB Look   E Stand   V Exterior   C Camera   1-6 Station   G Extend/stow   I Test fit   Arrows Aim";
            screen.Text(help, {26, size.y - 33}, normal);
            return;
        }
        if (cdcView_.FreeCameraActive()) {
            screen.Rect({16, 16}, {417, 58}, {10, 20, 30, 220});
            screen.Text("Free camera   /   F12 Return   F10 Exterior", {28, 26}, title);
            screen.Text("WASD Fly   Q/E Down/Up   RMB Look   Shift/Ctrl Speed", {28, 51}, normal);
            return;
        }
        if (cdcView_.Walking()) {
            if (characterControls_.Released()) {
                screen.Rect({16, 16}, {275, 36}, {10, 20, 30, 220});
                screen.Text("Click to return to the character", {28, 26}, title);
                return;
            }
            graphics_->districtHud.Draw(screen, cdcView_);
            if (graphics_->menu.MeterEnabled() && !graphics_->districtHud.Hidden())
                graphics_->meter.Draw(screen);
            return;
        }
        screen.Rect({16, 16}, {446, 294}, {10, 20, 30, 235});
        screen.Text("CDC  /  EQUIPMENT SELECT", {28, 26}, title);
        for (std::size_t index = 0; index < weapons_.size(); ++index) {
            const auto& weapon = weapons_[index];
            const pxPoint position = SelectorPosition(index);
            screen.Rect(position, kSelectorSize, index == selected_ ? pxColorRgba{36, 65, 83, 255}
                                                                    : pxColorRgba{19, 31, 45, 255});
            if (index == selected_) screen.Rect(position, {3.0, kSelectorSize.y}, {111, 224, 235});
            screen.Text(std::format("{}  {}", index + 1, weapon.Binding().name),
                        {position.x + 10.0, position.y + 2.0}, normal);
            const auto& statusStyle = weapon.Invalid() ? error : weapon.Bound() ? subdued : pending;
            screen.Text(ModelStatus(weapon), {position.x + 10.0, position.y + 19.0}, statusStyle);
        }

        const auto* deployable = SelectedDeployable();
        if (deployable) {
            const auto& gun = GunState(selected_);
            screen.Text(selected_ == kAftStation ? "Aft station" : "Top gun station", {28, 137}, normal);
            screen.Text(titan::TitanDeployable::Status(gun), {28, 162}, gun.Extended() ? normal : pending);
            if (gun.Installed()) {
                screen.Text(std::format("Traverse {:+.1f} deg    Elevation {:+.1f} deg    Extension {:.0f}%",
                                        gun.TraverseDegrees(), gun.ElevationDegrees(),
                                        100.0 * gun.Extension()), {28, 211}, normal);
            }
        } else {
            const auto& weapon = weapons_[selected_];
            const auto& mount = ship_.MountAt(selected_);
            screen.Text(std::format("Traverse    {:+6.1f} deg   {:+.2f} RPM   {:.2f} TW   {:.0f} C",
                                    glm::degrees(mount.traverse.Angle()), mount.traverse.Rpm(),
                                    mount.traverse.Telemetry().motorDraw / 1e12,
                                    mount.traverse.Telemetry().temperature),
                        {28, 137}, normal);
            screen.Text(std::format("Elevation  {:6.1f} deg   {:+.2f} RPM   {:.2f} TW   {:.0f} C",
                                    weapon.Binding().nominalElevationDegrees + glm::degrees(mount.elevation.Angle()),
                                    mount.elevation.Rpm(), mount.elevation.Telemetry().motorDraw / 1e12,
                                    mount.elevation.Telemetry().temperature),
                        {28, 162}, normal);
            if (!titan::IsMainTurret(weapon.Binding()))
                screen.Text("Front mount: provisional reference load", {28, 211}, pending);
            else
                screen.Text("Main mount: provisional mass study", {28, 211}, subdued);
        }
        screen.Text(std::format("Ship pitch  {:+.1f} deg     Fuel {:.0f}%    Reserve {:.0f}%", glm::degrees(ship_.PitchRadians()),
                                ship_.EngineeringMeters().fuel * 100., ship_.EngineeringMeters().Reserve() * 100.),
                    {28, 187}, normal);
        const std::string_view selectionHelp = deployable ?
            deployable->Bound() ? "I Install / remove when stowed    G Extend / stow    Arrows Aim" :
                                  "1-4 Return to an equipped station" :
            "1-4 Select     Left/Right Traverse     Up/Down Elevation";
        screen.Text(selectionHelp, {28, 230}, subdued);
        screen.Text(cdcViewNotice_ ? "Bridge room or operator console unavailable" :
                    following_ && !cameraFeed_ ? "Following Titan     WASD Fly     RMB Look     P Pitch test" :
                    "T Inspect     F Follow Titan     P Pitch test",
                    {28, 249}, cdcViewNotice_ ? pending : subdued);
        screen.Rect(kViewButtonPosition, kViewButtonSize, cdcView_.Available() ? pxColorRgba{36, 65, 83, 255}
                                                                            : pxColorRgba{19, 31, 45, 255});
        const std::string_view viewLabel = !cdcView_.Available() ? "CDC VIEW PENDING [V]" :
                                           cdcView_.Active() ? "SPACE VIEW [V]" : "BACK TO BRIDGE [V]";
        screen.Text(viewLabel, {kViewButtonPosition.x + 10.0, kViewButtonPosition.y + 6.0},
                    cdcView_.Available() ? normal : subdued);
        screen.Rect(kAftButtonPosition, kViewButtonSize, selected_ == kAftStation ? pxColorRgba{36, 65, 83, 255}
                                                                               : pxColorRgba{19, 31, 45, 255});
        screen.Text("AFT STATION [5]", {kAftButtonPosition.x + 10.0, kAftButtonPosition.y + 6.0}, normal);
        radarDisplay_.Draw(screen, ship_);
        if (bigGuns_[1].Bound()) screen.Text("6 Top gun    C Cycle weapon cameras", {28, 319}, subdued);
        if (LoadoutMenuShown()) titan::LoadoutMenu::Draw(screen, ship_, sideGuns_);
        if (cameraFeed_) {
            screen.Rect({16, 341}, {446, 33}, {10, 20, 30, 235});
            screen.Text(std::format("{}   C Next    V Return to CDC", weaponCameras_[*cameraFeed_].id), {28, 351}, normal);
        }
    }

private:
    // The bench of assets/cdc_console_v3, against the right wall of the bridge and facing it. The first one stands against
    // the left wall. The room marks this place as Second_Console_Anchor. Without the bench's model, nothing changes.
    void LoadBench(pixie::World& world) {
        bench_ = {};
        kestrel_ = titan::scenes::Find(world, titan::scenes::kBridge, titan::scenes::kKestrel);
        if (!kestrel_) return;
        const auto& instance = kestrel_.Get<pixie::StaticModelInstance3D>();
        if (!instance.visible) return;
        for (std::size_t index = 0; index < weapons_.size(); ++index)
            bench_.Wiring().SetRestElevation(static_cast<titan::Station>(index), weapons_[index].Binding().nominalElevationDegrees);
        std::error_code missing;
        const auto path = titan::ProjectAsset(instance.model);
        if (!std::filesystem::is_regular_file(path, missing)) return;
        std::string error;
        auto model = titan::BenchModel::Load(path, error);
        if (!model || !model->Eye() || !model->Stand()) {
            std::cerr << "The next console was left out. " << (error.empty() ? "It has no seat." : error) << '\n';
            return;
        }
        const pixie::Transform3D place{.position = titan::ModelPosition(instance), .rotation = titan::ModelRotation(instance)};
        const auto matrix = glm::translate(pxMat4{1.0}, place.position) * glm::mat4_cast(place.rotation);
        const auto at = [&](const pxVec3& point) { return pxVec3(matrix * pxVec4(point, 1.0)); };
        const titan::CdcView::Seat seat{at(model->Eye()->position), place.rotation * model->Eye()->rotation, at(model->Stand()->position), model->EyeFieldDegrees()};
        const auto obstacle = pixie::LoadStaticGlb(titan::ProjectAsset("models/kestrel-collision.glb"), error);
        cdcView_.AddSeat(seat, obstacle ? &*obstacle : nullptr, place);
        bench_.Load(std::move(*model));
        bench_.Place(matrix);
    }

    bool SeenOutside(pixie::Entity entity, const pixie::StaticModelInstance3D& model) const {
        for (std::size_t index = 0; index < bigGuns_.size(); ++index) {
            const auto visible = bigGuns_[index].DisplayVisibility(GunState(kAftStation + index), model.model);
            if (visible) return *visible;
        }
        return views_.VisibleInFeed(entity, model);
    }

    // The cameras of the station in use, in the order the console steps through them.
    const titan::TitanFeed* BenchFeed(std::size_t index) const {
        std::vector<const titan::TitanFeed*> feeds;
        for (const auto& feed : weaponCameras_) if (FeedAvailable(feed, selected_)) feeds.push_back(&feed);
        // The one that looks most along the barrels comes first.
        const auto barrel = ship_.BarrelDirection(static_cast<titan::Station>(selected_));
        if (barrel) {
            const pxVec3 ahead = hullRest_ * pxVec3{(*barrel)[0], (*barrel)[1], (*barrel)[2]};
            const auto along = [&](const titan::TitanFeed* feed) {
                const auto& part = feed->part.Get<pixie::StaticModelInstance3D>();
                return -glm::dot(titan::ModelRotation(part) * feed->rotation * pxVec3{0, 0, -1}, ahead);
            };
            std::ranges::stable_sort(feeds, {}, along);
        }
        if (index >= feeds.size()) return nullptr;
        const auto count = static_cast<int>(feeds.size());
        const int first = (bench_.Wiring().CameraOffset() % count + count) % count;
        return feeds[(static_cast<std::size_t>(first) + index) % feeds.size()];
    }
    const titan::TitanFeed* FeedOf(titan::BenchWiring::Page page) const {
        using Page = titan::BenchWiring::Page;
        return page == Page::MainCamera ? BenchFeed(0) : page == Page::AuxiliaryCamera ? BenchFeed(1) : nullptr;
    }

    pixie::View BenchCameraView(const titan::TitanFeed& feed, pixie::FramebufferSize size) const {
        return titan::BenchScreens::CameraView(MakeFeedView(feed, size), bench_.Wiring().CameraMag());
    }

    std::vector<titan::CdcDisplays::Picture> BenchPictures(std::string_view face, pixie::FramebufferSize layout) const {
        const auto number = titan::BenchWiring::ScreenNumber(face);
        if (!number) return {};
        const auto& wiring = bench_.Wiring();
        if (*number != 0 || !wiring.MainIsSplit()) {
            const auto* feed = FeedOf(wiring.PageOf(*number));
            if (!feed) return {};
            return {{{}, layout, BenchCameraView(*feed, layout)}};
        }
        std::vector<titan::CdcDisplays::Picture> pictures;
        for (std::size_t quarter = 0; quarter < 4; ++quarter) {
            const auto* feed = FeedOf(wiring.QuarterPage(quarter));
            if (!feed) continue;
            const auto area = titan::BenchScreens::Quarter({static_cast<double>(layout.width), static_cast<double>(layout.height)}, quarter);
            const pixie::FramebufferSize size{static_cast<int>(area.size.x), static_cast<int>(area.size.y)};
            pictures.push_back({area.origin, size, BenchCameraView(*feed, size)});
        }
        return pictures;
    }

    void PaintBenchPage(titan::BenchWiring::Page page, const titan::BenchScreens::Area& area, pixie::ScreenCanvas& screen) const {
        using Page = titan::BenchWiring::Page;
        using titan::BenchScreens;
        const auto station = static_cast<titan::Station>(selected_);
        switch (page) {
            case Page::MainCamera:
            case Page::AuxiliaryCamera: {
                const auto* feed = FeedOf(page);
                if (feed && page == Page::MainCamera) {
                    const auto view = BenchCameraView(*feed, {static_cast<int>(area.size.x), static_cast<int>(area.size.y)});
                    titan::TargetPanel::DrawMarks(screen, view, FeedEye(*feed), ship_, station,
                                                  [this](const pxVec3& direction) { return hullRest_ * direction; }, area.origin, area.size);
                }
                std::string label = feed ? feed->id : "no camera at this station";
                for (auto& letter : label) letter = letter == '_' ? ' ' : static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
                BenchScreens::CameraLabel(screen, area, label, feed ? bench_.Wiring().CameraMag() : 0,
                                          feed ? flightLabel_ : std::string_view{});
                break;
            }
            case Page::TargetCamera: BenchScreens::TargetCamera(screen, area, ship_, bench_.Wiring().CameraMag()); break;
            case Page::TargetData: BenchScreens::TargetData(screen, area, ship_); break;
            case Page::FiringData: BenchScreens::FiringData(screen, area, ship_, bench_.Wiring()); break;
            case Page::GearSetup: BenchScreens::GearSetup(screen, area, ship_, station); break;
            // The logs have no content until the owner decides what they show. For now they lend their pages to the
            // working drawings of the energy, and to the controls of the bus.
            case Page::LogPower: titan::EnergyScreens::Power(screen, area, ship_, station); break;
            case Page::LogCooling: titan::EnergyScreens::Fluids(screen, area, ship_, station); break;
            case Page::LogHull: titan::EnergyScreens::Motor(screen, area, ship_, station); break;
            case titan::BusPage::kPage: titan::EnergyScreens::Bus(screen, area, ship_, bench_.Wiring()); break;
        }
    }

    void PaintBench(std::string_view face, pixie::ScreenCanvas& screen) const {
        using titan::BenchScreens;
        const auto& wiring = bench_.Wiring();
        if (face == "radar") return BenchScreens::Radar(screen, ship_, wiring.RadarScale());
        if (face == "thermal") return BenchScreens::Thermal(screen, ship_, static_cast<titan::Station>(selected_));
        if (face == "limit_line") return BenchScreens::LimitLine(screen, wiring.Limit(ship_));
        if (face == "plate_radar_mode") {
            constexpr std::array modes{"STANDBY", "SEARCH", "TRACK", "STARE"};
            return BenchScreens::Plate(screen, modes[static_cast<std::size_t>(ship_.CurrentRadarMode())]);
        }
        if (face.starts_with("plate_display_"))
            return BenchScreens::Plate(screen, titan::BenchWiring::PageName(wiring.PageOf(static_cast<std::size_t>(face.back() - '0'))));
        const auto number = titan::BenchWiring::ScreenNumber(face);
        if (!number) return;
        if (*number != 0 || !wiring.MainIsSplit()) return PaintBenchPage(wiring.PageOf(*number), BenchScreens::Whole(screen), screen);
        for (std::size_t quarter = 0; quarter < 4; ++quarter)
            PaintBenchPage(wiring.QuarterPage(quarter), BenchScreens::Quarter(screen.Size(), quarter), screen);
        const auto size = screen.Size();
        screen.FlushLayer();
        screen.Rect({size.x * 0.5 - 0.6, 0}, {1.2, size.y}, BenchScreens::kLine);
        screen.Rect({0, size.y * 0.5 - 0.6}, {size.x, 1.2}, BenchScreens::kLine);
        // The quarter that the page selector changes.
        const auto chosen = BenchScreens::Quarter(size, wiring.Quarter());
        screen.Rect(chosen.origin, {chosen.size.x, 2.0}, BenchScreens::kMint);
    }

    void DrawWorldOverlay(pixie::World& world, const pixie::View& view) {
        if (!BridgeCamera()) {
            if (cdcView_.District().Enabled()) graphics_->sky.PaintSpace(view,graphics_->skyTime);
            graphics_->effects_.Draw(world, view);
            return;
        }
        const auto& district=cdcView_.District();
        // Decode the shared wall and greenhouse textures before the first walk.
        if (district.Enabled()) graphics_->sky.PrepareOutlook();
        if (district.Enabled() && district.Visible(titan::crew::kCommons,cdcView_.CameraEye()) &&
            titan::crew::Window::InSight(view)) {
            const auto& clock=district.Outlook();
            GLuint picture=0;
            if (clock.LiveBlend()>0 && hull_) {
                // A cool fill for the dark flank of the leisure picture only.
                const std::array fill{lights_[0],pixie::Light3D{.kind=pixie::LightKind3D::Directional,
                    .direction=glm::normalize(pxVec3{.56,.37,.73}),.color={.64f,.813f,1.f},.intensity=1.08f}};
                const pixie::Lighting3D light{.ambient={.77f,.82f,.91f},.lights=fill};
                const auto origin=titan::ModelPosition(hull_.Get<pixie::StaticModelInstance3D>());
                picture=graphics_->window.Draw(clock,graphics_->skyTime,origin,shipRotation_,world,
                    graphics_->displays_,[this](pixie::Entity entity,const auto& model){
                        return SeenOutside(entity,model);
                    },light,graphics_->sky);
            }
            graphics_->sky.PaintOutlook(view,clock,-1.,picture);
        }
        if (district.Enabled() && district.Visible(titan::crew::kGarden,cdcView_.CameraEye()))
            graphics_->sky.PaintOutlook(view,district.Outlook(),district.GardenHour());
        const auto& probe=graphics_->probe;
        if (district.Enabled()) {
            const bool reports=cdcView_.SeeBridge() && (!probe || (probe->mode!=Probe::NoConsole &&
                probe->mode!=Probe::NoScreens && probe->mode!=Probe::NoPrimary));
            graphics_->instruments.Draw(view,district,graphics_->terminal.Keys(),
                district.Visible(titan::crew::kEngineering,cdcView_.CameraEye()),reports,
                reports ? cdcView_.ConsoleTransform() : pxMat4(1.),graphics_->terminal.Watch(),cdcView_.Screens());
        }
        if (probe) probe->Stamp(Probe::BeforeWater);
        if (district.Enabled() && (!probe || probe->mode!=Probe::NoWater)) {
            const bool drawn=graphics_->water.Draw(view,district.Systems(),district.Outlook().Daylight());
            if (probe) probe->waterDrawn=drawn;
        }
        if (probe) {
            probe->Stamp(Probe::AfterWater);
            if (probe->mode==Probe::NoConsole) return;
        }
        if (!cdcView_.SeeBridge()) return;
        const pixie::Lighting3D outside{.ambient = {0.75f, 0.79f, 0.86f}, .lights = lights_};
        const titan::CdcDisplays::Exterior feedSource{world, graphics_->effects_,
            [this](pixie::Entity entity, const auto& model) { return SeenOutside(entity, model); },
            cdcView_.Seated() ? -1. : graphics_->skyTime, probe ? &probe->displays : nullptr,
            probe && probe->mode==Probe::RawFeeds};
        if (bench_.Loaded() && (!probe || probe->mode!=Probe::NoBench)) DrawBench(view, outside, feedSource);
        if (probe && (probe->mode==Probe::NoScreens || probe->mode==Probe::NoPrimary)) return;
        if (cdcView_.Screens().empty() || cdcView_.NearSecondSeat() || graphics_->terminal.Modular(cdcView_)) return;
        graphics_->displays_.Draw(titan::CdcDisplays::Group::Primary,view, cdcView_.ConsoleTransform(), cdcView_.Screens(), cdcView_.ZoomFactor() > 1.2 ? 2 : 1,
            [this](std::string_view face, pixie::FramebufferSize layout) -> std::vector<titan::CdcDisplays::Picture> {
                const auto* feed = DisplayFeed(face);
                if (!feed) return {};
                return {{{}, layout, MakeFeedView(*feed, layout)}};
            },
            feedSource, outside,
            [this](std::string_view face, pixie::ScreenCanvas& output) {
                PaintDisplay(face, output);
                static_.Draw(output, face);
            });
    }

    void DrawBench(const pixie::View& view, const pixie::Lighting3D& outside, const titan::CdcDisplays::Exterior& feedSource) {
        graphics_->benchRenderer_.Draw(view, bench_.Placement(), bench_.Model(),
            [this](std::size_t node) { return bench_.Pointed(node); },
            graphics_->probe ? &graphics_->probe->bench : nullptr);
        if (graphics_->probe && graphics_->probe->mode==Probe::NoScreens) return;
        if (!cdcView_.NearSecondSeat()) return;
        graphics_->displays_.Draw(titan::CdcDisplays::Group::Bench,view, bench_.Placement(), bench_.Model().Screens(), cdcView_.ZoomFactor() > 1.6 ? 3 : 2,
            [this](std::string_view face, pixie::FramebufferSize layout) { return BenchPictures(face, layout); },
            feedSource, outside,
            [this](std::string_view face, pixie::ScreenCanvas& output) {
                PaintBench(face, output);
                // The plates are lit labels, not screens.
                if (!face.starts_with("plate_")) static_.Draw(output, face);
            });
    }

    void DrawBenchHelp(pixie::ScreenCanvas& screen) const {
        constexpr pixie::TextStyle normal{"fonts/inter-regular.ttf", 14.0, {224, 235, 246}};
        constexpr pixie::TextStyle name{"fonts/inter-regular.ttf", 16.0, {111, 224, 235}};
        const auto size = screen.Size();
        if (cdcView_.Exploring()) {
            const pxPoint center{size.x * 0.5, size.y * 0.5};
            screen.Circle(center, 3.5, {13, 22, 31, 220});
            screen.Circle(center, 2.0, bench_.OnControl() ? pxColorRgba{111, 230, 214} : normal.color);
        }
        const std::string_view help = demo_ ? "DEMO     1-4 Station     F9 Stop     Space Take over     F10 Exterior     E Stand" :
                                      "LMB Use   Wheel Turn or zoom   Ctrl+Wheel Zoom   RMB Look   Arrows Aim   Space Fire   "
                                      "W/S Counter   E Stand   Backspace Other console   F10 Exterior   F11 Crosshair";
        screen.Rect({0, 0}, {size.x, 24}, {10, 20, 30, 200}); // above the bench, where it covers no control
        screen.Text(help, {(size.x - screen.MeasureText(help, normal).x) * 0.5, 4}, normal);
        const auto label = bench_.Label(ship_);
        if (label.empty()) return;
        const auto extent = screen.MeasureText(label, name);
        const pxPoint at{(size.x - extent.x) * 0.5, size.y - 40};
        screen.Rect({at.x - 12, at.y - 6}, {extent.x + 24, extent.y + 12}, {10, 20, 30, 230});
        screen.Text(label, at, name);
    }

    // The operator's hands on the next console.
    void UseBench(const pixie::Input& input, bool aimed, bool hasCursor) {
        const auto frame = cdcView_.Viewport();
        const pxPoint cursor = input.Cursor();
        const pxPoint pixel = aimed ? pxPoint{frame.width * 0.5, frame.height * 0.5} : cursor;
        if (!stickOrigin_ || bench_.Sliding()) bench_.Point(aimed || hasCursor ? cdcView_.Ray(pixel) : std::nullopt);
        if (input.WasPressed(pixie::MouseButton::Left) && (aimed || hasCursor)) {
            if (bench_.OnControl()) {
                bench_.Press(ship_);
                stickOrigin_ = cursor;
            } else if (const auto screen = bench_.OnScreen(); screen && screen->first == "radar") {
                const auto pick = titan::CdcRadar::ClickRound(screen->second, titan::BenchScreens::ScaleKm(bench_.Wiring().RadarScale()));
                if (pick) ship_.Submit(*pick);
            }
        }
        if (!stickOrigin_) return;
        if (input.IsDown(pixie::MouseButton::Left)) {
            bench_.Drag(cursor - *stickOrigin_, ship_);
        } else {
            bench_.Release();
            stickOrigin_.reset();
        }
    }

    enum class SystemsPage { Damage, Drive, Power, Thermal };

    std::string_view StationName() const {
        if (selected_ < weapons_.size()) return weapons_[selected_].Binding().name;
        return selected_ == kAftStation ? "Aft station" : "Top gun station";
    }

    std::optional<titan::TurretTemperatures> StationTemperatures() const {
        if (selected_ >= weapons_.size() || !weapons_[selected_].Bound()) return std::nullopt;
        const auto& mount = ship_.MountAt(selected_);
        return titan::TurretTemperatures{
            mount.traverse.MotorTemperature(), mount.traverse.TransmissionTemperature(),
            mount.elevation.MotorTemperature(), mount.elevation.TransmissionTemperature(),
        };
    }

    void PaintDisplay(std::string_view face, pixie::ScreenCanvas& screen) const {
        const pxVec2 size = screen.Size();
        constexpr pxColorRgba blue{111, 224, 235};
        constexpr pxColorRgba grey{153, 175, 193};
        constexpr pixie::TextStyle heading{"fonts/inter-regular.ttf", 24, blue};
        constexpr pixie::TextStyle body{"fonts/inter-regular.ttf", 19, {224, 235, 246}};
        constexpr pixie::TextStyle detail{"fonts/inter-regular.ttf", 15, grey};
        if (TargetCameraOn(face)) {
            titan::ContactPanel::Draw(screen, ship_);
            return;
        }
        if (face.starts_with("camera_")) {
            const auto* feed = DisplayFeed(face);
            if (!feed) {
                const bool auxiliary = face != "camera_main" && !auxiliaryDisplays_;
                screen.Text(auxiliary ? "Auxiliary display off" : "No camera feed available", {16, 18}, heading);
                if (!auxiliary) screen.Text("Select an equipped station or extend its gun", {16, 51}, detail);
                return;
            }
            if (face == "camera_main" && !displayStation_) {
                const auto view = MakeFeedView(*feed, {static_cast<int>(size.x), static_cast<int>(size.y)});
                titan::TargetPanel::DrawMarks(screen, view, FeedEye(*feed), ship_, static_cast<titan::Station>(selected_),
                                              [this](const pxVec3& direction) { return hullRest_ * direction; });
                if (!flightLabel_.empty()) screen.Text(flightLabel_, {10, 8}, detail);
            }
            screen.Rect({0, size.y - 29}, {size.x, 29}, {7, 16, 27, 218});
            std::string label = feed->id;
            std::ranges::replace(label, '_', ' ');
            screen.Text(label, {10, size.y - 24}, detail);
            return;
        }
        if (face == "radar") {
            titan::CdcRadar::DrawFace(screen, ship_);
            return;
        }
        if (face == "thermal_metrics") {
            titan::CdcThermalView::DrawInstruments(screen, StationName(), StationTemperatures());
            return;
        }
        const auto* deployable = SelectedDeployable();
        const std::string_view status = deployable ? titan::TitanDeployable::Status(GunState(selected_)) :
                                                     ModelStatus(weapons_[selected_]);
        if (face == "status") {
            screen.Text(std::format("{}   |   {}", StationName(), status), {10, 2}, detail);
            return;
        }
        if (face == "systems") {
            if (systemsPage_ == SystemsPage::Thermal) {
                const int barrels = deployable ? 2 : static_cast<int>(ship_.MountAt(selected_).guns.Barrels().size());
                titan::CdcThermalView::DrawMap(screen, StationName(), barrels, StationTemperatures());
                return;
            }
            const auto page = [this]() -> std::string_view {
                switch (systemsPage_) {
                    case SystemsPage::Damage: return "GUNS";
                    case SystemsPage::Drive: return "DRIVE";
                    case SystemsPage::Power: return "POWER";
                    case SystemsPage::Thermal: return "THERMAL";
                }
                return {};
            }();
            screen.Text(page, {18, 12}, heading);
            screen.Text(std::format("{}   |   {}", StationName(), status), {18, 46}, body);
            if (systemsPage_ == SystemsPage::Drive) {
                if (!deployable) titan::DrivePanel::Draw(screen, ship_.MountAt(selected_).traverse);
                if (deployable) {
                    const auto& gun = GunState(selected_);
                    screen.Text(std::format("Extension {:.0f}%   Traverse {:+.1f}°   Elevation {:+.1f}°",
                                            100.0 * gun.Extension(), gun.TraverseDegrees(), gun.ElevationDegrees()),
                                {18, 110}, detail);
                }
                titan::TargetPanel::Draw(screen, ship_, static_cast<titan::Station>(selected_),
                                         bench_.Wiring().CounterOf(static_cast<titan::Station>(selected_)),
                                         bench_.Wiring().Automatic().Of(static_cast<titan::Station>(selected_)));
            } else if (systemsPage_ == SystemsPage::Power) {
                titan::PowerPanel::Draw(screen, ship_, selected_);
            } else {
                if (deployable) titan::GunPanel::DrawBig(screen, ship_, static_cast<titan::Station>(selected_));
                else titan::GunPanel::Draw(screen, ship_, selected_);
            }
        }
    }

    void BindModels(pixie::World& world) {
        hull_ = titan::scenes::Find(world, titan::scenes::kSpace, titan::scenes::kHull);
        hullRest_ = glm::dquat{1.0, 0.0, 0.0, 0.0};
        shipCenter_ = {};
        titan::scenes::EachSpaceModel(world, [this](pixie::Entity entity, pixie::StaticModelInstance3D& model) {
            for (auto& weapon : weapons_) weapon.Observe(entity, model);
        });
        if (!hull_) return;

        const auto& hull = hull_.Get<pixie::StaticModelInstance3D>();
        hullRest_ = titan::ModelRotation(hull);
        shipCenter_ = titan::ModelPosition(hull) + hullRest_ * pxVec3{titan_asset::kShipCenterX, 0.0, 0.0};
        for (auto& weapon : weapons_) weapon.BindToHull(hull);
        sideGuns_.Bind(world, hull);
#if defined(LUMEN_HAS_TITAN_RIG)
        auto rig = titan::ReadTitanRigExport(titan_asset::kDeployableWeapons, titan_asset::kWeaponCameras);
        const auto muzzles = titan::ReadWeaponMuzzles(titan_asset::kWeaponMuzzles);
        for (std::size_t index = 0; index < weapons_.size(); ++index) {
            const auto* muzzle = MuzzleOf(muzzles, weapons_[index].Binding().id);
            if (!muzzle) continue;
            graphics_->effects_.Bind(index, *muzzle, weapons_[index].Binding().gunCount);
            if (const auto geometry = weapons_[index].Geometry(*muzzle))
                ship_.ConfigureWeapon(static_cast<titan::Station>(index), *geometry);
        }
        for (std::size_t index = 0; index < bigGuns_.size(); ++index) {
            auto motion = rig.stowedWeapons[index].Motion();
            // The ship's layout holds 22 rounds for the rear gun and 52 for the top gun, two of them ready.
            motion.magazineRounds = index == 0 ? 20 : 50;
            const auto geometry = [setup = rig.stowedWeapons[index]](const pxVec3& barrel) { return setup.Geometry(barrel); };
            bigGuns_[index].Bind(world, hull, std::move(rig.stowedWeapons[index]));
            if (!bigGuns_[index].Bound()) continue;
            const auto station = static_cast<titan::Station>(kAftStation + index);
            ship_.ConfigureGun(station, motion);
            if (const auto* muzzle = MuzzleOf(muzzles, index == 0 ? "rear_gun" : "top_gun")) {
                graphics_->effects_.Bind(kAftStation + index, *muzzle, 1);
                ship_.ConfigureWeapon(station, geometry(muzzle->direction));
            }
        }
        weaponCameras_ = std::move(rig.feeds);
        titan::scenes::EachSpaceModel(world, [this](pixie::Entity entity, const pixie::StaticModelInstance3D& model) {
            graphics_->effects_.Observe(entity, model.model);
            for (auto& feed : weaponCameras_) {
                if (feed.partModel == model.model) feed.part = entity;
            }
        });
#endif
    }

    static const titan::WeaponMuzzle* MuzzleOf(const std::vector<titan::WeaponMuzzle>& muzzles, std::string_view station) {
        const auto found = std::ranges::find(muzzles, station, &titan::WeaponMuzzle::station);
        return found == muzzles.end() ? nullptr : &*found;
    }

    // The test menu shows in the view from outside, where what it changes can be seen.
    bool LoadoutMenuShown() const { return !observing_ && !cdcView_.Active() && weapons_[0].TakesGuns(); }

    void Install(const titan::LoadoutMenu::Choice& choice) {
        using Row = titan::LoadoutMenu::Row;
        if (choice.option == titan::LoadoutMenu::Current(choice.row, ship_, sideGuns_)) return;
        switch (choice.row) {
        case Row::MainStarboard:
        case Row::MainPort: {
            const auto index = static_cast<std::size_t>(choice.row);
            const int guns = static_cast<int>(choice.option) + 1;
            ship_.Submit(titan::InstallGuns{static_cast<titan::Station>(index), titan::SetupOf(weapons_[index].Binding(), guns)});
            graphics_->effects_.SetGuns(index, guns);
            break;
        }
        case Row::SideStarboard: sideGuns_.Install(titan::SideGuns::Flank::Starboard, static_cast<titan::SideGuns::Loadout>(choice.option)); break;
        case Row::SidePort: sideGuns_.Install(titan::SideGuns::Flank::Port, static_cast<titan::SideGuns::Loadout>(choice.option)); break;
        case Row::RearGun: ship_.Submit(titan::ToggleGunInstallation{titan::Station::RearGun}); break;
        case Row::TopGun: ship_.Submit(titan::ToggleGunInstallation{titan::Station::TopGun}); break;
        }
    }

    const titan::TitanDeployable* SelectedDeployable() const {
        return selected_ >= kAftStation ? &bigGuns_[selected_ - kAftStation] : nullptr;
    }

    const titan::BigGun& GunState(std::size_t station) const {
        return ship_.GunAt(static_cast<titan::Station>(station));
    }

    bool FeedAvailable(const titan::TitanFeed& feed, std::size_t station) const {
        if (!feed.part) return false;
        if (station >= kAftStation) {
            const auto& deployable = bigGuns_[station - kAftStation];
            return deployable.Bound() && feed.partModel == deployable.CradleModel() &&
                   (!feed.requiresExtension || GunState(station).Extended());
        }
        const auto& weapon = weapons_[station];
        return weapon.Bound() && (feed.partModel == weapon.Binding().traverseModel ||
                                  feed.partModel == weapon.Binding().elevationModel);
    }

    // Until the next console has a page for it, the target camera takes the main screen while it is on.
    bool TargetCameraOn(std::string_view face) const { return face == "camera_main" && ship_.Contacts().CameraOn(); }

    const titan::TitanFeed* DisplayFeed(std::string_view face) const {
        if (TargetCameraOn(face)) return nullptr;
        if (!face.starts_with("camera_") || (face != "camera_main" && !auxiliaryDisplays_)) return nullptr;
        std::array<const titan::TitanFeed*, 8> feeds{};
        const std::size_t station = displayStation_.value_or(selected_);
        std::size_t count = 0;
        for (const auto& feed : weaponCameras_) {
            if (FeedAvailable(feed, station) && count < feeds.size()) feeds[count++] = &feed;
        }
        const std::size_t other = face == "camera_aux_left" ? 1 : face == "camera_aux_right" ? 2 : 0;
        if (other < count) {
            const auto modulus = static_cast<int>(count);
            const auto base = static_cast<std::size_t>((displayOffset_ % modulus + modulus) % modulus);
            return feeds[(base + other) % count];
        }
        if (other == 0) return nullptr;
        const std::size_t fallback = other == 1 ? 0 : 1;
        for (const auto& feed : weaponCameras_) {
            if (FeedAvailable(feed, station == fallback ? 1 - fallback : fallback)) return &feed;
        }
        return nullptr;
    }

    // An overheated barrel shakes its mount, and the cameras on it with it.
    glm::dquat FeedShake(const titan::TitanFeed& feed) const {
        for (std::size_t index = 0; index < weapons_.size(); ++index) {
            const auto& binding = weapons_[index].Binding();
            if (feed.partModel != binding.traverseModel && feed.partModel != binding.elevationModel) continue;
            const double shake = ship_.MountAt(index).guns.Shake();
            if (shake < 1e-3) return {1.0, 0.0, 0.0, 0.0};
            // Uneven frequencies, so the movement never settles into a rhythm.
            const double time = ship_.Time();
            const double across = std::sin(61.0 * time) + 0.6 * std::sin(97.3 * time + 1.0);
            const double along = std::sin(53.7 * time + 2.0) + 0.6 * std::sin(88.1 * time);
            constexpr double kMostRadians = 0.02;
            return glm::angleAxis(kMostRadians * shake * across, pxVec3{1, 0, 0}) *
                   glm::angleAxis(kMostRadians * shake * along, pxVec3{0, 1, 0});
        }
        return {1.0, 0.0, 0.0, 0.0};
    }

    static pxVec3 FeedEye(const titan::TitanFeed& feed) {
        const auto& part = feed.part.Get<pixie::StaticModelInstance3D>();
        return titan::ModelPosition(part) + titan::ModelRotation(part) * feed.offset;
    }

    pixie::View MakeFeedView(const titan::TitanFeed& feed, pixie::FramebufferSize size) const {
        const auto& part = feed.part.Get<pixie::StaticModelInstance3D>();
        const glm::dquat partRotation = titan::ModelRotation(part);
        const glm::dquat orientation = partRotation * feed.rotation * FeedShake(feed);
        const pxVec3 eye = FeedEye(feed);
        pixie::Camera3D camera;
        camera.SetViewport(size);
        camera.LookAt(eye, eye + orientation * pxVec3{0, 0, -1}, orientation * kUp);
        camera.SetPerspective(feed.verticalFovDegrees, 1.0, titan::Projectile3D::kRangeMeters + 20'000.0);
        return camera.MakeView();
    }

    bool CycleFeed() {
        if (weaponCameras_.empty()) return false;
        const std::size_t count = weaponCameras_.size();
        const std::size_t first = cameraFeed_ ? (*cameraFeed_ + 1) % count : 0;
        for (std::size_t offset = 0; offset < count; ++offset) {
            const std::size_t index = (first + offset) % count;
            if (!FeedAvailable(weaponCameras_[index], selected_)) continue;
            cameraFeed_ = index;
            cdcView_.SetActive(false);
            return true;
        }
        return false;
    }

    bool PressConsoleButton(std::string_view action) {
        if ((action.starts_with("select_weapon_") && action.size() == 15) ||
            (action.starts_with("select_station_") && action.size() == 16)) {
            const auto index = static_cast<std::size_t>(action.back() - '1');
            if (index <= kTopStation) selected_ = index;
        } else if (action == "external_view" || action == "return_exterior" || action == "camera_weapon") {
            return true;
        } else if (action == "camera_next") {
            ++displayOffset_;
        } else if (action == "camera_previous") {
            --displayOffset_;
        } else if (action == "camera_main") {
            displayStation_.reset();
            displayOffset_ = 0;
        } else if (action == "camera_pip" || action == "camera_aux_toggle") {
            auxiliaryDisplays_ = !auxiliaryDisplays_;
        } else if (action == "camera_forward" || action == "camera_aft" || action == "camera_left" ||
                   action == "camera_right" || action == "camera_dorsal" || action == "camera_ventral") {
            constexpr std::pair<std::string_view, std::size_t> stations[]{
                {"camera_forward", 2}, {"camera_aft", kAftStation}, {"camera_left", 1},
                {"camera_right", 0}, {"camera_dorsal", kTopStation}, {"camera_ventral", 0},
            };
            for (const auto& [camera, station] : stations) if (action == camera) displayStation_ = station;
            displayOffset_ = action == "camera_ventral" ? 1 : 0;
        } else if (action == "radar_select") {
            ship_.Submit(titan::SelectNextContact{});
        } else if (action == "radar_clear" || action == "lock_release") {
            ship_.Submit(titan::ClearContact{});
        } else if (action == "radar_interrogate" || action == "interrogate") {
            ship_.Submit(titan::InterrogateContact{});
        } else if (action == "weapon_deploy" && selected_ >= kAftStation) {
            ToggleGunExtension();
        } else if ((action == "weapon_extend" || action == "weapon_stow") && selected_ >= kAftStation) {
            ship_.Submit(titan::OrderGunExtension{static_cast<titan::Station>(selected_), action == "weapon_extend"});
        } else if ((action == "weapon_install" || action == "weapon_install_dev") && selected_ >= kAftStation) {
            ship_.Submit(titan::ToggleGunInstallation{static_cast<titan::Station>(selected_)});
        } else if (action == "systems_page_damage") {
            systemsPage_ = SystemsPage::Damage;
        } else if (action == "systems_page_drive") {
            systemsPage_ = SystemsPage::Drive;
        } else if (action == "systems_page_power") {
            systemsPage_ = SystemsPage::Power;
        } else if (action == "systems_page_thermal" || action == "thermal_quick_view") {
            systemsPage_ = SystemsPage::Thermal;
        }
        return false;
    }

    bool Interact(const titan::CdcView::Interaction& target, pxPoint cursor) {
        using Kind = titan::CdcView::InteractionKind;
        switch (target.kind) {
        case Kind::Chair:
            if (cdcView_.ToggleSeat()) discardLook_ = true;
            break;
        case Kind::Button:
            return PressConsoleButton(target.action);
        case Kind::Stick:
            stickOrigin_ = cursor;
            break;
        case Kind::Radar:
            if (const auto pick = titan::CdcRadar::ClickFace(target.uv)) ship_.Submit(*pick);
            break;
        case Kind::Camera:
            ++displayOffset_;
            break;
        case Kind::Display:
            break;
        }
        return false;
    }

    void ToggleView(pixie::WorldView3D& view) {
        stickOrigin_.reset();
        cameraFeed_.reset();
        cdcViewNotice_ = !cdcView_.Toggle();
        view.capturesPointer = false;
        discardLook_ = true;
    }

    void SelectWeapon(pixie::WorldView3D& view, const pixie::Input& input) {
        const std::size_t previous = selected_;
        const bool atBench = cdcView_.AtSecondSeat();
        const bool gearKeys = cdcView_.Seated() && !atBench && selected_ < weapons_.size() &&
                              titan::DrivePanel::ReadGearKeys(input, ship_, static_cast<titan::Station>(selected_));
        for (std::size_t index = 0; index < weapons_.size() && !gearKeys; ++index) {
            if (input.WasPressed(kSelectorKeys[index])) selected_ = index;
        }
        if (!cdcView_.Walking() && input.WasPressed(pixie::Key::Num5)) selected_ = kAftStation;
        if (!cdcView_.Walking() && bigGuns_[1].Bound() && input.WasPressed(pixie::Key::Num6)) selected_ = kTopStation;
        bool changeView = input.WasPressed(pixie::Key::V);
        const bool nextFeed = !cdcView_.Walking() && input.WasPressed(pixie::Key::C);
        const bool aimed = cdcView_.Exploring();
        const bool hasCursor = !cdcView_.Walking() && !view.capturesPointer && !input.IsDown(pixie::MouseButton::Right);
        bench_.Wiring().Select(static_cast<titan::Station>(selected_));
        if (atBench) {
            UseBench(input, aimed, hasCursor);
            selected_ = static_cast<std::size_t>(bench_.Wiring().Selected());
        } else {
            bench_.Point(std::nullopt);
        }
        if (!atBench && input.WasPressed(pixie::MouseButton::Left) && (aimed || hasCursor)) {
            const pxPoint cursor = input.Cursor();
            const auto target = aimed ? cdcView_.AimedInteraction() : cdcView_.ConsoleInteraction(cursor);
            if (target) {
                changeView = Interact(*target, cursor) || changeView;
            } else if (!aimed) {
                if (const auto choice = LoadoutMenuShown() ? titan::LoadoutMenu::Pick(cursor) : std::nullopt) {
                    Install(*choice);
                } else if (Contains(cursor, kViewButtonPosition, kViewButtonSize)) {
                    changeView = true;
                } else if (Contains(cursor, kAftButtonPosition, kViewButtonSize)) {
                    selected_ = kAftStation;
                } else if (Contains(cursor, {16, 16}, {446, 294})) {
                    for (std::size_t index = 0; index < weapons_.size(); ++index) {
                        if (Contains(cursor, SelectorPosition(index), kSelectorSize)) selected_ = index;
                    }
                } else if (!cdcView_.Seated() || cdcView_.Screens().empty()) {
                    if (const auto pick = radarDisplay_.Click(cursor)) ship_.Submit(*pick);
                }
            }
        }

        if (previous != selected_) {
            if (cameraFeed_) {
                cameraFeed_.reset();
                cdcView_.SetActive(true);
            }
            displayOffset_ = 0;
            displayStation_.reset();
            cdcView_.SetSelection(selected_);
        }
        if (changeView) {
            ToggleView(view);
        } else if (nextFeed) {
            if (atBench) {
                bench_.Wiring().Push("camera_next", ship_);
            } else if (cdcView_.Seated() && !cdcView_.Screens().empty()) {
                ++displayOffset_;
            } else if (CycleFeed()) {
                view.capturesPointer = false;
                discardLook_ = true;
            }
        }
    }

    void ToggleGunExtension() {
        const auto station = static_cast<titan::Station>(selected_);
        ship_.Submit(titan::OrderGunExtension{station, !ship_.GunAt(station).ExtensionOrdered()});
    }

    void SelectObserverStation(const pixie::Input& input) {
        for (std::size_t i = 0; i < kSelectorKeys.size(); ++i) {
            if (!input.WasPressed(kSelectorKeys[i]) || !weapons_[i].Bound()) continue;
            selected_ = i;
            observedStation_ = i;
            bench_.Wiring().Select(static_cast<titan::Station>(i));
            cdcView_.SetSelection(i);
            displayOffset_ = 0;
            displayStation_.reset();
            FrameStation();
        }
    }

    // Keep the preview on the game clock. Switching back to the seated view lets the
    // player see the same events on the live feeds. Manual input ends the preview.
    bool DemoStep(const pixie::Input& input) {
        using pixie::Key;
        const bool available = observing_ || (cdcView_.Seated() && !cdcView_.FreeCameraActive());
        if (available && input.WasPressed(Key::F9)) {
            demo_ = !demo_;
            demoStart_ = ship_.Time();
        }
        if (!available || input.IsDown(Key::Space) || input.WasPressed(Key::Escape) ||
            input.WasPressed(pixie::MouseButton::Left) || (!observing_ && input.WasPressed(Key::E)))
            demo_ = false;
        return demo_ && ship_.Time() >= demoStart_;
    }

    // Turns what the operator holds into orders, advances the ship one step and poses its models.
    void TickShip(double seconds, const pixie::Input& input) {
        cdcView_.TickRail(seconds);
        const auto axis = [&input](pixie::Key positive, pixie::Key negative) {
            return int(input.IsDown(positive)) - int(input.IsDown(negative));
        };
        int traverseDirection = axis(pixie::Key::Right, pixie::Key::Left);
        int elevationDirection = axis(pixie::Key::Up, pixie::Key::Down);
        const bool atBench = cdcView_.AtSecondSeat() && !cdcView_.FreeCameraActive() && !observing_;
        const bool demoStep = DemoStep(input);
        if (stickOrigin_ && (!cdcView_.Seated() || !input.IsDown(pixie::MouseButton::Left))) {
            bench_.Release();
            stickOrigin_.reset();
        }
        if (stickOrigin_ && !atBench) {
            const auto delta = input.Cursor() - *stickOrigin_;
            constexpr double deadZone = 9.0;
            traverseDirection = int(delta.x > deadZone) - int(delta.x < -deadZone);
            elevationDirection = int(delta.y < -deadZone) - int(delta.y > deadZone);
        }
        if (input.WasPressed(pixie::Key::P)) pitchTarget_ = pitchTarget_ == 0.0 ? kPitchTestRadians : 0.0;
        titan::ShipOrders orders{.active = static_cast<titan::Station>(selected_), .pitchRadians = pitchTarget_};
        const bool bigGun = selected_ >= kAftStation;
        if (!bigGun || !cdcView_.Walking()) orders.aim[selected_] = {traverseDirection, elevationDirection};
        if (bigGun && !cdcView_.Walking()) {
            if (input.WasPressed(pixie::Key::I))
                ship_.Submit(titan::ToggleGunInstallation{static_cast<titan::Station>(selected_)});
            if (input.WasPressed(pixie::Key::G)) ToggleGunExtension();
        }
        auto& wiring = bench_.Wiring();
        // While walking, F1/F2/F6 belong to the map, HUD and outfit. Do not
        // also inject an electrical fault or move a tie behind those actions.
        if (observing_ || !cdcView_.CharacterActive()) titan::PowerPanel::ReadKeys(input, ship_);
        const bool atFirst = cdcView_.Seated() && !cdcView_.FreeCameraActive() && !atBench && !observing_;
        if (atFirst) titan::ContactPanel::ReadKeys(input, ship_);
        if (atFirst && !bigGun) {
            const auto station = static_cast<titan::Station>(selected_);
            titan::DrivePanel::ReadKeys(input, ship_, station);
            titan::GunPanel::ReadKeys(input, ship_, station);
            titan::TargetPanel::ReadKeys(input, ship_, station, wiring.Counter(), wiring.Automatic(), seconds);
            orders.fire[selected_] = input.IsDown(pixie::Key::Space);
        }
        if (atFirst && bigGun) {
            const auto station = static_cast<titan::Station>(selected_);
            if (input.WasPressed(pixie::Key::M)) ship_.Submit(titan::ArmGuns{station, !ship_.GunAt(station).Armed()});
            titan::TargetPanel::ReadCounterweight(input, wiring.Counter(), seconds);
            titan::TargetPanel::ReadSensors(input, ship_);
            orders.fire[selected_] = input.IsDown(pixie::Key::Space);
        }
        orders.counter = wiring.Counters();
        wiring.Automatic().Hold(ship_, orders);
        titan::BenchWiring::Hand hand{traverseDirection, elevationDirection, orders.fire[selected_]};
        if (atBench) {
            // The keys do what the sticks do.
            const auto held = bench_.Hand();
            hand = {held.traverse != 0 ? held.traverse : traverseDirection, held.elevation != 0 ? held.elevation : elevationDirection,
                    held.fire || input.IsDown(pixie::Key::Space)};
            titan::TargetPanel::ReadCounterweight(input, wiring.Counter(), seconds);
            orders = wiring.Orders(hand, ship_);
            orders.pitchRadians = pitchTarget_;
        }
        if (demoStep || (observing_ && input.IsDown(pixie::Key::Space))) {
            // The game's exterior shortcut works from any camera. Use the same ship
            // commands and event stream as the console so its screens stay in sync.
            const auto station = static_cast<titan::Station>(selected_);
            if (ship_.LimitOf(station) == titan::FireLimit::Safe)
                ship_.Submit(titan::ArmGuns{station, true});
            orders.fire[selected_] = true;
            hand.fire = true;
        }
        auto& habitat = cdcView_.District();
        ship_.ElectricalInputs(habitat.GridControls(), habitat.GridDemand());
        habitat.GridControls().request = titan::electrical::Command::None;
        ship_.Step(orders, seconds);
        habitat.Supply(ship_.EngineeringMeters());
        wiring.Watch(ship_);
        bench_.Update(ship_, hand, seconds);
        static_.Step(std::ranges::any_of(ship_.Power().Distributors(), &titan::Distributor::energised),
                     ship_.LoadOf(titan::ShipLoad::Essential).Charge(), seconds);

        if (!observing_ && cameraFeed_ && !FeedAvailable(weaponCameras_[*cameraFeed_], selected_)) {
            cameraFeed_.reset();
            cdcView_.SetActive(true);
        }
        shipRotation_ = hullRest_ * glm::angleAxis(ship_.PitchRadians(), kShipPitchAxis);
        if (following_) {
            const auto target = shipCenter_ + shipRotation_ * kStart;
            if (exterior_.position != target)
                exterior_.LookFrom(exterior_.position + (target - exterior_.position) * (1.0 - std::exp(-6.0 * seconds)), shipCenter_);
        }
        if (!hull_) return;
        const pxVec3 shipOrigin = shipCenter_ - shipRotation_ * pxVec3{titan_asset::kShipCenterX, 0.0, 0.0};
        titan::SetModelPose(hull_.Get<pixie::StaticModelInstance3D>(), shipOrigin, shipRotation_);
        for (std::size_t index = 0; index < weapons_.size(); ++index)
            weapons_[index].ApplyPose(ship_.MountAt(index), shipOrigin, shipRotation_);
        sideGuns_.ApplyPose(shipOrigin, shipRotation_);
        for (std::size_t index = 0; index < bigGuns_.size(); ++index)
            bigGuns_[index].ApplyPose(GunState(kAftStation + index), shipOrigin, shipRotation_, observing_ || !cdcView_.Active());
    }

    void UpdateZoom(const pixie::WorldView3D& view, const pixie::Input& input, double seconds) {
        const auto frame = cdcView_.Viewport();
        const pxPoint center{frame.width * 0.5, frame.height * 0.5};
        const bool control = input.IsDown(pixie::Key::LeftControl) || input.IsDown(pixie::Key::RightControl);
        const bool fine = input.IsDown(pixie::Key::LeftShift) || input.IsDown(pixie::Key::RightShift);
        if (control || !cdcView_.AtSecondSeat() || !bench_.Wheel(input.Scroll().y, fine, ship_))
            cdcView_.Zoom(input.Scroll().y, cdcView_.Seated() && !view.capturesPointer ? input.Cursor() : center);
        cdcView_.TickZoom(seconds);
    }

    void FrameStation() {
        if (selected_ < weapons_.size()) {
            if (const auto focus = weapons_[selected_].Inspect(shipRotation_)) {
                observer_.LookFrom(focus->position, focus->target);
                return;
            }
        } else if (const auto part = graphics_->effects_.PartPosition(selected_)) {
            const double side = selected_ == kAftStation ? 1.0 : -1.0;
            observer_.LookFrom(*part + shipRotation_ * pxVec3{side * 720, 620, 1550},
                               *part + shipRotation_ * pxVec3{side * 320, 0, 0});
            return;
        }
        observer_.LookFrom(shipCenter_ + kStart, shipCenter_);
    }

    bool BridgeCamera() const { return !observing_ && cdcView_.Active(); }

    void FollowShip() {
        following_ = true;
        exterior_.LookFrom(shipCenter_ + shipRotation_ * kStart, shipCenter_);
    }

    void ToggleObserver() {
        observing_ = !observing_;
        if (observing_ && observedStation_ != selected_) {
            FrameStation();
            observedStation_ = selected_;
        }
    }

    void UpdateCamera(pixie::WorldView3D& view, double seconds, const pixie::Input& input,
                      const titan::CharacterCommand& command) {
        using pixie::Key;
        using pixie::MouseButton;
        const bool room = BridgeCamera();
        const bool bridgeFlight = room && cdcView_.FreeCameraActive();
        auto& camera = observing_ ? observer_ : exterior_;
        if (observing_) {
            if (input.WasPressed(Key::F)) observer_.LookFrom(shipCenter_ + kStart, shipCenter_);
            if (input.WasPressed(Key::T)) FrameStation();
        } else if (!bridgeFlight && input.WasPressed(Key::F)) {
            cdcViewNotice_ = false;
            cameraFeed_.reset();
            cdcView_.SetActive(false);
            view.capturesPointer = false;
            FollowShip();
        }
        if (!observing_ && !bridgeFlight && selected_ < weapons_.size() && input.WasPressed(Key::T)) {
            cdcViewNotice_ = false;
            if (const auto focus = weapons_[selected_].Inspect(shipRotation_)) {
                cameraFeed_.reset();
                cdcView_.SetActive(false);
                view.capturesPointer = false;
                following_ = false;
                exterior_.LookFrom(focus->position, focus->target);
            }
        }

        if (!observing_ && cameraFeed_) return;

        if (!observing_ && cdcView_.CharacterActive()) {
            if ((command.interact && cdcView_.ToggleSeat()) ||
                (input.WasPressed(Key::Backspace) && cdcView_.SwitchSeat())) {
                bench_.Release();
                stickOrigin_.reset();
                view.capturesPointer = cdcView_.Exploring();
                discardLook_ = true;
            } else {
                view.capturesPointer = characterControls_.Captured();
                cdcView_.DriveCharacter(command, seconds);
            }
            return;
        }

        if (input.WasPressed(Key::Escape)) {
            if (!observing_) cdcView_.StopExploration();
            stickOrigin_.reset();
            view.capturesPointer = false;
        } else if (!observing_ && cdcView_.Exploring()) {
            if (!view.capturesPointer) discardLook_ = true;
            view.capturesPointer = true;
        } else {
            if (input.WasPressed(MouseButton::Right)) {
                view.capturesPointer = true;
                discardLook_ = true;
            }
            if (!input.IsDown(MouseButton::Right)) view.capturesPointer = false;
        }

        if (view.capturesPointer) {
            const auto cursor = input.CursorMoved();
            if (!discardLook_ && !(cdcView_.Exploring() && stickOrigin_)) {
                if (!observing_ && cdcView_.Active()) {
                    cdcView_.Look(cursor, kLookSensitivity);
                } else {
                    if (!observing_ && (cursor.x != 0 || cursor.y != 0)) following_ = false;
                    camera.yaw += cursor.x * kLookSensitivity;
                    camera.pitch = std::clamp(camera.pitch - cursor.y * kLookSensitivity, -kPitchLimit, kPitchLimit);
                }
            }
            discardLook_ = false;
        }

        const auto axis = [&input](Key positive, Key negative) {
            return double(input.IsDown(positive)) - double(input.IsDown(negative));
        };
        const bool fast = input.IsDown(Key::LeftShift) || input.IsDown(Key::RightShift);
        if (!observing_ && cdcView_.Active() && !bridgeFlight) {
            const int railStep = int(input.WasPressed(Key::D)) - int(input.WasPressed(Key::A));
            if (railStep != 0) cdcView_.RequestRailStop(railStep);
            if ((input.WasPressed(Key::E) && cdcView_.ToggleSeat()) || (input.WasPressed(Key::Backspace) && cdcView_.SwitchSeat())) {
                bench_.Release();
                stickOrigin_.reset();
                view.capturesPointer = cdcView_.CharacterActive() || cdcView_.Exploring();
                discardLook_ = true;
            }
            return;
        }
        double speed = bridgeFlight ? kBridgeFlightSpeed : kCruiseSpeed;
        if (fast) speed *= 4.0;
        if (input.IsDown(Key::LeftControl) || input.IsDown(Key::RightControl)) speed *= 0.1;
        const pxVec3 direction{axis(Key::D, Key::A), axis(Key::E, Key::Q), axis(Key::W, Key::S)};
        if (bridgeFlight) {
            cdcView_.Fly(direction, speed * seconds);
            return;
        }
        if (!observing_ && following_) {
            if (glm::length(direction) == 0.0) return;
            following_ = false;
        }
        const pxVec3 forward = camera.Forward();
        const pxVec3 right = glm::normalize(glm::cross(forward, kUp));
        pxVec3 motion = forward * direction.z + right * direction.x + kUp * direction.y;
        const double length = glm::length(motion);
        if (length > 1.0) motion /= length;

        camera.position += motion * speed * seconds;
    }

    pixie::WorldFrame3D Frame(pixie::FramebufferSize size) {
        if (BridgeCamera()) {
            auto frame = cdcView_.Frame(size);
            const auto& probe=graphics_->probe;
            if (probe) probe->Start();
            graphics_->characters.Frame(cdcView_, frame, probe ? probe->Omission() : titan::IrisStage::Omit::None);
            if (probe) probe->Stamp(Probe::Actors);
            return frame;
        }
        pixie::Lighting3D lighting;
        lighting.ambient = {0.36f, 0.39f, 0.47f};
        lighting.lights = lights_;
        if (!observing_ && cameraFeed_) return {MakeFeedView(weaponCameras_[*cameraFeed_], size), lighting};
        const auto& pose = observing_ ? observer_ : exterior_;
        pixie::Camera3D camera;
        camera.SetViewport(size);
        camera.LookAt(pose.position, pose.position + pose.Forward());
        // Leave room for the ship's extent and for a spectator on the opposite side of the ship.
        const double farClip = glm::length(pose.position - shipCenter_) + 10'000.0 + titan::Projectile3D::kRangeMeters;
        camera.SetPerspective(52.0, titan::ExteriorEffects::kNearClip, farClip);
        return {camera.MakeView(), lighting};
    }

    pixie::Entity hull_;
    std::array<titan::WeaponMount, kSelectorKeys.size()> weapons_{{
        titan::WeaponMount(titan_asset::kWeaponBindings[0]),
        titan::WeaponMount(titan_asset::kWeaponBindings[1]),
        titan::WeaponMount(titan_asset::kWeaponBindings[2]),
        titan::WeaponMount(titan_asset::kWeaponBindings[3]),
    }};
    std::array<titan::TitanDeployable, 2> bigGuns_;
    titan::SideGuns sideGuns_;
    std::vector<titan::TitanFeed> weaponCameras_;
    std::optional<std::size_t> cameraFeed_;
    std::optional<std::size_t> displayStation_;
    int displayOffset_ = 0;
    bool auxiliaryDisplays_ = true;
    std::optional<pxPoint> stickOrigin_;
    SystemsPage systemsPage_ = SystemsPage::Drive;
    titan::ScreenStatic static_;
    titan::Bench bench_;
    std::size_t selected_ = 0;
    titan::ShipSimulation ship_;
    titan::CdcRadar radarDisplay_;
    titan::CdcView cdcView_;
    titan::scenes::SceneViews views_;
    pixie::Entity kestrel_;
    BridgeGraphics* graphics_ = nullptr;
    titan::CharacterControls characterControls_;
    bool enterCdcOnUpdate_ = false;
    bool cdcViewNotice_ = false;
    glm::dquat hullRest_{1.0, 0.0, 0.0, 0.0};
    glm::dquat shipRotation_{1.0, 0.0, 0.0, 0.0};
    pxVec3 shipCenter_{};
    double pitchTarget_ = 0.0;
    ExteriorCamera exterior_, observer_;
    bool observing_ = false;
    bool following_ = true;
    bool demo_ = false;
    double demoStart_ = 0.0;
    std::string flightLabel_;
    std::optional<std::size_t> observedStation_;
    bool discardLook_ = false;
    const std::array<pixie::Light3D, 1> lights_{{{
        .kind = pixie::LightKind3D::Directional,
        .direction = glm::normalize(pxVec3{-0.56, -0.78, -0.64}),
        .color = {1.0f, 0.95f, 0.88f},
        .intensity = 2.0f,
    }}};
};

} // namespace

std::unique_ptr<pixie::Project> pixie::CreateProject() {
    return std::make_unique<LumenProject>();
}
