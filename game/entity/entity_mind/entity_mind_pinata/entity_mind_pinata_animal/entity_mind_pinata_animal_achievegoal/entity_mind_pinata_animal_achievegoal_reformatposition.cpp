// entity_mind_pinata_animal_achievegoal_reformatposition, native: the animal mind's reform at position goal: walking
// back to a point, or being warped there.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_reformatposition.h"

#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;

constexpr float kStoppedDistance = 10.0f;  // 8210A9F4
constexpr float kStoppedCheck = 5.0f;      // 820E6E90
constexpr float kArrived = 1.0f;

}  // namespace

// entityMindPinataAnimalAchieveGoal_ReformAtPosition(actor, vpad, runtime, target): the animal walks back to target
// (5, failed, when target is not safe for it): it is warped there (2, done) when the time out runs down, or when the
// stopped timer runs down and it has moved less than 10 since the last check (else the check starts again, 5 seconds);
// otherwise the pad's stick points at target, 1 (running), until it is within 1 (stick released, 2).
uint32_t entityMindPinataAnimalAchieveGoal_ReformAtPosition(avatar::avatarInst_s* actor, pad::padInfo_s* vpad, actor::actorMindGoal_ReformAtPosition_Runtime_s* runtime, const ml::mlVec* target) {
  ml::mlVec position{};
  if (support::supportPinataAStarIsWpSafeForActorX(actor, target, 0u) == 0) {
    return 5;
  }
  if (std::bit_cast<uint32_t>(runtime->timeout) != 0 && CountDown(runtime->timeout, actor->_timer.secs) == 0.0f) {
    support::supportPinataActorPosWarp(actor, target);
    return 2;
  }
  if (std::bit_cast<uint32_t>(runtime->stoppedTimer) != 0 && CountDown(runtime->stoppedTimer, actor->_timer.secs) == 0.0f) {
    avatar::avatarPosGet(actor, &position);
    const float moved = Distance(position, runtime->lastPos);
    if (moved < kStoppedDistance) {
      support::supportPinataActorPosWarp(actor, target);
      return 2;
    }
    runtime->lastPos = position;
    runtime->stoppedTimer = kStoppedCheck;
  }
  avatar::avatarPosGet(actor, &position);
  const ml::mlVec way = *target - position;
  float* stick = pad::padInfoGetCurrentFrameSticks(vpad);
  const float distance = LengthXZ(way);
  if (distance < kArrived) {
    stick[0] = 0.0f;
    stick[1] = 0.0f;
    return 2;
  }
  const float inverse = 1.0f / distance;
  stick[0] = way.x * inverse;
  stick[1] = way.z * inverse;
  return 1;
}
DETIP_NATIVE(sub_823935B8, entityMindPinataAnimalAchieveGoal_ReformAtPosition);

}  // namespace detip::native::entity
