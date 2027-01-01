// The operator's zoom: what is under the pointer stays there, a click lands where it looks, and the view comes back.

#include "CdcView.hpp"
#include "MainSceneFixture.hpp"

#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {

constexpr pixie::FramebufferSize kSize{1920, 1080};
constexpr double kStep = 1.0 / 60.0;

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

pxVec3 Under(titan::CdcView& view, pxPoint pixel) {
    const auto inverse = glm::inverse(view.Frame(kSize).view.ViewProjection());
    const double x = 2.0 * pixel.x / kSize.width - 1.0, y = 1.0 - 2.0 * pixel.y / kSize.height;
    const pxVec4 near = inverse * pxVec4(x, y, 0.1, 1.0), far = inverse * pxVec4(x, y, 0.9, 1.0);
    return glm::normalize(pxVec3(far) / far.w - pxVec3(near) / near.w);
}

double Degrees(const pxVec3& a, const pxVec3& b) {
    return glm::degrees(std::atan2(glm::length(glm::cross(a, b)), glm::dot(a, b)));
}

void Settle(titan::CdcView& view) {
    for (int step = 0; step < 120; ++step) view.TickZoom(kStep);
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: LumenCdcZoomTests <project-root>\n";
        return 2;
    }
    try {
        pixie::World world;
        titan::tests::LoadMainScene(world, argv[1]);
        titan::CdcView view;
        view.Build(world, 0);
        Check(view.SetActive(true), "The bridge is not available");
        const titan::CdcView::Seat seat{{0.0, 5.2, -8.71}, glm::angleAxis(std::numbers::pi, pxVec3{0, 1, 0}), {-0.84, 4.0, -9.34}, 60.0};
        view.AddSeat(seat, nullptr, {});
        Check(view.SwitchSeat() && view.AtSecondSeat() && view.SwitchSeat() && view.Seated() && !view.AtSecondSeat(),
              "Could not take the first seat for the console zoom test");
        view.Frame(kSize);

        // The seat looks a little down. So does this.
        view.Look({140.0, 90.0}, 0.0025);
        const pxPoint middle{960, 540};
        const auto rest = Under(view, middle);
        for (const pxPoint pixel : {middle, pxPoint{1400, 700}, pxPoint{500, 300}, pxPoint{300, 950}, pxPoint{1900, 20}}) {
            const auto before = Under(view, pixel);
            view.Zoom(4.0, pixel);
            for (int step = 0; step < 120; ++step) {
                view.TickZoom(kStep);
                Check(Degrees(Under(view, pixel), before) < 0.6, "The view slid away from under the pointer");
            }
            Check(std::abs(view.ZoomFactor() - std::pow(titan::CdcView::kZoomPerNotch, 4.0)) < 1e-9, "The zoom did not settle");
            view.Zoom(-10.0, {960, 100});
            Settle(view);
            Check(view.ZoomFactor() == 1.0 && Degrees(Under(view, middle), rest) < 1e-6, "The view did not come back");
        }

        // Up close, the same movement of the mouse turns the view less. And there is a limit.
        view.Zoom(100.0, middle);
        Settle(view);
        Check(view.ZoomFactor() == titan::CdcView::kMostZoom, "The zoom has no limit");
        const auto close = Under(view, middle);
        view.Look({100.0, 0.0}, 0.0025);
        const double turned = Degrees(Under(view, middle), close);
        Check(turned > 0.5 && turned < 0.2 * glm::degrees(100.0 * 0.0025), "Looking around is not finer up close");

        // Leaving the bridge and coming back starts plain, and the free camera has no zoom.
        view.ToggleFreeCamera();
        Check(view.ZoomFactor() == 1.0, "The free camera is zoomed");
        view.Zoom(3.0, middle);
        view.ToggleFreeCamera();
        Settle(view);
        Check(view.ZoomFactor() == titan::CdcView::kMostZoom, "The wheel in the free camera changed the seat's zoom");
        // A seat change clears the previous console's magnification.
        Check(!view.AtSecondSeat() && view.SwitchSeat() && view.AtSecondSeat() && view.NearSecondSeat(), "There is no way to the second seat");
        Check(view.ZoomFactor() == 1.0 && Degrees(Under(view, middle), {0, 0, 1}) < 1e-6, "The second seat does not look the other way");
        Check(view.SwitchSeat() && view.Seated() && !view.AtSecondSeat(), "There is no way back to the first seat");
        std::cout << "The zoom holds what is under the pointer, comes back, and has a limit.\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
