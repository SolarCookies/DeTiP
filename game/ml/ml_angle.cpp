// ml_angle, native: angles in radians, wrapped to a turn.

#include "game/ml/ml_angle.h"

#include "game/ml/ml_rnd/ml_rnd.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ml/ml_rest.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace detip::native::ml {

// stage 1 not verified yet
// mlAngleInRangeIE(angle, lower, upper): 1 when angle lies in lower..upper going the positive way round, lower
// included and upper excluded, else 0. Both offsets are wrapped to 0..2pi and compared by fsel, so a NaN gives 0.
int32_t mlAngleInRangeIE(float angle, float lower, float upper) {
  const float span = angle::Mod2PI(upper - lower);
  const float offset = angle::Mod2PI(angle - lower);
  const float before_upper = offset >= span ? 0.0f : 1.0f;
  return fpu::ConvertToInt32TowardZero(offset >= 0.0f ? before_upper : 0.0f);
}
DETIP_NATIVE(sub_82241BA0, mlAngleInRangeIE);

namespace {

// The offset from one angle to another in turns, less the nearest whole turn, back in radians (single precision turns,
// the rest in double as the original's fsub and fmul): -pi..pi.
float OffsetWithinTurn(float from, float to) {
  constexpr double kTwoPi = static_cast<double>(std::bit_cast<float>(0x40C90FDBu));  // 0x821612B0, 2pi as a float
  const float turns = (to - from) * ml::kInverseTwoPi;
  const float whole = static_cast<float>(fpu::ConvertToInt64(turns));
  return static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPi);
}

}  // namespace

// mlAngleClosestOf2(angle, angle1, angle2): whichever of angle1 and angle2 is closer to angle the short way round
// (angle2 on a tie).
float mlAngleClosestOf2(float angle, float angle1, float angle2) {
  const float offset1 = OffsetWithinTurn(angle, angle1);
  const float offset2 = OffsetWithinTurn(angle, angle2);
  return std::fabs(offset1) < std::fabs(offset2) ? angle1 : angle2;
}
DETIP_NATIVE(sub_82241CE0, mlAngleClosestOf2);

// mlAngleClipRange(angle, lower, upper): angle wrapped to 0..2pi when it lies in lower..upper (also wrapped, either way
// round), else whichever of the wrapped bounds is closer to it, by mlAngleClosestOf2.
float mlAngleClipRange(float angle, float lower, float upper) {
  const float low = angle::Mod2PI(lower);
  const float high = angle::Mod2PI(upper);
  const float wrapped = angle::Mod2PI(angle);
  if (high < low) {
    if (!(wrapped > high) || !(wrapped < low)) {  // the range passes 0
      return wrapped;
    }
  } else if (!(wrapped < low) && !(wrapped > high)) {
    return wrapped;
  }
  return mlAngleClosestOf2(wrapped, low, high);
}
DETIP_NATIVE(sub_82241C30, mlAngleClipRange);

// stage 1 not verified yet
// mlAngleAddRndRange(angle, range): angle plus a random amount in -range / 2..range / 2 from the global generator,
// wrapped to 0..2pi.
float mlAngleAddRndRange(float angle, float range) {
  const float half_range = range * 0.5f;
  const float low = -half_range;
  uint32_t* seed = mlRndGetGlobalPtr();
  const float span = half_range - low;
  const float unit = mlRndInstStepOneToTwo(seed) - 1.0f;
  const float offset = low + span * unit;
  return angle::Mod2PI(offset + angle);
}
DETIP_NATIVE(sub_82241D50, mlAngleAddRndRange);

// mlAngleMoveTowards(current, target, radiansPerSecond, secs): current turned the short way towards target by
// radiansPerSecond * secs (at most pi), stopping on target, wrapped to 0..2pi.
float mlAngleMoveTowards(float current, float target, float radiansPerSecond, float secs) {
  const float wanted_step = radiansPerSecond * secs;
  const float step = std::min(wanted_step, ml::kPi);
  const float difference = angle::ModPI(target - current);
  const float sign = difference >= 0.0f ? 1.0f : -1.0f;
  const float moved = current + sign * step;
  const float overshoot = step - sign * difference;  // step - |difference|
  return angle::Mod2PI(overshoot >= 0.0f ? target : moved);
}
DETIP_NATIVE(sub_82241E30, mlAngleMoveTowards);

// mlAngleBlend(current, target, minTurnPerSec, maxTurnPerSec, scalar, secs): current turned the short way towards
// target at |difference * scalar| radians per second, clipped to minTurnPerSec..maxTurnPerSec, for secs, stopping on
// target, wrapped to 0..2pi.
float mlAngleBlend(float current, float target, float minTurnPerSec, float maxTurnPerSec, float scalar, float secs) {
  const float difference = angle::ModPI(target - current);
  const float scaled = difference * scalar;
  const float sign = scaled >= 0.0f ? 1.0f : -1.0f;
  const float turn = sign * scaled;
  const float distance = sign * difference;
  const float clipped = std::min(std::max(minTurnPerSec, turn), maxTurnPerSec);
  const float wanted_step = clipped * secs;
  const float step = std::min(wanted_step, distance);
  return angle::Mod2PI(current + step * sign);
}
DETIP_NATIVE(sub_82241EC8, mlAngleBlend);

// mlAngleAreEqual(a, b): 1 when a and b, both wrapped to -pi..pi, are equal, else 0 (and for a NaN).
int32_t mlAngleAreEqual(float a, float b) {
  return angle::ModPI(a) == angle::ModPI(b) ? 1 : 0;
}
DETIP_NATIVE(sub_82241F68, mlAngleAreEqual);

}  // namespace detip::native::ml

namespace detip::native::asset {

// assetIdGetNameCopy(name, aid): the name of the asset aid copied into name (127 characters at most), 1; an empty name
// and 0 for a null aid or an aid the database does not know. (The linker placed it in ml_angle.cpp.)
int32_t assetIdGetNameCopy(char* name, const uint8_t* aid) {
  char found[144];
  uint64_t value = 0;
  std::memcpy(&value, aid, sizeof(value));
  if (value != 0 && assetDbFindByHash(found, aid) != 0) {
    size_t length = 0;
    while (length < 127 && found[length] != 0) {
      name[length] = found[length];
      ++length;
    }
    name[length] = 0;
    return 1;
  }
  name[0] = 0;
  return 0;
}
DETIP_NATIVE(sub_82241B20, assetIdGetNameCopy);

}  // namespace detip::native::asset
