// support_pinata_actor_mind_input, native: the walk input a pinata mind generates towards a point: the turning circle
// walk of the avatar path object code, with the pinata's own checks around it (stuck, slowing near the goal, gates on
// the way).

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_pathignore.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

// What this function answers for each result of the turning circle walk (0x820E9018): no walk is 2 (keep going), a
// walk 1, a blocked walk 5. The walk answers nothing else.
constexpr uint32_t kWalkResults[] = {2, 1, 5};

constexpr uint32_t kResultBlocked = 1;
constexpr uint32_t kResultStuck = 5;
constexpr int32_t kStuckLimit = 5;

// The body flag the moving test reads first: bit 0x80 of the flag bits' second byte (the stick is held).
constexpr uint32_t kStickFlagByte = 1;
constexpr uint8_t kStickFlagBit = 0x80;

}  // namespace

// supportPinataActorMindInputGenerateWalkToPointXZ(mind, input, point, tight, least, radius, stopDistance, tolerance, a,
// done, b): the walk towards point. A body whose input is held back (ignored this frame, disabled, or a disable timer
// running) is blocked (1); one that turned on the spot five times has its turn count cleared and answers 5. Otherwise
// the gates on the way open when pathable (outside a sub garden), a fast body slows to urgency 1 within its run out
// distance of point, the actor's deflected flag follows the stick or the body's deflection, and the turning circle
// walk runs (a is its avoidBlocked, b its direct); its result is mapped through the result table. *done is set to 1
// first. (The original also takes four stack words it never reads, and hands the walk the default node query.)
uint32_t supportPinataActorMindInputGenerateWalkToPointXZ(actor::actorMindInst_s* mind, pad::padInfo_s* input, const ml::mlVec* point, float tight, float least, float radius, float stopDistance, float tolerance, uint32_t a, uint32_t* done, uint32_t b) {
  avatar::avatarInst_s* actor = mind->actor;
  actor::actorBodyInst_s* body = ActorOf(actor)->body;
  *done = 1;
  if (body->_input.ignoreThisFrame != 0 || body->_input.disableCount != 0) {
    return kResultBlocked;
  }
  if (!(body->_input.disableTimer == 0.0f)) {
    return kResultBlocked;
  }
  pinataactor::pinataactorBodyInst_s& pinataBody = PinataBody(body)->pinataBody;
  if (pinataBody.turnCounter >= kStuckLimit) {
    pinataBody.turnYawAccumulator = 0.0f;
    pinataBody.turnResetTimer = 0.0f;
    pinataBody.turnCounter = 0;
    return kResultStuck;
  }
  uint32_t removedGates = 0;
  if (supportSceneIsThisASubGardenScene(actor->scene) == 0) {
    removedGates = supportPinataAStarRemoveGatesIfPathable(actor, 0, 0.0f);
  }
  if (stopDistance > 0.0f) {
    entity::entityBodyPinataInst_s* moveBody = PinataBody(ActorOf(actor)->body.get());
    if (moveBody->urgency > 1.0f) {
      const avatar::avatarInst_s* owner = moveBody->pinataBody.actorBody.actor;
      const float scale = owner->_model.scale.z * owner->scale.z;
      const float stopping = Juice(owner)->runtime.runOutDistance * scale;
      ml::mlVec actorPos;
      avatar::avatarPosGet(actor, &actorPos);
      const float distanceSqr = DistanceSq(actorPos, *point);
      if (distanceSqr < stopping * stopping) {
        moveBody->urgency = 1.0f;
      }
    }
  }
  if ((body->_flag.bitArray.base.get()[kStickFlagByte] & kStickFlagBit) != 0) {
    actor->_pathObject.deflected = 1;
  } else {
    const ml::mlVec& delta = body->_hit.deflection.delta;
    const float speedSqr = LengthSq(delta);
    actor->_pathObject.deflected = speedSqr > 0.0f ? 1 : 0;
  }
  const uint32_t result = supportAvatarPathObjectInputGenerateWalkToPointUsingTurningCircleXZ(actor, input, point, tight, least, radius, stopDistance, tolerance, a, done, b);
  if (removedGates != 0) {
    entity::entityMindPinataAnimalPathIgnorePostTick(AnimalMind(Mind(actor)));
  }
  return kWalkResults[result];
}
DETIP_NATIVE(sub_82550D40, supportPinataActorMindInputGenerateWalkToPointXZ);

}  // namespace detip::native::support
