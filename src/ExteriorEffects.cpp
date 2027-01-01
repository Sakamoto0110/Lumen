#include "ExteriorEffects.hpp"

#include "GraphicsState.hpp"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <format>

namespace titan {
namespace {

constexpr double kFlashTime = 0.16;
constexpr double kPlasmaTime = 0.32;
constexpr float kMinimumHaloPixels = 3.5f;
enum class Glow { Hot, Blue, Plasma, Tail };

// The same depth-tested quad draws a radial flash and a short, tapered light streak.
constexpr std::string_view kVertex = R"glsl(
#version 450 core
layout(location = 0) uniform mat4 projection;
layout(location = 1) uniform vec3 start;
layout(location = 2) uniform vec3 end;
layout(location = 3) uniform float width;
layout(location = 6) uniform float pixelScale;
noperspective out vec2 uv;
void main() {
    uv = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0;
    // Use the projected direction even when the endpoints have very different depths.
    vec2 delta = end.xy / -end.z - start.xy / -start.z;
    vec2 along = length(delta) > 1e-7 ? normalize(delta) : vec2(1, 0);
    vec2 across = vec2(-along.y, along.x);
    vec3 point = mix(start, end, uv.x * 0.5 + 0.5);
    float radius = max(width, -point.z * pixelScale);
    point.xy += radius * (uv.x * along + uv.y * across);
    gl_Position = projection * vec4(point, 1.0);
}
)glsl";

constexpr std::string_view kFragment = R"glsl(
#version 450 core
layout(location = 4) uniform float intensity;
layout(location = 5) uniform int kind;
layout(location = 7) uniform float age;
layout(location = 8) uniform float seed;
noperspective in vec2 uv;
out vec4 color;

float hash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * vec3(0.1031, 0.11369, 0.13787));
    q += dot(q, q.yzx + 19.19);
    return fract((q.x + q.y) * q.z);
}
float noise2(vec2 p) {
    vec2 c = floor(p), f = fract(p);
    f = f*f*(3.0 - 2.0*f);
    return mix(mix(hash(c),hash(c+vec2(1,0)),f.x),
               mix(hash(c+vec2(0,1)),hash(c+vec2(1,1)),f.x), f.y);
}

// Advect a few bands of noise along the short blue plume. The glow is local to this quad.
vec3 plasma() {
    float x = 0.5 * (uv.x + 1.0);
    float y = uv.y;
    vec2 p = vec2(x * 6.0 - age * 4.8, y * 3.0 + seed);
    float curl = noise2(p) - 0.5;
    p.y += curl * 1.2 + 0.3 * sin(p.x * 2.7 + seed);
    float mist = 0.58 * noise2(p) + 0.29 * noise2(p*2.4) + 0.13 * noise2(p*5.5);
    float spread = 0.14 + 0.48 * x + age * 0.2;
    float r = abs(y + curl * (0.09 + x * 0.55)) / spread;
    float veil = smoothstep(0.0, 0.105, x) * (1.0 - smoothstep(0.3, 1.0, x));
    float haze = exp(-2.1*r*r) * (0.23 + 1.8*mist);
    float threads = exp(-14.0*abs(r - 0.65*mist)) * (0.3 + mist);
    float core = exp(-32.0*r*r - 3.2*x - 3.0*age);
    return veil * (1.0 - smoothstep(0.75, 1.0, abs(y))) *
           (vec3(0.04,0.27,1.0) * haze + vec3(0.12,0.76,1.0) * threads + vec3(0.8,1.0,1.0) * core);
}

void main() {
    if (kind == 2) {
        color = vec4(plasma() * intensity, 0.0);
        return;
    }
    float r = length(uv);
    float glow = pow(max(0.0, 1.0 - r), 2.0);
    float core = 1.0 - smoothstep(0.02, 0.23, r);
    vec3 light = kind == 1 ? vec3(0.10, 0.48, 1.0) : vec3(1.0, 0.44, 0.065);
    float taper = kind == 3 ? smoothstep(-1.0, 0.45, uv.x) : 1.0;
    color = vec4((light * glow + vec3(1.0,0.91,0.7)*core) * intensity * taper, 0.0);
}
)glsl";
} // namespace

void ExteriorEffects::Reset() {
    anchors_ = {};
    impacts_.clear();
}

void ExteriorEffects::Bind(std::size_t index, const WeaponMuzzle& socket, int count) {
    anchors_.at(index) = {socket, count, {}};
}

void ExteriorEffects::Observe(pixie::Entity entity, std::string_view model) {
    for (auto& anchor : anchors_)
        if (anchor.count && anchor.socket.partModel == model) anchor.part = entity;
}

std::optional<pxVec3> ExteriorEffects::PartPosition(std::size_t index) const {
    const auto part = anchors_.at(index).part;
    if (!part) return std::nullopt;
    return ModelPosition(part.Get<pixie::StaticModelInstance3D>());
}

// Derive the readout from live entities, including while the exterior models are hidden.
std::string ExteriorEffects::FlightLabel(pixie::World& world, std::size_t index) const {
    const auto source = anchors_.at(index).part;
    if (!source) return {};
    int count = 0;
    double farthest = 0.0;
    world.Each<Projectile3D>([&](pixie::Entity, const Projectile3D& pulse) {
        if (pulse.source != source) return;
        ++count;
        farthest = std::max(farthest, glm::length(pulse.position - pulse.origin));
    });
    if (!count) return {};
    return std::format("{} IN FLIGHT   /   {:.0f} KM", count, farthest / 1000.0);
}

void ExteriorEffects::Update(pixie::World& world, double seconds, std::span<const FiredShot> events, bool visible,
                             const ProjectileScene::Solid& solid) {
    scene_.Step(world, seconds, visible, solid);
    for (auto& flash : impacts_) flash.age += seconds;
    std::erase_if(impacts_, [](const Flash& flash) { return flash.age >= kFlashTime; });
    for (const auto& contact : scene_.Impacts()) impacts_.push_back({contact.position});
    for (const auto& event : events) {
        const auto& anchor = anchors_.at(event.station);
        if (!anchor.part) continue;
        const auto& part = anchor.part.Get<pixie::StaticModelInstance3D>();
        const auto rotation = ModelRotation(part);
        auto point = anchor.socket.positionMeters;
        // The Titan GLBs place the three parallel mesh nodes at local Y = -75, 0, +75.
        // The exported socket refers to the middle one. Two guns take the outer places.
        if (anchor.count == 3) point.y += (event.shot.barrel - 1) * 75.0;
        if (anchor.count == 2) point.y += (2 * event.shot.barrel - 1) * 75.0;
        scene_.Spawn(world, Projectile3D(ModelPosition(part) + rotation * point, rotation * anchor.socket.direction,
                                         event.shot.speed, anchor.part), visible);
    }
}

void ExteriorEffects::Draw(pixie::World& world, const pixie::View& view, bool inDisplay) {
    if (impacts_.empty() && world.Registry().view<Projectile3D>().empty()) return;
    if (view.Viewport().height <= 0 || view.Viewport().width <= 0) return;
    RestoreGraphics graphics;
    if (!program_.IsValid() && !program_.Create("Exterior light pulses", kVertex, kFragment)) return;
    if (!quad_.Id()) quad_.Create();
    glUseProgram(program_.Id());
    glBindVertexArray(quad_.Id());
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    if (!inDisplay) glDisable(GL_SCISSOR_TEST);
    GLint src{}, dst{}, srcAlpha{}, dstAlpha{};
    glGetIntegerv(GL_BLEND_SRC_RGB, &src);
    glGetIntegerv(GL_BLEND_DST_RGB, &dst);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ZERO, GL_ONE);
    const glm::mat4 projection(view.ProjectionMatrix());
    glUniformMatrix4fv(0, 1, GL_FALSE, glm::value_ptr(projection));
    // A camera texture is reduced again when drawn onto the physical console.
    const float pixels = kMinimumHaloPixels * (inDisplay ? 2.0f : 1.0f);
    const float halo = 2.0f * pixels / (static_cast<float>(view.Viewport().height) * projection[1][1]);
    const auto draw = [&](const pxVec3& a, const pxVec3& b, double width, double intensity, Glow kind, float minRadius) {
        glm::vec3 start(view.ViewMatrix() * pxVec4{a, 1.0});
        glm::vec3 end(view.ViewMatrix() * pxVec4{b, 1.0});
        // Clip before projecting the segment to keep a crossing behind the eye from flipping the quad.
        constexpr float nearZ = -static_cast<float>(kNearClip);
        if (start.z > nearZ && end.z > nearZ) return;
        if (start.z > nearZ) start = glm::mix(start, end, (nearZ - start.z) / (end.z - start.z));
        else if (end.z > nearZ) end = glm::mix(end, start, (nearZ - end.z) / (start.z - end.z));
        glUniform3fv(1, 1, glm::value_ptr(start));
        glUniform3fv(2, 1, glm::value_ptr(end));
        glUniform1f(3, static_cast<float>(width));
        glUniform1f(4, static_cast<float>(intensity));
        glUniform1i(5, static_cast<int>(kind));
        glUniform1f(6, minRadius);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    };
    for (const auto& impact : impacts_) {
        const double t = impact.age / kFlashTime;
        draw(impact.position, impact.position, 45.0 + 150.0 * t, 2.0 * (1.0 - t), Glow::Hot, halo);
    }
    world.Each<Projectile3D>([&](pixie::Entity entity, const Projectile3D& pulse) {
        if (pulse.age < kPlasmaTime) {
            const double t = pulse.age / kPlasmaTime;
            const double fade = (1.0 - t) * (1.0 - t);
            glUniform1f(7, static_cast<float>(t));
            glUniform1f(8, static_cast<float>(entity.Number() % 101) * 5.7f);
            draw(pulse.origin, pulse.origin, 63.0 + 49.0 * t, 1.4 * fade, Glow::Blue, 0);
            const auto start = pulse.origin + pulse.direction * (t * 90.0);
            const auto end = pulse.origin + pulse.direction * (170.0 + 520.0 * std::sqrt(t));
            draw(start, end, 30.0 + 67.0 * t, 1.5 * fade, Glow::Plasma, 0);
        }
        if (pulse.age > 0.0) {
            draw(pulse.At(pulse.age - Projectile3D::kTrailSeconds), pulse.position, 14.0, 0.8, Glow::Tail, 0);
        }
        draw(pulse.position, pulse.position, 20.0, 1.65, Glow::Hot, halo);
    });
    glBlendFuncSeparate(src, dst, srcAlpha, dstAlpha);
}

} // namespace titan
