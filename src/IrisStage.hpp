#pragma once

#include "pixie/runtime/WorldView3D.hpp"

#include <memory>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace pixie { class Telemetry; }

namespace titan {

class CdcView;

/// One stage per bridge world. The World owns GPU resources through its last draw.
class IrisStage {
public:
    IrisStage();
    ~IrisStage();
    void Build(CdcView& view, pixie::Telemetry& telemetry);
    void Update(const CdcView& view, double seconds);
    struct Snapshot {
        double waveTime = -1, referenceTime = 0, playerClock = 0, companionTime = 0;
        bool holdingCup = false, showcase = false, pausedNpc = false, armOverride = false;
        bool advancedTurn = false;
        double poseYaw = 0, strideYaw = 0;
        std::string turnClip;
        std::string_view playerId, playerModel, playerMapping;
        struct Bystander {
            std::string_view role, model;
            bool submitted = false;
        };
        std::array<Bystander, 2> bridgeBystanders{};
        struct Foot {
            std::array<double, 3> world{};
            std::uint64_t plantId = 0;
            double slipMm = 0, angleError = 0;
            bool planted = false;
            std::array<double, 3> knee{};
        };
        std::array<Foot, 2> feet{};
        struct Skinning {
            double deformMs=0, submitMs=0;
            std::size_t vertices=0, triangles=0;
        };
        std::array<Skinning,3> skinning{};
        double actorMs=0;
    };
    Snapshot Read() const;
    enum class Omit { None, Bystanders, Actors, Mirror };
    void Frame(CdcView& view, pixie::WorldFrame3D& frame, Omit omit=Omit::None);
private:
    struct State;
    pixie::Telemetry* telemetry_ = nullptr;
    std::unique_ptr<State> state_;
};

} // namespace titan
