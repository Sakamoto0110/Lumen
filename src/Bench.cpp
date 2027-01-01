#include "Bench.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace titan {

namespace {

using Kind = BenchModel::Kind;

constexpr double kStickPixels = 150.0;    // from the middle to the end of a stick's way
constexpr double kStickDeadPixels = 9.0;
constexpr double kHandRate = 14.0;        // how fast parts follow, 1/s
constexpr double kNeedleRate = 5.0;

double At(const std::vector<BenchModel::Position>& positions, std::string_view name) {
    const auto found = std::ranges::find(positions, name, &BenchModel::Position::name);
    return found == positions.end() ? 0.0 : found->at;
}

// The end of a push button's or a trigger's way.
double Pressed(const BenchModel::Axis& axis) { return std::abs(axis.high) >= std::abs(axis.low) ? axis.high : axis.low; }

double Toward(double fraction, double sense, const BenchModel::Axis& axis) {
    const double way = fraction * sense;
    return way >= 0.0 ? way * axis.high : -way * axis.low;
}

std::string Words(std::string_view name) {
    std::string words(name.substr(0, name.find("__")));
    for (auto& letter : words) letter = letter == '_' ? ' ' : static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
    return words;
}

} // namespace

void Bench::Load(BenchModel model) {
    model_ = std::move(model);
    hover_.reset();
    held_ = nullptr;
    slider_ = {};
    now_.clear();
}

void Bench::Point(const std::optional<pixie::Ray3D>& ray) {
    hover_.reset();
    if (!model_ || !ray) return;
    const auto inverse = glm::inverse(placement_);
    hover_ = model_->Pick({pxVec3(inverse * pxVec4(ray->origin, 1.0)), pxVec3(inverse * pxVec4(ray->direction, 0.0))});
}

std::optional<std::pair<std::string, pxVec2>> Bench::OnScreen() const {
    if (!hover_ || hover_->what != BenchModel::Touch::Screen) return std::nullopt;
    return std::pair{model_->Screens()[hover_->index].node.id, hover_->uv};
}

std::optional<pxVec2> Bench::OnSheet() const {
    if (!hover_ || hover_->what != BenchModel::Touch::Screen) return std::nullopt;
    const auto& screen = model_->Screens()[hover_->index];
    const auto number = BenchWiring::ScreenNumber(screen.node.id);
    if (!number) return std::nullopt;
    auto uv = hover_->uv;
    auto page = wiring_.PageOf(*number);
    if (*number == 0 && wiring_.MainIsSplit()) {
        const std::size_t right = uv.x >= 0.5 ? 1 : 0, below = uv.y >= 0.5 ? 1 : 0;
        page = wiring_.QuarterPage(2 * below + right);
        uv = uv * 2.0 - pxVec2{static_cast<double>(right), static_cast<double>(below)};
    }
    if (page != BusPage::kPage) return std::nullopt;
    return BusPage::OnSheet(uv, screen.widthMeters / screen.heightMeters);
}

std::optional<BusPage::Touch> Bench::OnPage() const {
    const auto sheet = OnSheet();
    return sheet ? BusPage::At(*sheet) : std::nullopt;
}

void Bench::Slide(double factor, ShipSimulation& ship) {
    const double place = BenchWiring::BusPlace(factor), nominal = BenchWiring::BusPlace(1.0);
    wiring_.Turn(slider_, slider_ == "bus_release" ? (place - nominal) / (1.0 - nominal) : place, ship);
}

bool Bench::Pointed(std::size_t node) const {
    const auto* control = held_ ? held_ : Under();
    return control && model_->PartOf(node, control->node);
}

void Bench::Press(ShipSimulation& ship) {
    drag_ = {};
    if (const auto touch = OnPage()) {
        if (!touch->box) {
            slider_ = touch->control;
            slidAt_ = touch->x;
            Slide(BusPage::Factor(touch->x), ship);
        } else if (wiring_.Value(touch->control, ship)) {
            wiring_.Turn(touch->control, std::nullopt, ship);
        } else {
            // On its own from now on, starting from where it was.
            wiring_.Turn(touch->control, BenchWiring::BusPlace(BenchWiring::BusFactorOf(touch->control, ship)), ship);
        }
        return;
    }
    const auto* control = Under();
    if (!control) return;
    held_ = control;
    // The hand that goes for a covered switch lifts its cover first.
    if (wiring_.Covered(control->id) && !control->guard.empty()) {
        wiring_.Put(control->guard, "open", ship);
        held_ = model_->Find(control->guard);
        return;
    }
    if (control->kind == Kind::Push) {
        wiring_.Push(control->id, ship);
    } else if (control->kind == Kind::Switch || control->kind == Kind::Cover) {
        wiring_.Put(control->id, wiring_.Next(control->id, ship), ship);
    } else if (control->kind == Kind::Hat) {
        // The side of the hat that was pressed.
        const auto& offset = hover_->offset;
        const double across = offset.x, up = offset.y - 0.6 * offset.z;
        hat_ = std::abs(across) > std::abs(up) ? std::pair{across > 0.0 ? 1 : -1, 0} : std::pair{0, up > 0.0 ? 1 : -1};
        wiring_.Hat(control->id, hat_.first, hat_.second, ship);
    } else if (control->id == "aim_counter") {
        const auto& counter = wiring_.Counter();
        counterFrom_ = {std::copysign(counter.traverse, lean_.x), std::copysign(counter.elevation, lean_.y)};
    }
}

void Bench::Drag(pxVec2 pixels, ShipSimulation& ship) {
    if (!held_ && !Sliding()) return;
    const pxVec2 before = drag_;
    drag_ = pixels;
    if (Sliding()) {
        // The slider stays under the cursor. With the crosshair the view holds still, so the mouse's way counts instead.
        const auto sheet = OnSheet();
        if (sheet && std::abs(sheet->x - slidAt_) > 0.05) {
            slidAt_ = sheet->x;
            Slide(BusPage::Factor(slidAt_), ship);
        } else if (sheet && pixels.x != before.x) {
            const double x = BusPage::X(BenchWiring::BusFactorOf(slider_, ship));
            Slide(BusPage::Factor(x + (pixels.x - before.x) / 300.0 * (BusPage::kHigh - BusPage::kLow)), ship);
        }
        return;
    }
    if (held_->id == "aim_counter") {
        lean_ = glm::clamp(counterFrom_ + pxVec2{pixels.x, -pixels.y} / kStickPixels, pxVec2{-1.0}, pxVec2{1.0});
        wiring_.Counter() = {std::abs(lean_.x), std::abs(lean_.y)};
    } else if (held_->kind == Kind::Dial || held_->kind == Kind::Roller) {
        const auto value = wiring_.Value(held_->id, ship);
        const double moved = (before.y - pixels.y) / 300.0;
        if (moved != 0.0) wiring_.Turn(held_->id, value.value_or(0.0) + moved, ship);
    }
}

void Bench::Release() {
    held_ = nullptr;
    slider_ = {};
    drag_ = {};
    hat_ = {};
}

void Bench::Step(const Control& control, int direction, ShipSimulation& ship) {
    // Between the places next to each other on the part, not in the order of their names.
    std::vector<std::string_view> places;
    for (const auto& position : control.positions) if (position.name != "reset") places.push_back(position.name);
    const auto at = std::ranges::find(places, wiring_.Position(control.id, ship));
    const auto next = at - places.begin() + direction;
    if (at != places.end() && next >= 0 && next < static_cast<std::ptrdiff_t>(places.size())) wiring_.Put(control.id, places[next], ship);
}

bool Bench::Wheel(double notches, bool fine, ShipSimulation& ship) {
    if (const auto touch = OnPage(); touch && notches != 0.0) {
        // A part that follows starts from where it is. One notch below nothing, it follows again.
        const double step = (fine ? 0.01 : 0.05) * notches;
        const auto own = wiring_.Value(touch->control, ship);
        const double from = own.value_or(BenchWiring::BusPlace(BenchWiring::BusFactorOf(touch->control, ship)));
        if (own && *own <= 0.0 && step < 0.0) wiring_.Turn(touch->control, std::nullopt, ship);
        else wiring_.Turn(touch->control, std::round((from + step) * 100.0) / 100.0, ship);
        return true;
    }
    const auto* control = Under();
    if (!control || notches == 0.0) return false;
    if (control->kind == Kind::Dial || control->kind == Kind::Roller) {
        const double step = (fine ? 0.01 : 0.05) * notches;
        const auto value = wiring_.Value(control->id, ship);
        // AUTO is one notch past the end it stands next to.
        const bool below = control->autoAt && *control->autoAt <= control->axes[0].low;
        if (!value) wiring_.Turn(control->id, below == (step > 0.0) ? std::optional{below ? 0.0 : 1.0} : std::nullopt, ship);
        else if (control->autoAt && (below ? *value <= 0.0 && step < 0.0 : *value >= 1.0 && step > 0.0)) wiring_.Turn(control->id, std::nullopt, ship);
        else wiring_.Turn(control->id, std::round((*value + step) * 100.0) / 100.0, ship);
        return true;
    }
    if (control->kind != Kind::Switch) return false;
    // Away from the operator is up, or clockwise on a knob.
    const auto& axis = control->axes[0];
    const auto turned = pxVec3(model_->Transform(control->node) * pxVec4(axis.direction, 0.0));
    const auto& eye = model_->Eye();
    const pxVec3 out = eye ? glm::normalize(eye->position - pxVec3(model_->Transform(control->node)[3])) : pxVec3{0, 0, 1};
    const double facing = glm::dot(glm::normalize(turned), out);
    const double sense = axis.turns && std::abs(facing) > 0.6 ? (facing > 0.0 ? -1.0 : 1.0) : model_->Upward(*control, 0);
    Step(*control, (notches > 0.0) == (sense > 0.0) ? 1 : -1, ship);
    return true;
}

BenchWiring::Hand Bench::Hand() const {
    BenchWiring::Hand hand;
    if (!held_) return hand;
    if (held_->id == "aim") {
        hand.traverse = int(drag_.x > kStickDeadPixels) - int(drag_.x < -kStickDeadPixels);
        hand.elevation = int(drag_.y < -kStickDeadPixels) - int(drag_.y > kStickDeadPixels);
    }
    hand.fire = held_->kind == Kind::Trigger;
    return hand;
}

std::pair<double, double> Bench::Wanted(const Control& control, const ShipSimulation& ship, const BenchWiring::Hand& hand) const {
    const auto& axis = control.axes[0];
    const bool held = held_ == &control;
    switch (control.kind) {
        case Kind::Switch:
        case Kind::Cover: return {At(control.positions, wiring_.Position(control.id, ship)), 0.0};
        case Kind::Dial:
        case Kind::Roller: {
            const auto value = wiring_.Value(control.id, ship);
            return {value ? std::lerp(axis.low, axis.high, *value) : control.autoAt.value_or(axis.low), 0.0};
        }
        case Kind::Push: return {held ? Pressed(axis) : 0.0, 0.0};
        case Kind::Trigger: return {hand.fire ? Pressed(axis) : 0.0, 0.0};
        case Kind::Hat:
        case Kind::Stick: {
            pxVec2 way{};
            if (control.kind == Kind::Hat) way = held ? pxVec2{hat_.first, hat_.second} : pxVec2{};
            else if (control.id == "aim") way = {hand.traverse, hand.elevation};
            else if (control.id == "aim_counter") {
                const auto& counter = wiring_.CounterOf(wiring_.Selected());
                way = {std::copysign(counter.traverse, lean_.x), std::copysign(counter.elevation, lean_.y)};
            }
            if (control.axes.size() < 2) return {Toward(way.x, 1.0, axis), 0.0};
            return {Toward(way.x, model_->Rightward(control, 0), axis), Toward(way.y, model_->Upward(control, 1), control.axes[1])};
        }
    }
    return {};
}

void Bench::Update(const ShipSimulation& ship, const BenchWiring::Hand& hand, double seconds) {
    if (!model_) return;
    const auto follow = [&](std::size_t node, std::pair<double, double> wanted, double rate) {
        const auto [entry, first] = now_.try_emplace(node, wanted);
        auto& now = entry->second;
        if (!first) {
            const double share = 1.0 - std::exp(-rate * seconds);
            now.first += (wanted.first - now.first) * share;
            now.second += (wanted.second - now.second) * share;
        }
        return now;
    };
    for (const auto& control : model_->Controls()) {
        const auto now = follow(control.node, Wanted(control, ship, hand), kHandRate);
        model_->Move(control, now.first, now.second);
    }
    for (const auto& needle : model_->Needles()) {
        // With nothing to read it rests a little below its scale.
        const auto reading = wiring_.Reading(needle.id, ship);
        const double share = reading ? std::clamp((*reading - needle.values[0]) / (needle.values[1] - needle.values[0]), 0.0, 1.0) : -0.05;
        const auto now = follow(needle.node, {needle.axis.low + share * (needle.axis.high - needle.axis.low), 0.0}, kNeedleRate);
        model_->Move(needle.node, needle.axis, now.first);
    }
    if (const auto& drum = model_->GearDrum()) {
        const auto now = follow(drum->node, {At(drum->positions, wiring_.Gear(ship)), 0.0}, kHandRate);
        model_->Move(drum->node, drum->axis, now.first);
    }
    for (const auto& lamp : model_->Lamps()) model_->Light(lamp, wiring_.Lamp(lamp.id, ship));
    model_->Update();
}

std::string Bench::Label(const ShipSimulation& ship) const {
    const auto touch = held_ ? std::nullopt : OnPage();
    if (Sliding() || touch) {
        const auto id = Sliding() ? slider_ : touch->control;
        return std::format("{}   {:.1f}X{}", Words(id), BenchWiring::BusFactorOf(id, ship), wiring_.Value(id, ship) ? "" : "   FOLLOWS");
    }
    const auto* control = held_ ? held_ : Under();
    if (!control) return {};
    std::string label = Words(control->id);
    if (!wiring_.Works(control->id, ship)) return label + "   OUT OF SERVICE";
    if (control->kind == Kind::Switch || control->kind == Kind::Cover) label += "   " + Words(wiring_.Position(control->id, ship));
    if (control->kind == Kind::Dial || control->kind == Kind::Roller) {
        const auto value = wiring_.Value(control->id, ship);
        label += value ? std::format("   {:.0f}%", 100.0 * *value) : "   AUTO";
    }
    if (control->id == "aim_counter") {
        const auto& counter = wiring_.CounterOf(wiring_.Selected());
        label += std::format("   {:.0f}%   {:.0f}%", 100.0 * counter.traverse, 100.0 * counter.elevation);
    }
    if (wiring_.Covered(control->id)) label += "   COVERED";
    return label;
}

} // namespace titan
