// support_pinata_animal_tricks, native: the two tricks an animal can learn: whether it should do one by itself, which
// learnt trick to do, and which animals can perform tricks at all.

#include <cstdint>

#include "core/native.h"
#include "game/requirements/requirements.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

// The pinata body flag that lets a resting or hungry animal act (+1120).
constexpr uint32_t kFlagCanAct = 1120 - 1040;

// The requirements of the first and second trick (indices 17 and 18 of the requirement set).
constexpr uint32_t kRequirementTrick1 = 17;
constexpr uint32_t kRequirementTrick2 = 18;

// requirementsMet on a trick requirement of the set, 0 without one. The repeat word is cleared first.
int32_t TrickRequirementMet(avatar::avatarInst_s* actor, uint32_t index, avatar::avatarInst_s* data, int32_t* repeat) {
  const requirements::requirementsManagerUnit_s* set = ActorJuice(actor)->requirementsUnit;
  const requirements::reqAnimal_Structure_s* requirement = set != nullptr ? set->requirements[index].get() : nullptr;
  *repeat = 0;
  if (requirement == nullptr) {
    return 0;
  }
  return requirements::requirementsMet(ActorJuice(actor)->garden, requirement, data, 1, actor, repeat);
}

}  // namespace

// supportPinataAnimalTricksShouldDoAutoTrick(actor, data): the unlearnt trick (1 or 2) whose requirements the animal
// meets now, so it does it by itself; 0 for none (also while nothing may happen, while a resting or hungry animal's
// body says it cannot act, or without a player).
uint32_t supportPinataAnimalTricksShouldDoAutoTrick(avatar::avatarInst_s* actor, avatar::avatarInst_s* data) {
  const entity::entityBodyPinataAnimalInst_s* body = AnimalBody(actor);
  if (supportPinataScriptGetNothingHappens() != 0) {
    return 0;
  }
  const int32_t tagClass = TagClassOf(actor);
  if (tagClass == 0 || tagClass == 2) {
    actor::actorBodyInst_s* current = Body(actor);
    if (current != nullptr && BodyFlag(current, kFlagCanAct) == 0) {
      return 0;
    }
  }
  if (player::playerInstGetCurrentPlayer() == nullptr) {
    return 0;
  }
  int32_t repeat = 0;
  if (static_cast<int32_t>(body->_tricks.primaryTrickLearnt) != 1 && TrickRequirementMet(actor, kRequirementTrick1, data, &repeat) != 0) {
    return 1;
  }
  if (static_cast<int32_t>(body->_tricks.secondaryTrickLearnt) == 1) {
    return 0;
  }
  return TrickRequirementMet(actor, kRequirementTrick2, data, &repeat) != 0 ? 2u : 0u;
}
DETIP_NATIVE(sub_8255CC10, supportPinataAnimalTricksShouldDoAutoTrick);

// supportPinataAnimalTricksSelectRandomLearntTrick(actor): a learnt trick to do: the only one learnt, or either at
// random (the thread's random seed stepped once, 1 when it comes out positive) when both are; 0 when none is.
uint32_t supportPinataAnimalTricksSelectRandomLearntTrick(avatar::avatarInst_s* actor) {
  const entity::entityBodyPinataAnimalInst_s* body = AnimalBody(actor);
  const bool first = body->_tricks.primaryTrickLearnt == 1;
  const bool second = body->_tricks.secondaryTrickLearnt == 1;
  if (!first) {
    return second ? 2u : 0u;
  }
  if (!second) {
    return 1;
  }
  return static_cast<int32_t>(NextRandomSeed()) > 0 ? 1u : 2u;
}
DETIP_NATIVE(sub_8255CD50, supportPinataAnimalTricksSelectRandomLearntTrick);

// supportPinataAnimalTricksIsTrickPerformer(actor): nonzero for a resting animal, not a pest, whose tag has
// requirements for both tricks.
uint32_t supportPinataAnimalTricksIsTrickPerformer(avatar::avatarInst_s* actor) {
  if (TagClassOf(actor) != 0) {
    return 0;
  }
  if (supportPinataTagIsPest(actor->_pinata.tag) != 0) {
    return 0;
  }
  if (requirements::requirementsExist(actor->_pinata.tag, kRequirementTrick1) == 0) {
    return 0;
  }
  return requirements::requirementsExist(actor->_pinata.tag, kRequirementTrick2) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8255CE38, supportPinataAnimalTricksIsTrickPerformer);

}  // namespace detip::native::support
