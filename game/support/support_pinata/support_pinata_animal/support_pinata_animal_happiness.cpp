// support_pinata_animal_happiness, native: what makes an animal happy: the variant tag of a species, whether something
// it sees cheers it up, and its direct reaction to being cheered.

#include <cstdint>

#include "core/native.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

constexpr float kHappyReaction = 5.0f;  // 0x820E6E90

constexpr int32_t kMemoryHappy = 7;

// The pinata body flags: the animal is cheered by an animal of class 37 (+1086) or of class 11 (+1147).
constexpr uint32_t kFlagLikesClass37 = 1086 - 1040;
constexpr uint32_t kFlagLikesClass11 = 1147 - 1040;
constexpr int32_t kClass37 = 37;
constexpr int32_t kClass11 = 11;

// How often the animal remembers being made happy (its body's actor's mind).
uint32_t HappyMemories(actor::actorBodyInst_s* body) {
  return supportPinataMemoryGetCount(Mind(body->actor), kMemoryHappy);
}

}  // namespace

// supportPinataAnimalGetVariantTagOfBase(tag) (name proposed): the variant animal of a species tag, the reverse of
// supportPinataAnimalGetBaseTag; 1 (the null tag) for a species without one.
int32_t supportPinataAnimalGetVariantTagOfBase(int32_t tag) {
  switch (tag) {
    case 3:
      return 31;
    case 16:
      return 37;
    case 43:
      return 47;
    case 52:
      return 50;
    case 54:
      return 4;
    case 85:
      return 49;
    case 96:
      return 48;
    case 101:
      return 41;
    case 113:
      return 35;
    case 121:
      return 51;
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_8255A620, supportPinataAnimalGetVariantTagOfBase);

// supportPinataAnimalHappinessIndirectIsEligable(actor, other, reason, happiness) (name proposed): nonzero when a
// resting animal that has never been made happy is cheered by seeing another animal of a class it likes (37 or 11);
// happiness then receives 5.
int32_t supportPinataAnimalHappinessIndirectIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, [[maybe_unused]] uint32_t reason, float* happiness) {
  int32_t result = 0;
  if (TagClassOf(actor) != 0) {
    return 0;
  }
  actor::actorBodyInst_s* body = Body(actor);
  const uint32_t memories = HappyMemories(body);
  if (memories == 0 && TagClassOf(other) == kClass37 && BodyFlag(body, kFlagLikesClass37) != 0) {
    *happiness = kHappyReaction;
    result = 1;
  }
  actor::actorBodyInst_s* again = Body(actor);
  if (HappyMemories(again) != 0) {
    return result;
  }
  if (TagClassOf(other) != kClass11 || BodyFlag(again, kFlagLikesClass11) == 0) {
    return result;
  }
  *happiness = kHappyReaction;
  return 1;
}
DETIP_NATIVE(sub_8255A878, supportPinataAnimalHappinessIndirectIsEligable);

// supportPinataAnimalHappinessDirectReaction(actor, amount): the animal cheered by amount and the happy memory added.
void supportPinataAnimalHappinessDirectReaction(avatar::avatarInst_s* actor, float amount) {
  supportPinataMsg_Send_SetCheered(actor, amount, nullptr);
  supportPinataMemoryAddExperience(actor, kMemoryHappy, 0, 0);
}
DETIP_NATIVE(sub_8255A940, supportPinataAnimalHappinessDirectReaction);

}  // namespace detip::native::support
