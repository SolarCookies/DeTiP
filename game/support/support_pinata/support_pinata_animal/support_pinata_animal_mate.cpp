// support_pinata_animal_mate, native: whether animals can take part in a romance, whether one is possible between two
// of them (or for one alone in the just for fun mode), and the garden space check that comes last.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/requirements/requirements.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

// The pinata body flags that let a resting or hungry animal act (+1120) and that rule a romance out (+1048, +1075,
// +1063).
constexpr uint32_t kFlagCanAct = 1120 - 1040;
constexpr uint32_t kFlagNoMate1 = 1048 - 1040;
constexpr uint32_t kFlagNoMate2 = 1075 - 1040;
constexpr uint32_t kFlagNoMate3 = 1063 - 1040;

constexpr uint32_t kMatureAdult = 4;
constexpr int32_t kTagClassEgg = 2;
constexpr int32_t kHappyModeRomance = 2;
constexpr uint32_t kStatScriptedRomance = 9025;
constexpr uint32_t kStatRomanced = 4632;
constexpr uint32_t kBonusRomance = 7;

// The requirements of a romance (index 3, +12 of the set) and of a visit (index 16, +64).
constexpr uint32_t kRequirementRomance = 3;
constexpr uint32_t kRequirementVisit = 16;

// The game event that says the garden is full, and the garden space checks made.
constexpr uint32_t kEventCharacter = 383;
constexpr uint32_t kEventLine = 257;
constexpr uint32_t kSpaceChecks[] = {0, 12};

// The count of mates in the scene: the main scene's objects of the mate's tag, any class, in location 4.
constexpr int32_t kSceneMain = 1;
constexpr int32_t kClassAny = 46;
constexpr scene::scenePinataSearchFlags_s kMateCountFlags = {0, 4, 0};


const stats::statsActorAnimal_MateData_s* MateData(avatar::avatarInst_s* actor, int32_t tag) {
  return stats::statsActorAnimalGetMateData(stats::StatsAs<stats::statsActorAnimal_s>(ActorStats(actor)), tag);
}

// Whether a resting or hungry animal's body lets it act (1 for animals in other classes or without a body).
uint32_t CanAct(avatar::avatarInst_s* actor) {
  const int32_t tagClass = TagClassOf(actor);
  if (tagClass == 0 || tagClass == 2) {
    actor::actorBodyInst_s* body = Body(actor);
    if (body != nullptr) {
      return BodyFlag(body, kFlagCanAct);
    }
  }
  return 1;
}

// requirementsMet(actor's garden, requirement, other, 0, actor, out) is nonzero.
bool Met(avatar::avatarInst_s* actor, const requirements::reqAnimal_Structure_s* requirement, avatar::avatarInst_s* other, int32_t* out) {
  return requirements::requirementsMet(ActorJuice(actor)->garden, requirement, other, 0, actor, out) != 0;
}

// The requirement of an index of the actor's requirement set, null without a set.
const requirements::reqAnimal_Structure_s* SetRequirement(avatar::avatarInst_s* actor, uint32_t index) {
  const requirements::requirementsManagerUnit_s* set = ActorJuice(actor)->requirementsUnit;
  return set != nullptr ? set->requirements[index].get() : nullptr;
}

bool JustForFun() {
  return player::playerInstGetJustForFunFlag() != 0;
}

}  // namespace

// supportPinataAnimalMateCanParticipate(actor, partner): nonzero when the animal (and the partner, if there is one) is
// an adult, may act, is not heartbroken, the partner is not sick, and the animal's stats give mate data for the
// partner's tag other than 1.
uint32_t supportPinataAnimalMateCanParticipate(avatar::avatarInst_s* actor, avatar::avatarInst_s* partner) {
  uint32_t partnerAdult = 0;
  uint32_t partnerCanAct = 0;
  int32_t partnerHeartbroken = 0;
  const bool adult = supportPinataObjGetMaturity(actor) == kMatureAdult;
  const uint32_t canAct = CanAct(actor);
  const int32_t heartbroken = supportPinataMsg_Send_GetHeartbroken(actor);
  if (partner != nullptr) {
    const int32_t tag = partner->_pinata.tag;
    partnerAdult = supportPinataObjGetMaturity(partner) == kMatureAdult ? 1u : 0u;
    partnerCanAct = CanAct(partner);
    partnerHeartbroken = supportPinataMsg_Send_GetHeartbroken(partner);
    const stats::statsActorAnimal_MateData_s* data = MateData(actor, tag);
    if (data == nullptr || data->eggTag == 1) {
      return 0;
    }
  }
  if (!adult || (partner != nullptr && partnerAdult == 0)) {
    return 0;
  }
  if (canAct == 0 || heartbroken != 0) {
    return 0;
  }
  if (partner == nullptr) {
    return 1;
  }
  if (partnerCanAct == 0 || partnerHeartbroken != 0) {
    return 0;
  }
  float sickness = 0.0f;
  return supportPinataMsg_Send_GetSick(partner, &sickness) != 0 ? 0u : 1u;
}
DETIP_NATIVE(sub_8255ADC0, supportPinataAnimalMateCanParticipate);

// meMateCheckGardenSpace(full) (name proposed): 1 when the garden has room for a baby; otherwise the player is told
// (game event 383, 257) and full set, and 0 returned.
uint32_t meMateCheckGardenSpace(uint32_t* full) {
  for (const uint32_t kind : kSpaceChecks) {
    if (garden::SpaceCheck2(kind) != 0) {
      if (full != nullptr) {
        *full = 1;
      }
      game::gameEventSendCharacterFromTable(kEventCharacter, kEventLine, nullptr, nullptr, nullptr, 1);
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8255AF30, meMateCheckGardenSpace);

// meMateIsMateInScene(actor) (name proposed): nonzero when the scene holds an animal of the tag the actor's mate data
// names. Retail quirk: the mate data is read without a null check.
uint32_t meMateIsMateInScene(avatar::avatarInst_s* actor) {
  const stats::statsActorAnimal_MateData_s* data = MateData(actor, actor->_pinata.tag);
  const int32_t count = scene::scenePinataCount_meCountSceneObjects(kSceneMain, data->homeTag, kClassAny, &kMateCountFlags, 1, 0, 1, 0, 0, 0, 0, 1, 0, 0);
  return count != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8255B008, meMateIsMateInScene);

// supportPinataAnimalMateIsPossible(actor, partner, full): nonzero when a romance can start: neither ruled out by the
// body flags, an egg, the participation checks or a happy meter below romance, a player exists, and the requirements of
// both sides are met (the visit requirements of differing species that have them, else the romance requirements; in
// the just for fun mode the mate being in the scene instead). An animal the player has romanced before, while the
// romance stat is not set, skips the requirements. The garden space check comes last and sets full when there is no
// room.
uint32_t supportPinataAnimalMateIsPossible(avatar::avatarInst_s* actor, avatar::avatarInst_s* partner, uint32_t* full) {
  if (full != nullptr) {
    *full = 0;
  }
  if (supportPinataScriptGetNothingHappens() != 0 && supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatScriptedRomance, player::playerInstGetCurrentPlayer()) != 0) {
    return 0;
  }
  actor::actorBodyInst_s* body = Body(actor);
  if (BodyFlag(body, kFlagNoMate1) != 0 || BodyFlag(body, kFlagNoMate2) != 0 || BodyFlag(body, kFlagNoMate3) != 0) {
    return 0;
  }
  if (supportPinataTagClassify(actor->_pinata.tag) == kTagClassEgg) {
    return 0;
  }
  if (supportPinataAnimalMateCanParticipate(actor, partner) == 0) {
    return 0;
  }
  if (static_cast<uint32_t>(entity::entityBodyPinataHappyMeterGetMode(PinataBody(actor))) < static_cast<uint32_t>(kHappyModeRomance)) {
    return 0;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  if (player::playerHistoryGetEventCount(player::playerInstGetHistory(player), 0, actor->_pinata.tag) != 0 && supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatRomanced, player::playerInstGetCurrentPlayer()) == 0) {
    return meMateCheckGardenSpace(full);
  }
  const requirements::reqAnimal_Structure_s* romance = SetRequirement(actor, kRequirementRomance);
  int32_t bonus = pinataactor::pinataactorAccessoryGetBonus(actor, kBonusRomance);
  uint32_t ready = 0;
  const bool sameTag = partner != nullptr && actor->_pinata.tag == partner->_pinata.tag;
  if (!sameTag && requirements::requirementsExist(actor->_pinata.tag, kRequirementVisit) != 0 && !JustForFun()) {
    if (Met(actor, SetRequirement(actor, kRequirementVisit), partner, &bonus)) {
      ready = 1;
    }
    if (partner == nullptr) {
      // Without a partner the original goes on to the romance requirement too (just for fun is off on this path).
      if (JustForFun()) {
        ready = meMateIsMateInScene(actor);
      } else if (Met(actor, romance, partner, &bonus)) {
        ready = 1;
      }
    } else if (requirements::requirementsExist(partner->_pinata.tag, kRequirementVisit) != 0 && !Met(partner, SetRequirement(partner, kRequirementVisit), actor, &bonus)) {
      return 0;
    }
    if (ready == 0) {
      return 0;
    }
    return meMateCheckGardenSpace(full);
  }
  if (JustForFun()) {
    ready = meMateIsMateInScene(actor);
  } else if (Met(actor, romance, partner, &bonus)) {
    ready = 1;
  }
  if (partner != nullptr) {
    if (JustForFun()) {
      ready = meMateIsMateInScene(partner);
    } else if (requirements::requirementsExist(partner->_pinata.tag, kRequirementRomance) != 0 && !Met(partner, SetRequirement(partner, kRequirementRomance), actor, &bonus)) {
      return 0;
    }
  }
  if (ready == 0) {
    return 0;
  }
  return meMateCheckGardenSpace(full);
}
DETIP_NATIVE(sub_8255B0B8, supportPinataAnimalMateIsPossible);

}  // namespace detip::native::support
