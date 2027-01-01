// ml_scalar, native: single values.

#include "ml/ml_scalar.h"

#include <algorithm>

#include "core/native.h"

namespace detip::native::ml {

// mlMap(value, in_min, in_max, out_min, out_max): value moved from the range in_min..in_max to out_min..out_max and
// kept inside it (either way round). An empty input range gives out_max. A NaN result is returned as it is, since every
// clamp is a comparison a NaN fails.
float mlMap(float value, float in_min, float in_max, float out_min, float out_max) {
  if (in_max == in_min) {
    return out_max;
  }
  const float result = out_min + (value - in_min) / (in_max - in_min) * (out_max - out_min);
  if (out_max > out_min) {
    if (result > out_max) {
      return out_max;
    }
    return std::max(result, out_min);
  }
  if (result < out_max) {
    return out_max;
  }
  return std::min(result, out_min);
}
DETIP_NATIVE(sub_82246280, mlMap);

}  // namespace detip::native::ml
