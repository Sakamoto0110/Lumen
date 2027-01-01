#pragma once

#include "pixie/runtime/ModelAsset3D.hpp"
#include "pixie/render/gl/Texture.hpp"

#include <cstddef>
#include <map>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace titan {

/// Construct and destroy with the graphics context current. Both camera
/// passes can borrow the same surfaces for the lifetime of this object.
class ActorMaterials {
public:
    explicit ActorMaterials(const pixie::ModelAsset3D& asset) {
        surfaces_.reserve(asset.materials.size());
        for (const auto& material : asset.materials) {
            auto& surface = surfaces_.emplace_back(material.surface);
            if (!material.baseColor) continue;
            const auto& source = asset.textures.at(*material.baseColor);
            const Key key{source.image, source.magFilter, source.minFilter, source.wrapS, source.wrapT};
            const auto [entry, fresh] = uploads_.try_emplace(key);
            auto& texture = entry->second.texture;
            if (fresh) Upload(texture, asset.images.at(source.image), source);
            surface.albedo = &texture;
        }
    }

    ActorMaterials(const ActorMaterials&) = delete;
    ActorMaterials& operator=(const ActorMaterials&) = delete;
    ~ActorMaterials() = default;

    const pixie::VisualMaterial3D& At(std::size_t index) const { return surfaces_.at(index); }

private:
    // Sampling parameters live on the GL texture. Equal image and sampler
    // pairs share an upload, even when the GLB uses distinct texture indices.
    using Key = std::tuple<std::size_t, int, int, int, int>;
    struct OwnedTexture {
        pixie::Texture texture;
        // Also runs when a later image fails during construction.
        ~OwnedTexture() { texture.Destroy(); }
    };

    static void Upload(pixie::Texture& texture, const pixie::Image& image,
                       const pixie::ModelTexture3D& source) {
        GLint limit = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
        if (image.width <= 0 || image.height <= 0 || image.width > limit || image.height > limit ||
            image.pixels.size() != static_cast<std::size_t>(image.width) * image.height * 4)
            throw std::runtime_error("Invalid actor base color image dimensions or RGBA data");

        GLint alignment = 4;
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
        const bool uploaded = texture.Create(image);
        if (alignment != 4) glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
        if (!uploaded || !texture.IsValid() || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Cannot upload actor base color image");
        glTextureParameteri(texture.Id(), GL_TEXTURE_MAG_FILTER, source.magFilter);
        glTextureParameteri(texture.Id(), GL_TEXTURE_MIN_FILTER, source.minFilter);
        glTextureParameteri(texture.Id(), GL_TEXTURE_WRAP_S, source.wrapS);
        glTextureParameteri(texture.Id(), GL_TEXTURE_WRAP_T, source.wrapT);
        if (glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Cannot configure actor base color texture");
    }

    std::map<Key, OwnedTexture> uploads_;
    std::vector<pixie::VisualMaterial3D> surfaces_;
};

} // namespace titan
