// entity_mind_pinata_animal_achievegoal_turntofaceavatar, native: the animal mind's goal that turns it to face its
// target avatar.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_turntofaceavatar.h"

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;

// The actor body flags 56 (the body may not turn) and 57 (it may), as bits of their byte.
constexpr uint8_t kFlagNoTurn = 1;
constexpr uint8_t kFlagMayTurn = 2;

}  // namespace

// entityMindPinataAnimalAchieveGoal_TurnToFaceAvatar(mind, body, vpad, goal): the pad's second stick pointed from the
// animal at its target avatar while the body may turn (flag 57 set, flag 56 clear; else 2) and the goal's try timer
// (avatarTimerCountDown, inlined) has not run out. 1 (running), 5 (failed: no target, or out of time).
uint32_t entityMindPinataAnimalAchieveGoal_TurnToFaceAvatar(entityMindPinataAnimalInst_s* mind, entityBodyPinataInst_s* body, pad::padInfo_s* vpad, actor::actorMindGoal_TurnToFaceAvatar_s* goal) {
  static const ml::mlVec kAxisZ{0.0f, 0.0f, 1.0f};  // mlVecConstAxisZ (0x820EB790)
  avatar::avatarInst_s* target = mind->targetAvatar;
  avatar::avatarInst_s* actor = Actor(mind);
  if (target == nullptr) {
    return 5;
  }
  const uint8_t flags = ActorBodyFlagByte7(body);
  if ((flags & kFlagMayTurn) == 0 || (flags & kFlagNoTurn) != 0) {
    return 2;
  }
  if (std::bit_cast<uint32_t>(goal->extra.tryTimer) != 0) {
    const float left = goal->extra.tryTimer - actor->_timer.secs;
    goal->extra.tryTimer = std::max(left, 0.0f);
    if (goal->extra.tryTimer == 0.0f) {
      return 5;
    }
  }
  ml::mlVec direction{};
  ml::mlVec own{};
  avatar::avatarPosGet(target, &direction);
  avatar::avatarPosGet(actor, &own);
  direction -= own;
  ml::mlVecNormalizeOr(&direction, &direction, &kAxisZ);
  // mlV2FromVecXZ and padInfoSetStick, inlined: the second stick of the pad's current frame.
  float* sticks = pad::padInfoGetCurrentFrameSticks(vpad);
  sticks[2] = direction.z;
  sticks[3] = direction.x;
  return 1;
}
DETIP_NATIVE(sub_82393790, entityMindPinataAnimalAchieveGoal_TurnToFaceAvatar);

}  // namespace detip::native::entity
