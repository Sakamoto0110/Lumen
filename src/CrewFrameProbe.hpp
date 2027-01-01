#pragma once

#include "BenchRenderer.hpp"
#include "CdcDisplays.hpp"
#include "CrewHabitat.hpp"
#include "IrisStage.hpp"
#include "LumenScenes.hpp"
#include "pixie/platform/Input.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <format>
#include <map>
#include <memory>
#include <string_view>

namespace titan::crew {

// Opt-in A/B tests for a single World. The interactive player has no probe.
// The private player uses Delete only while the measurement session is active.
class FrameProbe {
public:
    enum Mode { Normal, NoScreens, NoConsole, NoNpcs, NoActors, NoMirror, LocalOnly, NoWater, NoPrimary, NoBench, RawFeeds, Count };
    static constexpr std::array<std::string_view, Count> names{
        "normal","no-screens","no-console","no-npcs","no-actors","no-mirror","local-only","no-water","no-primary","no-bench","raw-feeds"};
    enum Mark { Begin, Actors, Scene, BeforeWater, AfterWater, Overlay, Screen, Marks };

    static std::unique_ptr<FrameProbe> Create() {
#if defined(_WIN32) && !defined(LUMEN_SHIPPING)
        char flag[4]{};
        std::size_t length=0, traceLength=0;
        if (getenv_s(&length, flag, sizeof(flag), "LUMEN_FRAME_PROBE") || length!=2 || flag[0]!='1' ||
            _wgetenv_s(&traceLength,nullptr,0,L"LUMEN_CAPTURE_DIR") || traceLength<2) return {};
        return std::make_unique<FrameProbe>();
#else
        return {};
#endif
    }

    ~FrameProbe() {
        for (auto& slot:slots_) if (slot.queries[0]) glDeleteQueries(Marks,slot.queries.data());
    }
    void Update(const pixie::Input& input) {
        if (input.WasPressed(pixie::Key::Delete))
            mode=static_cast<Mode>((static_cast<int>(mode)+1)%Count);
    }
    IrisStage::Omit Omission() const {
        if (mode==NoNpcs) return IrisStage::Omit::Bystanders;
        if (mode==NoActors) return IrisStage::Omit::Actors;
        if (mode==NoMirror) return IrisStage::Omit::Mirror;
        return IrisStage::Omit::None;
    }

    void CountModels(pixie::World& world) {
        scopes_.clear();
        world.Each<pixie::StaticModelInstance3D>([&](pixie::Entity entity, const auto& model) {
            if (!model.visible) return;
            const auto scope=world.ScopeOf(entity);
            ++scopes_[scope ? scope->value : 0];
        });
    }

    // Timestamps delimit the GL command stream. Poll older frames, never wait
    // on the GPU or count a latency sample against a different configuration.
    void Start() {
        displays={};
        bench={};
        waterDrawn=false;
        gpu_=nullptr;
        auto& slot=slots_[cursor_];
        if (!slot.queries[0]) glGenQueries(Marks,slot.queries.data());
        recording_=slot.queries[0]!=0;
        if (slot.pending) {
            GLint ready=0;
            glGetQueryObjectiv(slot.queries[Screen],GL_QUERY_RESULT_AVAILABLE,&ready);
            if (!ready) {
                recording_=false;
                return;
            }
            if (slot.mode==mode) {
                std::array<GLuint64,Marks> ns{};
                for (int i=0;i<Marks;++i)
                    glGetQueryObjectui64v(slot.queries[i],GL_QUERY_RESULT,&ns[i]);
                if (std::is_sorted(ns.begin(),ns.end())) {
                    gpu_={{"characters",double(ns[Actors]-ns[Begin])*1e-6},
                          {"scene",double(ns[Scene]-ns[Actors])*1e-6},
                          {"other",double(ns[BeforeWater]-ns[Scene])*1e-6},
                          {"water",double(ns[AfterWater]-ns[BeforeWater])*1e-6},
                          {"console",double(ns[Overlay]-ns[AfterWater])*1e-6},
                          {"post",double(ns[Screen]-ns[Overlay])*1e-6}};
                }
            }
            slot.pending=false;
        }
        slot.mode=mode;
        next_=Begin;
        Stamp(Begin);
    }
    void Stamp(Mark mark) {
        if (!recording_) return;
        if (mark!=next_) {
            recording_=false;
            return;
        }
        auto& slot=slots_[cursor_];
        glQueryCounter(slot.queries[mark],GL_TIMESTAMP);
        ++next_;
        if (mark==Screen) {
            slot.pending=true;
            cursor_=(cursor_+1)%slots_.size();
            recording_=false;
        }
    }

    nlohmann::json Read(const Habitat& plant) const {
        nlohmann::json visible=nlohmann::json::object();
        for (const auto& [scope,models]:scopes_)
            visible[std::format("{:016x}",scope)]=models;
        const auto& flow=plant.MeasuredWork();
        return {{"mode",names[mode]},{"visible",visible},{"waterDrawn",waterDrawn},
                {"flowMs",flow.milliseconds},{"flowTicks",flow.ticks},{"solves",flow.solves},
                {"benchTriangles",bench.triangles},{"benchDraws",bench.draws},{"benchCulled",bench.culled},
                {"panels",displays.panels},{"refreshes",displays.refreshes},
                {"feeds",displays.feeds},{"feedPlacements",displays.placements},{"feedCulled",displays.culled},
                {"addedModels",displays.addedModels},{"residentModels",displays.residentModels},
                {"streamMs",gpu_}};
    }

    Mode mode=Normal;
    pixie::Entity console;
    CdcDisplays::Counters displays;
    BenchRenderer::Work bench;
    bool waterDrawn=false;
private:
    struct Slot {
        std::array<GLuint,Marks> queries{};
        bool pending=false;
        Mode mode=Normal;
    };
    std::array<Slot,8> slots_{};
    std::size_t cursor_=0;
    bool recording_=false;
    int next_=0;
    nlohmann::json gpu_;
    std::map<std::uint64_t,std::size_t> scopes_;
};

} // namespace titan::crew
