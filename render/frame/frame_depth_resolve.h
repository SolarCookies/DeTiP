#pragma once

// A depth target read into a colour texture (ported from the old game's native frame, frame_depth_resolve.h): its depth
// in red, R32_FLOAT, as the depth of field, the fog and the water's reflection read it. The frame script's depth
// copy (kSceneDepth) is made with it, each a render pass of its own on the destination.

#include <cstdint>

#include "render/rhi/rhi.h"

namespace detip::native::render::frame {

class FrameDepthResolve {
 public:
  static constexpr rhi::Format kFormat = rhi::Format::kR32Float;

  bool Init(rhi::Device* device);
  void Shutdown();

  // Draws the depth over the destination rectangle (pixels), reading the depth target at the same place moved by the
  // source offset. Ends the render pass open before.
  void Draw(rhi::CommandList* commands, rhi::Texture* depth, rhi::Texture* target, int32_t x, int32_t y, int32_t width, int32_t height, int32_t source_x = 0, int32_t source_y = 0);

 private:
  rhi::Device* device_ = nullptr;
  const rhi::GraphicsPipeline* pipeline_ = nullptr;
};

}  // namespace detip::native::render::frame
