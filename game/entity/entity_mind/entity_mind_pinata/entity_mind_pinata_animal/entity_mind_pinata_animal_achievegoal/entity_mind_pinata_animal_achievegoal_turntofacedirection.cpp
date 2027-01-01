// entity_mind_pinata_animal_achievegoal_turntofacedirection, native: the animal mind's goal that turns it to face a
// direction.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_turntofacedirection.h"

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;

// The actor body flags 56 (the body may not turn) and 57 (it may), as bits of their byte.
constexpr uint8_t kFlagNoTurn = 1;
constexpr uint8_t kFlagMayTurn = 2;

}  // namespace

// entityMindPinataAnimalAchieveGoal_TurnToFaceDirection(body, vpad, direction): the pad's second stick pointed along
// direction (padInfoSetStick, inlined) while the body may turn (flag 57 set, flag 56 clear): 1 (running), else 2.
uint32_t entityMindPinataAnimalAchieveGoal_TurnToFaceDirection(entityBodyPinataInst_s* body, pad::padInfo_s* vpad, const ml::mlV2_s* direction) {
  const uint8_t flags = ActorBodyFlagByte7(body);
  if ((flags & kFlagNoTurn) != 0 || (flags & kFlagMayTurn) == 0) {
    return 2;
  }
  float* sticks = pad::padInfoGetCurrentFrameSticks(vpad);
  sticks[2] = direction->x;  // direction may not alias the stick: x is stored first
  sticks[3] = direction->y;
  return 1;
}
DETIP_NATIVE(sub_823938D8, entityMindPinataAnimalAchieveGoal_TurnToFaceDirection);

}  // namespace detip::native::entity
