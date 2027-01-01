#pragma once

// The next console's model: its parts by the names of the contract, how each one moves, and what a ray touches.
// The file shows every part at rest. Here each one gets a motion on top of that pose, and the whole stays one asset.

#include "CdcModelBindings.hpp"

#include "pixie/core/Spatial3D.hpp"
#include "pixie/runtime/ModelAsset3D.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace titan {

class BenchModel {
public:
    enum class Kind { Stick, Switch, Dial, Push, Hat, Roller, Cover, Trigger };

    struct Axis {
        std::string name;
        pxVec3 direction{};   // in the node's own axes
        double low = 0.0, high = 0.0;
        bool turns = true;    // degrees, or else metres
    };
    struct Position {
        std::string name;
        double at;
    };
    struct Control {
        std::string id;
        Kind kind;
        std::size_t node;
        std::vector<Axis> axes;
        std::vector<Position> positions; // in the order of `at`
        std::optional<double> autoAt;
        std::string guard;
    };
    struct Needle {
        std::string id;
        std::size_t node;
        Axis axis;                    // from the low end of the scale to the high one
        std::array<double, 2> values; // what the two ends read
    };
    struct Drum {
        std::size_t node;
        Axis axis;
        std::vector<Position> positions;
    };
    struct Lamp {
        std::string id;
        std::size_t node;
        std::vector<std::pair<std::string, std::size_t>> lit; // state, and the node that shows it
    };
    struct Place {
        pxVec3 position{};
        glm::dquat rotation{1.0, 0.0, 0.0, 0.0};
    };

    static std::optional<BenchModel> Load(const std::filesystem::path& path, std::string& error);
    static std::optional<BenchModel> Read(pixie::ModelAsset3D asset, std::string& error);
    // The shading painted on the vertices of a mesh's part, from 0 to 1. The engine's reader leaves it out.
    std::span<const float> Shades(std::size_t mesh, std::size_t part) const;

    const pixie::ModelAsset3D& Asset() const { return asset_; }
    const std::vector<Control>& Controls() const { return controls_; }
    const std::vector<Needle>& Needles() const { return needles_; }
    const std::optional<Drum>& GearDrum() const { return drum_; }
    const std::vector<Lamp>& Lamps() const { return lamps_; }
    const std::vector<CdcScreenBinding>& Screens() const { return screens_; }
    const std::optional<Place>& Eye() const { return eye_; }
    const std::optional<Place>& Stand() const { return stand_; }
    double EyeFieldDegrees() const { return eyeField_; }
    const Control* Find(std::string_view id) const;

    // Moves a part away from its rest, in the units of its axes.
    void Move(std::size_t node, const Axis& first, double offset);
    void Move(const Control& control, double first, double second = 0.0);
    // Which way a part has to turn for its near side to go right or up, as the operator sees it: +1 or -1.
    double Rightward(const Control& control, std::size_t axis) const;
    double Upward(const Control& control, std::size_t axis) const;
    void Light(const Lamp& lamp, std::string_view state); // nothing: off
    // Recomputes where everything is, after the moves.
    void Update();

    const pxMat4& Transform(std::size_t node) const { return world_[node]; }
    bool Shown(std::size_t node) const { return shown_[node]; } // its own mesh
    // Whether a node moves with a control, and is not part of another one that sits on it.
    bool PartOf(std::size_t node, std::size_t control) const;

    enum class Touch { Control, Screen };
    struct Hit {
        Touch what;
        std::size_t index;   // of the control or the screen
        double distance;
        pxVec3 offset;       // from the part's origin, in the model's axes
        pxVec2 uv{};         // on a screen
    };
    // The nearest thing with a name that a ray touches, in the model's axes.
    std::optional<Hit> Pick(const pixie::Ray3D& ray) const;

private:
    static constexpr double kReach = 0.003; // m around a part, so that a thin lever is not hard to hit

    struct Box {
        std::size_t node;
        pxVec3 low, high; // in the node's own axes
        bool exact = false; // follow its triangles instead, as a stick is mostly empty box
    };
    std::vector<Box> BoxesOf(std::size_t node, bool exact) const;
    std::optional<double> Distance(const Box& box, const pixie::Ray3D& ray) const;
    double Sense(const Control& control, std::size_t axis, const pxVec3& wanted) const;

    void ReadShades(std::span<const std::uint8_t> file);

    pixie::ModelAsset3D asset_;
    std::vector<std::vector<std::vector<float>>> shades_;
    std::vector<Control> controls_;
    std::vector<Needle> needles_;
    std::optional<Drum> drum_;
    std::vector<Lamp> lamps_;
    std::vector<CdcScreenBinding> screens_;
    std::optional<Place> eye_, stand_;
    double eyeField_ = 60.0;
    std::vector<std::vector<Box>> boxes_; // of each control
    std::vector<bool> named_;             // nodes that are controls of their own
    std::vector<pxMat4> motion_, world_;
    std::vector<bool> hidden_, hiddenBranch_, shown_;
};

} // namespace titan
