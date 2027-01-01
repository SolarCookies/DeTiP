#pragma once

// The index list of a quad list (two triangles a quad: v, v + 1, v + 2 and v, v + 2, v + 3), shared by the passes that
// draw the game's quad lists (the weather's precipitation, the particles' sprites), which the APIs have no primitive
// for. One buffer, made again longer when a draw has more quads.

#include <cstdint>

#include "render/rhi/rhi.h"

namespace detip::native::render::frame {

struct FrameContext;

class FrameQuads {
 public:
  // The list of at least `quads` quads; null when it cannot be made.
  const rhi::Buffer* Indices(const FrameContext& context, uint32_t quads);

 private:
  rhi::BufferPtr indices_;
  uint32_t quads_ = 0;
};

}  // namespace detip::native::render::frame
