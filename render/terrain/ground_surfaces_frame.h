#pragma once

// The textures of the mods' grounds on the frame's device (ground_surfaces.h), kept in the frame's cache. Render thread.

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "render/frame/frame_context.h"
#include "render/rhi/rhi.h"
#include "render/terrain/ground_surfaces.h"

namespace detip::native::render::terrain {

class GroundSurfaceTextures {
 public:
  // What the ground's shader binds (shaders/render_terrain_surfaces.hlsli).
  struct Views {
    const rhi::Texture* maps = nullptr;
    const rhi::Texture* looks = nullptr;
    const rhi::Texture* pictures = nullptr;
  };

  // The textures holding these surfaces, whatever changed since the last draw uploaded. False when the device refuses one.
  bool Prepare(const frame::FrameContext& context, const GroundSurfaces& surfaces, Views* views);

 private:
  // As the field textures (terrain_work_frame.cpp): two records of a frame may carry two states of the ground, so what
  // changes goes into the texture the frame does not use.
  struct Maps {
    rhi::TexturePtr texture;
    uint64_t serial = 0;
    uint64_t used_frame = ~0ull;  // the frame that drew with it last
  };

  const rhi::Texture* PrepareMaps(const frame::FrameContext& context, const GroundSurfaces& surfaces);
  bool PrepareLooks(const frame::FrameContext& context, const GroundSurfaces& surfaces);
  bool PreparePictures(const frame::FrameContext& context, const GroundSurfaces& surfaces);

  rhi::Device* device_ = nullptr;
  std::array<Maps, 2> maps_;
  rhi::TexturePtr looks_;
  rhi::TexturePtr pictures_;
  uint64_t looks_serial_ = 0;                                   // of what looks_ and pictures_ hold
  std::vector<std::shared_ptr<const GroundPicture>> uploaded_;  // by layer of pictures_
};

}  // namespace detip::native::render::terrain
