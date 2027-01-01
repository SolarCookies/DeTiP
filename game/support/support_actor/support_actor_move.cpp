// support_actor_move, native: movement helpers: a step slowed down on an up slope, and the turning circle an avatar
// needs to reach a point.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_body_types.h"
#include "game/avatar/avatar.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

namespace {

constexpr float kSlopeLimit = -0.3f;    // 0x820CC494 (0xBE99999A): the most a slope slows a step
constexpr float kEpsilon = 2.0e-7f;     // 0x82161288 (0x3456BF95)

// The body flag byte 5 bit 2: steps are slowed on slopes.
constexpr uint8_t kFlagByteSlopes = 5;
constexpr uint8_t kFlagSlopes = 0x2;

}  // namespace

// supportActorMoveAdjustDeltaForSlopeSimple(move, body, delta): on the ground of a body that minds slopes, the step's xz
// scaled by 1 plus how much it climbs against the ground's normal (its xz direction dotted with the normal, when
// negative, no lower than -0.3). A zero step is left alone.
void supportActorMoveAdjustDeltaForSlopeSimple(actor::actorMoveInst_s* move, actor::actorBodyInst_s* body, ml::mlVec* delta) {
  static_cast<void>(move);
  if (delta->x == 0.0f && delta->y == 0.0f && delta->z == 0.0f) {
    return;
  }
  if ((body->_flag.bitArray.base[kFlagByteSlopes] & kFlagSlopes) == 0) {
    return;
  }
  const hit::HitResult_s& ground = body->_hit.hitResults[0].result;
  if (ground.isValid == 0) {
    return;
  }
  ml::mlVec direction{delta->x, 0.0f, delta->z};
  ml::mlVecMeNormalize(&direction);
  float dot = Dot(direction, ground.normal);
  if (!(dot < 0.0f)) {
    return;
  }
  dot = std::max(dot, kSlopeLimit);
  const float scale = dot + 1.0f;
  delta->x *= scale;
  delta->z *= scale;
}
DETIP_NATIVE(sub_82286358, supportActorMoveAdjustDeltaForSlopeSimple);

// supportActorMoveCalculateRequiredTurningCircle(avatar, target, minDistance, flatten): the radius of the circle the
// avatar must turn on to reach target (flatten ignores height): the distance over twice (1 + the sine of the angle
// between its facing and the target, the target's part along the second row of its rotation taken out). 0 when the
// target is straight ahead or closer than minDistance.
float supportActorMoveCalculateRequiredTurningCircle(avatar::avatarInst_s* avatar, const ml::mlVec* target, float minDistance, uint32_t flatten) {
  ml::mlVec vec{};
  ml::mlVec dir{};
  ml::mlMtx44 mtx{};
  avatar::avatarPosGet(avatar, &vec);
  avatar::avatarRotGetDirectionVector(avatar, &dir);
  ml::mlVec way = *target - vec;
  if (flatten != 0) {
    way.y = 0.0f;
  }
  ml::mlRot_s pyr{};
  avatar::avatarRotGetPYR(avatar, &pyr);
  ml::mlMtxRotationPYR(&mtx, &pyr);
  const ml::mlVec up = Row(mtx, 1);
  vec = way - up * Dot(up, way);
  if (!(LengthSq(vec) > kEpsilon)) {
    return 0.0f;
  }
  ml::mlVecMeNormalize(&vec);
  const float least = std::max(kEpsilon, minDistance);
  const float distance = Length(way);
  if (distance < least) {
    return 0.0f;
  }
  const float cosine = Dot(dir, vec);
  const float oneLessSquare = 1.0f - cosine * cosine;
  const float sineSquare = std::max(oneLessSquare, 0.0f);
  return distance / ((std::sqrt(sineSquare) + kEpsilon) * 2.0f);
}
DETIP_NATIVE(sub_82286450, supportActorMoveCalculateRequiredTurningCircle);

}  // namespace detip::native::support
