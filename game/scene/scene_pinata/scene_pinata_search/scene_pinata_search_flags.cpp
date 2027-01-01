// scene_pinata_search_flags, native: the avatar flag tests of the pinata searches, and whether the player can select
// or sell an avatar.

#include <cstdint>

#include "game/challenge/challenge_requirement_inst.h"
#include "game/entity/entity_actor_fields.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges_types.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player_types.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/garden/garden_access.h"
#include "game/scene/scene_pinata_foodsource_pending.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The juice's props bits: one an avatar cannot be selected with (nor counts as unowned), one it cannot be sold with,
// and the one the ignore flags leave out.
constexpr uint32_t kPropsUnselectable = 0x200000;
constexpr uint32_t kPropsUnsellable = 0x100000;
constexpr uint32_t kPropsIgnored = 0x200;

// The juice's owners: the one that may be selected besides none, a display item, and the shop's before placement.
constexpr int32_t kOwnerSelectable = 5;
constexpr int32_t kOwnerDisplayItem = 3;
constexpr int32_t kOwnerShopFirst = 11;
constexpr int32_t kOwnerShopLast = 13;

// The pinata statuses an avatar has to have one of to be selected, and the one to be sold.
constexpr uint32_t kSelectStatuses[] = {3, 4, 2, 19};
constexpr uint32_t kSellStatus = 9;

// The tags that are never sold, and the class that is never sold.
constexpr int32_t kUnsellableTags[] = {32, 29, 211, 208, 719};
constexpr int32_t kUnsellableClass = 15;

// The garden regions the location flags stand for.
constexpr uint32_t kRegionGarden = 3;
constexpr uint32_t kRegionPerimeter = 2;
constexpr uint32_t kRegionForest = 1;

constexpr int32_t kTagSkip = 29;
constexpr int32_t kTagNoAccessory = 32;
constexpr int32_t kAccessoryBlocking = 1904;
constexpr int32_t kMaximumCandiosity = 13;
constexpr int32_t kLinkedTagNone = 1;
constexpr int32_t kClassNoSleep = 46;

// The messages the tests ask the avatar, and the abilities of the ability query (message 292).
constexpr uint32_t kMsgAbilityQuery = 292;
constexpr uint32_t kMsgIsTooDry = 280;
constexpr uint32_t kMsgIsGardenJunk = 635;
constexpr uint32_t kMsgIsWaterSource = 441;
constexpr uint32_t kMsgIsMoney = 442;
constexpr uint32_t kAbilityPlant = 22;
constexpr uint32_t kAbilityMove = 11;
constexpr uint32_t kAbilitySpade = 6;
constexpr uint32_t kAbilityTinker = 3;
constexpr uint32_t kAbilityTinkerFirst = 4;
constexpr uint32_t kAbilityTinkerSecond = 155;

constexpr float kHalfHealth = 0.5f;  // 0x820CC70C
constexpr double kFullAge = 1.0;     // 0x8215C734

// The ability query (message 292): the ability (+4), the answer (+8), 0 (+12) and the two arguments (+16, +20).
struct AbilityQueryMsg {
  obj::objMsg_s head;
  uint32_t ability;
  int32_t answer;
  uint32_t unknown_0C;
  uint32_t a;
  Ptr<player::playerInst_s> player;
};

// A yes or no message, its answer at +4.
struct AnswerMsg {
  obj::objMsg_s head;
  int32_t answer;
};

void Send(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(avatar), msg);
}

// The ability query the game inlines.
bool AskAbility(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t a, player::playerInst_s* player) {
  AbilityQueryMsg msg{};
  obj::objMsgInit(&msg.head, kMsgAbilityQuery);
  msg.a = a;
  msg.unknown_0C = 0;
  msg.ability = ability;
  msg.player = player;
  Send(avatar, &msg.head);
  return msg.answer != 0;
}

// A yes or no message.
bool AskYesNo(avatar::avatarInst_s* avatar, uint32_t id) {
  AnswerMsg msg{};
  obj::objMsgInit(&msg.head, id);
  Send(avatar, &msg.head);
  return msg.answer != 0;
}

// The avatar's class, signed as the tests compare it.
int32_t ClassOf(const avatar::avatarInst_s* avatar) {
  return static_cast<int32_t>(avatar::avatarInstGetClass(avatar));
}

// The garden of the avatar's scene.
garden::gardenMain_s* SceneGarden(const avatar::avatarInst_s* avatar) {
  return avatar::avatarInstGetScene(avatar)->game->garden;
}

// The body is resident, or there is none.
bool ResidentOrNoBody(const avatar::avatarInst_s* avatar) {
  const uint8_t* const resident = avatar::avatarInstGetResidentFlag(avatar);
  return resident == nullptr || *resident != 0;
}

// The class is 0 or 2.
bool PinataOrClassTwo(const avatar::avatarInst_s* avatar) {
  const int32_t cls = ClassOf(avatar);
  return cls == 0 || cls == 2;
}

// Whether the animal is a wildcard (its animal body's isWildcard, +0xB78). Retail quirk: without a body the original
// reads guest address 2936; natively that is no wildcard.
bool IsWildcard(const avatar::avatarInst_s* avatar) {
  const entity::entityBodyPinataInst_s* const body = avatar::avatarInstGetBody(avatar);
  return body != nullptr && reinterpret_cast<const entity::entityBodyPinataAnimalInst_s*>(body)->isWildcard != 0;
}

// Whether the juice's stats say a ruffian may go for it. Retail quirk: with no juice, stats unit or stats the original
// reads +628 of guest address 0; natively that is not targetable.
bool Targetable(const avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(avatar);
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return false;
  }
  const stats::statsCommon_s* const common = juice->statsUnit->common;
  return common != nullptr && stats::statsCommonGetRuffianTargetable(common) != 0;
}

// Whether the avatar is in a region of the garden the location flags allow: the garden, its perimeter or the forest,
// tested in that order at the avatar's interact position.
uint32_t InAllowedLocation(avatar::avatarInst_s* avatar, const scenePinataSearchFlags_s* search, garden::gardenMain_s* garden) {
  ml::mlVec pos;
  float radius;
  support::supportPinataAvatarGetInteractPosAndRadius(avatar, &pos, &radius, 1);
  if ((search->locations & kSearchLocationGarden) != 0 && garden::gardenRegionContainsPositionMutuallyExclusive(garden, kRegionGarden, &pos) != 0) {
    return 1;
  }
  if ((search->locations & kSearchLocationPerimeter) != 0 && garden::gardenRegionContainsPositionMutuallyExclusive(garden, kRegionPerimeter, &pos) != 0) {
    return 1;
  }
  if ((search->locations & kSearchLocationForest) == 0) {
    return 0;
  }
  return garden::gardenRegionContainsPositionMutuallyExclusive(garden, kRegionForest, &pos) != 0 ? 1 : 0;
}

// Whether the host's challenge country the garden's challenges last chose (their world record's latest country) is in
// use and its open requirement met by the avatar. Retail quirk: without a host the original reads the countries from
// guest address 0; natively there is none.
bool WantedByWorldChallenge(avatar::avatarInst_s* avatar) {
  garden::gardenMain_s* const garden = SceneGarden(avatar);
  const entity::scenecontrol::entitySceneControlPinataChallengesRuntime_s* const challenges = garden::gardenMainGetChallengesRuntime(garden);
  const int32_t index = challenges->world.latestCountryChallengeIndex;
  const player::playerInst_s* const host = player::playerMainGetHost();
  if (host == nullptr) {
    return false;
  }
  const challenge::challengeRequirementCountry_s& country = host->profile->challengeReqs->countries[index];
  if (country.inUse == 0) {
    return false;
  }
  const auto* const requirement = static_cast<const requirements::reqAnimal_Structure_s*>(country.openAsset.get());
  return requirement != nullptr && requirements::requirementsMet(garden, requirement, avatar, 0, avatar, nullptr) != 0;
}

// The attribute tests up to the world challenge, each a flag of the search's attributes the avatar has to pass; false
// at the first it fails. owner is the juice's owner. The flags are read again where the original reads them again.
bool PassesAttributes(avatar::avatarInst_s* avatar, const scenePinataSearchFlags_s* search, uint32_t a, player::playerInst_s* player, int32_t owner) {
  const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(avatar);
  const uint32_t attributes = search->attributes;
  if ((attributes & kSearchAttributeNoClass) != 0 && ClassOf(avatar) != 0) {
    return false;
  }
  if ((attributes & kSearchAttributeResident) != 0 && PinataOrClassTwo(avatar) && !ResidentOrNoBody(avatar)) {
    return false;
  }
  if ((attributes & kSearchAttributeCanBePlanted) != 0 && !AskAbility(avatar, kAbilityPlant, a, player)) {
    return false;
  }
  if ((search->attributes & kSearchAttributeIsTooDry) != 0) {
    const double age = support::supportPinataMsg_Send_GetAge(avatar);
    if (age == kFullAge || !AskYesNo(avatar, kMsgIsTooDry)) {
      return false;
    }
  }
  if ((search->attributes & kSearchAttributeCanBeSelected) != 0 && meCanBeSelected(avatar, a, player) == 0) {
    return false;
  }
  if ((search->attributes & kSearchAttributeCanBeMoved) != 0 && !AskAbility(avatar, kAbilityMove, a, player)) {
    return false;
  }
  if ((search->attributes & kSearchAttributeCanBeHitBySpade) != 0 && !AskAbility(avatar, kAbilitySpade, a, player)) {
    return false;
  }
  if ((search->attributes & kSearchAttributeCanBeSold) != 0 && meCanBeSold(avatar, a, player) == 0) {
    return false;
  }

  // The owner: none for unowned, else none or the shop's before placement.
  const uint32_t flags = search->attributes;
  if ((flags & kSearchAttributeOwnedByShop) != 0 || (flags & kSearchAttributeUnowned) != 0) {
    if ((flags & kSearchAttributeUnowned) != 0) {
      if (owner != 0 || (juice->props & kPropsUnselectable) != 0) {
        return false;
      }
    } else if (owner != 0 && (owner < kOwnerShopFirst || owner > kOwnerShopLast)) {
      return false;
    }
  }
  // An owner that has settled: none, 2, 5, or the shop's (the original's jump table over 0 to 13).
  if ((flags & kSearchAttributeSettledOwner) != 0) {
    if (static_cast<uint32_t>(owner) > static_cast<uint32_t>(kOwnerShopLast)) {
      return false;
    }
    if (!(owner == 0 || owner == 2 || owner == 5 || owner >= kOwnerShopFirst)) {
      return false;
    }
  }
  if ((flags & kSearchAttributeIsIll) != 0 && (ClassOf(avatar) != 0 || !(juice->health < kHalfHealth))) {
    return false;
  }
  if ((flags & kSearchAttributeCanBeTinkered) != 0) {
    const int32_t linked = support::supportPinataTag_meGetLinkedTagOfTag(avatar::avatarInstGetTag(avatar));
    if (!AskAbility(avatar, kAbilityTinker, a, player)) {
      return false;
    }
    if (support::supportPinataMsg_Send_AbilityQuery(avatar, kAbilityTinkerFirst, a, player) == 0) {
      return false;
    }
    if (support::supportPinataMsg_Send_AbilityQuery(avatar, kAbilityTinkerSecond, a, player) == 0) {
      return false;
    }
    if (linked == kLinkedTagNone) {
      return false;
    }
  }
  if ((search->attributes & kSearchAttributeCanBePacked) != 0 && support::meCanAvatarGoInCrate(avatar, a, player) == 0) {
    return false;
  }
  if ((search->attributes & kSearchAttributeCanBeAccessorised) != 0) {
    if (ClassOf(avatar) != 0 || avatar::avatarInstGetIsMature(avatar) == 0) {
      return false;
    }
    const int32_t tag = avatar::avatarInstGetTag(avatar);
    if (tag == kTagNoAccessory || tag == kTagSkip) {
      return false;
    }
    if (!ResidentOrNoBody(avatar)) {
      return false;
    }
    if (juice->health < kHalfHealth) {
      return false;
    }
    if (support::supportPinataMsg_Send_IsActorFighting(avatar) != 0) {
      return false;
    }
    if (pinataactor::pinataactorAccessoryHasAccessory(avatar, kAccessoryBlocking) != 0) {
      return false;
    }
  }
  if ((search->attributes & kSearchAttributeIsGardenJunk) != 0) {
    AnswerMsg msg{};
    obj::objMsgInit(&msg.head, kMsgIsGardenJunk);
    msg.answer = 0;
    Send(avatar, &msg.head);
    if (msg.answer == 0) {
      return false;
    }
  }
  if ((search->attributes & kSearchAttributeIsWaterSource) != 0 && !AskYesNo(avatar, kMsgIsWaterSource)) {
    return false;
  }
  if ((search->attributes & kSearchAttributeIsMoney) != 0 && !AskYesNo(avatar, kMsgIsMoney)) {
    return false;
  }
  if ((search->attributes & kSearchAttributeAvailableToFight) != 0) {
    if (!PinataOrClassTwo(avatar) || support::supportPinataActorIsAvailableToFight(avatar) == 0) {
      return false;
    }
  }
  const uint32_t fights = search->attributes;
  if ((fights & kSearchAttributeRuffianCanAttack) != 0) {
    if (support::supportPinataTagGroup_meIsSearchedClass(avatar::avatarInstGetClass(avatar)) == 0 || !Targetable(avatar)) {
      return false;
    }
  }
  if ((fights & kSearchAttributeRuffianCanFight) != 0) {
    if (!PinataOrClassTwo(avatar) || !Targetable(avatar)) {
      return false;
    }
  }
  if ((fights & kSearchAttributeAtMaximumCandiosity) != 0) {
    if (ClassOf(avatar) != 0 || entity::entityBodyPinataHappyMeterGetValue(avatar::avatarInstGetBody(avatar)) != kMaximumCandiosity) {
      return false;
    }
  }
  if ((search->attributes & kSearchAttributeWantedByWorldChallenge) != 0 && !WantedByWorldChallenge(avatar)) {
    return false;
  }
  return true;
}

}  // namespace

// scenePinataSearchFlagsGetPathState(context, avatar): the path state flag of the avatar's pinata body (+0x970, the byte
// at +0x41A). Name proposed. Retail quirk: without a body the original reads guest address 0x41A; natively that is 0.
uint32_t scenePinataSearchFlagsGetPathState([[maybe_unused]] void* context, avatar::avatarInst_s* avatar) {
  const entity::entityBodyPinataInst_s* const body = avatar::avatarInstGetBody(avatar);
  return body != nullptr ? body->pinataBody.flags[pinataactor::kFlagAtDeath] : 0u;
}
DETIP_NATIVE(sub_82545550, scenePinataSearchFlagsGetPathState);

// meCanBeSelected(avatar, a, player): whether the player can select the avatar: it has a juice owned by none or 5
// without the unselectable props bit, and one of the pinata statuses 3, 4, 2 or 19 (asked with a and the player).
int32_t meCanBeSelected(avatar::avatarInst_s* avatar, uint32_t a, player::playerInst_s* player) {
  const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(avatar);
  if (juice == nullptr) {
    return 0;
  }
  const int32_t owner = juice->owner;
  if (owner != 0 && owner != kOwnerSelectable) {
    return 0;
  }
  if ((juice->props & kPropsUnselectable) != 0) {
    return 0;
  }
  for (const uint32_t status : kSelectStatuses) {
    if (support::supportPinataMsg_Send_AbilityQuery(avatar, status, a, player) != 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82545E58, meCanBeSelected);

// meCanBeSold(avatar, a, player): whether the player can sell the avatar: not one of the unsellable tags, not a pest,
// not of class 15, its juice without the unsellable props bit, not (on a client of a session) an animal its body holds
// back, and with pinata status 9 (asked with a and the player).
int32_t meCanBeSold(avatar::avatarInst_s* avatar, uint32_t a, player::playerInst_s* player) {
  const int32_t tag = avatar::avatarInstGetTag(avatar);
  for (const int32_t unsellable : kUnsellableTags) {
    if (tag == unsellable) {
      return 0;
    }
  }
  if (support::supportPinataTagIsPest(tag) != 0) {
    return 0;
  }
  if (support::supportPinataTagClassify(tag) == kUnsellableClass) {
    return 0;
  }
  const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(avatar);
  if (juice != nullptr && (juice->props & kPropsUnsellable) != 0) {
    return 0;
  }
  if (live::liveSessionInstIsClient(0) != 0 && avatar::avatarInstGetClass(avatar) == 0 && IsWildcard(avatar)) {
    return 0;
  }
  return support::supportPinataMsg_Send_AbilityQuery(avatar, kSellStatus, a, player);
}
DETIP_NATIVE(sub_82545F38, meCanBeSold);

// scenePinataSearchFlagsTestAvatarAgainst(avatar, search, a, player): whether the avatar matches a pinata search: it
// has a juice that is no display item and is not left out by the search's ignore flags, passes every attribute test
// the search asks for (asking the avatar's abilities and states with a and the player), and stands in one of the
// locations the search allows, if it names any.
uint32_t scenePinataSearchFlagsTestAvatarAgainst(avatar::avatarInst_s* avatar, const scenePinataSearchFlags_s* search, uint32_t a, player::playerInst_s* player) {
  const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(avatar);
  if (juice == nullptr) {
    return 0;
  }
  const int32_t owner = juice->owner;
  if (owner == kOwnerDisplayItem) {
    return 0;
  }
  const uint32_t ignore = search->ignore;
  if (ignore != 0) {
    if ((ignore & kSearchIgnoreShop) != 0 && !(owner < kOwnerShopFirst) && !(owner > kOwnerShopLast)) {
      return 0;
    }
    if ((ignore & kSearchIgnoreTag29) != 0 && avatar::avatarInstGetTag(avatar) == kTagSkip) {
      return 0;
    }
    if ((ignore & kSearchIgnoreProps) != 0 && (juice->props & kPropsIgnored) != 0) {
      return 0;
    }
  }
  if (search->attributes != 0) {
    if (!PassesAttributes(avatar, search, a, player, owner)) {
      return 0;
    }
    // The flags of the avatar's look and home, then its memory, from the attribute word as it is now.
    const uint32_t flags = search->attributes;
    if ((flags & kSearchAttributeIsFlagged) != 0) {
      const pinatajuice::pinatajuiceInst_s* const flagged = avatar::avatarInstGetJuice(avatar);
      if (flagged == nullptr || flagged->isFlagged == 0) {
        return 0;
      }
    }
    if ((flags & kSearchAttributeDrawnAndAwake) != 0) {
      if (avatar::avatarDrawIsInDrawListAndNotHidden(avatar) == 0) {
        return 0;
      }
      // Retail quirk: without a body the original reads guest address 1051; natively that is not at home.
      const int32_t cls = ClassOf(avatar);
      const entity::entityBodyPinataInst_s* const body = avatar::avatarInstGetBody(avatar);
      if (cls != kClassNoSleep && scenePinataClassType(cls) == 1 && body != nullptr && body->pinataBody.flags[pinataactor::kFlagAtHome] != 0) {
        return 0;
      }
    }
    if ((flags & kSearchAttributeCanMate) != 0) {
      if (ClassOf(avatar) != 0 || entity::entityActorGetCanMate(avatar) == 0) {
        return 0;
      }
    } else if ((flags & kSearchAttributeCannotMate) != 0 && ClassOf(avatar) == 0 && entity::entityActorGetCanMate(avatar) != 0) {
      return 0;
    }
    if ((flags & kSearchAttributePassesMemory) != 0) {
      if (requirements::requirementsMemoryCheckMemory(avatar) == 0) {
        return 0;
      }
    } else if ((flags & kSearchAttributeFailsMemory) != 0 && requirements::requirementsMemoryCheckMemory(avatar) != 0) {
      return 0;
    }
  }
  if (search->locations == 0) {
    return 1;
  }
  return InAllowedLocation(avatar, search, SceneGarden(avatar));
}
DETIP_NATIVE(sub_82545560, scenePinataSearchFlagsTestAvatarAgainst);

}  // namespace detip::native::scene
