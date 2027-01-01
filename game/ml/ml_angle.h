#pragma once

// ml_angle, native: angles in radians, wrapped to a turn.
//
// Two wraps recur, both inlined in retail. angle::ModPI takes the nearest whole number of turns away (-pi..pi);
// angle::Mod2PI takes the whole turns below (0..2pi), by rounding turns minus a constant just under a half. Both scale
// to turns in float, subtract and scale back in double, then round to float.

#include <bit>
#include <cstdint>

#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::ml {

namespace angle {

constexpr double kAlmostHalf = std::bit_cast<double>(UINT64_C(0x3FDFFFFFF543388F));  // 0x821611A0: 0.49999999
constexpr double kTwoPi = std::bit_cast<double>(UINT64_C(0x401921FB60000000));       // 0x821612B0: the float 2pi, widened

// mlAngleModPI, inlined: angle wrapped to -pi..pi.
inline float ModPI(float angle) {
  const float turns = angle * ml::kInverseTwoPi;
  const float whole_turns = static_cast<float>(fpu::ConvertToInt64(turns));
  return static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole_turns)) * kTwoPi);
}

// mlAngleMod2PI, inlined: angle wrapped to 0..2pi.
inline float Mod2PI(float angle) {
  const float turns = angle * ml::kInverseTwoPi;
  const float whole_turns = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(turns) - kAlmostHalf));
  return static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole_turns)) * kTwoPi);
}

}  // namespace angle

int32_t mlAngleInRangeIE(float angle, float lower, float upper);
float mlAngleClipRange(float angle, float lower, float upper);
float mlAngleClosestOf2(float angle, float angle1, float angle2);
float mlAngleAddRndRange(float angle, float range);
float mlAngleMoveTowards(float current, float target, float radiansPerSecond, float secs);
float mlAngleBlend(float current, float target, float minTurnPerSec, float maxTurnPerSec, float scalar, float secs);
int32_t mlAngleAreEqual(float a, float b);

}  // namespace detip::native::ml
