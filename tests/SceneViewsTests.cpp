#include "MainSceneFixture.hpp"
#include "CdcView.hpp"
#include "PartBounds.hpp"

#include "pixie/runtime/Project.hpp"
#include "pixie/runtime/WorldView3D.hpp"

#include <iostream>
#include <stdexcept>

namespace {

using namespace titan::scenes;

void Check(bool condition, const char* error) {
    if (!condition) throw std::runtime_error(error);
}

void CheckViews(const std::filesystem::path& root) {
    auto project = pixie::CreateProject();
    pixie::World world;
    titan::tests::LoadMainScene(world, root);
    const auto hull = Find(world, kSpace, kHull);
    const auto room = Find(world, kBridge, kRoom);
    const auto console = Find(world, kBridge, kConsole);
    const auto chair = Find(world, kBridge, kChair);
    const auto entry = Find<BridgeEntry3D>(world, kBridge, kEntry);
    Check(hull && room && console && chair && entry, "Missing authored scene roles");
    Check(!Find(world, kSpace, kRoom), "A Bridge entity resolved in Space");
    Check(world.RenameScope(kBridge, "Interior") && world.RenameScope(kSpace, "Outside"), "Cannot rename scopes");
    auto hidden = world.Create("Hidden exterior detail");
    hidden.Add<pixie::StaticModelInstance3D>().visible = false;
    Check(world.SetScope(hidden, kSpace), "Cannot assign Space");
    auto global = world.Create("Global");
    global.Add<pixie::StaticModelInstance3D>().visible = true;
    constexpr pixie::ScopeId other{0x5cefe123};
    auto detail = world.Create("Another interior");
    detail.Add<pixie::StaticModelInstance3D>().visible = true;
    Check(world.CreateScope(other, "Other") && world.SetScope(detail, other), "Cannot add a third scope");

    const auto count = [&]() {
        int models = 0;
        world.Each<pixie::StaticModelInstance3D>([&](pixie::Entity, const auto&) { ++models; });
        return models;
    };
    const int authored = count();
    pixie::Camera2D camera;
    camera.SetViewport({1280, 720});
    project->Build(world, camera);
    Check(authored == count(), "Build duplicated authored static models");
    pixie::Input input;
    const auto step = [&]() {
        project->BeforeStep(world, camera, input);
        world.Step(1.0 / 60.0, input);
        input.EndUpdate();
    };
    const auto tap = [&](pixie::Key key) {
        for (bool down : {true, false}) {
            input.SetKey(static_cast<int>(key), down);
            step();
        }
    };
    const auto visible = [](pixie::Entity entity) { return entity.Get<pixie::StaticModelInstance3D>().visible; };
    const auto checkPass = [&](bool inside) {
        Check(visible(room) == inside && visible(console) == inside && visible(chair) == inside,
              "Bridge leaked into the wrong pass");
        Check(visible(hull) != inside && !visible(hidden) && visible(global), "Incorrect Space or global visibility");
        Check(!visible(detail), "An unrelated scene leaked into the active camera");
        Check(Find(world, kSpace, kHull) == hull && Find(world, kBridge, kRoom) == room, "A view change rebuilt entities");
    };
    step();
    auto* bridge = world.Registry().ctx().get<const titan::CdcView*>();
    if (!bridge->Active()) tap(pixie::Key::V);
    checkPass(true);
    const auto feet = bridge->CharacterFeet();
    for (auto key : {pixie::Key::V, pixie::Key::F10}) {
        tap(key);
        checkPass(false);
        tap(key);
        checkPass(true);
        Check(bridge->CharacterFeet() == feet, "The player moved during a camera round trip");
    }
    if (bridge->CharacterActive() && Find(world, kBridge, kKestrel)) {
        tap(pixie::Key::Backspace);
        Check(bridge->AtSecondSeat(), "Could not take the Kestrel seat");
        input.SetMouseButton(static_cast<int>(pixie::MouseButton::Right), true);
        step();
        input.SetCursor({42, 28});
        step();
        input.SetMouseButton(static_cast<int>(pixie::MouseButton::Right), false);
        step();
        const auto& camera3D = world.Registry().ctx().get<pixie::WorldView3D>();
        const auto atConsole = camera3D.frame({1280, 720}).view.ViewMatrix();
        tap(pixie::Key::V);
        checkPass(false);
        tap(pixie::Key::V);
        checkPass(true);
        Check(bridge->AtSecondSeat() && camera3D.frame({1280, 720}).view.ViewMatrix() == atConsole,
              "Space did not preserve the operator's seat and look direction");
    }

    // Reset takes a snapshot of the live registry. Both main views must remain available.
    project->Capture(world);
    Check(visible(hull) && visible(room) && visible(detail) && !visible(hidden), "Reset would persist a camera mask");
    SceneViews views;
    views.Present(world, kBridge);
    bool sawHull = false;
    EachSpaceModel(world, [&](pixie::Entity entity, const auto& model) {
        Check(world.ScopeOf(entity) == kSpace, "An interior or global model reached a monitor");
        if (entity == hull) sawHull = views.VisibleInFeed(entity, model);
        if (entity == hidden) Check(!views.VisibleInFeed(entity, model), "Feed unhid a hidden model");
    });
    Check(sawHull && !visible(hull), "Bridge camera masking also hid the ship on the monitor");
    views.Restore();
    views.Present(world, kSpace);
    views.Restore();
    Check(visible(room) && visible(hull) && !visible(hidden), "Space mask was not reversible");
}

void CheckPanelBounds() {
    titan::PartBounds part;
    part.Include({-.1f,-.1f,-.1f});
    part.Include({.1f,.1f,.1f});
    const auto clipped=[&](glm::vec3 offset) {
        glm::mat4 pose(1.f);
        pose[3]=glm::vec4(offset,1.f);
        return !part.InView(glm::transpose(pose));
    };
    Check(!clipped({0,0,0}), "Visible part was rejected");
    for (int axis=0;axis<3;++axis) {
        for (float sign : {-1.f,1.f}) {
            glm::vec3 offset{};
            offset[axis]=sign*1.1f;
            Check(!clipped(offset), "Panel touching the viewport was rejected");
            offset[axis]=sign*1.2f;
            Check(clipped(offset), "Offscreen panel was submitted");
        }
    }
    glm::mat4 pose(1.f);
    pose[0]=glm::vec4(0,2,0,0);
    pose[1]=glm::vec4(-4,0,0,0);
    pose[3]=glm::vec4(1.3f,0,0,1);
    Check(part.InView(glm::transpose(pose)), "Rotated and scaled part was rejected");
    pose[3].w=-1;
    Check(!part.InView(glm::transpose(pose)), "Part behind the camera was submitted");
}

} // namespace

int main(int argc, char** argv) {
    try {
        Check(argc == 2, "Expected the Lumen project directory");
        CheckPanelBounds();
        CheckViews(argv[1]);
        std::cout << "Scene ownership, cameras, reset and monitor isolation passed.\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
