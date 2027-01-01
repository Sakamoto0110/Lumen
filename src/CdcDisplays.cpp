#include "CdcDisplays.hpp"
#include "ExteriorEffects.hpp"

#include "GraphicsState.hpp"
#include "PanelProjection.hpp"
#include "LumenScenes.hpp"
#include "ModelPose.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/type_ptr.hpp>

#if defined(LUMEN_SHIPPING) && defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace titan {
namespace {

constexpr std::string_view kSurfaceVertex = R"glsl(
#version 450 core
uniform vec3 corners[4];
uniform mat4 viewProjection;
out vec2 uv;
const vec2 coordinates[4] = vec2[](vec2(0, 1), vec2(0, 0), vec2(1, 1), vec2(1, 0));
void main() {
    uv = coordinates[gl_VertexID];
    gl_Position = viewProjection * vec4(corners[gl_VertexID], 1.0);
}
)glsl";

constexpr std::string_view kSurfaceFragment = R"glsl(
#version 450 core
uniform sampler2D picture;
uniform bool videoFeed;
uniform bool disc;
in vec2 uv;
out vec4 color;
void main() {
    if (disc && length(uv - 0.5) > 0.5) discard;
    vec3 image = texture(picture, uv).rgb;
    color = vec4(videoFeed ? pow(image, vec3(0.76)) : image, 1.0);
}
)glsl";

} // namespace

std::filesystem::path ProjectAsset(std::string_view path) {
    const std::filesystem::path relative(path);
#if defined(LUMEN_SHIPPING) && defined(_WIN32)
    static const auto folder = [] {
        std::wstring path(32768, L'\0');
        const auto length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (!length || length >= path.size()) throw std::runtime_error("Cannot resolve the game folder");
        path.resize(length);
        return std::filesystem::path(path).parent_path();
    }();
    return folder / relative;
#elif defined(LUMEN_SHIPPING)
    return relative;
#else
    std::error_code error;
    if (std::filesystem::is_regular_file(relative, error)) return relative;
    return std::filesystem::path(LUMEN_ASSET_FALLBACK) / relative;
#endif
}

bool CdcDisplays::Initialize() {
    if (attempted_) return ready_;
    attempted_ = true;
    quad_.Create();
    fonts_.SetFolder(ProjectAsset("fonts/inter-regular.ttf").parent_path().parent_path());
    ready_ = quad_.Id() != 0 && surface_.Create("CDC display", kSurfaceVertex, kSurfaceFragment) && renderer_.Create(256) &&
             shapes_.Create() && paths_.Create() && sprites_.Create();
    return ready_;
}

const CdcDisplays::Model& CdcDisplays::ModelFor(const std::string& path) {
    auto [entry, inserted] = models_.try_emplace(path);
    auto& model = entry->second;
    if (!inserted) return model;

    std::string error;
    const auto asset = pixie::LoadStaticGlb(ProjectAsset(path), error);
    if (!asset) return model;
    model.textures.resize(asset->images.size());
    for (std::size_t index = 0; index < asset->images.size(); ++index) model.textures[index].Create(asset->images[index]);
    for (const auto& material : asset->materials) {
        auto surface = material.surface;
        if (material.baseColorImage) surface.albedo = &model.textures[*material.baseColorImage];
        model.materials.push_back(surface);
    }
    for (const auto& primitive : asset->parts) {
        auto mesh = std::make_unique<pixie::MeshBuffer3D>();
        if (!mesh->Create(primitive.mesh)) continue;
        PartBounds bounds;
        for (const auto& vertex : primitive.mesh.vertices) bounds.Include(vertex.position);
        model.parts.push_back({std::move(mesh), primitive.material, bounds});
    }
    return model;
}

void CdcDisplays::Collect(const pixie::StaticModelInstance3D& instance,std::vector<Instance>& scene) {
    const auto& model=ModelFor(instance.model);
    pxMat4 matrix=glm::mat4_cast(ModelRotation(instance));
    matrix[3]=pxVec4(ModelPosition(instance),1.0);
    matrix=glm::scale(matrix,pxVec3{instance.scaleX,instance.scaleY,instance.scaleZ});
    scene.push_back({model,matrix});
}

void CdcDisplays::Place(const std::vector<Instance>& scene,const pixie::View& view,
                        const pixie::Lighting3D& lighting,std::vector<pixie::MeshPlacement3D>& draws,
                        Counters* counters,bool unfiltered) {
    // Offscreen geometry can still cast a shadow into the image. Retain it
    // whenever a pass requests a shadow map. Never mutate world visibility.
    const bool clip=!unfiltered && !lighting.shadow && !lighting.secondaryShadow &&
                    lighting.additionalShadows.empty();
    const glm::mat4 projection(view.ViewProjection());
    draws.clear();
    for (const auto& [model,matrix] : scene) {
        const auto clipRows=glm::transpose(projection*glm::mat4(matrix));
        for (const auto& part : model.parts) {
            if (clip && !part.bounds.InView(clipRows)) {
                if (counters) ++counters->culled;
                continue;
            }
            draws.push_back({part.mesh.get(),matrix,&model.materials[part.material]});
        }
    }
}

bool CdcDisplays::DrawLandscape(pixie::World& world,const ModelVisible& visible,
                                const pixie::View& view,const pixie::Lighting3D& lighting) {
    if (!Initialize()) return false;
    std::vector<Instance> scene;
    std::vector<pixie::MeshPlacement3D> draws;
    scenes::EachSpaceModel(world,[&](pixie::Entity entity,const auto& instance) {
        if (visible(entity,instance)) Collect(instance,scene);
    });
    Place(scene,view,lighting,draws);
    return !scene.empty() && (draws.empty() || renderer_.DrawPlacements(view,draws,lighting));
}

void CdcDisplays::Draw(Group group,const pixie::View& roomView, const pxMat4& consoleTransform,
                       const std::vector<CdcScreenBinding>& faces, int detail, const Pictures& pictures, const Exterior& exterior,
                       const pixie::Lighting3D& lighting, const FacePainter& paint) {
    if (faces.empty()) return;
    struct Surface {
        const CdcScreenBinding& face;
        PanelCorners corners;
        pixie::FramebufferSize layout;
        std::vector<Picture> views;
        SurfaceHistory& image;
        bool refresh;
    };
    std::vector<Surface> visible;
    visible.reserve(faces.size());
    bool cameraRequested=false;
    unsigned index=0;
    auto& history=groups_[static_cast<std::size_t>(group)];
    ++history.pass;
    for (const auto& face:faces) {
        const auto phase=index++;
        const auto corners=ProjectPanel(roomView,consoleTransform,face);
        if (!corners) continue;
        const double aspect=std::clamp(face.aspect,.25,32.);
        const pixie::FramebufferSize layout{512,std::max(24,static_cast<int>(512./aspect))};
        auto& image=history.targets[face.node.id];
        const auto size=image.target.Size();
        const unsigned period=exterior.walkTime<0.?1:PanelPeriod(roomView,*corners);
        const bool refresh=image.schedule.Refresh(exterior.walkTime,period,phase,history.pass) ||
            !image.target.IsValid() || size.width!=layout.width*detail || size.height!=layout.height*detail;
        visible.push_back({face,*corners,layout,{},image,refresh});
        if (refresh) {
            visible.back().views=pictures(face.node.id,layout);
            cameraRequested |= !visible.back().views.empty();
        }
    }
    if (visible.empty()) return;
    RestoreGraphics graphics;
    if (!Initialize()) return;
    std::vector<Instance> scene;
    std::vector<pixie::MeshPlacement3D> draws;
    const auto before=models_.size();
    if (cameraRequested) {
        const auto append = [&](const pixie::StaticModelInstance3D& instance) { Collect(instance,scene); };
        // Both consoles sample Space at this step, regardless of the main camera.
        scenes::EachSpaceModel(exterior.world, [&](pixie::Entity entity, const auto& instance) {
            if (exterior.visible(entity, instance)) append(instance);
        });
        // Transient exterior bodies are hidden from the bridge camera, but live in its feeds.
        exterior.world.Each<Projectile3D, pixie::StaticModelInstance3D>(
            [&](pixie::Entity, const Projectile3D&, const auto& model) { append(model); });
    }

    if (exterior.counters) {
        exterior.counters->addedModels+=models_.size()-before;
        exterior.counters->residentModels=models_.size();
    }
    const auto refreshSurface=[&](Surface& panel) {
        auto& target=panel.image.target;
        const auto& layout=panel.layout;
        const auto& views=panel.views;
        const pixie::FramebufferSize size{layout.width * detail, layout.height * detail};
        const bool resized = target.IsValid() ? target.Resize(size) : target.CreateWithDepth(size);
        if (!resized) return false;
        target.Bind();
        glDisable(GL_SCISSOR_TEST);
        glDepthMask(GL_TRUE);
        if (views.empty()) pixie::ClearColor(0.02f, 0.06f, 0.09f, 1.0f);
        else pixie::ClearColor(0.035f, 0.056f, 0.086f, 1.0f);
        pixie::ClearDepth();
        for (const auto& picture : views) {
            // The renderer always draws to the whole target. So the picture is shrunk into its place by its projection,
            // and what falls outside of it is cut off. OpenGL counts from the bottom.
            const double width = static_cast<double>(picture.size.width) / layout.width, height = static_cast<double>(picture.size.height) / layout.height;
            const double left = picture.origin.x / layout.width, bottom = 1.0 - picture.origin.y / layout.height - height;
            pxMat4 fit{1.0};
            fit[0][0] = width;
            fit[1][1] = height;
            fit[3][0] = 2.0 * left + width - 1.0;
            fit[3][1] = 2.0 * bottom + height - 1.0;
            glEnable(GL_SCISSOR_TEST);
            glScissor(static_cast<int>(std::lround(left * size.width)), static_cast<int>(std::lround(bottom * size.height)),
                      picture.size.width * detail, picture.size.height * detail);
            const pixie::View feed(picture.view.ViewMatrix(), fit * picture.view.ProjectionMatrix(), size);
            // Clip against this picture before the viewport fit. A different
            // picture on the same panel can still see a different set of parts.
            Place(scene,picture.view,lighting,draws,exterior.counters,exterior.unfiltered);
            if (exterior.counters) {
                ++exterior.counters->feeds;
                exterior.counters->placements+=draws.size();
            }
            if (!draws.empty()) renderer_.DrawPlacements(feed, draws, lighting);
            exterior.effects.Draw(exterior.world, feed, true);
        }
        glDisable(GL_SCISSOR_TEST);
        glViewport(0, 0, size.width, size.height);
        panel.image.video = views.size() == 1 && views[0].size.width == layout.width;
        const auto faceCamera = pixie::ScreenCanvas::PixelCamera(layout);
        pixie::ScreenCanvas faceCanvas(faceCamera, shapes_, paths_, sprites_, text_, images_, fonts_);
        paint(panel.face.node.id, faceCanvas);
        faceCanvas.FlushLayer();
        graphics.RestoreFramebuffer();
        return true;
    };

    const glm::mat4 projection(roomView.ViewProjection());
    for (auto& panel:visible) {
        if (panel.refresh && !refreshSurface(panel)) continue;
        if (exterior.counters) {
            ++exterior.counters->panels;
            if (panel.refresh) ++exterior.counters->refreshes;
        }
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        glUseProgram(surface_.Id());
        glUniform1i(glGetUniformLocation(surface_.Id(), "videoFeed"), panel.image.video);
        glUniform1i(glGetUniformLocation(surface_.Id(), "disc"), panel.face.round);
        glUniformMatrix4fv(glGetUniformLocation(surface_.Id(), "viewProjection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3fv(glGetUniformLocation(surface_.Id(), "corners"), 4, glm::value_ptr(panel.corners.front()));
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, panel.image.target.ColorTexture());
        glBindSampler(0, 0);
        glBindVertexArray(quad_.Id());
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
}

} // namespace titan
