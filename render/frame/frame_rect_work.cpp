#include "render/frame/frame_rect_work.h"

#include <algorithm>

#include "render/frame/frame_context.h"
#include "render/frame/frame_rect_clear.h"

namespace detip::native::render::frame {

bool RectFillWork::Record(FrameContext& context) const {
  rhi::Texture* const target = context.ColourTexture();
  if (target == nullptr || context.rect_clear == nullptr) {
    return true;
  }
  const int32_t width = int32_t(target->desc.width);
  const int32_t height = int32_t(target->desc.height);
  const std::array<float, 4> fill = {colour[0], colour[1], colour[2], colour[3]};
  for (const Rect& rect : rects) {
    const int32_t left = std::clamp(rect.x, 0, width), top = std::clamp(rect.y, 0, height);
    const int32_t right = std::clamp(rect.x + rect.width, 0, width), bottom = std::clamp(rect.y + rect.height, 0, height);
    context.rect_clear->Draw(context, left, top, right - left, bottom - top, fill);
  }
  return true;
}

}  // namespace detip::native::render::frame
