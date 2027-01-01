#pragma once

#include "BenchModel.hpp"
#include "PartBounds.hpp"

#include "pixie/render/View.hpp"
#include "pixie/render/gl/GlBuffer.hpp"
#include "pixie/render/gl/GlVertexArray.hpp"
#include "pixie/render/gl/ShaderProgram.hpp"
#include "pixie/render/gl/Texture.hpp"

#include <functional>
#include <vector>

namespace titan {

// Draws the next console over the room, each part where the model says it is.
//
// It has a drawing of its own because the engine's leaves out two things the bench needs while the light in the bridge is
// even: the shading painted on its vertices, and the curve that turns linear light into the screen's colors.
class BenchRenderer {
public:
    ~BenchRenderer() {
        for (auto& parts : meshes_) for (auto& part : parts) {
            part.array.Destroy();
            part.vertices.Destroy();
            part.indices.Destroy();
        }
        for (auto& image : images_) image.Destroy();
        program_.Destroy();
    }
    // `lit`: nodes to draw a little brighter, for what is under the pointer.
    struct Work { std::size_t draws=0, triangles=0, culled=0; };
    void Draw(const pixie::View& view, const pxMat4& placement, const BenchModel& model,
              const std::function<bool(std::size_t)>& lit, Work* work=nullptr);

private:
    struct Part {
        pixie::GlVertexArray array;
        pixie::GlBuffer vertices, indices;
        PartBounds bounds;
        GLsizei count = 0;
        std::size_t material = 0;
    };
    bool Load(const BenchModel& model);

    const pixie::ModelAsset3D* loaded_ = nullptr;
    std::vector<pixie::Texture> images_;
    std::vector<std::vector<Part>> meshes_;
    pixie::ShaderProgram program_;
    bool ready_ = false;
};

} // namespace titan
