#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string_view>

namespace titan::crew {

// One shared simulation clock per game. An accelerated civil day lasts 24
// minutes. Background motion and the clock can be held independently.
class Ambience {
public:
    static constexpr double daySeconds=24*60.;
    void Advance(double seconds) {
        if (!(seconds>0) || !std::isfinite(seconds)) return;
        if (moving_) motion_=std::fmod(motion_+seconds,57600.);
        if (autoTime_) {
            hour_=Wrap(hour_+24*seconds/daySeconds);
        } else if (transition_<1) {
            transition_=std::min(1.,transition_+seconds/1.65);
            hour_=Wrap(source_+span_*Ease(transition_));
        }
        liveBlend_=std::clamp(liveBlend_+(live_?1.:-1.)*seconds/.83,0.,1.);
        const double goal=lake_?1.:0.;
        blend_=std::clamp(goal,blend_-seconds/1.36,blend_+seconds/1.36);
        influence_+=((linked_?1.:0.)-influence_)*(1.-std::exp(-3.15*seconds));
    }
    void SetHour(double value) {
        if (!std::isfinite(value)) return;
        source_=hour_;
        span_=std::remainder(Wrap(value)-source_,24.);
        transition_=0;
        autoTime_=false;
    }
    void Shift(int steps) { SetHour(Target()+steps*.5); }
    void ToggleCycle() { autoTime_=!autoTime_; transition_=1; }
    void ToggleMovement() { moving_=!moving_; }
    void ToggleScene() { if (live_) live_=false; else lake_=!lake_; }
    void ToggleExterior() { live_=!live_; }
    void NextAngle() {
        if (live_) angle_=(angle_+1)%lenses.size();
        live_=true;
    }
    bool Live() const { return live_; }
    double LiveBlend() const { return Ease(liveBlend_); }
    std::size_t Angle() const { return angle_; }
    void ToggleLights() { linked_=!linked_; }
    bool Cycling() const { return autoTime_; }
    bool Moving() const { return moving_; }
    bool Linked() const { return linked_; }
    bool Lake() const { return lake_; }
    double Hour() const { return hour_; }
    double Motion() const { return motion_; }
    double Blend() const { return Ease(blend_); }
    double Link() const { return influence_; }
    double Target() const { return transition_==1 ? hour_ : Wrap(source_+span_); }
    double Altitude() const { return std::sin((hour_-6)*std::numbers::pi/12); }
    float Daylight() const { return static_cast<float>(Ease(std::clamp((Altitude()+.243)/.616,0.,1.))); }
    std::string_view Landscape() const {
        if(live_)return lenses[angle_];
        return lake_?"Alpine lake":"Low orbit";
    }
private:
    static double Wrap(double hour) { return hour-24*std::floor(hour/24); }
    static double Ease(double t) { return t*t*(3-2*t); }
    double hour_=5.887, motion_=0, source_=0, span_=0, transition_=1, blend_=0, influence_=1;
    static constexpr std::array<std::string_view,4> lenses{"Titan   /   Drift","Titan   /   Port",
        "Titan   /   Zenith","Titan   /   Homeward"};
    double liveBlend_=0;
    std::size_t angle_=0;
    bool moving_=true, autoTime_=true, lake_=false, linked_=true, live_=false;
};

} // namespace titan::crew
