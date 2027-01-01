// support_pinata_actor_state_walk, native: the walk state's set up of a pinata's body (turn blending, acceleration) and
// the velocity it wants from the stick.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_body.h"
#include "game/avatar/avatar.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "ml/ml_yaw.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr float kStickDeadZone = std::bit_cast<float>(0x3A83126Fu);       // 0x8204A4A0, 0.001

}  // namespace

// supportPinataActorStateWalkConstruct(actor, body, urgency, keep): the walk state's body set up at urgency: unless
// keep, the turn rate blended in over 4 at twice the stats' rate, and the acceleration pushed: the current one kept as
// the stacked one and the new one 20 times the stats' value over 5.
void supportPinataActorStateWalkConstruct(avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, int32_t urgency, uint32_t keep) {
  const stats::statsActorCommon_s* stats = OwnStats(actor);
  const uint32_t flag = Flag(PinataBody(body), kFlagMovement);
  // Without stats the original passes the address of their movement past null; natively none is passed.
  const float turnRate = stats::statsActorMovementGetTurnRate(stats != nullptr ? &stats->movement : nullptr, urgency, flag);
  if (keep != 0) {
    return;
  }
  ++body->_rotation.blend.index;
  actor::actorBodyRotationSetBlendDefaults(body);
  actor::actorBodyRotationSetBlendValues(ActorOf(actor)->body, 0.0f, turnRate * 2.0f, 4.0f);
  const float acceleration = stats::statsActorMovementGetAcceleration(stats, urgency, flag);
  actor::actorBodyMoveAcceleration_s& accel = body->_move.acceleration;
  const actor::actorBodyMoveAccelerationItem_s previous = accel.current;
  accel.current.accelScale = 5.0f;
  accel.current.accelMax = acceleration * 20.0f;
  accel.stacked = previous;
  ++accel.stackSize;
}
DETIP_NATIVE(sub_82553A58, supportPinataActorStateWalkConstruct);

// supportPinataActorStateWalkGenerateVelocity(body, input, angle, magnitude, scale): the stick's polar reading turned
// into the body's wanted velocity: past the dead zone, magnitude times scale along the avatar's yaw (1 returned), else
// none (0). The stick's magnitude goes to *magnitude; *angle gets the stick angle when it moves, else the avatar's yaw.
uint32_t supportPinataActorStateWalkGenerateVelocity(actor::actorBodyInst_s* body, pad::padInfo_s* input, float* angle, float* magnitude, float scale) {
  float stickMagnitude = 0.0f;
  float stickAngle = 0.0f;
  uint32_t moved = 0;
  supportActorBodyInputGetStickMainPolar(body, input, &stickAngle, &stickMagnitude);
  const float amount = stickMagnitude;
  *magnitude = amount;
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(body->actor, &rotation);
  ml::mlVec velocity = {0.0f, 0.0f, 0.0f};
  float heading = 0.0f;
  if (amount > kStickDeadZone) {
    ml::mlVecMeAddYawDist(&velocity, rotation.y, amount * scale);
    heading = stickAngle;
    moved = 1;
  } else {
    heading = rotation.y;
  }
  actor::actorBodyMoveSetWantedVelocity(body, &velocity);
  *angle = heading;
  return moved;
}
DETIP_NATIVE(sub_82553B38, supportPinataActorStateWalkGenerateVelocity);

}  // namespace detip::native::support
