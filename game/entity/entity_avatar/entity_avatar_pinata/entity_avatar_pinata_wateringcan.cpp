// entity_avatar_pinata_wateringcan, native: the watering can: its class, its dose and target, its tick through its
// pour modes, its messages, its drawing (the water container's, else the pinata avatar's), the darkened ground where it
// pours, its interface, and its save (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_wateringcan.cpp).

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_wateringcan.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_watercontainer.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_wateringcan_pending.h"
#include "game/fx/fx.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

constexpr int32_t kDefIdWateringCan = 47;

// The messages the can handles.
constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgToolListAdd = 163;
constexpr uint32_t kMsgPour = 270;
constexpr uint32_t kMsgPourOut = 271;
constexpr uint32_t kMsgIsPouring = 272;
constexpr uint32_t kMsgPickup = 276;
constexpr uint32_t kMsgPutDown = 279;
constexpr uint32_t kMsgActionExecute = 295;
constexpr uint32_t kMsgGetMode = 310;
constexpr uint32_t kMsgSetMode = 311;
constexpr uint32_t kMsgStopWatering = 313;
constexpr uint32_t kMsgStopWateringIfAsked = 660;
constexpr uint32_t kMsgSetParentCursor = 631;
constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kMsgWatered = 264;

// 310 and 311: the mode and whether the can took the message.
struct ModeMsg {
  obj::objMsg_s head;
  int32_t mode;
  uint32_t handled;
};

// 272: whether the can pours, and a float it clears.
struct IsPouringMsg {
  obj::objMsg_s head;
  uint32_t pouring;
  float value;
};

// 660: the word at +12 says whether to stop.
struct StopIfAskedMsg {
  obj::objMsg_s head;
  uint32_t unknown_04[2];
  uint32_t stop;
};

// 631: the cursor that holds the can.
struct ParentCursorMsg {
  obj::objMsg_s head;
  Ptr<cursor::cursorInst_s> cursor;
};

// 264 as the can sends it: where the water falls, its reach, its kind, the player and the cursor watering (the
// plants read it as entity_avatar_pinata_bifplant_message.cpp's WaterMsg).
struct WaterMsg {
  obj::objMsg_s head;
  ml::mlVec pos;
  float range;
  uint32_t kind;
  Ptr<player::playerInst_s> player;
  Ptr<cursor::cursorInst_s> cursor;
};

constexpr uint32_t kActionUse = 3;
constexpr uint32_t kActionSlot = 2;
constexpr uint32_t kActionPour = 29;
constexpr uint32_t kActionStop = 30;
constexpr uint32_t kActionNone = 220;  // what the action switch sees without an action

constexpr uint32_t kAnimEventCursorTarget = 72;  // the event that pours the can

constexpr float kTargetRadius = 5.0f;                             // 0x820E6E90
constexpr float kDarkenBelow = -2.5f;                             // 0x82161A78: the height above which the ground darkens
constexpr float kPoleHeight = 10.0f;                              // 0x8210A9EC + 8
constexpr float kJustPassed = std::bit_cast<float>(0x3F7FBE77u);  // 0x821618F8: 0.999 of the cycle

// The mixer's first stream's controller paused once more (`step` 1) or once less (255), the mixer marked changed.
void StepPause(avatarInst_s* can, uint8_t step) {
  anim::animMixer_s* mixer = can->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  anim::animCtrl_s* ctrl = mixer->streamUnits.get()[0].anCtrl;
  if (ctrl != nullptr) {
    ctrl->paused = static_cast<uint8_t>(ctrl->paused + step);
  }
  mixer->dirty = 1;
  mixer->blendThresholdIsDirty = 1;
}

// The water callback told of the can's water: (can, current, max, a, data).
void NotifyWater(avatarInst_s* can, uint32_t a) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  entityAvatarPinataWateringCanWaterFunc callback = part->waterCallback;
  if (callback != nullptr) {
    callback(can, part->dose.current, part->dose.max, a, part->waterCallbackData);
  }
}

// One dose poured out of a can that is not infinite and holds water, the water callback told.
void UseDose(avatarInst_s* can) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  if (part->dose.infinite != 0 || part->dose.current == 0) {
    return;
  }
  --part->dose.current;
  NotifyWater(can, 0);
}

bool AnimAtEnd(avatarInst_s* can) {
  return avatar::avatarAnimIsStreamAtEnd(can, 0) != 0;
}

// While pouring: the share of water left follows the pour animation (unless infinite), and the ground darkens once
// (`second` for the second pour) while the can starts watering; it may darken again once watering stops.
void TickPouring(avatarInst_s* can, uint32_t second) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  if (part->dose.infinite == 0) {
    const float cycle = avatar::avatarAnimGetStreamCycle(can);
    part->dose.percentageOfCurrent = 1.0f - cycle;
  }
  if (part->startWatering == 0) {
    part->doneDarkeningGround = 0;
    return;
  }
  if (part->doneDarkeningGround != 0) {
    return;
  }
  meDarkenGround(can, second);
  part->doneDarkeningGround = 1;
}

// Watering stopped: mode 8, and the stop callback called with its context.
void StopWatering(avatarInst_s* can) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  part->stopWatering = 0;
  entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePourOutOfAgain);
  entityAvatarPinataWateringCanStopFunc callback = part->stopCallback;
  if (callback != nullptr) {
    callback(can, part->callbackContext);
  }
}

// Mode 1: an empty can refills by its refill rate; each dose refilled restarts the timer, updates the interface and
// tells the water callback (with the infinite flag).
void TickRefill(avatarInst_s* can) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  const uint32_t water = part->dose.current;
  const uint32_t max = part->dose.max;
  if (max <= water) {
    return;
  }
  const float timer = part->dose.refillTimer - can->_timer.secs;
  const float rate = part->dose.refillRate;
  part->dose.refillTimer = timer;
  part->dose.percentageOfCurrent = 1.0f - timer / rate;
  if (timer > 0.0f) {
    return;
  }
  part->dose.refillTimer = rate;
  part->dose.current = water + 1;
  part->dose.percentageOfCurrent = max == water + 1 ? 1.0f : 0.0f;
  entityAvatarPinataWateringCan_meUpdateInterface(can);
  NotifyWater(can, part->dose.infinite);
}

// Message 11 from the pour's event (72): the watering message (264) sent to everything the pour's pole meets at the
// target, with the target, its radius, the dose kind, the cursor's player and the cursor; the can starts watering.
void PourOnTarget(avatarInst_s* can) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  cursor::cursorInst_s* cursor = part->parentCursor;
  player::playerInst_s* player = player::playerInstGetFromKey(cursor::cursorInstGetOwnerKey(cursor));
  garden::gardenMain_s* garden = avatar_support::PinataAvatarOf(can)->juice.garden;
  const uint32_t doseKind = part->dose.type;
  const float radius = part->target.area;
  WaterMsg msg{};
  obj::objMsgInit(&msg.head, kMsgWatered);
  msg.kind = doseKind;
  msg.player = player;
  msg.range = radius;
  msg.cursor = cursor;
  msg.pos = part->target.pos;
  scene::sceneObjMsgSendToAllIntersectingPole(garden::gardenMainGetScene(garden), &msg.head, &part->target.pos, kPoleHeight, 0.0f, radius);
  part->startWatering = 1;
}

// A member structure the can saves without checking its end: only a failed begin fails it (the read clearing `size`
// bytes of it).
template <typename T, typename Body>
void SerialiseSubStructure(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t size, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, 0) != 0) {
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, member, size);
}

constexpr uint32_t kNodeSubStructure = 19;
constexpr uint32_t kNodeAidText = 1001;

// An asset id's text saved as a member structure (node 1001, its address registered) through assetIdText_Serialise;
// a failed begin or end fails it.
void SerialiseTexture(serialise::serialiseStream_s* stream, char* texture, const char* name) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, texture, name, kNodeAidText, 1) != 0) {
    audio::assetIdText_Serialise(stream, texture);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, texture, kWateringCanTextureSize);
}

int32_t ConstructSlot(obj::objInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataWateringCan_meInstConstruct(avatar_support::AsAvatar(inst), params));
}

void TickSlot(avatarInst_s* can) {
  entityAvatarPinataWateringCan_meInstTick(can);
}

}  // namespace

// entityAvatarPinataWateringCan_meGetSize(sizeInfo): a watering can's instance and parameter sizes (4000 and 744 bytes
// on the guest).
void entityAvatarPinataWateringCan_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataWateringCanInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataWateringCanParams_s>();
}
DETIP_NATIVE(sub_8237C038, entityAvatarPinataWateringCan_meGetSize);

// entityAvatarPinataWateringCanClassFuncGet(): the watering can's function table, the pinata avatar's with the can's
// own functions over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataWateringCanClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataWateringCanInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarClassFuncInit(table.funcs);
    obj::objFunc_s& objFuncs = table.funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataWateringCan_meGetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataWateringCan_meInstDestruct>;
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataWateringCan_meInstMessage>;
    table.funcs->avatar.tickX = TickSlot;
    table.funcs->avatar.draw = entityAvatarPinataWateringCan_meInstDraw;
  });
}
DETIP_NATIVE(sub_8237C050, entityAvatarPinataWateringCanClassFuncGet);

// entityAvatarPinataWateringCan_meInstConstruct(can, params): its dose from the stats of its juice, no target (a radius
// of 5), mode 1, and the texture it darkens the ground with from the params. Returns 1. (Without stats the original
// reads them from guest address 0; a native can always has its stats.)
uint32_t entityAvatarPinataWateringCan_meInstConstruct(avatarInst_s* can, const obj::objParams_s* params) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  const stats::statsAvatarWateringCan_s* stats = WateringCanStats(can);
  part->stopWatering = 0;
  part->startWatering = 0;
  part->moveDelta = stats->pourMoveSpeed;
  part->stopCallback = nullptr;
  part->callbackContext = nullptr;
  part->cursorMoveDelta = 1.0f;
  part->waterCallback = nullptr;
  part->waterCallbackData = nullptr;
  part->dose.type = stats->doseType;
  part->dose.infinite = stats->infiniteWater;
  const uint32_t amount = stats->numDoses;
  part->dose.max = amount;
  part->dose.pourPause = stats->pourPause;
  part->dose.current = amount;
  part->dose.pourPauseTimer = 0.0f;
  part->dose.refillRate = 0.0f;
  part->dose.refillTimer = 0.0f;
  part->dose.percentageOfCurrent = 1.0f;
  part->target.pos = {};
  part->target.area = kTargetRadius;
  entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModeStand);
  libcmt::strncpy_s(part->darkenGroundTexture, kWateringCanTextureSize, WateringCanParamsOf(params)->darkenGroundTexture, kWateringCanTextureSize - 1);
  return 1;
}
DETIP_NATIVE(sub_8237C0E8, entityAvatarPinataWateringCan_meInstConstruct);

// entityAvatarPinataWateringCan_meInstDestruct(can): while watering (modes 3, 6 and 7), its cursor given back its speed.
void entityAvatarPinataWateringCan_meInstDestruct(avatarInst_s* can) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  const int32_t mode = part->mode;
  if (mode != kWateringCanModePour && !(mode > kWateringCanModePourIntoAgain && mode <= kWateringCanModePourPause)) {
    return;
  }
  cursor::cursorInst_s* cursor = part->parentCursor;
  if (cursor == nullptr) {
    return;
  }
  *cursor::cursorInstGetSpeedScale(cursor) = part->cursorMoveDelta;
}
DETIP_NATIVE(sub_8237C1F0, entityAvatarPinataWateringCan_meInstDestruct);

// entityAvatarPinataWateringCan_meInstDraw(can, params): the water container's drawing (its answer), else the pinata
// avatar's.
int32_t entityAvatarPinataWateringCan_meInstDraw(avatarInst_s* can, const scene::sceneObjDrawParams_s* params) {
  int32_t result = 0;
  if (entityAvatarPinataWaterContainerDraw(can, params, &result, 0) == 0) {
    const WaterContainerLiquid liquid(can, params);
    return pinataavatar::pinataavatarInstDraw(can, params);
  }
  return result;
}
DETIP_NATIVE(sub_8237C870, entityAvatarPinataWateringCan_meInstDraw);

// meDarkenGround(can, strong): a darkened ground effect where the can pours (it frees itself), when it has a darken
// texture, the target is above -2.5 and the surface there is not one of 13, 16, 19, 23 and 24.
void meDarkenGround(avatarInst_s* can, uint32_t strong) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  if (std::memcmp(part->darkenGroundTexture, "aid_", 4) != 0) {
    return;
  }
  const uint32_t surface = scene::sceneAStarGetSurfaceTypeAtPosition(&can->scene->aStar, &part->target.pos) & 0xFFu;
  switch (surface) {
    case 13:
    case 16:
    case 19:
    case 23:
    case 24:
      return;
    default:
      break;
  }
  if (!(part->target.pos.y > kDarkenBelow)) {
    return;
  }
  void* memory = Allocate(sizeof(fx::effectPinataDarkenGround));
  if (memory != nullptr) {
    fx::effectPinataDarkenGround__effectPinataDarkenGround(static_cast<fx::effectPinataDarkenGround*>(memory), can->scene, &part->target.pos, part->darkenGroundTexture, strong);
  }
}
DETIP_NATIVE(sub_8237CDB0, meDarkenGround);

// entityAvatarPinataWateringCanInst_Serialise(stream, can): mode, target, dose, stopWatering, startWatering, moveDelta,
// cursorMoveDelta, parentCursor, darkenGroundTexture, doneDarkeningGround, callbackContext.
int32_t entityAvatarPinataWateringCanInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* can) {
  using namespace serialise;
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataWateringCanInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  SerialiseSubStructure(stream, &part->target, "target", kNodeSubStructure, static_cast<uint32_t>(sizeof(part->target)), [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(part->target)));
    RWStructure(stream, &part->target.pos, "pos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
    RWFloat(stream, &part->target.area, "area");
  });
  SerialiseSubStructure(stream, &part->dose, "dose", kNodeSubStructure, static_cast<uint32_t>(sizeof(part->dose)), [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(part->dose)));
    RWIntLeaveSuccess(stream, &part->dose.type, "type");
    RWInt(stream, &part->dose.max, "max");
    RWInt(stream, &part->dose.current, "current");
    RWFloat(stream, &part->dose.percentageOfCurrent, "percentageOfCurrent");
    RWFloat(stream, &part->dose.refillRate, "refillRate");
    RWFloat(stream, &part->dose.refillTimer, "refillTimer");
    RWFloat(stream, &part->dose.pourPause, "pourPause");
    RWFloat(stream, &part->dose.pourPauseTimer, "pourPauseTimer");
    RWBool(stream, &part->dose.infinite, "infinite");
  });
  RWBool(stream, &part->stopWatering, "stopWatering");
  RWBool(stream, &part->startWatering, "startWatering");
  RWFloat(stream, &part->moveDelta, "moveDelta");
  RWFloat(stream, &part->cursorMoveDelta, "cursorMoveDelta");
  RWPointer(stream, &part->parentCursor, "parentCursor");
  SerialiseTexture(stream, part->darkenGroundTexture, "darkenGroundTexture");
  RWBool(stream, &part->doneDarkeningGround, "doneDarkeningGround");
  RWPointer(stream, &part->callbackContext, "callbackContext");
  return 1;
}
DETIP_NATIVE(sub_8237CE88, entityAvatarPinataWateringCanInst_Serialise);

// entityAvatarPinataWateringCan_meInstTick(can): mode 1 refills; the pour into and out of modes move on once their
// animation ends; pouring modes move on as the pour passes its cycle (the second pour using a dose, or stopping when
// asked) while the water share follows the pour; the pause between pours (7) counts down; then the can ticks as a
// pinata avatar.
void entityAvatarPinataWateringCan_meInstTick(avatarInst_s* can) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  switch (part->mode) {
    case kWateringCanModeStand:
      TickRefill(can);
      break;
    case kWateringCanModePourInto:
      if (AnimAtEnd(can)) {
        entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePour);
      }
      break;
    case kWateringCanModePour:
      if (avatar::avatarAnimHasStreamJustPassedCycle(can, 0, kJustPassed) != 0) {
        entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePourOutOf);
      } else {
        TickPouring(can, 0);
      }
      break;
    case kWateringCanModePourIntoAgain:
      if (AnimAtEnd(can)) {
        entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePourAgain);
      }
      break;
    case kWateringCanModePourAgain:
      if (avatar::avatarAnimHasStreamJustPassedCycle(can, 0, kJustPassed) == 0) {
        TickPouring(can, 1);
      } else if (part->stopWatering != 0) {
        StopWatering(can);
      } else if (part->dose.infinite == 0 && part->dose.current == 0) {
        entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePourOutOfAgain);
      } else {
        UseDose(can);
        entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePourPause);
      }
      break;
    case kWateringCanModePourPause: {
      if (part->stopWatering != 0) {
        StopWatering(can);
        break;
      }
      const float timer = part->dose.pourPauseTimer - can->_timer.secs;
      part->dose.pourPauseTimer = timer;
      if (!(timer > 0.0f)) {
        part->doneDarkeningGround = 0;
        entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePourAgain);
      }
      break;
    }
    case kWateringCanModePourOutOf:
    case kWateringCanModePourOutOfAgain:
    case kWateringCanModePickup:
      if (AnimAtEnd(can)) {
        entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModeStand);
      }
      break;
    case kWateringCanModePutDown:
      if (AnimAtEnd(can)) {
        entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModeOnFloor);
      }
      break;
    default:
      break;
  }
  pinataavatar::pinataavatarInstTick(can);
}
DETIP_NATIVE(sub_8237C228, entityAvatarPinataWateringCan_meInstTick);

// entityAvatarPinataWateringCan_meInstMessage(can, msg): pouring started by the pour's event (11), the tool list told of
// the can (163), the can poured (270), poured out (271), asked whether it pours (272), picked up (276) and put down
// (279); the action executed (295: pour 27, pour out 28, pour again 29, stop watering 30), its mode asked (310) and set
// (311), watering stopped (313, and 660 when asked) while pouring again, and its parent cursor set (631). Then the
// pinata avatar's handler, whose answer it returns (the original returns nothing of its own).
uint32_t entityAvatarPinataWateringCan_meInstMessage(avatarInst_s* can, obj::objMsg_s* msg) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  switch (msg->id) {
    case kMsgAnimEvent:
      if (reinterpret_cast<const support::supportPinataMsgAnimationEvent_s*>(msg)->event->eventId == kAnimEventCursorTarget) {
        PourOnTarget(can);
      }
      break;
    case kMsgToolListAdd: {
      const cursor::cursorTool_s* tool = cursor::cursorInstGetToolSlot(part->parentCursor)->get();
      cursor::cursorTarget_s* list = cursor::cursorInstGetTarget(cursor::cursorToolGetOwner(tool));
      if (list != nullptr) {
        cursor::cursorTargetToolListAddAvatar(list, cursor::cursorToolGetAvatar(tool));
      }
      break;
    }
    case kMsgPour:
      entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePourInto);
      break;
    case kMsgPourOut:
      entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePourOutOf);
      break;
    case kMsgIsPouring: {
      auto* query = reinterpret_cast<IsPouringMsg*>(msg);
      const int32_t mode = part->mode;
      query->pouring = mode >= kWateringCanModePourInto && mode <= kWateringCanModePourOutOfAgain ? 1u : 0u;
      query->value = 0.0f;
      break;
    }
    case kMsgPickup:
      entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePickup);
      break;
    case kMsgPutDown:
      entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePutDown);
      break;
    case kMsgActionExecute: {
      auto* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
      const support::supportPinataActionExec_s* exec = action->action;
      switch (exec != nullptr ? exec->action : kActionNone) {
        case 27:
          entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePourInto);
          action->answer = 1;
          break;
        case 28:
          entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePourOutOf);
          action->answer = 1;
          break;
        case 29:
          entityAvatarPinataWateringCan_meSetMode(can, kWateringCanModePourIntoAgain);
          action->answer = 1;
          break;
        case 30:
          part->stopWatering = 1;
          entityAvatarPinataWateringCan_meUpdateInterface(can);
          action->answer = 1;
          break;
        default:
          break;
      }
      break;
    }
    case kMsgGetMode: {
      auto* mode = reinterpret_cast<ModeMsg*>(msg);
      mode->handled = 1;
      mode->mode = part->mode;
      break;
    }
    case kMsgSetMode: {
      auto* mode = reinterpret_cast<ModeMsg*>(msg);
      mode->handled = 1;
      entityAvatarPinataWateringCan_meSetMode(can, mode->mode);
      break;
    }
    case kMsgStopWateringIfAsked:
      if (reinterpret_cast<StopIfAskedMsg*>(msg)->stop == 0) {
        break;
      }
      [[fallthrough]];
    case kMsgStopWatering: {
      const int32_t mode = part->mode;
      if (mode >= kWateringCanModePourIntoAgain && mode <= kWateringCanModePourPause) {
        part->stopWatering = 1;
        entityAvatarPinataWateringCan_meUpdateInterface(can);
      }
      break;
    }
    case kMsgSetParentCursor:
      part->parentCursor = reinterpret_cast<ParentCursorMsg*>(msg)->cursor;
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(can, msg);
}
DETIP_NATIVE(sub_8237C588, entityAvatarPinataWateringCan_meInstMessage);

// entityAvatarPinataWateringCan_meSetMode(can, mode): the can into a new mode (marked dirty on its own box): leaving
// the pause clears its timer and unpauses the animation. Mode 1 stands with a full refill timer; 2 and 5 pour in (using
// a dose); 3 and 6 pour (unless coming from the pause), the parent cursor taking the can's move delta and the pour at
// its stats' speed; 4 and 8 pour out, the cursor's speed put back; 7 pauses with its pause timer; 9 to 11 pick up, put
// down and lie on the floor. The interface is updated after, and its answer returned (the object id test's when the
// mode is unchanged).
uint32_t entityAvatarPinataWateringCan_meSetMode(avatarInst_s* can, int32_t mode) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  const obj::gameIdComplete_s& id = can->objectInstance._id.complete;
  const uint32_t local = obj::objIdIsLocal(id.key, id.save);
  if (static_cast<int8_t>(local) == -1) {
    can->objectInstance._netsync.actualDirtyFlags |= 0x200u;
  }
  const int32_t current = part->mode;
  if (current == mode) {
    return local;
  }
  if (current == kWateringCanModePourPause) {
    part->dose.pourPauseTimer = 0.0f;
    StepPause(can, 255);
  }
  part->mode = mode;
  switch (mode) {
    case kWateringCanModeStand:
      part->dose.refillTimer = part->dose.refillRate;
      avatar::PlayAnim(can, "stand1");
      break;
    case kWateringCanModePourInto:
    case kWateringCanModePourIntoAgain:
      UseDose(can);
      part->stopWatering = 0;
      avatar::PlayAnim(can, "pourinto");
      break;
    case kWateringCanModePour:
    case kWateringCanModePourAgain: {
      if (current == kWateringCanModePourPause) {
        break;
      }
      cursor::cursorInst_s* cursor = part->parentCursor;
      if (cursor != nullptr) {
        float* speed = cursor::cursorInstGetSpeedScale(cursor);
        part->cursorMoveDelta = *speed;
        *speed = part->moveDelta;
      }
      avatar::PlayAnim(can, "pour");
      const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(can);
      const stats::statsAvatarWateringCan_s* stats = WateringCanStats(can);
      anim::animMixer_s* mixer = can->_anim.mixer;
      if (mixer != nullptr) {
        // Retail quirk: without stats the pour speed is read from guest address 844; a native can always has stats.
        const float time = stats->pourSpeed * cycle;
        avatar::animMixerSetStreamCycleTime(mixer, 0, time);
      }
      break;
    }
    case kWateringCanModePourOutOf:
    case kWateringCanModePourOutOfAgain: {
      cursor::cursorInst_s* cursor = part->parentCursor;
      if (cursor != nullptr) {
        *cursor::cursorInstGetSpeedScale(cursor) = part->cursorMoveDelta;
      }
      avatar::PlayAnim(can, "pouroutof");
      part->startWatering = 0;
      break;
    }
    case kWateringCanModePourPause:
      part->dose.pourPauseTimer = part->dose.pourPause;
      StepPause(can, 1);
      break;
    case kWateringCanModePickup:
      avatar::PlayAnim(can, "pickup");
      break;
    case kWateringCanModePutDown:
      avatar::PlayAnim(can, "putdown");
      break;
    case kWateringCanModeOnFloor:
      avatar::PlayAnim(can, "onfloor");
      break;
    default:
      break;
  }
  return entityAvatarPinataWateringCan_meUpdateInterface(can);
}
DETIP_NATIVE(sub_8237C8D0, entityAvatarPinataWateringCan_meSetMode);

// meUpdateInterface (the watering can's)(can): the can's use action (3, slot 2) and abilities for its mode: pouring
// (action 29) or stopping (30), ability 27 and 30 while it holds water, 29 while it holds more than one dose (or any
// with its infinite flag), 16 and 82 in most modes. The action is asked of the can (message 296) and changed when it
// differs. Returns the last ability message's answer, which the can's set mode returns.
uint32_t entityAvatarPinataWateringCan_meUpdateInterface(avatarInst_s* can) {
  entityAvatarPinataWateringCanInst_s* part = WateringCanOf(can);
  uint32_t action[4] = {};
  support::supportPinataMsgActionQuery_s query{};
  obj::objMsgInit(&query.head, kMsgActionQuery);
  query.answer = 0;
  query.group = kActionUse;
  query.slot = kActionSlot;
  query.action = action;
  obj::objInstSendMsg(avatar_support::AsObj(can), &query.head);
  uint32_t use = 0;       // ability 27
  uint32_t pourMore = 0;  // ability 29
  uint32_t stop = 0;      // ability 30
  uint32_t handling = 1;  // abilities 16 and 82
  uint32_t wanted = kActionPour;
  switch (part->mode) {
    case kWateringCanModePourInto:
    case kWateringCanModePour:
      handling = 0;
      break;
    case kWateringCanModePourIntoAgain:
      wanted = kActionStop;
      handling = 0;
      break;
    case kWateringCanModePourAgain:
    case kWateringCanModePourPause:
      wanted = kActionStop;
      stop = part->stopWatering == 0 ? 1u : 0u;
      break;
    case kWateringCanModePickup:
    case kWateringCanModePutDown:
    case kWateringCanModeOnFloor:
      break;
    default: {
      const uint32_t water = part->dose.current;
      if (water != 0) {
        use = 1;
        stop = 1;
        if (water > 1 || part->dose.infinite != 0) {
          pourMore = 1;
        }
      }
      break;
    }
  }
  if (static_cast<int32_t>(action[0]) != static_cast<int32_t>(wanted)) {
    action[0] = wanted;
    action[3] = 1;
    support::supportPinataMsg_Send_ActionModify(can, kActionUse, kActionSlot, action);
  }
  support::supportPinataMsg_Send_AbilityModify(can, 27, use);
  support::supportPinataMsg_Send_AbilityModify(can, 29, pourMore);
  support::supportPinataMsg_Send_AbilityModify(can, 30, stop);
  support::supportPinataMsg_Send_AbilityModify(can, 16, handling);
  return support::supportPinataMsg_Send_AbilityModify(can, 82, handling);
}
DETIP_NATIVE(sub_8237CC00, entityAvatarPinataWateringCan_meUpdateInterface);

// The can's class getter put on the native object factory, and its _Serialise on its node type (native only).
void entityAvatarPinataWateringCanInstall() {
  obj::objDefSetClassFuncGet(kDefIdWateringCan, entityAvatarPinataWateringCanClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(10000 + kDefIdWateringCan), serialise::SerialiseFuncOf<avatarInst_s, entityAvatarPinataWateringCanInst_Serialise>);
}

}  // namespace detip::native::entity
