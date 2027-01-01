#include "BenchRenderer.hpp"

#include "GraphicsState.hpp"

#include <glm/gtc/type_ptr.hpp>

#include <cstddef>
#include <optional>
#include <span>

namespace titan {

namespace {

constexpr std::string_view kVertex = R"glsl(
#version 450 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 texcoord;
layout(location = 3) in float shade;
layout(location = 0) uniform mat4 viewProjection;
layout(location = 1) uniform mat4 model;
layout(location = 2) uniform mat3 turn;
out vec3 facing;
out vec2 uv;
out float paint;
void main() {
    facing = turn * normal;
    uv = texcoord;
    paint = shade;
    gl_Position = viewProjection * model * vec4(position, 1.0);
}
)glsl";

// The light comes from everywhere, a little more from above, so that a shape still reads as one.
constexpr std::string_view kFragment = R"glsl(
#version 450 core
layout(location = 3) uniform vec3 base;
layout(location = 4) uniform vec3 glow;
layout(location = 5) uniform bool textured;
layout(location = 6) uniform float brighter;
layout(binding = 0) uniform sampler2D picture;
in vec3 facing;
in vec2 uv;
in float paint;
out vec4 color;
void main() {
    vec3 surface = base * paint;
    if (textured) surface *= pow(texture(picture, uv).rgb, vec3(2.2));
    vec3 n = normalize(gl_FrontFacing ? facing : -facing);
    surface *= mix(0.80, 1.06, 0.5 + 0.5 * n.y);
    vec3 light = surface + glow;
    light /= max(1.0, max(light.r, max(light.g, light.b)));
    color = vec4(mix(pow(light, vec3(1.0 / 2.2)), vec3(1.0), brighter), 1.0);
}
)glsl";

struct Vertex {
    pxVec3f position, normal;
    pxVec2f uv;
    float shade;
};

} // namespace

bool BenchRenderer::Load(const BenchModel& model) {
    const auto& asset = model.Asset();
    if (loaded_ == &asset) return ready_;
    loaded_ = &asset;
    ready_ = false;
    images_.clear();
    meshes_.clear();
    if (!program_.IsValid() && !program_.Create("Next console", kVertex, kFragment)) return false;

    images_.resize(asset.images.size());
    for (std::size_t index = 0; index < asset.images.size(); ++index) {
        if (!images_[index].Create(asset.images[index])) return false;
        // Seen from across the bridge and from up close, so every size in between is needed.
        const auto id = images_[index].Id();
        glGenerateTextureMipmap(id);
        glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(id, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTextureParameteri(id, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
    std::vector<Vertex> vertices;
    for (std::size_t mesh = 0; mesh < asset.meshes.size(); ++mesh) {
        auto& parts = meshes_.emplace_back();
        for (std::size_t index = 0; index < asset.meshes[mesh].size(); ++index) {
            const auto& primitive = asset.meshes[mesh][index];
            const auto shades = model.Shades(mesh, index);
            Part part;
            vertices.clear();
            for (std::size_t point = 0; point < primitive.mesh.vertices.size(); ++point) {
                const auto& vertex = primitive.mesh.vertices[point];
                part.bounds.Include(vertex.position);
                vertices.push_back({vertex.position, vertex.normal, vertex.uv, point < shades.size() ? shades[point] : 1.0f});
            }
            part.array.Create();
            part.vertices.Create();
            part.indices.Create();
            part.vertices.Upload(std::span<const Vertex>(vertices));
            part.indices.Upload(std::span(primitive.mesh.triangles));
            part.array.BindBuffer(0, part.vertices.Id(), sizeof(Vertex), false);
            part.array.Attribute(0, 0, 3, GL_FLOAT, offsetof(Vertex, position));
            part.array.Attribute(1, 0, 3, GL_FLOAT, offsetof(Vertex, normal));
            part.array.Attribute(2, 0, 2, GL_FLOAT, offsetof(Vertex, uv));
            part.array.Attribute(3, 0, 1, GL_FLOAT, offsetof(Vertex, shade));
            glVertexArrayElementBuffer(part.array.Id(), part.indices.Id());
            part.count = static_cast<GLsizei>(primitive.mesh.triangles.size() * 3);
            part.material = primitive.material;
            parts.push_back(std::move(part));
        }
    }
    ready_ = true;
    return true;
}

void BenchRenderer::Draw(const pixie::View& view, const pxMat4& placement, const BenchModel& model,
                         const std::function<bool(std::size_t)>& lit, Work* work) {
    RestoreGraphics graphics;
    if (!Load(model)) return;
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glUseProgram(program_.Id());
    glBindSampler(0, 0);
    const glm::mat4 projection(view.ViewProjection());
    glUniformMatrix4fv(0, 1, GL_FALSE, glm::value_ptr(projection));

    const auto& asset = model.Asset();
    std::optional<std::size_t> current; // the material that is set
    for (std::size_t index = 0; index < asset.nodes.size(); ++index) {
        if (!asset.nodes[index].mesh || !model.Shown(index)) continue;
        const pxMat4 matrix = placement * model.Transform(index);
        const glm::mat4 transform(matrix);
        const auto clipRows=glm::transpose(projection*transform);
        bool bound=false;
        for (const auto& part : meshes_[*asset.nodes[index].mesh]) {
            if (!part.bounds.InView(clipRows)) {
                if (work) ++work->culled;
                continue;
            }
            if (!bound) {
                const glm::mat3 turn(glm::transpose(glm::inverse(glm::dmat3(matrix))));
                glUniformMatrix4fv(1, 1, GL_FALSE, glm::value_ptr(transform));
                glUniformMatrix3fv(2, 1, GL_FALSE, glm::value_ptr(turn));
                glUniform1f(6, lit(index) ? 0.16f : 0.0f);
                bound=true;
            }
            if (current != part.material) {
                current = part.material;
                const auto& material = asset.materials[part.material];
                const pxVec3f base(material.surface.baseColor);
                glUniform3fv(3, 1, glm::value_ptr(base));
                glUniform3fv(4, 1, glm::value_ptr(material.surface.emissive));
                const bool textured = material.baseColor && *material.baseColor < asset.textures.size();
                glUniform1i(5, textured);
                if (textured) glBindTextureUnit(0, images_[asset.textures[*material.baseColor].image].Id());
                material.surface.doubleSided ? glDisable(GL_CULL_FACE) : glEnable(GL_CULL_FACE);
            }
            glBindVertexArray(part.array.Id());
            glDrawElements(GL_TRIANGLES, part.count, GL_UNSIGNED_INT, nullptr);
            if (work) {
                ++work->draws;
                work->triangles+=static_cast<std::size_t>(part.count)/3;
            }
        }
    }
}

} // namespace titan
