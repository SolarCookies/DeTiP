#pragma once

// ml_rect, native: integer rectangles (x, y, width, height), as the output viewport keeps them.

#include <cstdint>

namespace detip::native::ml {

// A rectangle in pixels. Proposed name: the output viewport is one.
struct mlRectI_s {
  int32_t x, y, width, height;
};

static_assert(sizeof(mlRectI_s) == 16);

bool mlRectFitAspect(mlRectI_s* out, const mlRectI_s* in, float aspect, float target_aspect);

}  // namespace detip::native::ml
