// ml_range, native: ranges a value moves within, three to a vector.

#include "ml/ml_range.h"

#include <algorithm>

#include "core/native.h"
#include "ml/ml_fpu.h"
#include "ml/ml_interp.h"

#pragma clang fp contract(off)

namespace detip::native::ml {

namespace {

// The limits of one range from a and b in either order, then the value clamped into them. Equal limits (or a NaN) also
// clear the two low flags. The limits are read back from the range for the clamp.
void SetRange(mlFloatPingPong_s* range, float a, float b) {
  if (a > b) {
    range->max = a;
    range->min = b;
  } else if (b > a) {
    range->min = a;
    range->max = b;
  } else {
    range->flags &= ~3u;
    range->max = a;
    range->min = b;
  }
  const float value = range->value;
  const float max = range->max;
  const float aboveMin = std::max(range->min, value);
  range->value = value >= max ? max : aboveMin;
}

}  // namespace

// mlRangeVecSet(ranges, a, b): the three ranges of a vector set to run between a and b on each axis (the callers pass
// rotations: p, y and r stand for x, y and z), each value clamped into its new range and its rate limited by
// mlFrameAnimClampRate.
void mlRangeVecSet(mlVecPingPong_s* ranges, const mlRot_s* a, const mlRot_s* b) {
  SetRange(&ranges->x, a->p, b->p);
  mlFrameAnimClampRate(&ranges->x);
  SetRange(&ranges->y, a->y, b->y);
  mlFrameAnimClampRate(&ranges->y);
  SetRange(&ranges->z, a->r, b->r);
  mlFrameAnimClampRate(&ranges->z);
}
DETIP_NATIVE(sub_8224B448, mlRangeVecSet);

}  // namespace detip::native::ml
