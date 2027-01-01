// Exercise the gameplay action map and the bridge's real camera/motor path.
// No graphics context, UI clicks, or manually generated skeleton are required.
#include "CdcView.hpp"
#include "CharacterControls.hpp"
#include "MainSceneFixture.hpp"

#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
using pixie::Input;
using pixie::Key;
using pixie::MouseButton;
using titan::CharacterCommand;
using titan::CharacterControls;

constexpr double kStep = 1.0 / 60.0;
constexpr double kSensitivity = 0.0025;
constexpr double kDegree = std::numbers::pi / 180;

void Check(bool result, const char* reason) {
    if (!result) throw std::runtime_error(reason);
}

bool Near(double a, double b) { return std::abs(a - b) < 1e-7; }

void KeyDown(Input& input, Key key) { input.SetKey(static_cast<int>(key), true); }
void KeyUp(Input& input, Key key) { input.SetKey(static_cast<int>(key), false); }

void CheckBindings() {
    for (const auto& binding : titan::kCharacterBindings) {
        if (const auto* key = std::get_if<Key>(&binding.control)) {
            Check(*key != titan::kPanelPolicy && *key != titan::kPanelCenter && *key != titan::kPanelView,
                  "A player key also belongs to a console shortcut");
        }
        for (const auto& other : titan::kCharacterBindings) {
            Check(&binding == &other || binding.control != other.control, "One player control maps to multiple actions");
        }
    }
    Check(titan::kPanelPolicy == Key::Insert && titan::kPanelCenter == Key::Home && titan::kPanelView == Key::End,
          "The remapped console keys disagree with the help text");

    CharacterControls controls;
    Input input;
    KeyDown(input, Key::W);
    KeyDown(input, Key::A);
    KeyDown(input, Key::LeftShift);
    KeyDown(input, Key::LeftAlt);
    KeyDown(input, Key::L);
    KeyDown(input, Key::F6);
    KeyDown(input, Key::X);
    KeyDown(input, Key::Z);
    input.SetMouseButton(static_cast<int>(MouseButton::Middle), true);
    const auto pressed = controls.Sample(input, true, kSensitivity);
    Check(controls.Captured() && pressed.run && pressed.movement == pxVec2(-1, 1), "Entry or movement bindings");
    Check(pressed.look.freeLook && pressed.wave && pressed.look.switchPerspective && pressed.look.center && pressed.outfit,
          "Character actions did not receive all press edges");
    Check(pressed.look.switchShoulder && pressed.look.zoomNotches == 0, "Shoulder click changed zoom");
    input.EndUpdate();
    for (const auto key : {Key::X, Key::L, Key::Z, Key::F6})
        input.SetKey(static_cast<int>(key), pixie::InputAction::Repeat, pixie::InputModifiers::Alt);
    input.AddScroll({0, -3});
    const auto repeat = controls.Sample(input, true, kSensitivity);
    Check(repeat.run && repeat.look.freeLook && repeat.look.zoomNotches == -3, "Lost held controls or wheel");
    Check(!repeat.wave && !repeat.look.switchPerspective && !repeat.look.center && !repeat.look.switchShoulder && !repeat.outfit,
          "Held or repeating controls triggered another action");

    input.ResetControls();
    for (const auto key : {Key::X, Key::L, Key::Z, Key::E, Key::S, Key::RightAlt}) KeyDown(input, key);
    input.AddScroll({0, 4});
    const auto inactive = controls.Sample(input, false, kSensitivity);
    Check(!controls.Captured() && !inactive.look.freeLook && !inactive.wave && !inactive.look.center &&
          !inactive.look.switchPerspective && !inactive.interact && inactive.look.zoomNotches == 0 &&
          inactive.movement == pxVec2(0), "Another view leaked input to the character");
    input.EndUpdate();
    const auto back = controls.Sample(input, true, kSensitivity);
    Check(!back.wave && !back.look.switchPerspective && !back.interact, "A held key became a new press on return");

    input.ResetControls();
    KeyDown(input, Key::E);
    KeyDown(input, Key::RightAlt);
    KeyDown(input, Key::RightShift);
    KeyDown(input, Key::D);
    KeyDown(input, Key::S);
    KeyDown(input, Key::PageDown);
    const auto right = controls.Sample(input, true, kSensitivity);
    Check(right.look.freeLook && right.run && right.interact && right.movement == pxVec2(1, -1) &&
          right.adjustBob == -1, "Right modifiers, interaction, backward strafe or bob");
    input.EndUpdate();
    KeyUp(input, Key::RightAlt);
    KeyUp(input, Key::RightShift);
    KeyDown(input, Key::PageUp);
    const auto up = controls.Sample(input, true, kSensitivity);
    Check(!up.look.freeLook && !up.run && !up.interact && up.adjustBob == 1, "Modifier release or bob edge");
    input.ResetControls();
    KeyDown(input, Key::RightControl);
    KeyDown(input, Key::W);
    const auto run = controls.Sample(input, true, kSensitivity);
    Check(run.run && run.movement == pxVec2(0, 1), "Right Control did not run on foot");
    input.EndUpdate();
    Check(!controls.Sample(input, false, kSensitivity, true).run && !controls.Sample(input, false, kSensitivity).run,
          "Right Control ran the player from a seat or spectator");
    KeyUp(input, Key::RightControl);
    KeyDown(input, Key::LeftControl);
    Check(!controls.Sample(input, true, kSensitivity).run, "Left Control was rebound or Right Control stayed held");
    input.ResetControls();
    KeyDown(input, Key::Tab);
    KeyDown(input, Key::X);
    const auto seated = controls.Sample(input, false, kSensitivity, true);
    Check(seated.cup && !seated.look.switchPerspective && !controls.Captured(), "Seated cup ownership");
    input.EndUpdate();
    Check(controls.Sample(input, true, kSensitivity).cup &&
          !controls.Sample(input, false, kSensitivity).cup, "Cup state walking or spectating");
    KeyUp(input, Key::Tab);
    Check(!controls.Sample(input, true, kSensitivity).cup, "Cup stayed held after release");
    KeyDown(input, Key::Tab);
    input.SetFocus(false);
    Check(!controls.Sample(input, false, kSensitivity, true).cup, "Seated focus loss kept the cup held");
}

void CheckFocus() {
    CharacterControls controls;
    Input input;
    input.SetCursor({640, 360});
    KeyDown(input, Key::LeftAlt);
    KeyDown(input, Key::W);
    const auto first = controls.Sample(input, true, kSensitivity);
    Check(controls.Captured() && first.look.freeLook && first.look.yawDelta == 0, "Initial pointer warp");
    input.EndUpdate();
    input.SetCursor({650, 352});
    const auto moved = controls.Sample(input, true, kSensitivity);
    Check(Near(moved.look.yawDelta, 10 * kSensitivity) && Near(moved.look.pitchDelta, 8 * kSensitivity),
          "Mouse sensitivity or sign");
    input.EndUpdate();
    KeyDown(input, Key::L);
    input.SetFocus(false);
    const auto lost = controls.Sample(input, true, kSensitivity);
    Check(!controls.Focused() && !controls.Captured() && !lost.look.freeLook && !lost.wave &&
          lost.movement == pxVec2(0), "Focus loss kept an action or pointer capture");
    input.EndUpdate();
    controls.Sample(input, true, kSensitivity);
    Check(!controls.Captured(), "Unfocused update recaptured pointer");
    input.SetFocus(true);
    controls.Sample(input, true, kSensitivity);
    Check(controls.Captured(), "Focus gain did not restore on-foot capture");
    input.EndUpdate();
    input.SetCursor({14, 90});
    input.SetCursor({18, 92});
    const auto fresh = controls.Sample(input, true, kSensitivity);
    Check(!fresh.look.freeLook && !fresh.wave && fresh.movement == pxVec2(0) &&
          Near(fresh.look.yawDelta, 4 * kSensitivity) && Near(fresh.look.pitchDelta, -2 * kSensitivity),
          "The stale focus motion survived, or the fresh motion was discarded too");
    input.EndUpdate();
    KeyDown(input, Key::Escape);
    controls.Sample(input, true, kSensitivity);
    Check(!controls.Captured() && controls.Released(), "Escape did not give up the cursor");
    input.EndUpdate();
    KeyDown(input, Key::X);
    Check(!controls.Sample(input, true, kSensitivity).look.switchPerspective, "Released pointer still controls player");
    input.EndUpdate();
    input.SetMouseButton(static_cast<int>(MouseButton::Left), true);
    const auto captured = controls.Sample(input, true, kSensitivity);
    Check(controls.Captured() && !captured.interact && !captured.look.switchPerspective, "Reacquire click leaked");
}

void CheckTravelSpeed(const std::filesystem::path& root) {
    pixie::World world;
    titan::tests::LoadMainScene(world,root);
    titan::CdcView view;
    view.Build(world,0);
    Check(view.SetActive(true) && view.CharacterActive(),"No player for the speed test");
    CharacterCommand command;
    command.movement={0,1};
    const auto drive=[&](bool run, double expected) {
        const auto start=view.CharacterFeet();
        command.run=run;
        view.DriveCharacter(command,kStep);
        const auto delta=view.CharacterFeet()-start;
        Check(std::abs(std::hypot(delta.x,delta.z)-expected*kStep)<.001,"Unexpected player travel");
    };
    drive(false,1.6);
    view.SetPace({{8,16}});
    drive(false,3.2);
    drive(true,16.);
    view.SetPace({{2,4}});
    drive(false,.8);
    drive(true,4.);
    view.SetPace({});
    drive(false,1.6);
}

void CheckBridge(const std::filesystem::path& root) {
    pixie::World world;
    titan::tests::LoadMainScene(world, root);
    titan::CdcView view;
    view.Build(world, 0);
    Check(view.SetActive(true) && view.CharacterActive(), "No walkable bridge");
    Check(view.SetGaitDurations(0.8, 0.5, 0.71, 0.68, 0.72) &&
          !view.SetGaitDurations(2.0, 0.0, 1.0, 1.0, 1.0), "Invalid clip lengths changed the gait map");
    view.Frame({1280, 720});
    Check(!view.CharacterState().firstPerson && !view.CharacterState().hideHead, "Entry must show the player");
    const double entryYaw = view.CharacterState().bodyYaw;
    CharacterCommand command;
    command.look.yawDelta = 5 * kDegree;
    view.DriveCharacter(command, kStep);
    Check(Near(view.CharacterState().bodyYaw, entryYaw) && Near(view.CharacterState().viewYaw, entryYaw + 5 * kDegree),
          "A small glance moved the feet");

    const auto start = view.CharacterFeet();
    command.look.freeLook = true;
    command.look.yawDelta = 100 * kDegree;
    command.movement = {0, 1};
    command.wave = true;
    view.DriveCharacter(command, kStep);
    Check(view.WaveStarted() && view.CharacterState().freeLook, "Gesture or free look failed on the move");
    command.wave = false;
    for (int i = 0; i < 10; ++i) {
        command.look.yawDelta = 18 * kDegree;
        view.DriveCharacter(command, kStep);
        Check(!view.WaveStarted() && Near(view.CharacterState().bodyYaw, entryYaw), "Orbit steered the gait or repeated the wave");
    }
    const auto walked = view.CharacterFeet() - start;
    const auto forward = pxVec3{std::sin(entryYaw), 0.0, -std::cos(entryYaw)};
    Check(glm::length(pxVec3{walked.x, 0, walked.z} - forward * (11 * kStep * 1.6)) < 0.002 &&
          Near(view.CharacterMotion().x, 0) && Near(view.CharacterMotion().y, 1.6) && view.GaitClip() == "Walk" &&
          Near(view.GaitPhase(), 2.0 * std::numbers::pi * 11 * kStep / 0.8),
          "Motor and body-relative gait diverged");
    const auto step = [&](pxVec2 movement, bool run, std::string_view clip, double duration) {
        const double phase = view.GaitPhase();
        CharacterCommand change;
        change.look.freeLook = true;
        change.movement = movement;
        change.run = run;
        view.DriveCharacter(change, kStep);
        const double delta = duration > 0 ? 2.0 * std::numbers::pi * kStep / duration : 0;
        Check(view.GaitClip() == clip && Near(view.GaitPhase(), phase + delta),
              "Motion changed clip without preserving the stride");
    };
    step({0, 1}, true, "Run", 0.50);
    step({0, -1}, false, "WalkBack", 0.71);
    step({-1, 0}, false, "StrafeLeft", 0.68);
    step({1, 0}, false, "StrafeRight", 0.72);
    step({0, 0}, false, "Idle", 0.0);
    Check(view.SetGaitDurations(0.8, 0.5, 0.71, 0.68, 0.72, 0.56, 0.54, 0.55), "Directional run map rejected");
    step({0, -1}, true, "RunBack", 0.56);
    step({-1, 0}, true, "RunStrafeLeft", 0.54);
    step({1, 0}, true, "RunStrafeRight", 0.55);

    command = {};
    command.look.center = true;
    command.look.switchShoulder = true;
    command.look.zoomNotches = 2;
    command.adjustBob = -1;
    view.DriveCharacter(command, kStep);
    Check(!view.CharacterState().rightShoulder && Near(view.CharacterState().viewYaw, entryYaw) &&
          Near(view.CharacterState().viewPitch, 0), "Centering altered the chosen shoulder or body orientation");
    const auto distance = view.CharacterState().distance;
    command = {};
    command.adjustBob = -1;
    for (int i = 0; i < 4; ++i) view.DriveCharacter(command, kStep);
    Check(view.BobAmplitude() == 0, "Could not disable camera bob");

    command = {};
    command.look.switchPerspective = true;
    view.DriveCharacter(command, kStep);
    for (int i = 0; i < 30; ++i) view.DriveCharacter({}, kStep);
    Check(view.CharacterState().firstPerson && view.CharacterState().firstPersonWeight == 1 &&
          view.CharacterState().hideHead, "Eye view did not engage");
    const auto checkPreferences = [&] {
        const auto& s = view.CharacterState();
        Check(s.firstPerson && !s.rightShoulder && Near(s.distance, distance) && view.BobAmplitude() == 0,
              "A temporary view overwrote camera preferences");
    };
    const auto feet = view.CharacterFeet();
    view.SetCupHeld(true);
    Check(view.CupHeld() && view.ToggleFreeCamera() && !view.CharacterActive() && !view.CupHeld(),
          "Switching to spectator left player actions active");
    view.Fly({1, 0, 0}, 2);
    view.DriveCharacter(command, kStep);
    Check(view.ToggleFreeCamera() && view.CharacterActive() && view.CharacterFeet() == feet, "Spectator moved the player");
    checkPreferences();
    Check(view.SetActive(false) && view.SetActive(true), "Could not return to the room");
    checkPreferences();
    view.AddSeat({feet + pxVec3{0, 1.2, 0}, {1, 0, 0, 0}, feet, 60}, nullptr, {});
    Check(view.CanSit() && view.ToggleSeat() && view.AtSecondSeat(), "Nearby seat is inaccessible");
    view.DriveCharacter(command, kStep);
    Check(view.ToggleSeat() && view.CharacterActive(), "Failed to stand");
    checkPreferences();
    view.Frame({1920, 1080});
    Check(view.Ray({960, 540}).has_value(), "Camera was invalid after a seat and viewport change");
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: LumenCharacterControlsTests <project-root>\n";
        return 2;
    }
    try {
        CheckBindings();
        CheckFocus();
        CheckTravelSpeed(argv[1]);
        CheckBridge(argv[1]);
        std::cout << "Character controls, ownership and camera preferences passed.\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
