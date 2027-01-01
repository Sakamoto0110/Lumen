#pragma once

#include "CdcModelBindings.hpp"
#include "PanelProjection.hpp"
#include "PartBounds.hpp"

#include "pixie/render/RenderTarget.hpp"
#include "pixie/render/3d/MeshRenderer3D.hpp"
#include "pixie/render/gl/GlVertexArray.hpp"
#include "pixie/runtime/ScreenCanvas.hpp"
#include "pixie/runtime/Fonts.hpp"
#include "pixie/runtime/SpriteImages.hpp"
#include "pixie/runtime/World.hpp"

#include <array>
#include <functional>
#include <map>
#include <memory>

namespace titan {

class ExteriorEffects;

class CdcDisplays {
public:
    ~CdcDisplays() {
        for (auto& group : groups_)
            for (auto& [name, surface] : group.targets) surface.target.Destroy();
        for (auto& [name, model] : models_) {
            for (auto& part : model.parts) part.mesh->Destroy();
            for (auto& image : model.textures) image.Destroy();
        }
        fonts_.ReleaseAll();
        images_.ReleaseAll();
        text_.Destroy();
        paths_.Destroy();
        sprites_.Destroy();
        shapes_.Destroy();
        quad_.Destroy();
        surface_.Destroy();
        renderer_.Destroy();
    }
    using FacePainter = std::function<void(std::string_view, pixie::ScreenCanvas&)>;
    // Part of a screen that a camera fills, in pixels of its layout.
    struct Picture {
        pxPoint origin{};
        pixie::FramebufferSize size{};
        pixie::View view;
    };
    using Pictures = std::function<std::vector<Picture>(std::string_view, pixie::FramebufferSize)>;
    using ModelVisible = std::function<bool(pixie::Entity, const pixie::StaticModelInstance3D&)>;

    enum class Group { Primary, Bench };
    struct Counters {
        std::size_t panels=0, refreshes=0, feeds=0, placements=0, culled=0, addedModels=0, residentModels=0;
    };
    struct Exterior {
        pixie::World& world;
        ExteriorEffects& effects;
        ModelVisible visible;
        double walkTime=-1.;
        Counters* counters=nullptr;
        bool unfiltered=false;
    };

    // Draw only the authored Space presentation into the caller's target.
    // The leisure wall uses the same immutable GPU meshes as the bridge.
    bool DrawLandscape(pixie::World& world,const ModelVisible& visible,
                       const pixie::View& view,const pixie::Lighting3D& lighting);

    // `detail`: how many pixels a screen gets for each one of its layout.
    void Draw(Group group, const pixie::View& roomView, const pxMat4& consoleTransform,
              const std::vector<CdcScreenBinding>& faces, int detail, const Pictures& pictures, const Exterior& exterior,
              const pixie::Lighting3D& lighting, const FacePainter& paint);

private:
    struct Part {
        std::unique_ptr<pixie::MeshBuffer3D> mesh;
        std::size_t material;
        PartBounds bounds;
    };

    struct Model {
        std::vector<pixie::Texture> textures;
        std::vector<pixie::VisualMaterial3D> materials;
        std::vector<Part> parts;
    };

    const Model& ModelFor(const std::string& path);
    struct Instance {
        const Model& model;
        pxMat4 transform;
    };
    void Collect(const pixie::StaticModelInstance3D& instance,std::vector<Instance>& scene);
    static void Place(const std::vector<Instance>& scene, const pixie::View& view,
                      const pixie::Lighting3D& lighting, std::vector<pixie::MeshPlacement3D>& draws,
                      Counters* counters=nullptr, bool unfiltered=false);
    bool Initialize();

    struct SurfaceHistory {
        pixie::RenderTarget target;
        PanelSchedule schedule;
        bool video=false;
    };
    // A face ID and its refresh clock are local to one panel group. Only the
    // immutable exterior meshes, textures and rendering resources are shared.
    struct GroupState {
        std::map<std::string, SurfaceHistory> targets;
        std::uint64_t pass=0;
    };
    std::array<GroupState,2> groups_;
    std::map<std::string, Model> models_;
    pixie::MeshRenderer3D renderer_;
    pixie::ShaderProgram surface_;
    pixie::GlVertexArray quad_;
    pixie::ShapeRenderer shapes_;
    pixie::PathRenderer paths_;
    pixie::SpriteRenderer sprites_;
    pixie::TextRenderer text_;
    pixie::Fonts fonts_{text_};
    pixie::SpriteImages images_;
    bool attempted_ = false;
    bool ready_ = false;
};

} // namespace titan
