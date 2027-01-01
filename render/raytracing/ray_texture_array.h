#pragma once

// A texture array of small copies of installed textures, a layer each, that ray query shaders read (docs/native_sdl_raytracing.md
// 11.3 and 18): the alpha tested surfaces' textures for the rays' alpha test (ray_scene.h), and the glowing surfaces'
// emissive textures for the light they give (ray_emitters.h). A texture's frame is blitted in the first time it is
// asked for, from the texture's own level nearest the array's side (and its levels below, for the array's mips), and
// keeps its layer until the array is let go or started again. The mods' ground pictures, which are no installed textures,
// are uploaded from their own levels (Picture). Render thread only.

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

#include "render/render_types.h"
#include "render/rhi/rhi.h"

namespace detip::native::render {

namespace frame {
class FrameTextures;
}

namespace terrain {
struct GroundPicture;
}

namespace raytracing {

class RayTextureArray {
 public:
  // The array made once: `side` texels square, `layers` deep, with `levels` mip levels. Its blit's pipeline is made now,
  // by a blit into its last layer (taken by a real texture only once the others are full): on Direct3D 12 the blit's
  // graphics pipeline alone takes tens of milliseconds. False when it cannot be made.
  bool Make(rhi::CommandList* commands, rhi::Device* device, uint32_t side, uint32_t layers, uint32_t levels, const std::string& name);
  bool made() const { return texture_ != nullptr && sampler_ != nullptr; }

  // The layer that already holds a texture's frame as the texture is now; false when none does yet.
  bool Find(rhi::CommandList* commands, frame::FrameTextures& textures, const TextureRef& ref, uint32_t* layer) const;
  // The layer holding a texture's frame, blitted in now when none does, and into the same layer again when the texture's
  // picture changed (TextureBinding::revision). False when the array is full or the texture
  // cannot be bound yet (not loaded, or not a 2D texture).
  bool Layer(rhi::CommandList* commands, frame::FrameTextures& textures, const TextureRef& ref, uint32_t* layer);

  // The layer holding a ground's picture, uploaded now when none does. False when the array is full.
  bool Picture(rhi::CommandList* commands, const std::shared_ptr<const terrain::GroundPicture>& picture, uint32_t* layer);

  rhi::TextureBinding binding() const { return {texture_.get(), sampler_}; }
  bool full() const;
  uint32_t used() const { return uint32_t(layers_.size() + pictures_.size()); }

  // Every layer forgotten (each texture is blitted again when next asked for); the array itself is kept.
  void Forget();
  // The array let go.
  void Clear();

 private:
  rhi::TexturePtr texture_;
  const rhi::Sampler* sampler_ = nullptr;
  struct Held {
    uint32_t layer = 0;
    uint32_t revision = 0;  // of the texture it was blitted from
  };
  std::unordered_map<uint64_t, Held> layers_;  // by texture id and frame
  std::unordered_map<std::shared_ptr<const terrain::GroundPicture>, uint32_t> pictures_;
};

}  // namespace raytracing
}  // namespace detip::native::render
