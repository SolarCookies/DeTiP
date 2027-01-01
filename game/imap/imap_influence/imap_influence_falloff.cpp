// imap_influence_falloff, native: how an influence fades over its range.

#include "game/imap/imap.h"
#include "math/math_pow.h"
#include "core/native.h"

namespace detip::native::imap {

namespace {

}  // namespace

// imapInfluenceFalloffLinear(value, power, range): value scaled by (1 / range) to the power, or value itself for a
// range of 0.
float imapInfluenceFalloffLinear(float value, float power, float range) {
  if (range == 0.0f) {
    return value;
  }
  const float scale = math::mathPow(1.0f / range, power);
  return scale * value;
}
DETIP_NATIVE(sub_824F5388, imapInfluenceFalloffLinear);

}  // namespace detip::native::imap
