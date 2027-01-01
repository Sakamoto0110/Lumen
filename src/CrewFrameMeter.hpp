#pragma once

#include "pixie/runtime/ScreenCanvas.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <optional>
#include <string_view>

namespace titan::crew {

// This counter samples the interval between rendered frames, including presentation.
// It is independent of the fixed simulation step, capture files and OpenGL queries.
class FrameMeter {
public:
    using Clock=std::chrono::steady_clock;
    struct Position {
        std::string_view room; // static district title
        double x, z, heading;
    };
    struct Window {
        double fps=0;
        double longestMs=0;
        Position spot{};
    };

    void Reset() {
        if (start_ || low_[0].fps || low_[1].fps) *this=FrameMeter{};
    }
    void Suspend() { start_.reset(); }
    const Window& Current() const { return current_; }
    const Window& Low(bool first) const { return low_[first]; }

    void Sample(Clock::time_point now, bool first, Position spot) {
        if (!start_ || first_!=first || now<previous_) {
            first_=first;
            current_={};
            Start(now,spot);
            return;
        }
        const auto elapsed=std::chrono::duration<double>(now-*start_).count();
        const auto deltaMs=std::chrono::duration<double,std::milli>(now-previous_).count();
        previous_=now;
        peakMs_=std::max(peakMs_,deltaMs);
        ++count_;
        if (elapsed<=.25) middle_=spot;
        if (elapsed<.5) return;
        current_={count_/elapsed,peakMs_,middle_};
        auto& low=low_[first];
        if (low.fps==0 || current_.fps<low.fps) low=current_;
        Start(now,spot);
    }

    void Draw(pixie::ScreenCanvas& screen) const {
        if (!start_) return;
        const auto size=screen.Size();
        const double scale=std::min({size.x/672.,size.y/360.,std::clamp(size.y/900.,.9,1.65)});
        if (scale<=0) return;
        const auto& worst=low_[first_];
        const auto& spot=worst.spot;
        const double x=size.x-318*scale, y=17*scale;
        constexpr pxColorRgba mint{111,230,214}, paper{231,243,250}, muted{178,200,210}, amber{255,197,116};
        screen.Rect({x,y},{300*scale,84*scale},{9,21,33,222});
        screen.Rect({x,y},{3*scale,84*scale},current_.fps>0 && current_.fps<60 ? amber : mint);
        const auto line=[&](std::string_view text,double dx,double dy,double font,pxColorRgba color) {
            screen.Text(text,{x+scale*dx,y+scale*dy},{"fonts/inter-regular.ttf",font*scale,color});
        };
        line(first_ ? "1P" : "3P",14,8,16,mint);
        if (current_.fps>0) {
            line(std::format("{:.1f} FPS",current_.fps),49,8,16,paper);
            line(std::format("{:.1f} ms peak",current_.longestMs),161,10,13,muted);
        } else line("Measuring...",49,8,15,paper);
        if (worst.fps>0) {
            line(std::format("Low (0.5 s)    {:.1f} FPS",worst.fps),14,34,14,worst.fps<60 ? amber : paper);
            const auto label=std::format("{}    X {:.1f}   Z {:.1f}    {:.0f} deg",spot.room,spot.x,spot.z,spot.heading);
            const auto labelWidth=screen.MeasureText(label,{"fonts/inter-regular.ttf",12*scale,muted}).x;
            line(label,14,57,12*std::min(1.,272*scale/std::max(1.,double(labelWidth))),muted);
        } else line("Waiting for a full 0.5 s of gameplay",14,44,13,muted);
    }

private:
    void Start(Clock::time_point now, Position spot) {
        start_=previous_=now;
        count_=0;
        peakMs_=0;
        middle_=spot;
    }
    std::optional<Clock::time_point> start_;
    Clock::time_point previous_{};
    int count_=0;
    double peakMs_=0;
    Position middle_{};
    bool first_=false;
    Window current_;
    std::array<Window,2> low_{};
};

} // namespace titan::crew
