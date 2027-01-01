#pragma once

// Clears of a rectangle (ported from the old game's native frame, frame_rect_clear.h). A render pass clears whole
// targets only, so a rectangle of the pass's colour target is filled by a screen triangle through the rectangle's
// scissor, drawn in the pass's own render pass. The game clears rectangles of the frame around a camera narrower than
// the screen (the letterbox, frame_rect_work.h).

#include <array>
#include <cstdint>

#include "render/rhi/rhi.h"

namespace detip::native::render::frame {

struct FrameContext;

class FrameRectClear {
 public:
  bool Init(rhi::Device* device);
  void Shutdown();

  // Fills the rectangle (pixels) of the pass's first colour target with the colour; the pass's other targets keep what
  // they hold.
  void Draw(FrameContext& context, int32_t x, int32_t y, int32_t width, int32_t height, const std::array<float, 4>& colour);

 private:
  rhi::Device* device_ = nullptr;
  const rhi::Shader* vs_ = nullptr;
  const rhi::Shader* ps_ = nullptr;
};

}  // namespace detip::native::render::frame
