// math_spline, native: splines.

#include "math/math_spline.h"

#include "core/native.h"

namespace detip::native::math {

namespace {

constexpr float kHalf = 0.5f;        // 0x82000AB8
constexpr float kTwo = 2.0f;         // 0x82000AB4
constexpr float kOneAndHalf = 1.5f;  // 0x8202EC80
constexpr float kTwoAndHalf = 2.5f;  // 0x82048178

// A key as the original converts it: the unsigned 32 bit value to double, rounded to float.
float KeyValue(uint32_t key) {
  return static_cast<float>(key);
}

}  // namespace

// Stage 1 not verified yet.
// mathCatmullRomU32(keys, t, scale, bias, out) (name proposed): the Catmull-Rom spline through four unsigned integer
// keys, each taken as (key + bias) * scale, at t in 0..1 between keys[1] and keys[2]. Every key is read before out is
// written.
void mathCatmullRomU32(const uint32_t* keys, float t, float scale, float bias, float* out) {
  const float p0 = (KeyValue(keys[0]) + bias) * scale;
  const float p1 = (KeyValue(keys[1]) + bias) * scale;
  const float p2 = (KeyValue(keys[2]) + bias) * scale;
  const float p3 = (KeyValue(keys[3]) + bias) * scale;
  const float half_p0 = p0 * kHalf;
  const float half_p3 = p3 * kHalf;
  const float cubic = p1 * kOneAndHalf - p2 * kOneAndHalf + (half_p3 - half_p0);
  const float quadratic = p0 - p1 * kTwoAndHalf + (p2 * kTwo - half_p3);
  const float linear = p2 * kHalf - half_p0;
  float value = quadratic + cubic * t;
  value = linear + value * t;
  *out = p1 + value * t;
}
DETIP_NATIVE(sub_829293B8, mathCatmullRomU32);

}  // namespace detip::native::math
