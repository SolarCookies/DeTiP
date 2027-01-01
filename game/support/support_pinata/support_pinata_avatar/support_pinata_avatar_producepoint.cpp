// support_pinata_avatar_producepoint, native: the produce points of a plant or other producer: the locators its produce
// grows at, the delay between items, pausing, and the items made and handed back.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "game/tags/tags_save.h"
#include "ml/ml_rnd.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr int32_t kProduceTagNull = 1;
constexpr int32_t kTagClassNoProducePoints = 46;
constexpr uint32_t kSpaceCheckProduce = 17;
constexpr uint32_t kStatProduceMade = 24;

constexpr uint32_t kMsgAttachToLocator = 407;  // to an item: attach to the producer's locator
constexpr uint32_t kMsgProduceFlags = 408;     // to a new item: the flags it was made with
constexpr uint32_t kMsgGrowthDuration = 348;   // to a new item: how long it takes to grow
constexpr uint32_t kMsgProduceMade = 418;      // to the producer: 1

constexpr int32_t kOwnerNoJuice = 7;  // the owner kind a producer without a juice gives its items
constexpr uint32_t kJuiceProduced = 0x02000000;

constexpr float kProduceChance = 0.99f;  // 0x82161708 (0x3F7D70A4)
constexpr float kProduceDelay = 30.0f;   // 0x820E74F4

constexpr uint32_t kNodeProducePt = static_cast<uint32_t>(-32525);  // the serialise node type of a produce point's slot

// The attach message (407): the producer, its locator and a word the point clears.
struct MsgAttachToLocator_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> parent;
  Ptr<const db::dbLocatorUnit_s> locator;
  uint32_t unknown_0C;
};

// The points that follow the produce point, locatorCount of them.
supportPinataAvatarProducePt_s* Points(supportPinataAvatarProducePoint_s* point) {
  return point->points;
}

}  // namespace

// supportPinataAvatarProducePointAlloc(avatar, tag, locatorId): a produce point for the avatar's locators with the id,
// making tag, its produce's bundles loading; null for the null tag, a tag class without produce points or no locators.
supportPinataAvatarProducePoint_s* supportPinataAvatarProducePointAlloc(avatar::avatarInst_s* avatar, int32_t tag, uint32_t locatorId) {
  if (tag == kProduceTagNull) {
    return nullptr;
  }
  if (supportPinataTagClassify(tag) == kTagClassNoProducePoints) {
    return nullptr;
  }
  const int32_t count = static_cast<int32_t>(avatar::avatarModelLocatorGetNumUnitsWithId(avatar, locatorId));
  if (count == 0) {
    return nullptr;
  }
  auto* point = static_cast<supportPinataAvatarProducePoint_s*>(gl::glMemAlloc(ProducePointSize(count)));
  point->delayDuration = 0.0f;
  point->locatorCount = count;
  point->growthDuration = 0.0f;
  point->avatar = avatar;
  point->delayTimer = 0.0f;
  point->tag = tag;
  point->shouldFinish = 0;
  point->activeCount = 0;
  point->selfProduce = 1;
  point->pausedRefCount = 0;
  point->useAvatarAttach = 1;
  char name[stats::kAidTextSize];
  alignas(8) uint8_t aid[stats::kAidSize];
  stats::statsCommonGetStatsAidFromTag(tag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, &point->bundles.unit, 0, 0);
  supportPinataAvatarProducePt_s* points = Points(point);
  for (int32_t i = 0; i < count; ++i) {
    points[i].locator = avatar::avatarModelLocatorGetNthUnitWithId(avatar, locatorId, static_cast<uint32_t>(i));
    points[i].avatar = nullptr;
    points[i].task = nullptr;
  }
  return point;
}
DETIP_NATIVE(sub_82566EE8, supportPinataAvatarProducePointAlloc);

// supportPinataAvatarProducePointTick(point): a self producing point that is not paused counts its delay down; when it
// runs out (or there was none) an item is made in an empty slot, unless the garden is full and the 0.99 chance comes
// up, when the delay starts again at 30 to 60 seconds. Returns 1, or what meMakeProduceItem returns.
int32_t supportPinataAvatarProducePointTick(supportPinataAvatarProducePoint_s* point) {
  if (point->selfProduce == 0 || point->pausedRefCount > 0) {
    return 1;
  }
  const float timer = point->delayTimer;
  if (timer > 0.0f) {
    // The delay is tested by its bits first: a timer of -0.0 counts on.
    if (!HasBits(timer)) {
      return 1;
    }
    if (!CountDown(&point->delayTimer, point->avatar->_timer.secs)) {
      return 1;
    }
  }
  bool make = garden::SpaceCheck2(kSpaceCheckProduce) == 0;
  if (!make) {
    make = !ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), kProduceChance);
  }
  if (!make) {
    if (point->selfProduce == 0) {
      return 1;
    }
    point->delayTimer = RandomUnit() * kProduceDelay + kProduceDelay;
    return 1;
  }
  uint32_t slot = 0;
  if (supportPinataAvatarProducePoint_meGetEmptyProduceSlot(point, &slot) == 0) {
    return 1;
  }
  return static_cast<int32_t>(meMakeProduceItem(point, slot));
}
DETIP_NATIVE(sub_82567010, supportPinataAvatarProducePointTick);

// supportPinataAvatarProducePointOneRemoved(point, item): the item's slot emptied and the active count lowered, when the
// item is on the point.
void supportPinataAvatarProducePointOneRemoved(supportPinataAvatarProducePoint_s* point, avatar::avatarInst_s* item) {
  if (point->locatorCount <= 0) {
    return;
  }
  supportPinataAvatarProducePt_s* points = Points(point);
  int32_t i = 0;
  do {
    if (points[i].avatar == item) {
      points[i].avatar = nullptr;
      --point->activeCount;
      return;
    }
    ++i;
  } while (i < point->locatorCount);
}
DETIP_NATIVE(sub_82567158, supportPinataAvatarProducePointOneRemoved);

// supportPinataAvatarProducePointSetPause(point, msg, pause): the pause count raised (or lowered when pause is 0), and
// each item of the first activeCount slots sent msg, or told to pause or go on without one.
void supportPinataAvatarProducePointSetPause(supportPinataAvatarProducePoint_s* point, obj::objMsg_s* msg, uint32_t pause) {
  point->pausedRefCount = pause != 0 ? point->pausedRefCount + 1 : point->pausedRefCount - 1;
  supportPinataAvatarProducePt_s* points = Points(point);
  for (int32_t i = 0; i < point->activeCount; ++i) {
    avatar::avatarInst_s* item = points[i].avatar;
    if (item == nullptr) {
      continue;
    }
    if (msg != nullptr) {
      SendMsg(item, msg);
    } else {
      supportPinataMsg_Send_PauseProduce(AsObj(item), pause);
    }
  }
}
DETIP_NATIVE(sub_825671B8, supportPinataAvatarProducePointSetPause);

// supportPinataAvatarProducePointPutItemInEmptySlot(point, item, slot): the item put in the slot and told the point is
// its parent; with useAvatarAttach it is also told to attach to the slot's locator on the producer.
void supportPinataAvatarProducePointPutItemInEmptySlot(supportPinataAvatarProducePoint_s* point, avatar::avatarInst_s* item, uint32_t slot) {
  supportPinataAvatarProducePt_s* points = Points(point);
  points[slot].avatar = item;
  ++point->activeCount;
  supportPinataMsg_Send_SetParentalProducePoint(item, point);
  if (point->useAvatarAttach == 0) {
    return;
  }
  avatar::avatarInst_s* producer = point->avatar;
  const db::dbLocatorUnit_s* locator = points[slot].locator;
  MsgStorage storage;
  MsgAttachToLocator_s* msg = NewMsg<MsgAttachToLocator_s>(storage, kMsgAttachToLocator);
  msg->parent = producer;
  msg->locator = locator;
  msg->unknown_0C = 0;
  SendMsg(item, &msg->head);
}
DETIP_NATIVE(sub_82567250, supportPinataAvatarProducePointPutItemInEmptySlot);

// supportPinataAvatarProducePointCreate(point, slot, scene, flags): an item of the point's produce made in the scene at
// the slot's locator (at the origin when items attach to the producer), of age 0 and the owner kind of the producer's
// juice, put in the slot, told its flags and growth duration and marked produced (sent on when hosting). An item takes
// its producer's scale when its stats say so, else the game scale of the producer's juice. Returns the item, or null.
avatar::avatarInst_s* supportPinataAvatarProducePointCreate(supportPinataAvatarProducePoint_s* point, uint32_t slot, app::appScene_s* scene, uint32_t flags) {
  supportPinataAvatarProducePt_s& pt = Points(point)[slot];
  ml::mlVec pos;
  ml::mlRot_s rot;
  if (point->useAvatarAttach != 0) {
    pos = {};
    rot = {};
  } else {
    avatar::avatarInst_s* producer = point->avatar;
    db::dbLocatorGetPosition(pt.locator, &producer->_mtx.basis, ModelPose(producer), &pos);
    avatar::avatarModelLocatorGetRotation(point->avatar, pt.locator, &rot);
  }
  stats::statsManagerUnit_s* unit = stats::meLoadStats(point->tag);
  const stats::statsCommon_s* stats = unit->common;
  int32_t kind = kOwnerNoJuice;
  float scale = 0.0f;
  avatar::avatarInst_s* producer = point->avatar;
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(producer);
  if (stats::statsCommonGetTakesProducerScale(stats) != 0) {
    if (juice != nullptr) {
      kind = juice->owner;
    }
    scale = producer->scale.z;
  } else {
    if (juice != nullptr) {
      kind = juice->owner;
    }
    // Retail reads the scale through a null juice too (guest address 416); natively that gives 0.
    scale = juice != nullptr ? juice->gameScale : 0.0f;
  }
  avatar::avatarInst_s* item = spawn::spawn_supportPinataCreateGeneralEx(scene, &pos, &rot, point->tag, 0u, static_cast<uint32_t>(kind), scale, 0.0f);
  // The stats unit is closed (its use count dropped) without a null check, as everywhere in the pinata code.
  --unit->refCount;
  if (item == nullptr) {
    return nullptr;
  }
  supportPinataAvatarProducePointPutItemInEmptySlot(point, item, slot);
  MsgStorage flagsStorage;
  MsgWord_s* flagsMsg = NewMsg<MsgWord_s>(flagsStorage, kMsgProduceFlags);
  flagsMsg->value = flags;
  SendMsg(item, &flagsMsg->head);
  const float growth = point->growthDuration;
  MsgStorage growthStorage;
  MsgFloat_s* growthMsg = NewMsg<MsgFloat_s>(growthStorage, kMsgGrowthDuration);
  growthMsg->value = growth;
  SendMsg(item, &growthMsg->head);
  pinatajuice::pinatajuiceInst_s* itemJuice = JuiceOf(item);
  const uint32_t properties = itemJuice->props;
  const uint32_t produced = properties | kJuiceProduced;
  if (produced != properties) {
    itemJuice->props = produced;
    if (IsHosting()) {
      avatar::avatarInst_s* owner = itemJuice->avatar;
      if (owner->scene != nullptr) {
        pinatajuice::pinatajuiceNetSyncSendProperty(owner, produced);
      }
    }
  }
  return item;
}
DETIP_NATIVE(sub_825672F8, supportPinataAvatarProducePointCreate);

// supportPinataAvatarProducePoint_meGetEmptyProduceSlot(point, slot): 1 and the first empty slot written to slot when
// the garden budget has room for the produce, else 0.
uint32_t supportPinataAvatarProducePoint_meGetEmptyProduceSlot(supportPinataAvatarProducePoint_s* point, uint32_t* slot) {
  const int32_t tag = point->tag;
  if (garden::gardenBudgetGetIsTagAvailable(tag, supportPinataTagClassify(tag)) == 0) {
    return 0;
  }
  const supportPinataAvatarProducePt_s* points = Points(point);
  const int32_t count = point->locatorCount;
  for (int32_t i = 0; i < count; ++i) {
    if (points[i].avatar == nullptr) {
      *slot = static_cast<uint32_t>(i);
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825674F8, supportPinataAvatarProducePoint_meGetEmptyProduceSlot);

// meMakeProduceItem(point, slot): an item made in the slot while the point has room and is not finishing (on a client
// the host makes it; here the producer's bundles must be loaded), the auto player stat counted and the producer told.
// A self producing point restarts its delay. Returns 1 when an item was made (always on a client).
uint32_t meMakeProduceItem(supportPinataAvatarProducePoint_s* point, uint32_t slot) {
  uint32_t made = 0;
  if (point->activeCount < point->locatorCount && point->shouldFinish == 0) {
    bool counted = true;
    if (!IsClient()) {
      counted = false;
      app::appScene_s* scene = point->avatar->scene;
      if (scene != nullptr && asset::assetDbPackageManagerIsUnitLoaded(&point->bundles.unit) != 0 && supportPinataAvatarProducePointCreate(point, slot, scene, 0) != nullptr) {
        supportPinataMsg_Send_IncDecAutoPlayerStat(kStatProduceMade, point->avatar->_pinata.tag, 1);
        counted = true;
      }
    }
    if (counted) {
      made = 1;
    }
    if (!IsClient() && made != 0) {
      MsgStorage storage;
      MsgWord_s* msg = NewMsg<MsgWord_s>(storage, kMsgProduceMade);
      msg->value = 1;
      SendMsg(point->avatar, &msg->head);
    }
  }
  if (point->selfProduce != 0) {
    point->delayTimer = point->delayDuration;
  }
  return made;
}
DETIP_NATIVE(sub_82567590, meMakeProduceItem);

// supportPinataAvatarProducePt_Serialise(stream, pt): a produce point's slot: its item.
int32_t supportPinataAvatarProducePt_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarProducePt_s* pt) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataAvatarProducePt_s));
  serialise::RWPointer(stream, &pt->avatar, "avatar");
  return 1;
}
DETIP_NATIVE(sub_82567690, supportPinataAvatarProducePt_Serialise);

// supportPinataAvatarProducePoint_Serialise(stream, point): growthDuration, delayDuration, tag, selfProduce,
// shouldFinish, activeCount, locatorCount, delayTimer, pausedRefCount, useAvatarAttach, uid, then each of the
// locatorCount slots (its item) in a loop. The structure's size is the point's without its slots, as on the guest.
int32_t supportPinataAvatarProducePoint_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarProducePoint_s* point) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(offsetof(supportPinataAvatarProducePoint_s, points)));
  RWFloat(stream, &point->growthDuration, "growthDuration");
  RWFloat(stream, &point->delayDuration, "delayDuration");
  RWTag(stream, &point->tag, "tag");
  RWBool(stream, &point->selfProduce, "selfProduce");
  RWBool(stream, &point->shouldFinish, "shouldFinish");
  RWInt(stream, &point->activeCount, "activeCount");
  RWInt(stream, &point->locatorCount, "locatorCount");
  RWFloat(stream, &point->delayTimer, "delayTimer");
  RWInt(stream, &point->pausedRefCount, "pausedRefCount");
  RWBool(stream, &point->useAvatarAttach, "useAvatarAttach");
  RWInt(stream, &point->uid, "uid");
  supportPinataAvatarProducePt_s* points = Points(point);
  stream->isSerialisingLoop = 1;
  for (int32_t i = 0; i < point->locatorCount; ++i) {
    RWStructure(stream, &points[i], "points", kNodeProducePt, 1, &supportPinataAvatarProducePt_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_825676E8, supportPinataAvatarProducePoint_Serialise);

}  // namespace detip::native::support
