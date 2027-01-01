#pragma once

#include "CrewPace.hpp"
#include "pixie/platform/Input.hpp"
#include "pixie/render/3d/SceneQuality3D.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace titan {

// Do not assume a device's advertised ceiling is allocatable at the current
// resolution. Back off only during startup. A later manual request stays put.
class LaunchQuality {
public:
    void Update(pixie::SceneQuality3D& quality) {
        if (done_ || quality.output.width <= 0 || quality.output.height <= 0) return;
        if (quality.requested != last_ || (started_ && quality.applied == last_ && !quality.rejected)) {
            done_ = true;
            return;
        }
        if (started_ && !quality.rejected) return;
        int allowed = started_ ? last_.samples - 1 : 16;
        int chosen = 1;
        for (int option : quality.sampleCounts)
            if (option <= allowed) chosen = std::max(chosen, option);
        last_ = {chosen, allowed > 0 ? 4 : 0, 100};
        started_ = true;
        done_ = allowed <= 0;
        quality.Request(last_);
    }
private:
    pixie::SceneQualitySettings3D last_{};
    bool started_ = false, done_ = false;
};

// The draft is local to this visit. Only Apply may request new GPU resources.
class GraphicsMenu {
    using Quality = pixie::SceneQuality3D;
    using Settings = pixie::SceneQualitySettings3D;

    enum Row { Smaa, Msaa, Scale, Vsync, Count };
    static constexpr std::array<std::string_view, 5> presets{"Off", "Low", "Medium", "High", "Ultra"};

    struct Box {
        double x, y, w, h;
        bool Contains(pxPoint p) const { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
    };
    static constexpr Box panel{0, 0, 600, 524};
#if defined(LUMEN_SHIPPING)
    static constexpr bool allowDev=false;
#else
    static constexpr bool allowDev=true;
#endif
    static constexpr Box graphicsTab{18, 15, 139, 44}, devTab{162, 15, 132, 44};
    static constexpr Box meterButton{378, 365, 198, 40};
    static constexpr Box SpeedEntry(int row) { return {24, 72.0+144*row,552,132}; }
    static constexpr Box SpeedTrack(int row) { return {43,SpeedEntry(row).y+65,514,30}; }
    static constexpr double SpeedFraction(int value) {
        return double(value-crew::Pace::minimum)/(crew::Pace::maximum-crew::Pace::minimum);
    }
    static constexpr Box slider{40, 252, 520, 28};
    static constexpr Box sliderHit{slider.x - 7, slider.y, slider.w + 14, slider.h};
    static constexpr Box reset{24, 458, 124, 42};
    static constexpr Box resume{268, 458, 146, 42};
    static constexpr Box apply{426, 458, 150, 42};

    static constexpr Box Entry(int row) {
        return {24, 72.0 + 62 * row + (row > Scale ? 52 : 0), 552, row == Scale ? 108.0 : 56.0};
    }
    static constexpr Box Switch(bool on) { return {on ? 457.0 : 346.0, Entry(Vsync).y + 9, 107, 38}; }
    static constexpr Box Arrow(int row, int direction) {
        return {direction < 0 ? 346.0 : 524.0, Entry(row).y + 9, 40, 38};
    }

    // Input and drawing share one layout in output pixels, even at a one-pixel scene resolution.
    struct Layout {
        explicit Layout(double width, double height) {
            scale = std::min({width / (panel.w + 24), height / (panel.h + 24), std::clamp(height / 840, 1.0, 2.0)});
            origin = {std::round((width - panel.w * scale) / 2), std::round((height - panel.h * scale) / 2)};
        }
        pxPoint Screen(double x, double y) const {
            return {origin.x + std::round(x * scale), origin.y + std::round(y * scale)};
        }
        pxPoint Local(pxPoint p) const { return {(p.x - origin.x) / scale, (p.y - origin.y) / scale}; }
        pxPoint origin;
        double scale;
    };

public:
    bool Open() const { return open_; }
    const crew::Pace& TravelPace() const { return pace_; }
    bool MeterEnabled() const { return allowDev && meter_; }
    std::optional<bool> ActiveVsync() const { return vsync_; }
    std::optional<bool> PendingVsync() const { return pendingVsync_; }

    // Presentation owns the swap interval. Only query it on the render thread.
    void SyncDisplay();
    void ReportVsync(std::optional<bool> active) {
        if (!open_ || !vsync_ || (!pendingVsync_ && draftVsync_ == *vsync_))
            draftVsync_ = active.value_or(false);
        if (pendingVsync_) vsyncRejected_ = active && active != pendingVsync_;
        else if (vsync_ != active || draftVsync_ == active) vsyncRejected_ = false;
        vsync_ = active;
        pendingVsync_.reset();
        displayChecked_ = true;
    }

    // Consume both toggle edges so closing the menu never also activates the scene.
    bool Update(const pixie::Input& input, Quality& quality, bool focused) {
        if (!focused) {
            dragging_ = false;
            hover_ = {-1, -1};
            return open_;
        }
        if (input.WasPressed(pixie::Key::Escape)) {
            open_ = !open_;
            draft_ = quality.requested;
            dev_ = false;
            draftPace_ = pace_;
            draftMeter_=meter_;
            speedRow_ = 0;
            draftVsync_ = pendingVsync_.value_or(vsync_.value_or(false));
            vsyncRejected_ = false;
            selected_ = Smaa;
            dragging_ = false;
            hover_ = {-1, -1};
            return true;
        }
        if (!open_) return false;
        const Layout layout(quality.output.width, quality.output.height);
        if (layout.scale <= 0) return true;

        // A resize or a new context can reduce the range while the panel is open.
        Clamp(quality);
        for (const auto& event : input.Events()) {
            if (const auto* key = std::get_if<pixie::KeyEvent>(&event); key && !key->Released()) {
                OnKey(*key, quality);
            } else if (const auto* button = std::get_if<pixie::MouseButtonEvent>(&event);
                       button && button->button == pixie::MouseButton::Left) {
                dragging_ = false;
                if (button->Pressed()) Click(layout.Local(button->position), quality);
                if (!open_) break;
            } else if (const auto* move = std::get_if<pixie::MouseMoveEvent>(&event)) {
                hover_ = layout.Local(move->position);
                if (dragging_) Drag(hover_.x, quality);
            } else if (const auto* wheel = std::get_if<pixie::MouseScrollEvent>(&event); wheel && wheel->offset.y != 0) {
                if (dev_) {
                    for (int i=0;i<2;++i) {
                        if (!SpeedEntry(i).Contains(layout.Local(wheel->position))) continue;
                        speedRow_=i;
                        AdjustSpeed(wheel->offset.y>0 ? 1 : -1);
                    }
                    continue;
                }
                for (int row = 0; row < Count; ++row) {
                    if (!Entry(row).Contains(layout.Local(wheel->position))) continue;
                    selected_ = row;
                    Adjust(quality, wheel->offset.y > 0 ? 1 : -1);
                }
            }
        }
        if (!input.IsDown(pixie::MouseButton::Left)) dragging_ = false;
        return true;
    }

    void Draw(pixie::ScreenCanvas& screen, const Quality& quality) const {
        if (!open_) return;
        const auto size = screen.Size();
        const Layout layout(size.x, size.y);
        if (layout.scale <= 0) return;
        constexpr pxColorRgba ink{10, 21, 32}, white{231, 243, 250}, muted{158, 185, 202};
        constexpr pxColorRgba accent{111, 230, 214}, amber{255, 197, 116}, button{35, 60, 77}, hot{53, 93, 109};
        const auto rect = [&](Box b, pxColorRgba color) {
            const auto start = layout.Screen(b.x, b.y);
            auto extent = layout.Screen(b.x + b.w, b.y + b.h) - start;
            screen.Rect(start, {std::max(1.0, extent.x), std::max(1.0, extent.y)}, color);
        };
        const auto text = [&](std::string_view label, double x, double y, double pixels, pxColorRgba color,
                              double align = 0.0) {
            const pixie::TextStyle style{"fonts/inter-regular.ttf", std::max(1.0, pixels * layout.scale), color};
            const auto measured = screen.MeasureText(label, style);
            auto position = layout.Screen(x, y);
            position.x -= std::round(align * measured.x);
            position.y -= std::round(measured.y * 0.5);
            screen.Text(label, position, style);
        };

        screen.FlushLayer();
        screen.Rect({0, 0}, size, {3, 8, 16, 148});
        rect(panel, ink);
        rect({0, 0, panel.w, 2}, accent);
        if (allowDev) {
            const auto tab=[&](Box box, bool current) {
                rect(box, current ? pxColorRgba{26,53,67} : box.Contains(hover_) ? hot : ink);
                if (current) rect({box.x,box.y+box.h-2,box.w,2},accent);
            };
            tab(graphicsTab,!dev_);
            tab(devTab,dev_);
            text("Dev Opt",174,38,18,dev_?white:muted);
            rect({252,28,33,20},button);
            text("Tab",269,38,12,white,.5);
        }
        // Monitor glyph.
        rect({26, 30, 24, 16}, accent);
        rect({28, 32, 20, 12}, ink);
        rect({33, 48, 10, 2}, accent);
        text("Graphics", 61, 38, 20, dev_?muted:white);
        text("Session only", allowDev?310:190, 40, 13, muted);
        text(std::format("Output   {} x {}", quality.output.width, quality.output.height), 574, 40, 14, muted, 1);

        const auto action = [&](Box box, std::string_view label, bool primary) {
            const bool hovered = box.Contains(hover_);
            rect(box, primary ? (hovered ? white : accent) : (hovered ? hot : button));
            text(label, box.x + box.w / 2, box.y + box.h / 2, 15, primary ? ink : white, 0.5);
        };
        const auto thumb=[&](double x,double y,bool hovered) {
            rect({x-7,y-9,14,18},hovered?white:accent);
            rect({x-1,y-5,2,10},ink);
        };
        action(reset, dev_ ? "R    Reset 1x" : "R    Reset", false);
        action(resume, "Esc    Resume", false);
        action(apply, "Enter    Apply", true);
        const bool dirty = draft_ != quality.requested || (vsync_ && draftVsync_ != *vsync_) ||
                           draftPace_ != pace_ || draftMeter_ != meter_;
        if (dev_) {
            for (int i=0;i<2;++i) {
                const Box entry=SpeedEntry(i), track=SpeedTrack(i);
                const bool selected=speedRow_==i, run=i==1;
                rect(entry,selected?pxColorRgba{26,53,67}:pxColorRgba{17,34,48});
                if (selected) rect({entry.x,entry.y,3,entry.h},accent);
                text(run?"Run speed":"Walk speed",41,entry.y+25,19,white);
                text(run?"Shift + WASD":"WASD",42,entry.y+48,14,muted);
                text(std::format("{:.2f}x",draftPace_.Factor(run)),558,entry.y+25,22,accent,1);
                text(std::format("{:.2f} m/s",draftPace_.Speed(run)),558,entry.y+49,14,white,1);
                const double y=track.y+track.h*.5;
                const double fill=track.w*SpeedFraction(draftPace_.steps[i]);
                rect({track.x,y-2,track.w,4},hot);
                if (fill>0.) rect({track.x,y-2,fill,4},accent);
                for (int tick:{2,4,8,12,16}) {
                    const double x=track.x+track.w*SpeedFraction(tick);
                    rect({x-1,y+7,2,5},tick==4?accent:muted);
                    const double align=tick==2?0.:tick==16?1.:.5;
                    text(std::format("{:g}x",tick*.25),x,y+28,13,tick==4?accent:muted,align);
                }
                thumb(track.x+fill,y,track.Contains(hover_));
            }
            text("On foot only. NPCs and swimming stay at 1x.",27,369,13,muted);
            action(meterButton,draftMeter_ ? "M    FPS meter    On" : "M    FPS meter    Off",draftMeter_);
            rect({27,389,8,8},accent);
            text(std::format("Active    Walk {:.2f}x     /     Run {:.2f}x",pace_.Factor(false),pace_.Factor(true)),
                 46,393,14,white);
            if (draftPace_.Speed(false)>draftPace_.Speed(true))
                text("Walk is faster than Run at these settings. Enter applies both speeds.",26,423,14,amber);
            else if (dirty) text("Apply to preview changes or resume to discard them.",26,423,14,amber);
            else if (meter_) text("Tracks the lowest 0.5 s average per view. Turn off and apply to clear.",26,423,14,muted);
            else text("Up/Down   Select      Left/Right   Adjust      Shift   1x steps      Home/End   Limits",
                      26,423,13,muted);
            return;
        }
        const auto target = quality.Dimensions(draft_.scalePercent);
        const std::array<std::string_view, Count> names{"SMAA", "MSAA", "Render scale", "VSync"};
        const std::array<std::string, Count> details{"Smooths edges in the image", "Samples geometry edges",
            std::format("{} x {} pixels", target.width, target.height), "Syncs frames to the display refresh rate"};
        const std::array<std::string, Count> values{std::string(Preset(draft_)), Samples(draft_),
                                                    ScaleLabel(draft_, quality), "Unavailable"};
        for (int row = 0; row < Count; ++row) {
            const auto entry = Entry(row);
            const bool selected = selected_ == row;
            rect(entry, selected ? pxColorRgba{26, 53, 67} : pxColorRgba{17, 34, 48});
            if (selected) rect({entry.x, entry.y, 3, entry.h}, accent);
            text(names[row], 40, entry.y + 18, 17, white);
            text(details[row], 40, entry.y + 39, row == Scale ? 15 : 13, row == Scale ? accent : muted);
            if (row == Vsync) {
                if (!vsync_) {
                    text(values[row], 455, entry.y + 28, 15, muted, 0.5);
                    continue;
                }
                for (bool on : {false, true}) {
                    const auto box = Switch(on);
                    const bool active = draftVsync_ == on;
                    rect(box, active ? accent : (box.Contains(hover_) ? hot : button));
                    text(on ? "On" : "Off", box.x + box.w / 2, box.y + box.h / 2, 16, active ? ink : white, 0.5);
                }
                continue;
            }
            text(values[row], 455, entry.y + 28, 17, selected ? accent : white, 0.5);
            for (int direction : {-1, 1}) {
                const auto box = Arrow(row, direction);
                rect(box, box.Contains(hover_) ? hot : button);
                const auto x = box.x + box.w / 2;
                const auto y = box.y + box.h / 2;
                const std::array points{layout.Screen(x - 3 * direction, y - 6), layout.Screen(x + 3 * direction, y),
                                        layout.Screen(x - 3 * direction, y + 6)};
                screen.Path(points, 2 * layout.scale, white);
            }
        }

        const int maximum = quality.MaxScalePercent();
        const double position = slider.w * Fraction(draft_.scalePercent, maximum);
        rect({slider.x, 264, slider.w, 4}, hot);
        if (position > 0) rect({slider.x, 264, position, 4}, accent);
        thumb(slider.x+position,266,sliderHit.Contains(hover_));
        text("1 pixel", slider.x, 287, 12, muted);
        if (maximum > 100) text("100% native", 300, 287, 12, muted, 0.5);
        const auto limit = quality.Dimensions(maximum);
        text(std::format("{} x {} max", limit.width, limit.height), slider.x + slider.w, 287, 12, muted, 1);

        const auto& active = quality.applied;
        rect({27,389,8,8},quality.rejected || vsyncRejected_ ? amber : accent);
        text(std::format("Active   {} x {}   /   {}   /   SMAA {}   /   MSAA {}   /   VSync {}", quality.internal.width,
                         quality.internal.height, ScaleLabel(active, quality), Preset(active), Samples(active),
                         !vsync_ ? "N/A" : (*vsync_ ? "On" : "Off")), 46, 393, 14, white);
        if (vsyncRejected_) {
            text("The display did not accept the requested VSync setting.", 26, 423, 14, amber);
        } else if (quality.rejected) {
            text("Settings unavailable. Try a lower scale or fewer samples.", 26, 423, 14, amber);
        } else if (dirty) {
            text("Apply to preview changes or resume to discard them.", 26, 423, 14, amber);
        } else if (selected_ == Vsync && vsync_) {
            text("Space   Toggle VSync      Left/Right   Off/On      Enter   Apply", 26, 423, 13, muted);
        } else {
            text("Up/Down   Select      Left/Right   Adjust      Shift   25% steps      Home/End   Limits",
                 26, 423, 13, muted);
        }

    }

private:
    static std::string_view Preset(const Settings& s) { return presets[std::clamp(s.smaa, 0, 4)]; }
    static std::string Samples(const Settings& s) { return s.samples <= 1 ? "Off" : std::format("{}x", s.samples); }
    static std::string ScaleLabel(const Settings& s, const Quality& q) {
        if (s.scalePercent == 0) return "1 pixel";
        if (s.scalePercent == q.MaxScalePercent() && s.scalePercent != 100) return "Max";
        return std::format("{}%", s.scalePercent);
    }

    void Clamp(const Quality& q) {
        draft_.scalePercent = std::clamp(draft_.scalePercent, 0, q.MaxScalePercent());
        draft_.smaa = std::clamp(draft_.smaa, 0, 4);
        const auto& counts = q.sampleCounts;
        if (std::find(counts.begin(), counts.end(), draft_.samples) == counts.end()) draft_.samples = 1;
    }

    void Adjust(const Quality& q, int direction, bool limit = false, bool coarse = false) {
        if (selected_ == Vsync && vsync_) draftVsync_ = direction > 0;
        const auto step = [&](int value, int lo, int hi) {
            if (limit) return direction < 0 ? lo : hi;
            return std::clamp(value + direction * (coarse && selected_ == Scale ? 25 : 1), lo, hi);
        };
        if (selected_ == Scale) draft_.scalePercent = step(draft_.scalePercent, 0, q.MaxScalePercent());
        if (selected_ == Smaa) draft_.smaa = step(draft_.smaa, 0, 4);
        if (selected_ == Msaa && !q.sampleCounts.empty()) {
            const auto& counts = q.sampleCounts;
            const auto current = std::find(counts.begin(), counts.end(), draft_.samples);
            const int index = static_cast<int>(current - counts.begin());
            draft_.samples = counts[step(index, 0, static_cast<int>(counts.size()) - 1)];
        }
    }

    void Reset(const Quality& q) {
        if (dev_) { draftPace_={}; return; }
        draft_ = {};
        draftVsync_ = pendingVsync_.value_or(vsync_.value_or(false));
        Clamp(q);
    }

    void Apply(Quality& q) {
        if (vsync_) pendingVsync_ = draftVsync_ != *vsync_ ? std::optional{draftVsync_} : std::nullopt;
        if (draft_ != q.requested || (!dev_ && !pendingVsync_ && draftPace_==pace_ && draftMeter_==meter_))
            q.Request(draft_);
        pace_=draftPace_;
        meter_=draftMeter_;
    }

    void ChangeTab(bool dev) {
        dev_=allowDev && dev;
        dragging_=false;
    }

    void AdjustSpeed(int delta) {
        auto& steps=draftPace_.steps[speedRow_];
        steps=std::clamp(steps+delta,crew::Pace::minimum,crew::Pace::maximum);
    }

    void OnKey(const pixie::KeyEvent& key, Quality& q) {
        using pixie::Key;
        const bool shift = pixie::HasModifier(key.modifiers, pixie::InputModifiers::Shift);
        if (key.key==Key::Tab) { if (key.Pressed()) ChangeTab(!dev_); return; }
        if (dev_) {
            switch (key.key) {
            case Key::M: if (key.Pressed()) draftMeter_=!draftMeter_; return;
            case Key::Space: return;
            case Key::Up: case Key::Down: speedRow_=1-speedRow_; dragging_=false; return;
            case Key::Left: AdjustSpeed(shift?-4:-1); return;
            case Key::Right: AdjustSpeed(shift?4:1); return;
            case Key::Home: draftPace_.steps[speedRow_]=crew::Pace::minimum; return;
            case Key::End: draftPace_.steps[speedRow_]=crew::Pace::maximum; return;
            default: break;
            }
        }
        switch (key.key) {
        case Key::Up: selected_ = (selected_ + Count - 1) % Count; break;
        case Key::Down: selected_ = (selected_ + 1) % Count; break;
        case Key::Left: case Key::Right: Adjust(q, key.key == Key::Left ? -1 : 1, false, shift); break;
        case Key::Home: case Key::End: Adjust(q, key.key == Key::Home ? -1 : 1, true); break;
        case Key::Space: if (key.Pressed() && selected_ == Vsync && vsync_) draftVsync_ = !draftVsync_; break;
        case Key::R: if (key.Pressed()) Reset(q); break;
        case Key::Enter: case Key::KeypadEnter: if (key.Pressed()) Apply(q); break;
        default: break;
        }
    }

    // Give sub-native scales half the track. A logarithmic upper range keeps 125-200%
    // usable even on devices advertising very large textures.
    static double Fraction(int value, int maximum) {
        value = std::clamp(value, 0, maximum);
        if (maximum <= 100) return double(value) / maximum;
        if (value <= 100) return double(value) / 200;
        return 0.5 + 0.5 * std::log(value / 100.0) / std::log(maximum / 100.0);
    }

    void Drag(double x, const Quality& q) {
        if (dev_) {
            const auto track=SpeedTrack(speedRow_);
            const double position=std::clamp((x-track.x)/track.w,0.,1.);
            draftPace_.steps[speedRow_]=static_cast<int>(std::lround(
                std::lerp(double(crew::Pace::minimum),double(crew::Pace::maximum),position)));
            return;
        }
        const double t = std::clamp((x - slider.x) / slider.w, 0.0, 1.0);
        const int maximum = q.MaxScalePercent();
        const double value = maximum <= 100 ? maximum * t :
                             t <= 0.5 ? 200 * t : 100 * std::pow(maximum / 100.0, 2 * t - 1);
        draft_.scalePercent = static_cast<int>(std::lround(value));
    }

    void Click(pxPoint p, Quality& q) {
        if (resume.Contains(p)) open_ = false;
        else if (reset.Contains(p)) Reset(q);
        else if (apply.Contains(p)) Apply(q);
        else if (allowDev && (graphicsTab.Contains(p) || devTab.Contains(p))) ChangeTab(devTab.Contains(p));
        else if (dev_) {
            if (meterButton.Contains(p)) { draftMeter_=!draftMeter_; return; }
            for (int i=0;i<2;++i) {
                if (!SpeedEntry(i).Contains(p)) continue;
                speedRow_=i;
                const auto track=SpeedTrack(i);
                dragging_=Box{track.x-8,track.y,track.w+16,track.h}.Contains(p);
                if (dragging_) Drag(p.x,q);
            }
        }
        else if (sliderHit.Contains(p)) {
            selected_ = Scale;
            dragging_ = true;
            Drag(p.x, q);
        } else {
            for (int row = 0; row < Count; ++row) {
                if (!Entry(row).Contains(p)) continue;
                selected_ = row;
                if (row == Vsync) {
                    if (vsync_) for (bool on : {false, true}) if (Switch(on).Contains(p)) draftVsync_ = on;
                    return;
                }
                for (int direction : {-1, 1}) if (Arrow(row, direction).Contains(p)) Adjust(q, direction);
            }
        }
    }

    bool open_ = false;
    bool dev_=false;
    bool meter_=false, draftMeter_=false;
    int speedRow_=0;
    crew::Pace pace_, draftPace_;
    bool dragging_ = false;
    int selected_ = Smaa;
    pxPoint hover_{-1, -1};
    Settings draft_{};
    std::optional<bool> vsync_, pendingVsync_;
    bool draftVsync_ = false, displayChecked_ = false, vsyncRejected_ = false;
};

} // namespace titan
