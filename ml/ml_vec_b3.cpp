// ml_vec_b3, native: vector tests, lengths and moves towards a target.

#include "ml/ml_vec_b3.h"

#include <bit>
#include <cmath>
#include <cstdint>

#include "game/ml/ml_vec/ml_vec_angle.h"
#include "ml/ml_rsqrt.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ml {

namespace {

constexpr uint32_t kExponentMask = 0x7F800000u;

// One component of mlVecMoveTowards, all in fsel: current moved step towards target, or target once it is within
// step (or the distance is NaN).
float StepTowards(float current, float target, float step) {
  const float overshoot = std::fabs(target - current) - step;
  const float limited = overshoot >= 0.0f ? step : 0.0f;
  const float delta = target >= current ? limited : -limited;
  return overshoot >= 0.0f ? delta + current : target;
}

// True for an infinite or NaN float: every exponent bit set.
bool IsInfOrNaN(float value) {
  return (std::bit_cast<uint32_t>(value) & kExponentMask) == kExponentMask;
}

}  // namespace

// mlVecMoveTowards(current, target, speed, time): each component of current moved speed * time towards target,
// stopping on it.
void mlVecMoveTowards(mlVec* current, const mlVec* target, float speed, float time) {
  const float step = speed * time;
  current->x = StepTowards(current->x, target->x, step);
  current->y = StepTowards(current->y, target->y, step);
  current->z = StepTowards(current->z, target->z, step);
}
DETIP_NATIVE(sub_8224B388, mlVecMoveTowards);

// mlVecIsNearlyEqual(a, b, tolerance): whether every component of a - b lies within -tolerance..tolerance. A NaN
// difference passes.
bool mlVecIsNearlyEqual(const mlVec* a, const mlVec* b, float tolerance) {
  const float low = -tolerance;
  const float dx = a->x - b->x;
  if (dx < low || dx > tolerance) {
    return false;
  }
  const float dy = a->y - b->y;
  if (dy < low || dy > tolerance) {
    return false;
  }
  const float dz = a->z - b->z;
  return !(dz < low || dz > tolerance);
}
DETIP_NATIVE(sub_8224C300, mlVecIsNearlyEqual);

// mlVecSetLength(out, in, length): in scaled to length through mlFastInvSqrt, or copied when its squared length is
// exactly 0. out may be in.
void mlVecSetLength(mlVec* out, const mlVec* in, float length) {
  const float length_sq = LengthSq(*in);
  *out = length_sq == 0.0f ? *in : *in * (mlFastInvSqrt(length_sq) * length);
}
DETIP_NATIVE(sub_8224C368, mlVecSetLength);

// mlVecNormalizeOr(out, in, fallback): in at unit length through mlFastInvSqrt, or fallback when in is exactly
// (0, 0, 0). out may be in.
void mlVecNormalizeOr(mlVec* out, const mlVec* in, const mlVec* fallback) {
  const bool zero = in->x == 0.0f && in->y == 0.0f && in->z == 0.0f;
  *out = zero ? *fallback : *in * mlFastInvSqrt(LengthSq(*in));
}
DETIP_NATIVE(sub_8224C400, mlVecNormalizeOr);

// mlVecIsFinite(v): false for a null v or one with an infinite or NaN component.
bool mlVecIsFinite(const mlVec* v) {
  if (v == nullptr) {
    return false;
  }
  return !IsInfOrNaN(v->x) && !IsInfOrNaN(v->y) && !IsInfOrNaN(v->z);
}
DETIP_NATIVE(sub_8224C4B8, mlVecIsFinite);

// mlVecMeApproach(pos, target, t, max_step): pos moved towards target. Within max_step it lands on target; else, when
// t of the way is at least max_step, it moves t of the way, and otherwise exactly max_step (through mlVecMeNormalize
// on the difference).
void mlVecMeApproach(mlVec* pos, const mlVec* target, float t, float max_step) {
  const mlVec place = *pos;
  const mlVec delta = *target - place;
  const float max_step_sq = max_step * max_step;
  const float distance_sq = LengthSq(delta);
  if (!(distance_sq > max_step_sq)) {
    *pos = *target;
    return;
  }
  if (!(t * t * distance_sq < max_step_sq)) {
    *pos = place + delta * t;
    return;
  }
  mlVec direction = delta;
  mlVecMeNormalize(&direction);
  *pos = place + direction * max_step;
}
DETIP_NATIVE(sub_8224C518, mlVecMeApproach);

// mlVecMidpoint(out, a, b): the point halfway from a to b. out may be a.
void mlVecMidpoint(mlVec* out, const mlVec* a, const mlVec* b) {
  *out = Lerp(*a, *b, 0.5f);
}
DETIP_NATIVE(sub_8224C600, mlVecMidpoint);

}  // namespace detip::native::ml
