// Exercise the real menu with ordered Pixie input and a simulated render report.
#include "GraphicsMenu.hpp"
#include "CrewFrameMeter.hpp"

#include <iostream>
#include <stdexcept>

namespace {

using pixie::Key;
using pixie::MouseButton;
using Settings = pixie::SceneQualitySettings3D;

void Check(bool result, const char* reason) {
    if (!result) throw std::runtime_error(reason);
}

struct Session {
    titan::GraphicsMenu menu;
    pixie::SceneQuality3D quality;
    pixie::Input input;

    Session() {
        quality.output = quality.internal = {1280, 720};
        quality.maximum = {16384, 16384};
        quality.sampleCounts = {1, 4, 8};
    }

    bool Update(bool focused = true) {
        const bool consumed = menu.Update(input, quality, focused);
        input.EndUpdate();
        return consumed;
    }

    void Press(Key key) {
        input.SetKey(static_cast<int>(key), true);
        input.SetKey(static_cast<int>(key), false);
    }

    void Tap(Key key) {
        Press(key);
        Check(Update(), "Modal key leaked to the scene");
    }

    void Click(pxPoint cursor) {
        input.SetCursor(cursor);
        input.SetMouseButton(static_cast<int>(MouseButton::Left), true);
        input.SetMouseButton(static_cast<int>(MouseButton::Left), false);
        Check(Update(), "Menu click leaked to the scene");
    }
};

void CheckKeyboard() {
    Session s;
    Check(!s.Update(), "Closed menu consumed input");
    s.Press(Key::Escape);
    Check(!s.Update(false) && !s.menu.Open(), "Unfocused menu opened");
    s.Tap(Key::Escape);
    Check(s.menu.Open(), "Escape did not open graphics");
    s.Press(Key::End);   // SMAA Ultra
    s.Press(Key::Down);
    s.Press(Key::Right); // 4x, the first supported multisample count
    s.Press(Key::Down);
    s.input.SetKey(static_cast<int>(Key::LeftShift), true);
    s.Press(Key::Right);
    s.input.SetKey(static_cast<int>(Key::LeftShift), false);
    s.Press(Key::Left);
    Check(s.Update() && s.quality.requested == Settings{}, "A draft requested GPU resources before Apply");
    s.Tap(Key::Enter);
    const Settings initial{4, 4, 124};
    Check(s.menu.Open() && s.quality.requested == initial && s.quality.applied == Settings{},
          "Apply wrote the wrong combination or overwrote the render report");
    s.quality.applied = initial;
    s.quality.internal = s.quality.Dimensions(initial.scalePercent);
    s.Tap(Key::R);
    s.Tap(Key::Escape);
    Check(!s.menu.Open() && !s.Update() && s.quality.requested == initial, "Escape committed a draft reset");

    s.Tap(Key::Escape);
    s.Tap(Key::Left);
    s.Tap(Key::Down);
    s.Tap(Key::End);
    s.Tap(Key::Down);
    s.Tap(Key::End);
    s.Tap(Key::KeypadEnter);
    Check(s.quality.requested == Settings{8, 3, 1280}, "Maximum scale, sparse samples or reopen lost");
    s.quality.rejected = true;
    s.Tap(Key::Home);
    s.Press(Key::Enter);
    Check(s.Update(false) && s.menu.Open() && s.quality.requested.scalePercent == 1280,
          "An unfocused key applied settings");
    s.Tap(Key::Enter);
    Check(s.quality.requested.scalePercent == 0 && !s.quality.rejected && s.quality.applied == initial,
          "A new request must clear the failure and preserve the active settings");
    s.Tap(Key::R);
    s.Tap(Key::Enter);
    Check(s.quality.requested == Settings{}, "Reset did not request single-sample native rendering");
}

void CheckResize() {
    Session s;
    s.Tap(Key::Escape);
    s.Tap(Key::Down);
    s.Tap(Key::End);
    s.Tap(Key::Down);
    s.Tap(Key::End);
    s.quality.output = {1920, 1080};
    s.quality.sampleCounts = {1};
    s.Tap(Key::Enter);
    const int percent = s.quality.requested.scalePercent;
    const auto target = s.quality.Dimensions(percent);
    Check(percent == s.quality.MaxScalePercent() && target.width == 16384 && target.height == 9216 &&
          s.quality.requested.samples == 1, "Draft exceeded new device limits or missed the last pixel");
    s.quality.output = {};
    s.Tap(Key::Escape);
    Check(!s.menu.Open(), "An unavailable framebuffer trapped the menu");
}

void CheckMouse() {
    Session s;
    s.Tap(Key::Escape);
    // At 1280 x 720 the panel starts at (340, 98), independent of scene scale.
    s.Click({884, 198});
    s.input.SetCursor({500, 260});
    s.input.AddScroll({0, 1});
    Check(s.Update(), "Wheel reached the game");
    s.input.SetCursor({640, 364});
    s.input.SetMouseButton(static_cast<int>(MouseButton::Left), true);
    Check(s.Update(), "Slider press reached the game");
    s.input.SetCursor({930, 364});
    s.input.SetMouseButton(static_cast<int>(MouseButton::Left), false);
    Check(s.Update() && s.quality.requested == Settings{}, "Dragging allocated framebuffers");
    s.Click({841, 577});
    Check(s.quality.requested == Settings{4, 1, 1280}, "Click, wheel or drag missed a control");
    s.Click({640, 364});
    s.Click({841, 577});
    Check(s.quality.requested.scalePercent == 100, "Center of the slider must restore native size");
    s.Click({380, 364});
    s.Click({841, 577});
    Check(s.quality.requested.scalePercent == 0, "Slider minimum was unreachable");
    s.Click({900, 364});
    s.Click({841, 577});
    Check(s.quality.requested.scalePercent == 1280, "The right endpoint missed the device maximum");
    s.Click({426, 577});
    s.Click({841, 577});
    s.Click({681, 577});
    Check(s.quality.requested == Settings{} && !s.menu.Open() && !s.Update(), "Reset, Apply or Resume missed");
}

void CheckPace() {
    Session s;
    s.menu.ReportVsync(true);
    s.quality.requested = {4, 3, 75};
    s.Tap(Key::Escape);
    s.Tap(Key::Tab);
    s.Tap(Key::End);
    s.Tap(Key::Down);
    s.Tap(Key::Home);
    Check(s.menu.TravelPace()==titan::crew::Pace{}, "Speed draft leaked");
    s.Tap(Key::Escape);
    s.Tap(Key::Escape);
    s.Click({549,135});
    s.Tap(Key::Enter);
    Check(s.menu.TravelPace()==titan::crew::Pace{}, "Escape retained a speed draft");
    s.quality.rejected=true;
    s.Tap(Key::Right);
    s.Tap(Key::Down);
    s.Tap(Key::End);
    s.Tap(Key::Right);
    s.Tap(Key::Enter);
    Check(s.menu.TravelPace().Speed(false)==2. && s.menu.TravelPace().Speed(true)==16.,
          "Independent speed settings or upper bound failed");
    Check(s.quality.rejected && s.quality.requested==Settings{4,3,75} && !s.menu.PendingVsync(),
          "Changing pace requested GPU settings");
    s.input.SetCursor({623,249});
    s.input.SetMouseButton(static_cast<int>(MouseButton::Left),true);
    s.Update();
    s.input.SetCursor({232,247});
    s.input.SetMouseButton(static_cast<int>(MouseButton::Left),false);
    s.Update();
    s.input.SetCursor({580,338});
    s.input.AddScroll({0,-1});
    s.Update();
    s.Click({841,577});
    Check(s.menu.TravelPace().Factor(false)==.5 && s.menu.TravelPace().Factor(true)==3.75,
          "Mouse drag, minimum or wheel failed");
    s.Tap(Key::R);
    s.Tap(Key::Tab);
    s.Tap(Key::Up);
    s.Tap(Key::Space);
    s.Tap(Key::Enter);
    Check(s.menu.PendingVsync()==false && s.menu.TravelPace()==titan::crew::Pace{} &&
          s.quality.requested==Settings{4,3,75}, "Cross-tab Apply or Dev reset affected other options");
}

void CheckFrameMeter() {
    using titan::crew::FrameMeter;
    using namespace std::chrono_literals;
    Session s;
    s.menu.ReportVsync(true);
    s.Tap(Key::Escape);
    s.Tap(Key::Up);
    s.Tap(Key::Tab);
    s.Tap(Key::Space);
    s.Tap(Key::M);
    Check(!s.menu.MeterEnabled(), "Meter was active before Apply");
    s.Tap(Key::Escape);
    s.Tap(Key::Escape);
    s.Tap(Key::Tab);
    s.Tap(Key::Enter);
    Check(!s.menu.MeterEnabled(), "Resume kept the draft meter");
    s.Tap(Key::M);
    s.Tap(Key::Enter);
    Check(s.menu.MeterEnabled() && !s.menu.PendingVsync(), "Meter changed the swap interval");
    s.Click({807,484});
    s.Tap(Key::Enter);
    Check(!s.menu.MeterEnabled(), "Meter click did not switch it off");

    FrameMeter meter;
    auto now=FrameMeter::Clock::time_point{};
    auto record=[&](int frames,auto step,bool first) {
        for (int i=1;i<=frames;++i) {
            now+=step;
            meter.Sample(now,first,{"Bridge",double(i),0.,-90.});
        }
    };
    meter.Sample(now,false,{});
    record(50,10ms,false);
    Check(meter.Current().fps==100 && meter.Low(false).spot.x==25, "Wrong interval or low point");
    record(25,20ms,false);
    Check(meter.Low(false).fps==50 && meter.Low(false).longestMs==20, "Did not retain a slower window");
    meter.Suspend();
    now+=30s;
    meter.Sample(now,false,{});
    record(50,10ms,false);
    Check(meter.Current().fps==100 && meter.Low(false).fps==50, "Menu time biased the sample");
    meter.Sample(now,true,{});
    record(100,5ms,true);
    Check(meter.Low(true).fps==200 && meter.Low(false).fps==50, "Cameras shared their lows");
    meter.Reset();
    Check(!meter.Low(false).fps && !meter.Low(true).fps, "Meter reset retained history");
    meter.Sample(now,true,{});
    meter.Reset();
    record(4,1s,false);
    Check(!meter.Low(true).fps && meter.Low(false).fps==1, "A partial sample leaked after reset");
}

void CheckVsync() {
    Session s;
    s.menu.ReportVsync(false); // The player can start with --vsync off.
    s.Tap(Key::Escape);
    s.Tap(Key::Up);
    s.Tap(Key::Space);
    s.menu.ReportVsync(false);
    Check(!s.menu.PendingVsync() && s.menu.ActiveVsync() == false, "Draft modified the display");
    s.Tap(Key::Escape);
    s.Tap(Key::Escape);
    s.Tap(Key::Enter);
    Check(!s.menu.PendingVsync(), "Escape kept a VSync draft");
    s.Tap(Key::Up);
    s.Tap(Key::End);
    s.Tap(Key::R);
    s.Tap(Key::Enter);
    Check(!s.menu.PendingVsync(), "Filter reset changed the launch interval");
    s.Tap(Key::Right);
    s.Press(Key::Enter);
    Check(s.Update(false) && !s.menu.PendingVsync(), "Unfocused VSync apply");
    s.quality.rejected = true;
    s.Tap(Key::Enter);
    Check(s.menu.PendingVsync() == true && s.menu.ActiveVsync() == false && s.quality.rejected,
          "VSync Apply changed scene quality or ignored a draft");
    s.menu.ReportVsync(false);
    Check(!s.menu.PendingVsync() && s.menu.ActiveVsync() == false, "Misreported a rejected interval");
    s.Tap(Key::KeypadEnter);
    Check(s.menu.PendingVsync() == true, "Rejected VSync request was lost");
    s.menu.ReportVsync(true);
    s.Tap(Key::Space);
    s.Tap(Key::Enter);
    Check(s.menu.PendingVsync() == false && s.menu.ActiveVsync() == true, "Space did not toggle");
    s.Tap(Key::Escape);
    s.menu.ReportVsync(false);
    Check(!s.menu.Open() && s.menu.ActiveVsync() == false, "Resume lost a queued display change");

    s.Tap(Key::Escape);
    s.Click({850, 436});
    s.Click({681, 577});
    Check(!s.menu.PendingVsync(), "Resume applied a pending mouse change");
    s.Tap(Key::Escape);
    s.Click({850, 436});
    s.Click({841, 577});
    Check(s.menu.PendingVsync() == true, "Mouse missed VSync On");
    s.menu.ReportVsync(true);
    s.Click({740, 436});
    s.Click({841, 577});
    Check(s.menu.PendingVsync() == false, "Mouse missed VSync Off");
    s.menu.ReportVsync(false);
    s.input.SetCursor({450, 436});
    s.input.AddScroll({0, 1});
    s.Update();
    s.Tap(Key::Enter);
    Check(s.menu.PendingVsync() == true, "Wheel did not select VSync");
    s.menu.ReportVsync(std::nullopt);
    s.Tap(Key::Space);
    s.Tap(Key::Enter);
    Check(!s.menu.ActiveVsync() && !s.menu.PendingVsync(), "Requested an unsupported interval");
}

} // namespace

int main() {
    try {
        CheckKeyboard();
        CheckResize();
        CheckMouse();
        CheckVsync();
        CheckFrameMeter();
        CheckPace();
        std::cout << "Graphics menu input, settings and device limits passed.\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
