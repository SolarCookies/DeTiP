// ml_rect, native: integer rectangles (x, y, width, height), as the output viewport keeps them.

#include "ml/ml_rect.h"

#include <algorithm>

#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

// a - b with 32 bit wraparound.
int32_t WrapSub(int32_t a, int32_t b) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

}  // namespace

// mlRectFitAspect(out, in, aspect, target_aspect): in fitted to target_aspect inside a display of aspect: the width
// scaled by aspect / target_aspect and the height by target_aspect / aspect, neither growing past in's, and the result
// centred in in. Returns false (and copies in) when the aspects are equal. out may be in: each size is stored and in's
// is read back after it, as the original does.
bool mlRectFitAspect(mlRectI_s* out, const mlRectI_s* in, float aspect, float target_aspect) {
  if (aspect == target_aspect) {
    *out = *in;
    return false;
  }

  out->width = fpu::ConvertToInt32TowardZero((aspect / target_aspect) * static_cast<float>(in->width));
  const int32_t in_width = in->width;
  out->width = std::min(out->width, in_width);
  const float inverse_ratio = target_aspect / aspect;
  out->x = fpu::ConvertToInt32TowardZero(static_cast<float>(WrapSub(in->width, out->width)) * 0.5f + static_cast<float>(in->x));

  out->height = fpu::ConvertToInt32TowardZero(inverse_ratio * static_cast<float>(in->height));
  const int32_t in_height = in->height;
  out->height = std::min(out->height, in_height);
  out->y = fpu::ConvertToInt32TowardZero(static_cast<float>(WrapSub(in->height, out->height)) * 0.5f + static_cast<float>(in->y));
  return true;
}
DETIP_NATIVE(sub_82241FC8, mlRectFitAspect);

}  // namespace detip::native::ml
