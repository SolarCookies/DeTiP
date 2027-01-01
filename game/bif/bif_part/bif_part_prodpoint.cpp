// bif_part_prodpoint, native: the produce point part: where a plant grows its produce (a
// supportPinataAvatarProducePoint_s), paused and unpaused with the plant's mood, and its modes.
//
#include <algorithm>
#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "game/bif/bif_serialise.h"
#include "game/net/net_sync/net_sync_bif_classes.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"

namespace detip::native::bif {

namespace {

// The produce point's function table (0x83EDFEE0) and whether bifPartProdPointClassFuncInit has filled it (the byte at
// 0x83EDFFA4).
ClassFuncTable<bifPartFunc_s>& ProdPointFuncTable() {
  static ClassFuncTable<bifPartFunc_s> table{New<bifPartFunc_s>(), false};
  return table;
}

// The produce point's constructor, destructor and message handler in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return bifPartProdPoint_meInstConstruct(AsPart<bifPartProdPointInst_s>(inst), reinterpret_cast<const bifPartProdPointParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  bifPartProdPoint_meInstDestruct(AsPart<bifPartProdPointInst_s>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  bifPartProdPoint_meInstMessage(AsBifPart(inst), msg);
  return 0;
}

// The messages the produce point answers or sends (the message table's names in brackets).
constexpr uint32_t kMsgItemRemoved = 273;    // (Pinata_SetParentalProducePoint) value cleared
constexpr uint32_t kMsgMatured = 373;        // arg 0 kMaturedValue
constexpr uint32_t kMsgSpent = 421;
constexpr uint32_t kMsgRemoved = 381;
constexpr uint32_t kMsgSceneInsert = 44;
constexpr uint32_t kMsgStageReached = 393;
constexpr uint32_t kMsgSetFullyGrown = 429;
constexpr uint32_t kMsgCount = 412;          // arg 0 counted, arg 1 the items that grow (or wait)
constexpr uint32_t kMsgWaterDanger = 417;    // arg 0 3: as kMsgWilt
constexpr uint32_t kMsgWilt = 380;
constexpr uint32_t kMsgKnockOff = 422;       // passed to the items, the producer's time back to its second
constexpr uint32_t kMsgFallNext = 424;       // passed to the items
constexpr uint32_t kMsgAttach = 426;         // bifMsgProducer_s: an item put in an empty slot
constexpr uint32_t kMsgGetProducer = 427;    // bifMsgProducer_s: the producer answered
constexpr uint32_t kMsgPauseProduce = 435;   // arg 0 paused

constexpr int32_t kWaterDangerWilt = 3;
constexpr float kMaturedValue = 0.1f;  // 0x8215C720

// Every item of the producer told to pause (1) or unpause (0).
void PauseItems(support::supportPinataAvatarProducePoint_s* producer, uint32_t pause) {
  for (int32_t index = 0; index < producer->activeCount; ++index) {
    avatar::avatarInst_s* item = producer->points[index].avatar;
    if (item != nullptr) {
      support::supportPinataMsg_Send_PauseProduce(&item->objectInstance, pause);
    }
  }
}

// One more pause, every item told.
void PauseProducer(support::supportPinataAvatarProducePoint_s* producer) {
  ++producer->pausedRefCount;
  PauseItems(producer, 1);
}

// The message passed to each item of the producer (no item is skipped, as in the original).
void EchoToItems(support::supportPinataAvatarProducePoint_s* producer, obj::objMsg_s* msg) {
  for (int32_t index = 0; index < producer->activeCount; ++index) {
    avatar::avatarInst_s* item = producer->points[index].avatar;
    SendObjMessage(item != nullptr ? &item->objectInstance : nullptr, msg);
  }
}

}  // namespace

// bifPartProdPoint_meGetSize(size): the produce point's instance and parameter sizes (168 and 216 bytes on the guest).
void bifPartProdPoint_meGetSize(obj::objSizeInfo_s* size) {
  size->instance = sizeof(bifPartProdPointInst_s);
  size->parameters = sizeof(bifPartProdPointParams_s);
}
DETIP_NATIVE(sub_822BB3B0, bifPartProdPoint_meGetSize);

// bifPartProdPointClassFuncGet(): the produce point's function table, filled on the first call.
obj::objFunc_s* bifPartProdPointClassFuncGet() {
  return ClassFuncGet(ProdPointFuncTable(), bifPartProdPointClassFuncInit);
}
DETIP_NATIVE(sub_822BB3C8, bifPartProdPointClassFuncGet);

// bifPartProdPointClassFuncInit(): the part's table with the produce point's slots over it (its create net sync sets
// the net module's, as the guest fills them).
void bifPartProdPointClassFuncInit() {
  bifPartFunc_s* funcs = ProdPointFuncTable().funcs;
  bifPartClassFuncInit(funcs);
  funcs->__objFunc.getSize = bifPartProdPoint_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = Destruct;
  funcs->__objFunc.message = Message;
  funcs->tick = bifPartProdPoint_meInstTick;
  funcs->stateRestore = _bifPartProdPointInstStateRestore;
  funcs->stateDump = _bifPartProdPointInstStateDump;
  net::netSyncBifSetClassCreateNetSync(&funcs->__objFunc, 96, {net::_netSyncBifProdPointPackCreate, net::_netSyncBifProdPointUnpackCreate, net::_netSyncBifProdPointGetCreateSize, net::_netSyncBifProdPointCreateExecute}, {net::_netSyncBifDOV1ProdPointPackCreate, net::_netSyncBifDOV1ProdPointUnpackCreate, net::_netSyncBifDOV1ProdPointGetCreateSize, net::_netSyncBifDOV2ProdPointCreateExecute}, {net::_netSyncBifDOV2ProdPointPackCreate, net::_netSyncBifDOV2ProdPointUnpackCreate, net::_netSyncBifDOV2ProdPointGetCreateSize, net::_netSyncBifDOV2ProdPointCreateExecute});
}
DETIP_NATIVE(sub_822BB428, bifPartProdPointClassFuncInit);

// bifPartProdPoint_meInstConstruct(part, params, fromStream): the producer allocated with the params' times (its time
// kept between 0 and their sum); a new part takes its immaturity time and value and becomes immature. Returns 1.
int32_t bifPartProdPoint_meInstConstruct(bifPartProdPointInst_s* part, const bifPartProdPointParams_s* params, int32_t fromStream) {
  support::supportPinataAvatarProducePoint_s* producer = support::supportPinataAvatarProducePointAlloc(part->__bifPart.owner, params->kind, params->locatorId);
  part->producer = producer;
  const float timeB = params->timeB;
  const float time = producer->delayTimer;
  const float timeA = params->timeA;
  producer->growthDuration = timeA;
  producer->delayDuration = timeB;
  const float total = timeA + timeB;
  producer->delayTimer = std::min(std::max(0.0f, time), total);
  if (fromStream != 0) {
    return 1;
  }
  part->immaturityTimer = params->immaturityTime;
  part->value = params->value;
  part->mode = 0;
  bifPartProdPointSetMode(part, kProdPointModeImmature);
  return 1;
}
DETIP_NATIVE(sub_822BB558, bifPartProdPoint_meInstConstruct);

// bifPartProdPoint_meInstDestruct(part): the producer's bundles freed, each item told it is removed and each patch up
// task cancelled, and the producer freed.
void bifPartProdPoint_meInstDestruct(bifPartProdPointInst_s* part) {
  support::supportPinataAvatarProducePoint_s* producer = part->producer;
  if (producer == nullptr) {
    return;
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&producer->bundles.unit);
  for (int32_t index = 0; index < producer->locatorCount; ++index) {
    support::supportPinataAvatarProducePt_s& slot = producer->points[index];
    avatar::avatarInst_s* item = slot.avatar;
    if (item != nullptr) {
      bifMsg_s msg;
      MsgInit(&msg, kMsgItemRemoved);
      msg.value.u = 0;
      SendObjMessage(&item->objectInstance, &msg);
      slot.avatar = nullptr;
      --producer->activeCount;
    }
    game::gameIdPatchupTask_s* task = slot.task;
    if (task != nullptr) {
      game::gameIdPatchupCancelTask(task);
      slot.task = nullptr;
    }
  }
  gl::glMemFree(producer);
  part->producer = nullptr;
}
DETIP_NATIVE(sub_822BB5F8, bifPartProdPoint_meInstDestruct);

// bifPartProdPoint_meInstTick(part): on the host, a mature part counts its immaturity time down and then follows its
// owner's mood (happy or unhappy); a producer that is spent sets the spent mode.
void bifPartProdPoint_meInstTick(bifPartInst_s* inst) {
  if (IsClient()) {
    return;
  }
  bifPartProdPointInst_s* part = AsPart<bifPartProdPointInst_s>(inst);
  avatar::avatarInst_s* owner = inst->owner;
  const int32_t mode = part->mode;
  if (mode == kProdPointModeMature) {
    const float timer = part->immaturityTimer;
    bool ready = !(timer > 0.0f);
    if (!ready && WordIsSet(part->immaturityTimer)) {
      const float left = CountDown(timer, TickTime(owner));
      part->immaturityTimer = left;
      ready = left == 0.0f;
    }
    if (ready) {
      const bool happy = support::supportPinataMsg_Send_IsHappy(inst->owner) != 0;
      bifPartProdPointSetMode(part, happy ? kProdPointModeHappy : kProdPointModeUnhappy);
    }
  } else if (mode == kProdPointModeHappy) {
    if (support::supportPinataMsg_Send_IsHappy(owner) == 0) {
      bifPartProdPointSetMode(part, kProdPointModeUnhappy);
    }
  } else if (mode == kProdPointModeUnhappy) {
    if (support::supportPinataMsg_Send_IsHappy(owner) != 0) {
      bifPartProdPointSetMode(part, kProdPointModeHappy);
    }
  }
  support::supportPinataAvatarProducePoint_s* producer = part->producer;
  if (producer != nullptr && support::supportPinataAvatarProducePointTick(producer) == 0) {
    bifPartProdPointSetMode(part, kProdPointModeSpent);
  }
}
DETIP_NATIVE(sub_822BB6B8, bifPartProdPoint_meInstTick);

// bifPartProdPoint_meInstMessage(part, msg): growth, mood, removal and the producer's item messages (counted, echoed to
// the items, put in a slot, paused); the rest go to the part's own handler.
void bifPartProdPoint_meInstMessage(bifPartInst_s* inst, obj::objMsg_s* header) {
  bifPartProdPointInst_s* part = AsPart<bifPartProdPointInst_s>(inst);
  bifMsg_s* msg = AsBifMsg(header);
  support::supportPinataAvatarProducePoint_s* producer = part->producer;
  switch (header->id) {
    case kMsgRemoved:
      bifPartProdPointSetMode(part, kProdPointModeRemoved);
      return;
    case kMsgSceneInsert:
      producer->uid = inst->uid;
      return;
    case kMsgPartStunted:
      if (inst->isFullyGrown == 0 && inst->isStunted == 0) {
        bifPartProdPointSetMode(part, kProdPointModeStunted);
      }
      return;
    case kMsgStageReached:
    case kMsgSetFullyGrown:
      bifPartProdPointSetMode(part, kProdPointModeMature);
      return;
    case kMsgCount: {
      ++msg->arg[0].u;
      const int32_t mode = part->mode;
      if (mode == kProdPointModeHappy || mode == kProdPointModeMature) {
        ++msg->arg[1].u;
      } else if (mode == kProdPointModeUnhappy) {
        msg->arg[1].u += static_cast<uint32_t>(part->producer->activeCount);
      }
      return;
    }
    case kMsgWaterDanger:
      if (msg->arg[0].i != kWaterDangerWilt) {
        return;
      }
      [[fallthrough]];
    case kMsgWilt:
      if (part->mode == kProdPointModeUnhappy) {
        bifPartProdPointSetMode(part, kProdPointModeHappy);
      }
      part->producer->shouldFinish = 1;
      return;
    case kMsgKnockOff:
      EchoToItems(producer, header);
      producer->delayTimer = producer->delayDuration;
      return;
    case kMsgFallNext:
      EchoToItems(producer, header);
      return;
    case kMsgAttach: {
      const bifMsgProducer_s* attach = AsMsg<bifMsgProducer_s>(header);
      if (attach->uid == inst->uid) {
        support::supportPinataAvatarProducePointPutItemInEmptySlot(producer, static_cast<avatar::avatarInst_s*>(attach->item.get()), 0);
      }
      return;
    }
    case kMsgGetProducer: {
      bifMsgProducer_s* get = AsMsg<bifMsgProducer_s>(header);
      if (get->uid == inst->uid) {
        get->item = producer;
      }
      return;
    }
    case kMsgPauseProduce:
      support::supportPinataAvatarProducePointSetPause(producer, header, msg->arg[0].u);
      return;
    default:
      bifPartInstMessage(inst, header);
      return;
  }
}
DETIP_NATIVE(sub_822BB7C0, bifPartProdPoint_meInstMessage);

// bifPartProdPointSetMode(part, mode): a new mode (1 to 7) and what it does: immature and removed pause the producer
// once more, happy takes a pause back, the first unhappy one pauses, mature adds the part's value to the owner and
// tells it the part matured (with its growth stage, unless negative), stunted tells the owner, spent pauses and tells
// the owner.
void bifPartProdPointSetMode(bifPartProdPointInst_s* part, int32_t mode) {
  if (part->mode == mode) {
    return;
  }
  bifPartInst_s* inst = &part->__bifPart;
  avatar::avatarInst_s* owner = inst->owner;
  part->mode = mode;
  switch (mode) {
    case kProdPointModeImmature:
    case kProdPointModeRemoved:
      PauseProducer(part->producer);
      return;
    case kProdPointModeMature: {
      const int32_t growthStage = inst->growthStage;
      support::supportPinataMsg_Send_AddToOwnersValue(owner, part->value);
      _bifPartInstNotifyOwnerIsFullyGrown(inst);
      if (growthStage < 0) {
        return;
      }
      const uint32_t uid = inst->uid;
      bifMsg_s msg;
      MsgInit(&msg, kMsgMatured);
      msg.value.u = uid;
      msg.growthStage.i = growthStage;
      msg.pass = 1;
      msg.arg[0].f = kMaturedValue;
      SendObjMessage(owner, &msg);
      return;
    }
    case kProdPointModeHappy: {
      support::supportPinataAvatarProducePoint_s* producer = part->producer;
      const int32_t pauses = producer->pausedRefCount;
      if (pauses <= 0) {
        return;
      }
      producer->pausedRefCount = pauses - 1;
      PauseItems(producer, 0);
      return;
    }
    case kProdPointModeUnhappy: {
      support::supportPinataAvatarProducePoint_s* producer = part->producer;
      const int32_t pauses = producer->pausedRefCount;
      if (pauses > 0) {
        return;
      }
      producer->pausedRefCount = pauses + 1;
      PauseItems(producer, 1);
      return;
    }
    case kProdPointModeStunted:
      _bifPartInstNotifyOwnerIsStunted(inst);
      return;
    case kProdPointModeSpent: {
      PauseProducer(part->producer);
      bifMsg_s msg;
      MsgInit(&msg, kMsgSpent);
      SendObjMessage(owner, &msg);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_822BBA80, bifPartProdPointSetMode);

// bifPartProdPointInst_Serialise(stream, part): a produce point (168 bytes): mode (its result not kept),
// immaturityTimer, its producer (a read that finds none clears it; the end's result not checked) and value. Always 1.
int32_t bifPartProdPointInst_Serialise(serialise::serialiseStream_s* stream, bifPartProdPointInst_s* part) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifPartProdPointInst_s)));
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWFloat(stream, &part->immaturityTimer, "immaturityTimer");
  if (serialiseStreamRW_BeginStructureX(stream, part->producer.get(), "producer", kNodeBifProducer, 1) != 0) {
    support::supportPinataAvatarProducePoint_Serialise(stream, part->producer);
    serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == kStreamRead) {
    part->producer = nullptr;
  }
  RWInt(stream, &part->value, "value");
  return 1;
}
DETIP_NATIVE(sub_822BBD40, bifPartProdPointInst_Serialise);

}  // namespace detip::native::bif
