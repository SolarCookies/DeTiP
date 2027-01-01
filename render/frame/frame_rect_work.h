#pragma once

// A record that fills rectangles of its pass's colour target with one colour (frame_rect_clear.h draws each): the
// game's clears of part of the frame, such as the letterbox bars cleared around a camera narrower than the screen
// (camMainPostDrawLetterbox). Rectangles are in the target's pixels and are cut to it.

#include <cstdint>
#include <vector>

#include "render/render_frame.h"

namespace detip::native::render::frame {

class RectFillWork final : public Work {
 public:
  struct Rect {
    int32_t x = 0, y = 0;
    int32_t width = 0, height = 0;
  };

  bool Record(FrameContext& context) const override;  // frame_rect_work.cpp

  std::vector<Rect> rects;
  float colour[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};

}  // namespace detip::native::render::frame
