// support_pinata_animal_scare, native: when animals scare each other (directly, by seeing a bigger animal, or by
// natural fear between species), how much, and how they react, plus a tag's icon aid.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings.h"
#include "game/obj/obj.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

constexpr float kNaturalFear = 7.0f;                              // 0x82161188
constexpr float kOutOfMyWayDistance = 80.0f;                      // 0x821616C8

// The messages asked: whether the animal is sick (objMsgId_Pinata_GetSick, a float at +4, above 0 while it is, and it
// cannot be scared) and how scared it is (objMsgId_PinataActor_GetScared, a float at +20, above 0 while it cannot
// scare).
constexpr uint32_t kObjMsgGetSick = 452;
constexpr uint32_t kObjMsgGetScared = 489;

struct GetSickMsg {
  obj::objMsg_s msg;
  float value;
};

struct GetScaredMsg {
  obj::objMsg_s msg;
  uint8_t unknown_04[16];
  float value;
};

constexpr int32_t kRegionGarden = 3;
constexpr int32_t kClassNormal = 0;
constexpr int32_t kClassHungry = 2;
constexpr int32_t kClassDragon = 32;
constexpr int32_t kClass37 = 37;
constexpr int32_t kTagFearsome = 133;  // the tag every animal fears (it gets out of its way instead)

// The controllers that keep a resting animal from being scared directly (their class ids).
constexpr uint32_t kControllerScared1 = 132;
constexpr uint32_t kControllerScared2 = 134;

// The pinata body flags: the animal scares dragons (+1083), scares class 37 (+1085), is scared by size (+1054), feels
// two sizes bigger (+1060) or four (+1048).
constexpr uint32_t kFlagScaresDragons = 1083 - 1040;
constexpr uint32_t kFlagScaresClass37 = 1085 - 1040;
constexpr uint32_t kFlagScaredBySize = 1054 - 1040;
constexpr uint32_t kFlagSizeBonus2 = 1060 - 1040;
constexpr uint32_t kFlagSizeBonus4 = 1048 - 1040;

// The feeling the scare amount is the timer of (the scared feeling, row 3 of the feeling table, 0x82BD4CE8).
constexpr uint32_t kFeelingScared = 3;

// The icon of no icon, as the stats name it.
constexpr const char* kDefaultIconName = "aid_texture_common_notexturewarning";  // 0x82159800

// Set while the natural fear is of the fearsome tag (the guest word at 0x83DBED9C).
uint32_t g_getOutOfMyWay = 0;

// The animal is in the garden region (the check only made for resting or hungry animals).
bool InGardenIfIdle(avatar::avatarInst_s* actor) {
  const int32_t tagClass = TagClassOf(actor);
  if (tagClass != kClassNormal && tagClass != kClassHungry) {
    return true;
  }
  return supportPinataAvatarGetGardenRegionAtPosition(actor) == kRegionGarden;
}

// The sickness the actor answers.
float AskSick(avatar::avatarInst_s* actor) {
  GetSickMsg msg{};
  obj::objMsgInit(&msg.msg, kObjMsgGetSick);
  actor::SendMsg(actor, &msg.msg);
  return msg.value;
}

// The scare the actor answers.
float AskScared(avatar::avatarInst_s* actor) {
  GetScaredMsg msg{};
  obj::objMsgInit(&msg.msg, kObjMsgGetScared);
  actor::SendMsg(actor, &msg.msg);
  return msg.value;
}

}  // namespace

// supportPinataAnimalScareDirectIsEligable(actor, other, reason, scare): nonzero when the actor scares the other
// directly: a dragon scared by an animal that scares dragons (scare 0.5), or an animal of class 37 by one that scares
// those (0.2, never from a hungry animal). Never while the other is sick, is resting with a scared controller (class
// 132 or 134), or either is resting or hungry outside the garden.
int32_t supportPinataAnimalScareDirectIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, [[maybe_unused]] uint32_t reason, float* scare) {
  if (AskSick(other) > 0.0f) {
    return 0;
  }
  if (TagClassOf(other) == kClassNormal) {
    const entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategy(other);
    if (strategy != nullptr) {
      const avatar::avatarInst_s* controller = strategy->_controller;
      if (controller != nullptr) {
        const uint32_t id = actor::AsObj(controller)->defId;
        if (id == kControllerScared1 || id == kControllerScared2) {
          return 0;
        }
      }
    }
  }
  if (!InGardenIfIdle(other) || !InGardenIfIdle(actor)) {
    return 0;
  }
  actor::actorBodyInst_s* body = Body(actor);
  if (BodyFlag(body, kFlagScaresDragons) != 0 && TagClassOf(other) == kClassDragon) {
    *scare = 0.5f;
    return 1;
  }
  if (BodyFlag(body, kFlagScaresClass37) == 0 || TagClassOf(actor) == kClassHungry || TagClassOf(other) != kClass37) {
    return 0;
  }
  *scare = 0.2f;
  return 1;
}
DETIP_NATIVE(sub_8255B3E8, supportPinataAnimalScareDirectIsEligable);

// supportPinataAnimalScareDirectReaction(actor, scarer, amount): the actor scared by amount, directly, from where the
// scarer is.
void supportPinataAnimalScareDirectReaction(avatar::avatarInst_s* actor, avatar::avatarInst_s* scarer, float amount) {
  ml::mlVec pos;
  avatar::avatarPosGet(scarer, &pos);
  supportPinataMsg_Send_SetScared(actor, &pos, scarer, 1, amount);
}
DETIP_NATIVE(sub_8255B530, supportPinataAnimalScareDirectReaction);

// supportPinataAnimalScareIndirectIsEligable(actor, other, reason, scare): nonzero when a resting animal that size can
// scare (the other) sees the actor (in the garden, not a pest) and its own logical size, less the two or four sizes its
// body flags take off, is at least the actor's; the actor must not be scared itself and the two have no natural fear.
// scare receives 0.8 of the other's scared feeling's timer (0 without the feeling's flag).
int32_t supportPinataAnimalScareIndirectIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, [[maybe_unused]] uint32_t reason, float* scare) {
  if (TagClassOf(other) != 0) {
    return 0;
  }
  if (supportPinataAvatarGetGardenRegionAtPosition(actor) != kRegionGarden) {
    return 0;
  }
  if (supportPinataTagIsPest(actor->_pinata.tag) != 0) {
    return 0;
  }
  actor::actorBodyInst_s* body = Body(other);
  if (BodyFlag(body, kFlagScaredBySize) == 0) {
    return 0;
  }
  const int32_t seenSize = static_cast<int32_t>(supportPinataMsg_Send_GetLogicalSize(actor));
  uint32_t size = supportPinataMsg_Send_GetLogicalSize(other) & 0xFFu;
  bool bigger = false;
  uint32_t bonus = 0;
  if (BodyFlag(body, kFlagSizeBonus2) != 0) {
    bigger = true;
    bonus = 2;
  }
  if (BodyFlag(body, kFlagSizeBonus4) != 0) {
    bonus = 4;
    bigger = true;
  }
  if (bigger) {
    size = (size & 0xFFu) > (bonus & 0xFFu) ? ((size - bonus) & 0xFFu) : 0u;
  }
  size &= 0xFFu;
  if (static_cast<int32_t>(size) != seenSize && static_cast<int32_t>(size) <= seenSize) {
    return 0;
  }
  if (AskScared(actor) > 0.0f) {
    return 0;
  }
  if (meHasNaturalFearOf(other, actor) != 0) {
    return 0;
  }
  entity::entityBodyPinataAnimalInst_s* current = AnimalBody(other);
  const uint32_t flag = entity::entityBodyPinataAnimalFeelingRow(kFeelingScared)->flag;
  const float amount = current->pinataBody.pinataBody.flags[flag] != 0 ? current->_feelings.units[kFeelingScared].timer : 0.0f;
  *scare = amount * 0.8f;
  return 1;
}
DETIP_NATIVE(sub_8255B588, supportPinataAnimalScareIndirectIsEligable);

// supportPinataAnimalScareIndirectReaction(actor, scarer, amount): outside the sub gardens, the actor scared by amount
// from the point the scarer gives (not directly).
void supportPinataAnimalScareIndirectReaction(avatar::avatarInst_s* actor, avatar::avatarInst_s* scarer, float amount) {
  if (supportSceneIsThisASubGardenScene(actor->scene) != 0) {
    return;
  }
  ml::mlVec pos;
  supportPinataMsg_Send_GetScared(scarer, &pos);
  supportPinataMsg_Send_SetScared(actor, &pos, scarer, 0, amount);
}
DETIP_NATIVE(sub_8255B708, supportPinataAnimalScareIndirectReaction);

// supportPinataAnimalScareNaturalFearIsEligable(actor, other, reason, scare): nonzero when the actor naturally fears
// the other (a different tag, not the target it is directed at, which is not sick, both in the garden when resting or
// hungry): by meHasNaturalFearOf for a resting other, else by the reaction the actor has to it (1 for a mature actor,
// 16 for a young one); the fearsome tag 133 always counts and marks that the actor should get out of its way. scare
// then receives 7. Returns meHasNaturalFearOf's result when that decided it.
int32_t supportPinataAnimalScareNaturalFearIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, [[maybe_unused]] uint32_t reason, float* scare) {
  g_getOutOfMyWay = 0;
  int32_t result = 0;
  const entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategy(actor);
  if (strategy->_directed.current.isSet != 0 && strategy->_directed.current.target == other) {
    return 0;
  }
  if (actor->_pinata.tag == other->_pinata.tag) {
    return 0;
  }
  if (AskSick(other) > 0.0f) {
    return 0;
  }
  if (!InGardenIfIdle(other) || !InGardenIfIdle(actor)) {
    return 0;
  }
  bool feared = false;
  if (TagClassOf(other) == 0) {
    result = meHasNaturalFearOf(actor, other);
    feared = result != 0;
  } else {
    const uint32_t reaction = actor->_pinata.isMature != 0 ? 1u : 16u;
    if (supportPinataObjHasReactionTo(actor, other, reaction) != 0) {
      result = 1;
      feared = true;
    }
  }
  if (!feared) {
    if (other->_pinata.tag != kTagFearsome) {
      return result;
    }
    g_getOutOfMyWay = 1;
    result = 1;
  }
  *scare = kNaturalFear;
  return result;
}
DETIP_NATIVE(sub_8255B788, supportPinataAnimalScareNaturalFearIsEligable);

// supportPinataAnimalScareNaturalFearReaction(actor, other, amount): the actor gets out of the fearsome animal's way
// (80 away), or is scared by amount, directly, from where the other is. The original hands on what avatarPosGet left
// in r3, the other.
void supportPinataAnimalScareNaturalFearReaction(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, float amount) {
  ml::mlVec pos;
  avatar::avatarPosGet(other, &pos);
  if (g_getOutOfMyWay != 0) {
    uint32_t answer = 0;
    supportPinataMsg_Send_ActorGetOutOfMyWay(actor, other, &pos, kOutOfMyWayDistance, &answer);
    return;
  }
  supportPinataMsg_Send_SetScared(actor, &pos, other, 1, amount);
}
DETIP_NATIVE(sub_8255B8F8, supportPinataAnimalScareNaturalFearReaction);

// supportPinataTagGetIconAid(tag, aid) (name proposed): the icon aid of a tag's stats into aid, left 0 for no tag, no
// stats or the placeholder icon.
void supportPinataTagGetIconAid(int32_t tag, uint8_t* aid) {
  std::memset(aid, 0, kAidBytes);
  if (tag == 0) {
    return;
  }
  stats::statsManagerUnit_s* unit = StatsOpen(tag);
  uint8_t placeholder[kAidBytes];
  asset::statsCommonGetStatsAidFromTag(kDefaultIconName, placeholder);
  if (unit == nullptr) {
    return;
  }
  const stats::statsCommon_s* stats = unit->common;
  if (stats != nullptr) {
    stats::statsCommonGetIconAid(stats, aid);
  }
  if (std::memcmp(aid, placeholder, kAidBytes) == 0) {
    std::memset(aid, 0, kAidBytes);
  }
  StatsClose(unit);
}
DETIP_NATIVE(sub_8255B988, supportPinataTagGetIconAid);

// meHasNaturalFearOf(actor, other): nonzero when the actor reacts to the other with fear or the other to the actor, by
// the pair of reactions their maturity gives (1 and 2 when both are mature, 64 and 128 when only the actor is, 16 and
// 32 when only the other is, 4 and 8 when neither is). The other's reaction wins with 1; otherwise the actor's gives 1
// or 0.
uint32_t meHasNaturalFearOf(avatar::avatarInst_s* actor, avatar::avatarInst_s* other) {
  const int32_t actorMature = static_cast<int32_t>(actor->_pinata.isMature);
  const int32_t otherMature = static_cast<int32_t>(other->_pinata.isMature);
  uint32_t first = 0;
  uint32_t second = 0;
  if (actorMature != 0) {
    first = otherMature == 0 ? 64u : 1u;
    second = otherMature == 0 ? 128u : 2u;
  } else {
    first = otherMature != 0 ? 16u : 4u;
    second = otherMature != 0 ? 32u : 8u;
  }
  uint32_t result = 0;
  if (supportPinataObjHasReactionTo(actor, other, first) != 0) {
    result = 1;
  }
  if (supportPinataObjHasReactionTo(other, actor, second) != 0) {
    return 1;
  }
  return result;
}
DETIP_NATIVE(sub_8255BA08, meHasNaturalFearOf);

}  // namespace detip::native::support
