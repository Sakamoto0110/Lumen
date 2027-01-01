#pragma once

// The next console in the operator's hands: what is under the pointer, what a click, a drag and the wheel do to it,
// and how every part stands for what the ship is doing. It draws nothing.

#include "BenchModel.hpp"
#include "BenchWiring.hpp"
#include "BusPage.hpp"

#include <map>
#include <optional>
#include <string>

namespace titan {

class Bench {
public:
    void Load(BenchModel model);
    bool Loaded() const { return model_.has_value(); }
    const BenchModel& Model() const { return *model_; }
    BenchWiring& Wiring() { return wiring_; }
    const BenchWiring& Wiring() const { return wiring_; }

    // Where the bench stands in the room.
    void Place(const pxMat4& transform) { placement_ = transform; }
    const pxMat4& Placement() const { return placement_; }

    // `ray` in the room. Nothing under it: nothing is held or named.
    void Point(const std::optional<pixie::Ray3D>& ray);
    // A screen's name under the pointer, with where on it.
    std::optional<std::pair<std::string, pxVec2>> OnScreen() const;
    bool Pointed(std::size_t node) const; // whether a node belongs to the control under the pointer
    bool OnControl() const { return Under() != nullptr || OnPage().has_value(); } // a slider on a screen is one too
    bool Sliding() const { return !slider_.empty(); }

    void Press(ShipSimulation& ship);           // the button goes down on what is under the pointer
    void Drag(pxVec2 pixels, ShipSimulation& ship); // since it went down
    void Release();
    bool Dragging() const { return held_ != nullptr && held_->kind == BenchModel::Kind::Stick; }
    // Turns what is under the pointer. False when there is nothing there that turns.
    bool Wheel(double notches, bool fine, ShipSimulation& ship);

    // What the hands hold on the sticks, with the keys added by the caller.
    BenchWiring::Hand Hand() const;

    // Moves every part toward where the ship says it is. `hand` is what is held on the right stick, keys included.
    void Update(const ShipSimulation& ship, const BenchWiring::Hand& hand, double seconds);

    // The name and the position of what is under the pointer, and nothing about what it will cause.
    std::string Label(const ShipSimulation& ship) const;

private:
    using Control = BenchModel::Control;
    const Control* Under() const { return hover_ && hover_->what == BenchModel::Touch::Control ? &model_->Controls()[hover_->index] : nullptr; }
    std::optional<pxVec2> OnSheet() const;       // where the pointer is on the bus's page, if it is on one
    std::optional<BusPage::Touch> OnPage() const;
    void Slide(double factor, ShipSimulation& ship);
    std::pair<double, double> Wanted(const Control& control, const ShipSimulation& ship, const BenchWiring::Hand& hand) const;
    void Step(const Control& control, int direction, ShipSimulation& ship);

    std::optional<BenchModel> model_;
    BenchWiring wiring_;
    pxMat4 placement_{1.0};
    std::optional<BenchModel::Hit> hover_;
    const Control* held_ = nullptr;
    std::string_view slider_;                  // of the bus's page, held
    double slidAt_ = 0.0;                      // where the pointer last moved it to, on the sheet
    pxVec2 drag_{};
    pxVec2 counterFrom_{};                     // where the left stick was when it was taken
    pxVec2 lean_{};                            // which way the left stick leans: its push has no direction of its own
    std::pair<int, int> hat_{};                // of the hat that is held
    std::map<std::size_t, std::pair<double, double>> now_; // offsets of the parts, by node
};

} // namespace titan
