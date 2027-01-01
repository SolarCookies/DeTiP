// support_actor_mind_move, native: when an actor's walk to a destination should stop: it is in trouble and steering
// away, it does not move, or it is close enough to the destination.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_body_types.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "game/support/support_core_support.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

namespace {

constexpr float kRadiusScale = 1.1f;    // 0x8212E10C (0x3F8CCCCD)
constexpr float kTroubleDot = -0.7f;    // 0x820CC440 (0xBF333333)

// The body flag bytes the walk reads: byte 1 bit 0x80 in trouble, byte 2 bit 0x20 steering.
constexpr uint8_t kFlagByteTrouble = 1;
constexpr uint8_t kFlagTrouble = 0x80;
constexpr uint8_t kFlagByteSteering = 2;
constexpr uint8_t kFlagSteering = 0x20;

// The direction the body faces: the normal of its second hit result (+0x150).
const ml::mlVec& Facing(const actor::actorBodyInst_s* body) {
  return body->_hit.hitResults[1].result.normal;
}

}  // namespace

// meIsPotentiallyInTrouble(body, dotOut, flagOut): while steering, whether the avatar's velocity (xz, normalised) points
// against the facing (a dot below -0.7, written to dotOut); otherwise whether the in trouble flag is set, which also
// sets *flagOut. *flagOut starts at 0 on the steering path.
int32_t meIsPotentiallyInTrouble(actor::actorBodyInst_s* body, float* dotOut, uint32_t* flagOut) {
  const uint8_t* flags = body->_flag.bitArray.base;
  if ((flags[kFlagByteSteering] & kFlagSteering) == 0) {
    if ((flags[kFlagByteTrouble] & kFlagTrouble) == 0) {
      return 0;
    }
    *flagOut = 1;
    return 1;
  }
  const avatar::avatarInst_s* avatar = body->actor;
  *flagOut = 0;
  ml::mlVec steer{};
  steer = {avatar->velocity.x, 0.0f, avatar->velocity.z};
  if (avatar->velocity.x == 0.0f && avatar->velocity.z == 0.0f) {
    return 0;
  }
  ml::mlVecMeNormalize(&steer);
  const ml::mlVec& facing = Facing(body);
  const float dot = Dot(steer, facing);
  *dotOut = dot;
  return dot < kTroubleDot ? 1 : 0;
}
DETIP_NATIVE(sub_82286160, meIsPotentiallyInTrouble);

// meIsCloseEnough(body, dotOut): whether the avatar's velocity and its main stick (both normalised, the stick as y, 0,
// x) agree (a dot not below 0.5, written to dotOut). 0 when either is zero.
int32_t meIsCloseEnough(actor::actorBodyInst_s* body, float* dotOut) {
  avatar::avatarInst_s* avatar = body->actor;
  ml::mlVec steer{};
  ml::mlVec stick{};
  steer.x = avatar->velocity.x;
  steer.z = avatar->velocity.z;
  if (avatar->velocity.x == 0.0f && avatar->velocity.y == 0.0f && avatar->velocity.z == 0.0f) {
    return 0;
  }
  const float* sticks = pad::padInfoGetCurrentFrameSticks(actor::ActorOf(avatar)->_vpad.pad);
  const float stickX = sticks[0];
  const float stickY = sticks[1];
  if (stickX == 0.0f && stickY == 0.0f) {
    return 0;
  }
  steer.y = 0.0f;
  ml::mlVecMeNormalize(&steer);
  stick = {stickY, 0.0f, stickX};
  ml::mlVecMeNormalize(&stick);
  const float dot = Dot(stick, steer);
  *dotOut = dot;
  return dot < 0.5f ? 0 : 1;
}
DETIP_NATIVE(sub_82286248, meIsCloseEnough);

// supportActorMindMoveShouldAbortWalkToDestination(mind, destination, distance, reason): whether the walk should stop.
// It stops when the actor is in trouble and its stick agrees with its velocity (unless the trouble came from the flag
// alone), or when it is within its radius (at least 2, scaled by the avatar) of the destination, which sets *reason. A
// body that does not deflect does not stop and has *distance cleared; a walking one adds this tick's step to *distance.
int32_t supportActorMindMoveShouldAbortWalkToDestination(actor::actorMindInst_s* mind, const ml::mlVec* destination, float* distance, uint32_t* reason) {
  avatar::avatarInst_s* avatar = mind->actor;
  float dot = 0.0f;
  uint32_t flag = 0;
  *reason = 0;
  actor::actorBodyInst_s* body = core::BodyOf(avatar);
  const int32_t trouble = meIsPotentiallyInTrouble(body, &dot, &flag);
  bool still = false;
  if (trouble != 0 && meIsCloseEnough(body, &dot) != 0) {
    if (flag != 0) {
      return 1;
    }
  } else {
    const ml::mlVec& delta = body->_hit.deflection.delta;
    still = delta.x == 0.0f && delta.y == 0.0f && delta.z == 0.0f;
  }
  if (still) {
    *distance = 0.0f;
    return 0;
  }
  const float toDestination = avatar::avatarPosGetDistanceToPoint(avatar, destination);
  const float smallest = reinterpret_cast<const entity::entityBodyPinataInst_s*>(body)->_turningCircle.smallestRadius;
  const avatar::avatarInst_s* bodyAvatar = body->actor;
  const float scale = bodyAvatar->scale.z;
  const float scaledRadius = body->radius * scale;
  const float reach = (smallest * kRadiusScale + 2.0f) * scale;
  const float atLeastTwo = std::max(2.0f, reach);
  const float limit = std::max(atLeastTwo, scaledRadius);
  const uint32_t arrived = toDestination - limit < 0.0f ? 1u : 0u;
  *reason = arrived;
  if (arrived != 0) {
    return 1;
  }
  *distance += avatar->_timer.secs;
  return 0;
}
DETIP_NATIVE(sub_82286020, supportActorMindMoveShouldAbortWalkToDestination);

}  // namespace detip::native::support
