// pinataactor_accessory, native: the accessories a pinata wears (hats, glasses and the like): adding, removing and
// exploding them, the bonuses their stats give, drawing and ticking them, their save, and their live messages (sent
// to the session, and the new and remove ones handled; declared in pinataactor_accessory_net.h).

#include <algorithm>
#include <bit>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cam/cam.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/modding/accessories/species_accessories.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_accessory_net.h"
#include "game/net/net_pack.h"
#include "game/requirements/requirements_net.h"
#include "game/pinataactor/pinataactor_accessory_pending.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/tags/tags_save.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::pinataactor {

namespace {

constexpr uint32_t kObjMsgAccessoryChanged = 608;  // an accessory came off (+4 0) or went on (+4 1), +8 its tag
constexpr uint32_t kObjMsgHappyMeterEvent = 517;   // a happy meter event: +4 the event, +8 its value
constexpr uint32_t kHappyAccessoryAdded = 3;
constexpr uint32_t kHappyAccessoryRemoved = 4;
constexpr uint32_t kHappyValue = 32000;
constexpr int32_t kGardenBudgetAccessory = 4;
constexpr int32_t kTagKeptOnCopy = 1904;  // a tag CopyAll skips unless told to copy everything
constexpr int32_t kPosHidden = 12;        // the position HasFreeSlot does not count unless it holds the null tag
constexpr uint32_t kMaxFreeSlots = 5;

// The accessory positions that mark the body's perch state, and the bits they set in its flag byte.
constexpr int32_t kPosHat = 0;
constexpr int32_t kPosHead = 9;
constexpr uint8_t kMarkHat = 0x08;
constexpr uint8_t kMarkHead = 0x10;

// The accessory message 608 and the happy meter message 517.
struct AccessoryChangedMsg {
  obj::objMsg_s msg;
  uint32_t added;
  int32_t tag;
};

struct HappyMeterEventMsg {
  obj::objMsg_s msg;
  uint32_t event;
  uint32_t value;
};

pinataactorAccessories_s* Accessories(avatar::avatarInst_s* actor) {
  return &PinataActorOf(actor)->accessoryWorkspace;
}

ds::dsList_s* AccessoryList(avatar::avatarInst_s* actor) {
  return Accessories(actor)->list;
}

// dsListGetBlock, inlined: block `index` of a list, null past its end or without a list.
pinataactorAccessory_s* ListBlock(ds::dsList_s* list, uint32_t index) {
  if (list == nullptr || !(list->listSize > index)) {
    return nullptr;
  }
  return reinterpret_cast<pinataactorAccessory_s*>(list->base.get() + list->blockSize * index);
}

uint32_t ListSize(const ds::dsList_s* list) {
  return list != nullptr ? list->listSize : 0u;
}

// The first accessory of a list whose tag is `tag`, null when none is (or there is no list).
pinataactorAccessory_s* FindByTag(ds::dsList_s* list, int32_t tag) {
  if (list == nullptr) {
    return nullptr;
  }
  for (uint8_t* block = list->base; block < list->top.get(); block += list->blockSize) {
    pinataactorAccessory_s* accessory = reinterpret_cast<pinataactorAccessory_s*>(block);
    if (accessory->tag == tag) {
      return accessory;
    }
  }
  return nullptr;
}

pinataactorAccessory_s* FindByPos(ds::dsList_s* list, int32_t pos) {
  if (list == nullptr) {
    return nullptr;
  }
  for (uint8_t* block = list->base; block < list->top.get(); block += list->blockSize) {
    pinataactorAccessory_s* accessory = reinterpret_cast<pinataactorAccessory_s*>(block);
    if (accessory->accessoryPos == pos) {
      return accessory;
    }
  }
  return nullptr;
}

// The flag byte a hat or head accessory marks: the disable mask of the actor's body's target group (the entity pinata
// body's +0x938), when the pinata's stats ask for the mark (the word at +0x938 or +0x93C of its stats) and the body has
// a target group. The original reads the stats
// through the juice's stats unit (+0xAD0 of the actor) and, without stats data, reads the flag from address 0 plus the
// offset; natively a pinata without stats data marks nothing.
uint8_t* MarkedFlags(avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, bool head) {
  const stats::statsManagerUnit_s* unit = PinataActorOf(actor)->juice.statsUnit;
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  if (stats == nullptr) {
    return nullptr;
  }
  const uint32_t wanted = head ? stats::statsCommonGetAccessoryHeadMarksBody(stats) : stats::statsCommonGetAccessoryHatMarksBody(stats);
  if (wanted == 0) {
    return nullptr;
  }
  const ds::dsHandleUnit_s* handle = EntityBodyOf(body)->targetGroup;
  if (handle == nullptr) {
    return nullptr;
  }
  auto* group = static_cast<scene::scenePinataTargetGroupUnit_s*>(handle->object.get());
  return group != nullptr ? &group->disableMask : nullptr;
}

// The mark of an accessory in a marking position set or cleared.
void SetMark(avatar::avatarInst_s* actor, const pinataactorAccessory_s* accessory, bool set) {
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  const int32_t pos = accessory->accessoryPos;
  uint8_t bit = 0;
  uint8_t* flags = nullptr;
  if (pos == kPosHat) {
    bit = kMarkHat;
    flags = MarkedFlags(actor, body, false);
  } else if (pos == kPosHead) {
    bit = kMarkHead;
    flags = MarkedFlags(actor, body, true);
  }
  if (flags == nullptr) {
    return;
  }
  *flags = set ? static_cast<uint8_t>(*flags | bit) : static_cast<uint8_t>(*flags & ~bit);
}

// The accessories in the first six blocks of the list that are not the null tag lose their mark on the body.
void UnmarkFirstAccessories(avatar::avatarInst_s* actor) {
  for (uint32_t i = 0; i < kAccessoryPositions; ++i) {
    const pinataactorAccessory_s* accessory = ListBlock(AccessoryList(actor), i);
    if (accessory == nullptr) {
      continue;
    }
    const int32_t tag = accessory->tag;
    if (tag != kAccessoryTagNone) {
      meAccessoryUnmarkBody(actor, tag);
    }
  }
}

// The stats data of a unit, null for no unit (stats::statsManagerClose is inlined as a use count drop).
const stats::statsCommon_s* StatsData(const stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? unit->common.get() : nullptr;
}

void StatsClose(stats::statsManagerUnit_s* unit) {
  --unit->refCount;
}

// Native only: how they are put on a model of a mod's own, null for what wears what was made for it.
const modding::accessories::Fitting* FittingOf(const pinataactorAccessories_s* accessories) {
  return modding::accessories::FittingOf(support::supportPinataAnimalGetBaseTag(accessories->tag));
}

const stats::statsAvatarAccessory_s* AccessoryStats(const stats::statsCommon_s* stats) {
  return stats::StatsAs<stats::statsAvatarAccessory_s>(stats);
}

// A happy meter event sent to the actor.
void SendHappyMeterEvent(avatar::avatarInst_s* actor, uint32_t event) {
  HappyMeterEventMsg msg;
  obj::objMsgInit(&msg.msg, kObjMsgHappyMeterEvent);
  msg.event = event;
  msg.value = kHappyValue;
  actor::SendMsg(actor, &msg.msg);
}

// The accessory message 608 sent to the wearer: added (1) or removed (0), and the tag.
void SendAccessoryChanged(avatar::avatarInst_s* actor, uint32_t added, int32_t tag) {
  AccessoryChangedMsg msg;
  obj::objMsgInit(&msg.msg, kObjMsgAccessoryChanged);
  msg.tag = tag;
  msg.added = added;
  actor::SendMsg(actor, &msg.msg);
}

}  // namespace

// pinataactorAccessoryAddEx(actor, tag, fadeTimer, scale, animated, temporary, colour): the accessory put on (always
// fading in from 0 at scale 1, whatever the caller passes). A hat or head accessory marks the body; a lasting one
// updates the bonuses, makes the pinata happier and tells the other box. Nonzero when it was added.
uint32_t pinataactorAccessoryAddEx(avatar::avatarInst_s* actor, int32_t tag, [[maybe_unused]] float fadeTimer, [[maybe_unused]] float scale, uint32_t animated, uint32_t temporary, int32_t colour) {
  entity::entityBodyPinataInst_s* body = avatar::avatarInstGetBody(actor);
  if (meAddAccessory(Accessories(actor), tag, 0.0f, 1.0f, animated, temporary, colour) == 0) {
    return 0;
  }
  const pinataactorAccessory_s* accessory = FindByTag(AccessoryList(actor), tag);
  if (accessory != nullptr) {
    SetMark(actor, accessory, true);
  }
  if (temporary == 0) {
    meAccessoryUpdateBonuses(actor);
    entity::entityBodyPinataAddHappyMeterEvent(body, entity::entityBodyGetHappyMeter(body), kHappyAccessoryAdded, kHappyValue);
    mePinataactorAccessorySendMessageWithTag(actor, tag, colour, animated);
  }
  return 1;
}
DETIP_NATIVE(sub_824FFF80, pinataactorAccessoryAddEx);

// pinataactorAccessoryRemove(actor, tag): the accessory of tag taken off (unmarked from the body first), the bonuses
// updated and the other box told. Nonzero when one came off.
uint32_t pinataactorAccessoryRemove(avatar::avatarInst_s* actor, int32_t tag) {
  meAccessoryUnmarkBody(actor, tag);
  uint32_t removed = 0;
  ds::dsList_s* list = AccessoryList(actor);
  if (list != nullptr) {
    removed = meRemoveAccessory(Accessories(actor), FindByTag(list, tag), 1u);
  }
  meAccessoryUpdateBonuses(actor);
  mePinataactorAccessorySendRemoveMessage(actor, tag, 0u);
  return removed;
}
DETIP_NATIVE(sub_82500100, pinataactorAccessoryRemove);

// pinataactorAccessoryExplode(actor, tag): as pinataactorAccessoryRemove, but the accessory bursts into parts.
uint32_t pinataactorAccessoryExplode(avatar::avatarInst_s* actor, int32_t tag) {
  meAccessoryUnmarkBody(actor, tag);
  uint32_t exploded = 0;
  pinataactorAccessory_s* accessory = FindByTag(AccessoryList(actor), tag);
  if (accessory != nullptr) {
    exploded = meExplodeAccessory(Accessories(actor), accessory);
  }
  meAccessoryUpdateBonuses(actor);
  mePinataactorAccessorySendRemoveMessage(actor, tag, 1u);
  return exploded;
}
DETIP_NATIVE(sub_82500198, pinataactorAccessoryExplode);

// pinataactorAccessoryExplodeAll(actor): every accessory burst (the first one each time, as many times as the list
// had blocks), the bonuses updated and the other box told to remove them all. Returns 0.
uint32_t pinataactorAccessoryExplodeAll(avatar::avatarInst_s* actor) {
  UnmarkFirstAccessories(actor);
  ds::dsList_s* list = AccessoryList(actor);
  if (list != nullptr) {
    const int32_t count = static_cast<int32_t>(list->listSize);
    for (int32_t i = count; i > 0; --i) {
      pinataactorAccessory_s* first = reinterpret_cast<pinataactorAccessory_s*>(list->base.get());
      if (first != nullptr) {
        meExplodeAccessory(Accessories(actor), first);
      }
    }
  }
  meAccessoryUpdateBonuses(actor);
  mePinataactorAccessorySendMessage(actor, 1u, 0u);
  return 0;
}
DETIP_NATIVE(sub_82500228, pinataactorAccessoryExplodeAll);

// pinataactorAccessoryHasFreeSlot(actor) (name proposed): nonzero when the actor wears fewer than five accessories,
// not counting one in position 12 unless it is the null tag.
uint32_t pinataactorAccessoryHasFreeSlot(avatar::avatarInst_s* actor) {
  ds::dsList_s* list = AccessoryList(actor);
  uint32_t count = ListSize(list);
  const pinataactorAccessory_s* hidden = FindByPos(list, kPosHidden);
  if (hidden != nullptr && hidden->tag != kAccessoryTagNone) {
    count -= 1;
  }
  return count < kMaxFreeSlots ? 1u : 0u;
}
DETIP_NATIVE(sub_825002F0, pinataactorAccessoryHasFreeSlot);

// pinataactorAccessoryHasAccessory(actor, tag): nonzero when the actor wears an accessory of tag.
int32_t pinataactorAccessoryHasAccessory(avatar::avatarInst_s* actor, int32_t tag) {
  return FindByTag(AccessoryList(actor), tag) != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_82500378, pinataactorAccessoryHasAccessory);

// pinataactorAccessoryGetAccessoryInSamePos(actor, tag, colour): the tag of the accessory worn where an accessory of
// tag would go (its stats' position), or the null tag. The colour is not passed on. The stats unit is closed before
// the lookup, and read without a null check.
int32_t pinataactorAccessoryGetAccessoryInSamePos(avatar::avatarInst_s* actor, int32_t tag, [[maybe_unused]] int32_t colour) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const int32_t pos = stats::statsAvatarAccessoryGetPos(AccessoryStats(StatsData(unit)));
  StatsClose(unit);
  return pinataactorAccessoryGetAccessoryInPos(Accessories(actor), pos, nullptr);
}
DETIP_NATIVE(sub_825003C8, pinataactorAccessoryGetAccessoryInSamePos);

// pinataactorAccessoryGetBonus(actor, bonus): the actor's accessory bonus of that kind; immortality as 0 or 1. The
// original jumps through a table with no range check, so a bonus past the last has no defined result.
int32_t pinataactorAccessoryGetBonus(avatar::avatarInst_s* actor, uint32_t bonus) {
  const int32_t value = PinataActorOf(actor)->accessoryBonuses[bonus];
  if (bonus == kBonusImmortality) {
    return value != 0 ? 1 : 0;
  }
  return value;
}
DETIP_NATIVE(sub_82500430, pinataactorAccessoryGetBonus);

// meAccessoryGetBonus(actor, bonus): the sum of that bonus over every accessory worn (the null tag's stats for a block
// past the end); immortality is 1 when any accessory gives it.
int32_t meAccessoryGetBonus(avatar::avatarInst_s* actor, uint32_t bonus) {
  int32_t total = 0;
  const uint32_t count = ListSize(AccessoryList(actor));
  for (uint32_t i = 0; i < count; ++i) {
    const pinataactorAccessory_s* accessory = ListBlock(AccessoryList(actor), i);
    const int32_t tag = accessory != nullptr ? accessory->tag : kAccessoryTagNone;
    stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
    const stats::statsAvatarAccessory_s* stats = AccessoryStats(StatsData(unit));
    if (bonus != kBonusImmortality) {
      total += stats::statsAvatarAccessoryGetBonus(stats, bonus);
    } else if (stats::statsAvatarAccessoryGetBonus(stats, kBonusImmortality) != 0) {
      total = 1;
    }
    StatsClose(unit);
  }
  return total;
}
DETIP_NATIVE(sub_825004C8, meAccessoryGetBonus);

// meAccessoryUpdateBonuses(actor): the nine bonuses worked out again from the accessories worn.
void meAccessoryUpdateBonuses(avatar::avatarInst_s* actor) {
  for (uint32_t bonus = 0; bonus < kBonusCount; ++bonus) {
    PinataActorOf(actor)->accessoryBonuses[bonus] = meAccessoryGetBonus(actor, bonus);
  }
}
DETIP_NATIVE(sub_825005B0, meAccessoryUpdateBonuses);

// pinataactorAccessoryRemoveAll(actor, addHappyMeterEvent, fromNetwork): every accessory taken off, the bonuses updated
// and, unless the message came from the network, the other box told.
void pinataactorAccessoryRemoveAll(avatar::avatarInst_s* actor, uint32_t addHappyMeterEvent, uint32_t fromNetwork) {
  UnmarkFirstAccessories(actor);
  meRemoveAllAccessories(Accessories(actor), addHappyMeterEvent);
  meAccessoryUpdateBonuses(actor);
  mePinataactorAccessorySendMessage(actor, 0u, fromNetwork);
}
DETIP_NATIVE(sub_82500688, pinataactorAccessoryRemoveAll);

// meAccessoryUnmarkBody(actor, tag) (name proposed): the mark a hat or head accessory of tag left on the body cleared.
// Returns 1.
uint32_t meAccessoryUnmarkBody(avatar::avatarInst_s* actor, int32_t tag) {
  const pinataactorAccessory_s* accessory = FindByTag(AccessoryList(actor), tag);
  if (accessory == nullptr) {
    return 1;
  }
  SetMark(actor, accessory, false);
  return 1;
}
DETIP_NATIVE(sub_82500CB8, meAccessoryUnmarkBody);

// pinataactorAccessoryTypeInTransit_Serialise(stream, inTransit): the tag and the colour; their results are not kept.
int32_t pinataactorAccessoryTypeInTransit_Serialise(serialise::serialiseStream_s* stream, pinataactorAccessoryTypeInTransit_s* inTransit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(pinataactorAccessoryTypeInTransit_s)));
  serialise::RWTagLeaveSuccess(stream, &inTransit->tag, "tag");
  serialise::RWIntLeaveSuccess(stream, &inTransit->colour, "colour");
  return 1;
}
DETIP_NATIVE(sub_82500DC0, pinataactorAccessoryTypeInTransit_Serialise);

// pinataactorAccessoryGetAccessoryInPos(accessories, pos, colour): the tag of the accessory in pos (and its colour, when
// asked: 0 without one), or the null tag.
int32_t pinataactorAccessoryGetAccessoryInPos(pinataactorAccessories_s* accessories, int32_t pos, int32_t* colour) {
  ds::dsList_s* list = accessories->list;
  if (colour != nullptr) {
    *colour = 0;
  }
  const pinataactorAccessory_s* accessory = FindByPos(list, pos);
  if (accessory == nullptr) {
    return kAccessoryTagNone;
  }
  if (colour != nullptr) {
    *colour = accessory->colour;
  }
  return accessory->tag;
}
DETIP_NATIVE(sub_8254D620, pinataactorAccessoryGetAccessoryInPos);

// meRemoveAllAccessories(accessories, addHappyMeterEvent) (name proposed): the first accessory removed as many times as
// the list had blocks, then the list freed.
void meRemoveAllAccessories(pinataactorAccessories_s* accessories, uint32_t addHappyMeterEvent) {
  ds::dsList_s* list = accessories->list;
  if (list == nullptr) {
    return;
  }
  for (uint32_t count = list->listSize; count != 0; --count) {
    meRemoveAccessory(accessories, reinterpret_cast<pinataactorAccessory_s*>(list->base.get()), addHappyMeterEvent);
  }
  gl::glMemFree(accessories->list);
  accessories->list = nullptr;
}
DETIP_NATIVE(sub_8254D688, meRemoveAllAccessories);

// pinataactorAccessoryCopyAll(from, to, copyEverything): every accessory of from put on to as it is (fade, scale,
// animation, temporary flag and colour); tag 1904 only when copyEverything.
void pinataactorAccessoryCopyAll(const pinataactorAccessories_s* from, pinataactorAccessories_s* to, uint32_t copyEverything) {
  const ds::dsList_s* list = from->list;
  if (list == nullptr) {
    return;
  }
  const uint8_t* top = list->top;
  for (const uint8_t* block = list->base; block < top; block += sizeof(pinataactorAccessory_s)) {
    const pinataactorAccessory_s* accessory = reinterpret_cast<const pinataactorAccessory_s*>(block);
    if (copyEverything == 0 && accessory->tag == kTagKeptOnCopy) {
      continue;
    }
    meAddAccessory(to, accessory->tag, accessory->fadeTimer, accessory->scaleOverride.x, static_cast<uint32_t>(accessory->useAnimatedSections), static_cast<uint32_t>(accessory->temporary), accessory->colour);
  }
}
DETIP_NATIVE(sub_8254D6E8, pinataactorAccessoryCopyAll);

// meGetBitCentre(accessory, avatar, switchIdx, pos, scale): the world space centre of the scenegraph bit the accessory
// switch maps to (its local centre through the avatar's matrix) and a twentieth of its radius. 0 when the switch has
// no bit.
uint32_t meGetBitCentre(const pinataactorAccessory_s* accessory, const avatar::avatarInst_s* avatar, uint32_t switchIdx, ml::mlVec* pos, float* scale) {
  constexpr float kRadiusScale = 0.05f;  // 0x820CC434
  const int32_t bit = accessory->switchBitIndex[switchIdx];
  if (bit < 0) {
    return 0;
  }
  const scenegraph::dbScenegraph_s* scenegraph = gl::glModelGetScenegraphInst(accessory->drawModel)->sg;
  const ml::mlMtx44* mtx = avatar::avatarInstGetMtx(avatar);
  *scale = db::dbScenegraphBitGetWorldSpaceRadius(scenegraph, bit, mtx) * kRadiusScale;
  *pos = TransformPoint(scenegraph->bitUnitList[bit].position, *mtx);
  return 1;
}
DETIP_NATIVE(sub_8254D768, meGetBitCentre);

// meGetModelAid(accessories, stats, aid): the asset id of the accessory model the stats name for the accessories'
// owner's tag; 0 and a cleared id when there is none.
uint32_t meGetModelAid(const pinataactorAccessories_s* accessories, const stats::statsCommon_s* stats, uint8_t* aid) {
  char text[stats::kAidTextSize];
  if (stats::statsAvatarAccessoryGetModelAid(AccessoryStats(stats), accessories->tag, text) == 0) {
    std::memset(aid, 0, kAccessoryAidSize);
    return 0;
  }
  asset::statsCommonGetStatsAidFromTag(text, aid);
  return 1;
}
DETIP_NATIVE(sub_8254D878, meGetModelAid);

// meRemoveAccessory(accessories, accessory, addHappyMeterEvent): the accessory taken off: its membranes, its model and
// its stats let go, its block removed. A lasting accessory tells the wearer (608) and, when asked, makes it sadder
// (517); afterwards the wearer's accessory achievement is checked unless it is busy (its state). The temporary flag is
// read again from the removed block, as the original does. 0 for no accessory.
uint32_t meRemoveAccessory(pinataactorAccessories_s* accessories, pinataactorAccessory_s* accessory, uint32_t addHappyMeterEvent) {
  if (accessory == nullptr) {
    return 0;
  }
  app::appScene_s* scene = avatar::avatarInstGetScene(accessories->actor);
  if (scene != nullptr) {
    scene::sceneMainPinataStallUntilGraphicsThreadIdle(scene);
  }
  avatar::avatarModelMembraneDestruct(reinterpret_cast<avatar::avatarModelMembrane_s*>(&accessory->membranes));
  ds::dsList_s* list = accessories->list;
  if (accessory->temporary == 0) {
    const stats::statsManagerUnit_s* unit = accessory->statsUnit;
    if (unit != nullptr && unit->common != nullptr) {
      SendAccessoryChanged(accessories->actor, 0u, accessory->tag);
    }
    if (addHappyMeterEvent != 0) {
      SendHappyMeterEvent(accessories->actor, kHappyAccessoryRemoved);
    }
  }
  if (accessory->addToGardenBudget != 0) {
    garden::gardenBudgetRemoveTag(accessory->tag, kGardenBudgetAccessory);
  }
  gl::glModelKill(accessory->drawModel);
  StatsClose(accessory->statsUnit);
  uint8_t* base = list->base;
  const int32_t blockSize = list->blockSize;
  const int32_t index = static_cast<int32_t>(reinterpret_cast<uint8_t*>(accessory) - base) / blockSize;
  ds::dsListRemoveBlock(list, base + index * blockSize);
  if (accessory->temporary == 0) {
    avatar::avatarInst_s* actor = accessories->actor;
    if (avatar::avatarInstGetState(actor) == 0) {
      entity::pinataactorAccessoryCheckAchievement(actor);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8254D8E8, meRemoveAccessory);

// meExplodeAccessory(accessories, accessory): the accessory removed, and when its model has explode parts, an explode
// parts effect spawned at the actor with the accessory's model, scaled by the actor's and the accessory's scale. The
// model's parts are looked up through the removed block, as the original does. 0 when nothing was removed.
uint32_t meExplodeAccessory(pinataactorAccessories_s* accessories, pinataactorAccessory_s* accessory) {
  constexpr float kPartsGravity = 0.3f;  // 0x8210AA10
  avatar::avatarInst_s* actor = accessories->actor;
  const modding::accessories::Fitting* const fitting = FittingOf(accessories);
  const float scale = (avatar::avatarInstGetModelScaleVec(actor)->x * avatar::avatarInstGetScale(actor)->x) * accessory->scaleOverride.x * (fitting != nullptr ? fitting->Size() : 1.0f);
  uint8_t modelAid[kAccessoryAidSize];
  stats::statsManagerUnit_s* unit = stats::meLoadStats(accessory->tag);
  meGetModelAid(accessories, StatsData(unit), modelAid);
  StatsClose(unit);
  if (meRemoveAccessory(accessories, accessory, 1u) == 0) {
    return 0;
  }
  // The model's parts to blow into: its scenegraph (the runtime's type 0 unit) with extended joints.
  const scenegraph::dbScenegraph_s* parts = gl::glModelGetDbModel(accessory->drawModel)->runtime->scenegraph;
  if (parts == nullptr || parts->numExtendedJoints == 0) {
    return 1;
  }
  stats::statsManagerUnit_s* statsUnit = stats::meLoadStats(accessory->tag);
  ml::mlVec position;
  avatar::avatarPosGet(accessories->actor, &position);
  void* params = AllocateCleared(entity::entityAvatarFxExplodePartsParamsSize());
  entity::entityAvatarFxExplodePartsParams_s* explode = static_cast<entity::entityAvatarFxExplodePartsParams_s*>(params);
  entity::entityAvatarFxExplodePartsParamsInit(explode, nullptr);
  explode->gravity = kPartsGravity;
  avatar::avatarParams_s* avatarParams = reinterpret_cast<avatar::avatarParams_s*>(params);
  avatar::avatarParamsSetModelAid(avatarParams, modelAid);
  *avatar::avatarParamsGetModelScale(avatarParams) = scale;
  *avatar::avatarParamsGetPosition(avatarParams) = position;
  reinterpret_cast<obj::objParams_s*>(params)->scene = avatar::avatarInstGetScene(accessories->actor);
  StatsClose(statsUnit);
  obj::objFactoryNewInstX(reinterpret_cast<obj::objParams_s*>(params));
  Free(params);
  return 1;
}
DETIP_NATIVE(sub_8254DA60, meExplodeAccessory);

// meAccessoryComparePos(a, b) (name proposed): the order of two accessories by position, for sorting: -1, 0 or 1.
int32_t meAccessoryComparePos(const pinataactorAccessory_s* a, const pinataactorAccessory_s* b) {
  const int32_t posA = a->accessoryPos;
  const int32_t posB = b->accessoryPos;
  if (posA < posB) {
    return -1;
  }
  return posA > posB ? 1 : 0;
}
DETIP_NATIVE(sub_8254DBA0, meAccessoryComparePos);

namespace {

constexpr float kFadeEpsilon = 0.001f;  // 0x8204A4A0
constexpr float kSwitchDelay = 0.1f;    // 0x8215C720
constexpr float kAlphaScale = 255.0f;   // 0x82161110
constexpr uint32_t kSwitchNone = kAccessorySwitches;  // the animated sections stop there
constexpr uint32_t kRunTimeHasWpAndScale = 65;
constexpr uint32_t kFxFlagFollowsAvatar = 8;

// A switch's two bits in a model's switch states set to `state` (0 off, 1 on).
void SetModelSwitch(model::modelInst_s* model, uint32_t index, uint32_t state) {
  const int32_t bit = static_cast<int32_t>((index << 1) & 0x1FEu);
  const int32_t byte = bit / 8;
  const uint32_t shift = static_cast<uint32_t>(bit - byte * 8);
  uint8_t& at = gl::glModelGetSwitchStates(model)[byte];
  at = static_cast<uint8_t>((at & ~(3u << shift)) | (state << shift));
}

// The model's solid colour set to the RGBA word, in both places the model keeps it.
void SetModelTint(model::modelInst_s* model, uint32_t colour) {
  *gl::glModelGetSolidColourEnabled(model) = 1u;
  *gl::glModelGetSolidColourEnabledAlt(model) = 1;
  *gl::glModelGetSolidColour(model) = colour;
  *gl::glModelGetSolidColourAlt(model) = colour;
}

// The colour word four bytes make, red first as on the guest (red in the high byte).
uint32_t ColourWord(const uint8_t bytes[4]) {
  return (static_cast<uint32_t>(bytes[0]) << 24) | (static_cast<uint32_t>(bytes[1]) << 16) | (static_cast<uint32_t>(bytes[2]) << 8) | bytes[3];
}

// The scene effect behind an fxNextGenSceneExecAsset handle: the workspace's list by the handle's second byte, its
// slot by the first.
fx::fxNextGenEmitter_s* FxOfHandle(fx::fxNextGenSceneWorkspace_s* workspace, uint32_t handle) {
  const fx::fxNextGenEmitterGroup_s* group = workspace->lists[(static_cast<uint32_t>(static_cast<int32_t>(handle) >> 8)) & 0xFFu];
  return group->slots[handle & 0xFFu];
}

// The scale matrix of an accessory's scale override times the wearer's matrix, built into `out` through `scaled`.
void BuildAccessoryMatrix(const pinataactorAccessory_s* accessory, ml::mlMtx44* scaled, ml::mlMtx44* out, const ml::mlMtx44* wearer) {
  d3dx::D3DXMatrixScaling(scaled, accessory->scaleOverride.x, accessory->scaleOverride.y, accessory->scaleOverride.z);
  d3dx::D3DXMatrixMultiply(out, scaled, wearer);
}

pinataactorAccessory_s* AccessoryAt(ds::dsList_s* list, uint32_t index) {
  return reinterpret_cast<pinataactorAccessory_s*>(list->base.get() + static_cast<uint32_t>(list->blockSize) * index);
}

// An asset id structure: begun, serialised, ended; when the begin or the end fails a read clears it and the stream
// fails.
void SerialiseAid(serialise::serialiseStream_s* stream, uint8_t* aid, const char* name, uint32_t nodeType) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, aid, name, nodeType, 1u) != 0) {
    audio::assetId_Serialise(stream, aid);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, aid, kAccessoryAidSize);
}

}  // namespace

// pinataactorAccessoryTick(accessories): every accessory worn stepped one frame. One fading in has its tint's alpha
// follow timer / fadeTimer while its timer runs; an animated one counts down its switch timer and shows its next
// section (with its appear effect at its bit's centre) until the sections run out.
void pinataactorAccessoryTick(pinataactorAccessories_s* accessories) {
  ds::dsList_s* list = accessories->list;
  if (list == nullptr) {
    return;
  }
  const uint32_t count = list->listSize;
  const ml::mlMtx44 wearerMtx = *avatar::avatarInstGetMtx(accessories->actor);
  if (count == 0) {
    return;
  }
  uint8_t tint[4] = {255, 255, 255, 0};
  ml::mlMtx44 scaled;
  ml::mlMtx44 placed;
  for (uint32_t i = 0; i < count; ++i) {
    pinataactorAccessory_s* accessory = AccessoryAt(list, i);
    tint[3] = 0;
    BuildAccessoryMatrix(accessory, &scaled, &placed, &wearerMtx);
    const float timer = accessory->timer;
    const float fade = timer / (accessory->fadeTimer + kFadeEpsilon);
    if (!(fade > 1.0f)) {
      const float alpha = fade * kAlphaScale;
      model::modelInst_s* model = accessory->drawModel;
      accessory->timer = avatar::avatarInstGetTimerSecs(accessories->actor) + timer;
      *gl::glModelGetSolidColourEnabled(model) = 1u;
      *gl::glModelGetSolidColourEnabledAlt(model) = 1;
      tint[3] = static_cast<uint8_t>(ml::fpu::ConvertToInt64TowardZero(alpha));
      const uint32_t colour = ColourWord(tint);
      *gl::glModelGetSolidColour(model) = colour;
      *gl::glModelGetSolidColourAlt(model) = colour;
    }
    if (accessory->useAnimatedSections == 0 || std::bit_cast<uint32_t>(accessory->setSwitchTimer) == 0u) {
      continue;
    }
    const float left = accessory->setSwitchTimer - avatar::avatarInstGetTimerSecs(accessories->actor);
    accessory->setSwitchTimer = std::max(left, 0.0f);
    if (accessory->setSwitchTimer != 0.0f) {
      continue;
    }
    SetModelSwitch(accessory->drawModel, accessory->currentSwitchId, 0u);
    accessory->setSwitchTimer = kSwitchDelay;
    const uint32_t switchId = accessory->currentSwitchId;
    if (avatar::avatarModelIsSwitchPresent(accessory->drawModel, switchId) == 0 || switchId == kSwitchNone) {
      accessory->useAnimatedSections = 0;
    }
    uint64_t aid = 0;
    std::memcpy(&aid, accessory->appearParticleAid, sizeof(aid));
    if (aid != 0) {
      fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(avatar::avatarInstGetScene(accessories->actor));
      avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
      runTime->flags = 0u;
      ml::mlVec centre;
      float scale = 0.0f;
      if (meGetBitCentre(accessory, accessories->actor, accessory->currentSwitchId, &centre, &scale) != 0) {
        runTime->flags = kRunTimeHasWpAndScale;
        runTime->wp = centre;
        runTime->scale = scale;
        const int32_t handle = fx::fxNextGenSceneExecAsset(workspace, accessory->appearParticleAid, runTime);
        if (handle != -1) {
          fx::fxNextGenEmitter_s* emitter = FxOfHandle(workspace, static_cast<uint32_t>(handle));
          emitter->flags |= kFxFlagFollowsAvatar;
        }
      }
    }
    accessory->currentSwitchId = static_cast<uint16_t>(accessory->currentSwitchId + 1u);
  }
}
DETIP_NATIVE(sub_8254CC68, pinataactorAccessoryTick);

// pinataactorAccessoryDraw(accessories, drawParams, tickMembranes, isAvatarViewer): every accessory drawn for a view
// that sees the wearer: its membranes ticked first when asked (from the graphics thread with the params' light, else
// against the wearer's pose), its pose copied from the wearer's model, its tint (the wearer's colour, red when
// highlighted, alpha 100 when transparent), then drawn at its scale on the wearer's matrix. Returns 1.
uint32_t pinataactorAccessoryDraw(pinataactorAccessories_s* accessories, const scene::sceneObjDrawParams_s* drawParams, uint32_t tickMembranes, uint32_t isAvatarViewer) {
  avatar::avatarInst_s* actor = accessories->actor;
  ds::dsList_s* list = accessories->list;
  if (list == nullptr) {
    return 1;
  }
  const uint32_t shift = scene::sceneObjDrawParamsGetVisibilityIndex(drawParams) & 0x3Fu;
  const uint32_t viewBit = (shift & 0x20u) != 0 ? 0u : 1u << shift;
  if ((viewBit & *avatar::avatarInstGetDrawVisibilityFlags(actor)) == 0) {
    return 1;
  }
  const scene::sceneObjDrawLight_s* light = scene::sceneObjDrawParamsGetLight(drawParams);
  const uint32_t count = list->listSize;
  const ml::mlMtx44 wearerMtx = light != nullptr ? *scene::sceneObjDrawLightGetBasis(light) : *avatar::avatarInstGetMtx(actor);
  const uint8_t* colourSource = reinterpret_cast<const uint8_t*>(avatar::avatarInstGetDrawColour(actor));
  const modding::accessories::Fitting* const fitting = FittingOf(accessories);
  ml::mlMtx44 scaled;
  ml::mlMtx44 placed;
  for (uint32_t i = 0; i < count; ++i) {
    pinataactorAccessory_s* accessory = AccessoryAt(list, i);
    avatar::avatarModelMembrane_s* membranes = reinterpret_cast<avatar::avatarModelMembrane_s*>(&accessory->membranes);
    if (tickMembranes != 0) {
      if (scene::sceneObjDrawParamsGetLight(drawParams) != nullptr) {
        avatar::avatarModelMembraneTickFromGraphicsThread(accessories->actor, accessory->drawModel, membranes, scene::sceneObjDrawParamsGetLight(drawParams), scene::sceneObjDrawParamsGetView(drawParams));
      } else {
        avatar::avatarInst_s* wearer = accessories->actor;
        model::modelInst_s* model = accessory->drawModel;
        const float step = avatar::avatarInstGetTimerSecs(wearer);
        const anim::animPose_s* pose = gl::glModelGetPose(model);
        avatar::avatarModelMembraneTickWithComponents(model, pose, membranes, avatar::avatarInstGetMtx(wearer), avatar::avatarInstGetInvMtx(wearer), &accessory->scaleOverride, step, isAvatarViewer);
      }
    }
    model::modelInst_s* model = accessory->drawModel;
    model::modelInst_s* wearerModel = avatar::avatarInstGetModel(accessories->actor);
    for (uint32_t buffer = 0; buffer < 2; ++buffer) {
      anim::animPose_s* dst = gl::glModelGetPoseStandard(model, buffer);
      const anim::animPose_s* src = gl::glModelGetPoseStandard(wearerModel, buffer);
      if (fitting != nullptr) {
        fitting->Pose(accessory->accessoryPos, *src, *dst);
        continue;
      }
      const uint32_t bytes = (static_cast<uint32_t>(dst->numExtendedJoints) << 6) + 16u;
      if (bytes != 0 && dst != src) {
        std::memcpy(dst, src, bytes);
      }
    }
    uint8_t colour[4];
    std::memcpy(colour, colourSource, sizeof(colour));
    if (accessory->highlighted != 0) {
      colour[0] = 255;
      colour[1] = 0;
      colour[2] = 0;
      colour[3] = 255;
    }
    if (accessory->transparent != 0) {
      colour[3] = 100;
    }
    SetModelTint(accessory->drawModel, ColourWord(colour));
    BuildAccessoryMatrix(accessory, &scaled, &placed, &wearerMtx);
    const scene::sceneObjDrawView_s* view = scene::sceneObjDrawParamsGetView(drawParams);
    const ml::mlVec* cameraPos = view != nullptr ? scene::sceneObjDrawViewGetCameraPos(view) : cam::camMainGetPosPtr();
    gl::glModelSetAllVisible(accessory->drawModel, &placed, scene::sceneObjDrawParamsGetVisibilityIndex(drawParams), cameraPos);
    gl::glModelDrawWithInvBasisMtx(accessory->drawModel, &placed, nullptr, scene::sceneObjDrawParamsGetPass(drawParams), view);
  }
  return 1;
}
DETIP_NATIVE(sub_8254CF10, pinataactorAccessoryDraw);

namespace {

// The colour displacement name of each accessory colour (0x82BA6670), colour 0 using the default.
constexpr const char* kColourNames[] = {"Default", "Red", "Orange", "Yellow", "Brown", "Pink", "Purple", "Green", "LGreen", "Blue", "LBlue", "Violet", "Black", "White"};
static_assert(sizeof(kColourNames) / sizeof(kColourNames[0]) == kAccessoryColours);
constexpr const char kDefaultColourName[] = "default";  // 0x82115BCC

constexpr int32_t kOwnerUnlimited = 3;  // a juice owner that wears any number of accessories and costs no budget
constexpr int32_t kOwnerNone = 7;        // the owner the original assumes without a juice
constexpr int32_t kMaxAccessories = 6;
constexpr int32_t kThreadIdUi = 4;

}  // namespace

// meAddAccessory(accessories, tag, fadeTimer, scale, animated, temporary, colour): an accessory of tag put on, unless
// one is worn already or six are (a pinata whose juice owner is 3 takes any number). Its stats and model are loaded,
// its switch bits mapped to the scenegraph bits their boxes fit, its membranes built and its colour set; an animated
// one starts with every section shown. A lasting one tells the wearer (608) when the active scene is not the UI's, and
// one of an owner other than 3 is added to the garden budget. Nonzero when it was added.
uint32_t meAddAccessory(pinataactorAccessories_s* accessories, int32_t tag, float fadeTimer, float scale, uint32_t animated, uint32_t temporary, int32_t colour) {
  avatar::avatarInst_s* actor = accessories->actor;
  const pinatajuice::pinatajuiceInst_s* wearerJuice = avatar::avatarInstGetJuice(actor);
  app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  if (scene != nullptr) {
    scene::sceneMainPinataStallUntilGraphicsThreadIdle(scene);
  }
  Ptr<ds::dsList_s>* listAt = &accessories->list;
  ds::dsList_s* existing = *listAt;
  if (existing != nullptr) {
    for (uint8_t* block = existing->base; block < existing->top.get(); block += existing->blockSize) {
      if (reinterpret_cast<const pinataactorAccessory_s*>(block)->tag == tag) {
        return 0;
      }
    }
  } else {
    *listAt = ds::dsListAllocX(static_cast<int32_t>(sizeof(pinataactorAccessory_s)), 1);
  }
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(accessories->actor);
  const int32_t worn = static_cast<int32_t>((*listAt)->listSize);
  if (!(juice != nullptr && juice->owner == kOwnerUnlimited) && !(worn < kMaxAccessories)) {
    return 0;
  }
  int32_t addToBudget = 0;
  const bool hasJuice = wearerJuice != nullptr;
  if (hasJuice) {
    addToBudget = (juice != nullptr ? juice->owner : kOwnerNone) != kOwnerUnlimited ? 1 : 0;
  }
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  if (unit == nullptr) {
    return 0;
  }
  const stats::statsCommon_s* stats = unit->common;
  uint8_t modelAid[kAccessoryAidSize];
  if (stats == nullptr || meGetModelAid(accessories, stats, modelAid) == 0) {
    StatsClose(unit);
    return 0;
  }
  pinataactorAccessory_s* accessory = static_cast<pinataactorAccessory_s*>(ds::dsListInsert(listAt));
  accessory->statsUnit = unit;
  accessory->tag = tag;
  model::modelInst_s* model = gl::glModelMake(modelAid, 1u);
  accessory->fadeTimer = fadeTimer;
  accessory->useAnimatedSections = static_cast<int32_t>(animated);
  accessory->scaleOverride.y = scale;
  accessory->scaleOverride.z = scale;
  accessory->drawModel = model;
  accessory->scaleOverride.x = scale;
  accessory->currentSwitchId = 0;
  accessory->timer = 0.0f;
  accessory->setSwitchTimer = kSwitchDelay;
  accessory->value = stats::statsCommonGetBasicValue(stats);
  accessory->highlighted = 0;
  accessory->transparent = static_cast<int32_t>(temporary);
  accessory->temporary = static_cast<int32_t>(temporary);
  accessory->hidden = 0;
  accessory->accessoryPos = stats::statsAvatarAccessoryGetPos(AccessoryStats(stats));
  accessory->colour = colour;
  accessory->addToGardenBudget = addToBudget;
  for (uint32_t i = 0; i < kAccessorySwitches; ++i) {
    accessory->switchBitIndex[i] = -1;
  }
  scenegraph::scenegraphInst_s* scenegraphInst = gl::glModelGetScenegraphInst(accessory->drawModel);
  const scenegraph::dbScenegraph_s* scenegraph = scenegraphInst->sg;
  for (int32_t bit = 0; bit < scenegraph->bitUnitListSize; ++bit) {
    const scenegraph::dbBitUnit_s& unitOfBit = scenegraph->bitUnitList[bit];
    // The bit's box, its lowest and highest corner.
    ml::mlVec boxMin = unitOfBit.boxMin;
    ml::mlVec boxMax = unitOfBit.boxMax;
    const int32_t found = scenegraph::scenegraphVisibilityFindSwitchForNodeWithAABB(scenegraph, scenegraphInst, &boxMin, &boxMax);
    if (found >= 0) {
      accessory->switchBitIndex[found] = static_cast<int8_t>(bit);
    }
  }
  avatar::avatarModelMembraneConstruct(gl::glModelGetDbModel(accessory->drawModel), reinterpret_cast<avatar::avatarModelMembrane_s*>(&accessory->membranes), &accessory->scaleOverride);
  if (colour != 0) {
    gl::glModelSetColourDisplacementBlendByName(accessory->drawModel, kColourNames[colour], 1.0f);
    gl::glModelSetColourDisplacementBlendByName(accessory->drawModel, kDefaultColourName, 0.0f);
  } else {
    gl::glModelSetColourDisplacementBlendByName(accessory->drawModel, kDefaultColourName, 1.0f);
  }
  std::memcpy(accessory->appearParticleAid, stats::statsAvatarAccessoryGetAppearParticleAid(AccessoryStats(stats)), kAccessoryAidSize);
  if (accessory->useAnimatedSections != 0) {
    for (uint32_t i = 0; i < kAccessorySwitches; ++i) {
      SetModelSwitch(accessory->drawModel, i, 1u);
    }
  }
  if (temporary == 0) {
    const app::appScene_s* active = app::appSceneGetActiveScene();
    if (!app::appSceneIsThreadId(active, kThreadIdUi) && hasJuice) {
      SendAccessoryChanged(accessories->actor, 1u, tag);
      if (avatar::avatarInstGetState(accessories->actor) == 0) {
        entity::pinataactorAccessoryCheckAchievement(accessories->actor);
      }
    }
  }
  if (addToBudget != 0) {
    garden::gardenBudgetAddTag(tag, kGardenBudgetAccessory);
  }
  return 1;
}
DETIP_NATIVE(sub_8254D1B0, meAddAccessory);

// supportPinataActorAccessory_Serialise(stream, accessory): an accessory through a serialise stream. Reading opens its
// stats and makes its model from the stream; then the fade, scale, flags, its appear effect's asset id, the garden
// budget flag (a read one is added to the budget again) and the 64 switch bits, these as a loop. Returns 1.
int32_t supportPinataActorAccessory_Serialise(serialise::serialiseStream_s* stream, pinataactorAccessory_s* accessory) {
  constexpr uint32_t kModelNodeType = 6004;
  constexpr uint32_t kVecNodeType = 1014;
  constexpr uint32_t kAidNodeType = 1002;
  constexpr const char* kModelName = "drawModel";
  serialise::RWTagLeaveSuccess(stream, &accessory->tag, "tag");
  uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead) {
    accessory->statsUnit = stats::meLoadStats(accessory->tag);
    type = stream->streamType;
  }
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* node = serialise::serialiseStreamReadFindStructureNodeX(stream, kModelNodeType, kModelName, 1u);
    if (node != nullptr) {
      model::modelInst_s* model = static_cast<model::modelInst_s*>(gl::glMemAlloc(gl::glModelInstSize()));
      gl::glMemClear1(model, 0, gl::glModelInstSize());
      serialise::serialiseStreamReadBeginStructureX2(stream, node, model, kModelName, kModelNodeType);
      accessory->drawModel = model;
      gl::glModel_Serialise(stream, model);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
  } else {
    model::modelInst_s* model = accessory->drawModel;
    if (model != nullptr) {
      serialise::serialiseStreamWriteBeginStructureX(stream, model, kModelName, kModelNodeType, 1u);
      gl::glModel_Serialise(stream, model);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
  }
  serialise::RWFloat(stream, &accessory->fadeTimer, "fadeTimer");
  serialise::RWFloat(stream, &accessory->timer, "timer");
  serialise::RWStructure(stream, &accessory->scaleOverride, "scaleOverride", kVecNodeType, 1, ml::mlVec_Serialise);
  serialise::RWBool(stream, &accessory->useAnimatedSections, "useAnimatedSections");
  serialise::RWShort(stream, &accessory->currentSwitchId, "currentSwitchId");
  serialise::RWFloat(stream, &accessory->setSwitchTimer, "setSwitchTimer");
  serialise::RWInt(stream, &accessory->value, "value");
  serialise::RWBool(stream, &accessory->highlighted, "highlighted");
  serialise::RWBool(stream, &accessory->transparent, "transparent");
  serialise::RWBool(stream, &accessory->temporary, "temporary");
  serialise::RWBool(stream, &accessory->hidden, "hidden");
  serialise::RWIntLeaveSuccess(stream, &accessory->accessoryPos, "accessoryPos");
  serialise::RWIntLeaveSuccess(stream, &accessory->colour, "colour");
  SerialiseAid(stream, accessory->appearParticleAid, "appearParticleAid", kAidNodeType);
  serialise::RWBool(stream, &accessory->addToGardenBudget, "addToGardenBudget");
  if (stream->streamType == serialise::kStreamRead && accessory->addToGardenBudget != 0) {
    garden::gardenBudgetAddTag(accessory->tag, kGardenBudgetAccessory);
  }
  stream->isSerialisingLoop = 1u;
  for (uint32_t i = 0; i < kAccessorySwitches; ++i) {
    serialise::RWByte(stream, reinterpret_cast<uint8_t*>(&accessory->switchBitIndex[i]), "switchBitIndex");
  }
  stream->isSerialisingLoop = 0u;
  return 1;
}
DETIP_NATIVE(sub_8254DBC8, supportPinataActorAccessory_Serialise);

// pinataactorGetAccessoryList(actor) (native only, read inline by the toy train and the info card's value tab): the
// actor's accessories, its accessory workspace's list (guest +0x1128), null before it has any.
ds::dsList_s* pinataactorGetAccessoryList(const avatar::avatarInst_s* actor) {
  return PinataActorOf(actor)->accessoryWorkspace.list;
}

namespace {

// The pinata packs the accessory messages use (0x83DBE370 + offset): the tag and the colour.
constexpr uint32_t kPackTag = 0x110;
constexpr uint32_t kPackColour = 0x1D0;
constexpr uint32_t kNetGameIdBits = 21;
constexpr uint32_t kMsgAccessoryNew = 115;
constexpr uint32_t kMsgAccessoryRemove = 116;
constexpr uint32_t kMsgAccessoryRemoveAll = 117;
constexpr uint32_t kSessionChannel = 6;
constexpr float kNetFadeTimer = 0.0f;  // 0x8215C724
constexpr float kNetScale = 1.0f;      // 0x8215C734

// objNetSyncCanSync(objNetSyncShouldSync(actor)) succeeded.
bool CanSync(const avatar::avatarInst_s* actor) {
  return static_cast<int32_t>(obj::objNetSyncCanSync(obj::objNetSyncShouldSync(&actor->objectInstance))) >= 0;
}

// The bits of the tag pack's first entry (the pack's own count is of a wider entry).
uint32_t TagEntryBits() {
  return net::netPackPinataGetPack(kPackTag)->firstEntry->sizeInBits;
}

// A buffer with the actor's id packed at bit 0.
uint8_t* NewMessage(avatar::avatarInst_s* actor) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  net::netPackCommonAvatarTo(buffer, &actor->objectInstance._id.complete, 0, 1);
  return buffer;
}

// The message sent to every box of the current session (liveSessionSendMessage to group 0), the buffer let go.
void SendToSession(uint32_t msgId, uint8_t* buffer, uint32_t bits) {
  live::liveSessionSendMessage(0, 2, 0xFFFFFFFFu, 1, msgId, kSessionChannel, nullptr, buffer, bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}

// The received message's data unpacked into the static receive buffer.
uint8_t* UnpackLiveMsg(live::liveMsg_s* msg, uint32_t offset) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(reinterpret_cast<const uint8_t*>(msg), nullptr, buffer, nullptr, offset);
  return buffer;
}

}  // namespace

// mePinataactorAccessorySendMessageWithTag(actor, tag, colour, animated): a new accessory of this box's actor (when it
// syncs) sent to the session (message 115): its tag, colour and whether it animates.
void mePinataactorAccessorySendMessageWithTag(avatar::avatarInst_s* actor, int32_t tag, int32_t colour, uint32_t animated) {
  if (!IsLocal(actor) || !CanSync(actor)) {
    return;
  }
  uint8_t* buffer = NewMessage(actor);
  const uint32_t colourAt = net::netPackPinataCompressSupportPinataTagTo(buffer, static_cast<uint32_t>(tag), kNetGameIdBits) + kNetGameIdBits;
  const uint32_t packed = static_cast<uint32_t>(colour);
  const net::netPackInst_s* colourPack = net::netPackPinataGetPack(kPackColour);
  net::netPackInstCompressTo(colourPack, buffer, &packed, 0, colourAt);
  const uint32_t animatedAt = colourPack->sizeInBits + colourAt;
  const uint32_t bits = net::netPackPinataCompressBoolTo(buffer, animated, animatedAt) + animatedAt;
  SendToSession(kMsgAccessoryNew, buffer, bits);
}
DETIP_NATIVE(sub_82500728, mePinataactorAccessorySendMessageWithTag);

// pinataactorAccessoryHandleLiveMsgNew(actor, msg, offset): a received new accessory put on (no fade, full size, not
// temporary) with its tag, colour and animation. Answers 0.
uint32_t pinataactorAccessoryHandleLiveMsgNew(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t tag = 0;
  uint32_t colour = 0;
  uint32_t animated = 0;
  net::netPackInstCompressFrom(net::netPackPinataGetPack(kPackTag), buffer, &tag, 0, kNetGameIdBits);
  const uint32_t colourAt = TagEntryBits() + kNetGameIdBits;
  const net::netPackInst_s* colourPack = net::netPackPinataGetPack(kPackColour);
  net::netPackInstCompressFrom(colourPack, buffer, &colour, 0, colourAt);
  net::netPackPinataCompressBoolFrom(buffer, &animated, colourPack->sizeInBits + colourAt);
  pinataactorAccessoryAddEx(actor, static_cast<int32_t>(tag), kNetFadeTimer, kNetScale, animated, 0, static_cast<int32_t>(colour));
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_82500850, pinataactorAccessoryHandleLiveMsgNew);

// mePinataactorAccessorySendMessage(actor, removeAll, fromNetwork): for this box's actor, unless the change came from
// the network, all accessories removed (or exploded) sent to the session (message 117).
void mePinataactorAccessorySendMessage(avatar::avatarInst_s* actor, uint32_t removeAll, uint32_t fromNetwork) {
  if (!IsLocal(actor) || fromNetwork != 0) {
    return;
  }
  uint8_t* buffer = NewMessage(actor);
  const uint32_t bits = net::netPackPinataCompressBoolTo(buffer, removeAll, kNetGameIdBits) + kNetGameIdBits;
  SendToSession(kMsgAccessoryRemoveAll, buffer, bits);
}
DETIP_NATIVE(sub_82500958, mePinataactorAccessorySendMessage);

// mePinataactorAccessorySendRemoveMessage(actor, tag, explode): for this box's actor, one accessory removed (or
// exploded) sent to each member of the session (message 116).
void mePinataactorAccessorySendRemoveMessage(avatar::avatarInst_s* actor, int32_t tag, uint32_t explode) {
  if (!IsLocal(actor)) {
    return;
  }
  uint8_t* buffer = NewMessage(actor);
  const uint32_t packed = static_cast<uint32_t>(tag);
  net::netPackInstCompressTo(net::netPackPinataGetPack(kPackTag), buffer, &packed, 0, kNetGameIdBits);
  const uint32_t explodeAt = TagEntryBits() + kNetGameIdBits;
  const uint32_t bits = net::netPackPinataCompressBoolTo(buffer, explode, explodeAt) + explodeAt;
  requirements::requirementsSendToSessionMembers(kMsgAccessoryRemove, buffer, bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82500A30, mePinataactorAccessorySendRemoveMessage);

// pinataactorAccessoryHandleLiveMsgRemove(actor, msg, offset): a received removal: the accessory of the tag exploded
// or taken off. Answers 0.
uint32_t pinataactorAccessoryHandleLiveMsgRemove(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t tag = 0;
  uint32_t explode = 0;
  net::netPackInstCompressFrom(net::netPackPinataGetPack(kPackTag), buffer, &tag, 0, kNetGameIdBits);
  net::netPackPinataCompressBoolFrom(buffer, &explode, TagEntryBits() + kNetGameIdBits);
  if (explode != 0) {
    pinataactorAccessoryExplode(actor, static_cast<int32_t>(tag));
  } else {
    pinataactorAccessoryRemove(actor, static_cast<int32_t>(tag));
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_82500BD8, pinataactorAccessoryHandleLiveMsgRemove);

}  // namespace detip::native::pinataactor
