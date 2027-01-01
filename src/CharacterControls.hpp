#pragma once

#include "pixie/runtime/ActionInput.hpp"
#include "pixie/runtime/CharacterCamera3D.hpp"

namespace titan {

// The alphabet is occupied. Keep these three legacy panel shortcuts outside
// the character bindings, including while a chair takes ownership of input.
inline constexpr auto kPanelPolicy = pixie::Key::Insert;
inline constexpr auto kPanelCenter = pixie::Key::Home;
inline constexpr auto kPanelView = pixie::Key::End;

enum class CharacterAction {
    Forward, Back, Left, Right, Run, FreeLook, Center, ChangePerspective,
    ChangeShoulder, Wave, Interact, HoldCup, Showcase, PauseStudy, LessBob, MoreBob, ReleasePointer, CapturePointer,
    Surface, Dive, LowerDeck, MiddleDeck, UpperDeck, Outfit
};

inline constexpr pixie::ActionBinding<CharacterAction> kCharacterBindings[]{
    {CharacterAction::Forward, pixie::Key::W},
    {CharacterAction::Back, pixie::Key::S},
    {CharacterAction::Left, pixie::Key::A},
    {CharacterAction::Right, pixie::Key::D},
    {CharacterAction::Run, pixie::Key::LeftShift},
    {CharacterAction::Run, pixie::Key::RightShift},
    {CharacterAction::Run, pixie::Key::RightControl},
    {CharacterAction::FreeLook, pixie::Key::LeftAlt},
    {CharacterAction::FreeLook, pixie::Key::RightAlt},
    {CharacterAction::Center, pixie::Key::Z},
    {CharacterAction::ChangePerspective, pixie::Key::X},
    {CharacterAction::Surface, pixie::Key::Space},
    {CharacterAction::Dive, pixie::Key::LeftControl},
    {CharacterAction::LowerDeck, pixie::Key::Num1},
    {CharacterAction::MiddleDeck, pixie::Key::Num2},
    {CharacterAction::UpperDeck, pixie::Key::Num3},
    {CharacterAction::Outfit, pixie::Key::F6},
    {CharacterAction::ChangeShoulder, pixie::MouseButton::Middle},
    {CharacterAction::Wave, pixie::Key::L},
    {CharacterAction::Interact, pixie::Key::E},
    {CharacterAction::HoldCup, pixie::Key::Tab},
    {CharacterAction::PauseStudy, pixie::Key::F4},
    {CharacterAction::Showcase, pixie::Key::GraveAccent},
    {CharacterAction::LessBob, pixie::Key::PageDown},
    {CharacterAction::MoreBob, pixie::Key::PageUp},
    {CharacterAction::ReleasePointer, pixie::Key::Escape},
    {CharacterAction::CapturePointer, pixie::MouseButton::Left},
};

struct CharacterCommand {
    pixie::CharacterLookInput3D look;
    pxVec2 movement{0.0};
    bool run = false;
    bool wave = false;
    bool interact = false;
    bool cup = false;
    bool pauseStudy = false;
    bool showcase = false;
    bool outfit = false;
    int adjustBob = 0;
    int swimVertical = 0;
    int liftStop = -1;
};

// Sample once per fixed update, including in other modes so focus events
// cannot be lost when a spectator or the seat owns the pointer.
class CharacterControls {
public:
    bool Focused() const { return focused_; }
    bool Captured() const { return captured_; }
    bool Released() const { return released_; }

    void Suspend() {
        captured_ = false;
        discardMove_ = true;
        released_ = false;
    }

    CharacterCommand Sample(const pixie::Input& input, bool onFoot, double sensitivity, bool seated = false) {
        using Action = CharacterAction;
        for (const auto& event : input.Events()) {
            if (const auto* focus = std::get_if<pixie::InputFocusEvent>(&event)) {
                focused_ = focus->focused;
                captured_ = false;
                discardMove_ = true;
            }
        }
        const pixie::ActionInput<Action> actions{kCharacterBindings};
        const auto held = [&](Action a) { return actions.IsDown(input, a); };
        if (!onFoot) {
            Suspend();
            CharacterCommand command;
            command.cup = seated && focused_ && held(Action::HoldCup);
            return command;
        }
        if (!focused_) return {};

        const auto pressed = [&](Action a) { return actions.WasPressed(input, a); };
        if (pressed(Action::ReleasePointer)) {
            Suspend();
            released_ = true;
        } else if (released_ && pressed(Action::CapturePointer)) {
            released_ = false;
            captured_ = true;
            return {}; // consume the click that reacquired the pointer
        }
        if (released_) return {};
        captured_ = true;

        // A host can deliver several fixed updates before any cursor event.
        // Drop just the first stale motion, preserving subsequent real motion.
        pxVec2 delta{0.0};
        for (const auto& event : input.Events()) {
            if (const auto* move = std::get_if<pixie::MouseMoveEvent>(&event)) {
                if (discardMove_) discardMove_ = false;
                else delta += move->delta;
            }
        }

        CharacterCommand command;
        command.look.yawDelta = delta.x * sensitivity;
        command.look.pitchDelta = -delta.y * sensitivity;
        command.look.zoomNotches = input.Scroll().y;
        command.look.freeLook = held(Action::FreeLook);
        command.look.center = pressed(Action::Center);
        command.look.switchPerspective = pressed(Action::ChangePerspective);
        command.look.switchShoulder = pressed(Action::ChangeShoulder);
        command.movement = {double(held(Action::Right)) - double(held(Action::Left)),
                            double(held(Action::Forward)) - double(held(Action::Back))};
        command.run = held(Action::Run);
        command.swimVertical = int(held(Action::Surface))-int(held(Action::Dive));
        command.wave = pressed(Action::Wave);
        command.outfit = pressed(Action::Outfit);
        command.interact = pressed(Action::Interact);
        command.liftStop = pressed(Action::LowerDeck) ? 0 : pressed(Action::MiddleDeck) ? 1 :
                           pressed(Action::UpperDeck) ? 2 : -1;
        command.showcase = pressed(Action::Showcase);
        command.pauseStudy = pressed(Action::PauseStudy) && !command.look.freeLook;
        command.cup = held(Action::HoldCup);
        command.adjustBob = int(pressed(Action::MoreBob)) - int(pressed(Action::LessBob));
        return command;
    }

private:
    bool focused_ = true;
    bool captured_ = false;
    bool released_ = false;
    bool discardMove_ = true;
};

} // namespace titan
