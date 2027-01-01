// entity_strategy_pincam, native: the pincam's strategy class (the camera actor's strategy): its class table, its
// instance, its save, and the camera messages that start the pincam strategies.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_eat.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/fx/fx.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control_types.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The pincam strategies the camera messages start.
constexpr uint32_t kStrategyFollow = 1018;
constexpr uint32_t kStrategyBlurred = 1021;
constexpr uint32_t kStrategyShot = 1016;
constexpr uint32_t kStrategyFrameTwo = 1024;
constexpr uint32_t kStrategyFrame = 1015;
constexpr uint32_t kStrategyHeightA = 1023;
constexpr uint32_t kStrategyHeightB = 1014;
constexpr uint32_t kStrategyBlendTo = 1017;
constexpr uint32_t kStrategyShotFloats = 1022;
constexpr uint32_t kStrategyLookAt = 1020;

// The camera reset a scene insert applies (0x83D1B97C).
entityPincamCameraReset_s gCameraReset = {};

// The class node types of a save's class structures (10000 and the class id).
constexpr uint32_t kClassNodeTypeBase = 10000;
constexpr uint32_t kNodeTypeV2 = 1012;  // mlV2

constexpr float kBlurHold = 3.0f;       // 0x8212B3DC
constexpr float kBlurStrength = 2.0f;   // 0x820E6F80

// The pincam strategy's function table (0x83EB25A8) and whether it is filled (the byte at 0x83EB265C).
actor::ClassFuncTable<actor::actorStrategyFunc_s>& StrategyFuncs() {
  static actor::ClassFuncTable<actor::actorStrategyFunc_s> table{New<actor::actorStrategyFunc_s>(), false};
  return table;
}

entityStrategyPincamInst_s* AsPincam(obj::objInst_s* inst) {
  return reinterpret_cast<entityStrategyPincamInst_s*>(inst);
}

// The strategy the message asks for: taken at once in a scene, else kept for later. Then the actor strategy's
// handler.
uint32_t StartStrategy(entityStrategyPincamInst_s* inst, obj::objMsg_s* msg, uint32_t strategyId) {
  if (inst->_strategy.actor->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(&inst->_strategy, strategyId);
  } else {
    inst->_strategy.initialStrategyId = strategyId;
  }
  return actor::_actorStrategyMessageHandler(&inst->_strategy, msg);
}

// entityStrategyPincam_meGetSize(sizeInfo): the instance's and the parameters' sizes (232 and 576 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = static_cast<uint32_t>(sizeof(entityStrategyPincamInst_s));
  sizeInfo->parameters = static_cast<uint32_t>(sizeof(actor::actorStrategyParams_s));
}
DETIP_NATIVE(sub_824C1720, meGetSize);

// entityStrategyPincam_meInstConstruct(inst): the pincam strategy starts with its first tick and its destination set
// last tick noted, and no focal avatar.
int32_t meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  entityStrategyPincamInst_s* pincam = AsPincam(inst);
  pincam->firstTick = 1;
  pincam->focalAvatar1 = nullptr;
  pincam->setDestLastTick = 1;
  return 1;
}
DETIP_NATIVE(sub_824C17D8, meInstConstruct);

// entityStrategyPincam_meInstMessage(inst, msg): the camera messages set the pincam's focal avatars, shot, bounds,
// heights, blend and look at point, and start the matching pincam strategy (in a scene at once, else when it is in
// one); the blurred shot also starts a screen blur (held 3, strength 2). A scene insert first passes the message on,
// then applies a pending camera reset, scales the time step by the scene's (0 while the scene is paused) and ticks the
// camera. Messages 50 and 51 stop here; every other one goes to the actor strategy's handler. (The original answers 50
// and 51 with the instance's address and the scene insert with the tick's leftover word, which no sender reads: 0
// here.)
uint32_t meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStrategyPincamInst_s* pincam = AsPincam(inst);
  avatar::avatarInst_s* actor = pincam->_strategy.actor;
  switch (msg->id) {
    case kMsgPincamIgnoredA:
    case kMsgPincamIgnoredB:
      return 0;

    case kMsgPincamSceneInsert: {
      actor::_actorStrategyMessageHandler(&pincam->_strategy, msg);
      const entityPincamCameraReset_s* reset = entityStrategyPincamGetCameraReset();
      if (reset->apply != 0) {
        const ml::mlVec position{reset->position[0], reset->position[1], reset->position[2]};
        const ml::mlRot_s rotation{reset->rotation[0], reset->rotation[1], reset->rotation[2]};
        avatar::avatarPosSet(actor, &position);
        avatar::avatarRotSetPYR(actor, &rotation);
      }
      const scene::sceneTimerWorkspace_s* timer = app::appSceneGetTimer(actor->scene);
      float scale = 0.0f;
      if (!(timer->pauseTimer > 0.0f)) {
        scale = timer->scale * entityStrategyPincamGetDeltaTick();
      }
      auto* funcs = reinterpret_cast<const actor::actorFunc_s*>(actor::AsObj(actor)->func.get());
      actor->_timer.secs = actor->_timer.scalar * scale;
      funcs->tick(actor);
      return 0;
    }

    case kMsgPincamFollow: {
      auto* follow = reinterpret_cast<entityStrategyPincamMsgFollow_s*>(msg);
      pincam->focalAvatar1 = follow->avatar;
      pincam->cameraFlag = follow->flag;
      pincam->blendTimer = follow->blendTimer;
      return StartStrategy(pincam, msg, kStrategyFollow);
    }

    case kMsgPincamBlurred: {
      pincam->focalAvatar1 = reinterpret_cast<entityStrategyPincamMsgAvatar_s*>(msg)->avatar;
      if (actor->scene != nullptr) {
        actor::actorStrategyInstSetStrategyId(&pincam->_strategy, kStrategyBlurred);
      } else {
        pincam->_strategy.initialStrategyId = kStrategyBlurred;
      }
      void* blur = Allocate(sizeof(fx::effectScreenBlur));
      if (blur != nullptr) {
        fx::effectScreenBlur__effectScreenBlur(static_cast<fx::effectScreenBlur*>(blur), actor->scene, 0.0f, kBlurHold, 0, 0, kBlurStrength);
      }
      return actor::_actorStrategyMessageHandler(&pincam->_strategy, msg);
    }

    case kMsgPincamShot: {
      auto* shot = reinterpret_cast<entityStrategyPincamMsgShot_s*>(msg);
      pincam->focalAvatar1 = shot->avatar;
      pincam->focalAvatar2 = shot->avatar2;
      pincam->cameraShot = shot->shot;
      pincam->focalPosition = shot->focalPosition;
      pincam->headBodyBlend = shot->headBodyBlend;
      pincam->timePeriod = shot->timePeriod;
      pincam->distanceScale = shot->distanceScale;
      return StartStrategy(pincam, msg, kStrategyShot);
    }

    case kMsgPincamFrameTwo: {
      auto* frame = reinterpret_cast<entityStrategyPincamMsgFrameTwo_s*>(msg);
      pincam->focalAvatar1 = frame->avatar;
      pincam->focalAvatar2 = frame->avatar2;
      pincam->topLeftBound = frame->topLeftBound;
      pincam->bottomRightBound = frame->bottomRightBound;
      return StartStrategy(pincam, msg, kStrategyFrameTwo);
    }

    case kMsgPincamFrame: {
      auto* frame = reinterpret_cast<entityStrategyPincamMsgFrame_s*>(msg);
      pincam->focalAvatar1 = frame->avatar;
      pincam->topLeftBound = frame->topLeftBound;
      pincam->bottomRightBound = frame->bottomRightBound;
      return StartStrategy(pincam, msg, kStrategyFrame);
    }

    case kMsgPincamHeightA:
    case kMsgPincamHeightB: {
      auto* height = reinterpret_cast<entityStrategyPincamMsgHeight_s*>(msg);
      pincam->focalAvatar1 = height->avatar;
      pincam->adjustHeight = height->adjustHeight;
      return StartStrategy(pincam, msg, msg->id == kMsgPincamHeightA ? kStrategyHeightA : kStrategyHeightB);
    }

    case kMsgPincamBlendTo: {
      auto* blend = reinterpret_cast<entityStrategyPincamMsgBlendTo_s*>(msg);
      pincam->focalAvatar1 = blend->avatar;
      pincam->focalAvatar2 = blend->avatar2;
      pincam->blendTimer = blend->blendTimer;
      return StartStrategy(pincam, msg, kStrategyBlendTo);
    }

    case kMsgPincamShotFloats: {
      auto* floats = reinterpret_cast<entityStrategyPincamMsgShotFloats_s*>(msg);
      for (uint32_t i = 0; i < 6; ++i) {
        pincam->staticPosition[i] = floats->staticPosition[i];
      }
      pincam->cameraFlag = floats->flag;
      return StartStrategy(pincam, msg, kStrategyShotFloats);
    }

    case kMsgPincamLookAt: {
      auto* lookAt = reinterpret_cast<entityStrategyPincamMsgLookAt_s*>(msg);
      pincam->focalAvatar1 = lookAt->avatar;
      pincam->framePoint = lookAt->point;
      pincam->cameraFlag = lookAt->flag;
      return StartStrategy(pincam, msg, kStrategyLookAt);
    }

    default:
      return actor::_actorStrategyMessageHandler(&pincam->_strategy, msg);
  }
}
DETIP_NATIVE(sub_824C17F8, meInstMessage);

// The release slot: nullsub_1 (0x8249E9D0) on the guest.
void NullRelease([[maybe_unused]] actor::actorStrategyInst_s* strategy, [[maybe_unused]] uint32_t id, [[maybe_unused]] uint32_t nextId) {}

}  // namespace

// entityStrategyPincamClassFuncGet(): the class table, the actor strategy's with the pincam's own slots, filled on the
// first call.
obj::objFunc_s* entityStrategyPincamClassFuncGet() {
  actor::ClassFuncTable<actor::actorStrategyFunc_s>& table = StrategyFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStrategyFunc_s* funcs = table.funcs;
    actor::actorStrategyClassFuncInit(funcs);
    funcs->obj.getSize = meGetSize;
    funcs->obj.constructor = meInstConstruct;
    funcs->obj.destructor = obj::objNullDestructor;
    funcs->obj.message = meInstMessage;
    funcs->tick = _entityStrategyPincamTick;
    funcs->initialiseStrategy = _entityStrategyPincamInstInitialiseStrategy;
    funcs->releaseStrategy = NullRelease;
  });
}
DETIP_NATIVE(sub_824C1738, entityStrategyPincamClassFuncGet);

// entityStrategyPincamInst_Serialise(stream, inst): the pincam strategy's state (232 bytes on the guest): its two
// focal avatars, the shot, the focal position, the blends and bounds of the framing and the blend timer. 1.
int32_t entityStrategyPincamInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPincamInst_s* inst) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPincamInst_s));
  serialise::RWPointer(stream, &inst->focalAvatar1, "focalAvatar1");
  serialise::RWBool(stream, &inst->firstTick, "firstTick");
  serialise::RWBool(stream, &inst->setDestLastTick, "setDestLastTick");
  serialise::RWPointer(stream, &inst->focalAvatar2, "focalAvatar2");
  serialise::RWIntLeaveSuccess(stream, &inst->cameraShot, "cameraShot");
  serialise::RWIntLeaveSuccess(stream, &inst->focalPosition, "focalPosition");
  serialise::RWFloat(stream, &inst->headBodyBlend, "headBodyBlend");
  serialise::RWFloat(stream, &inst->timePeriod, "timePeriod");
  serialise::RWFloat(stream, &inst->distanceScale, "distanceScale");
  serialise::RWStructure(stream, &inst->topLeftBound, "topLeftBound", kNodeTypeV2, 1, ml::mlV2_Serialise);
  serialise::RWStructure(stream, &inst->bottomRightBound, "bottomRightBound", kNodeTypeV2, 1, ml::mlV2_Serialise);
  serialise::RWBool(stream, &inst->adjustHeight, "adjustHeight");
  serialise::RWFloat(stream, &inst->blendTimer, "blendTimer");
  return 1;
}
DETIP_NATIVE(sub_824C1FA0, entityStrategyPincamInst_Serialise);

// entityStrategyPincamGetCameraReset(): the camera reset a scene insert applies (native only, unmarked: the guest's
// static).
entityPincamCameraReset_s* entityStrategyPincamGetCameraReset() {
  return &gCameraReset;
}

// The pincam strategy's class getter handed to the class table (native only, unmarked: the guest's table has it from
// the start).
void entityStrategyPincamClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(kDefIdEntityStrategyPincam, entityStrategyPincamClassFuncGet);
}

// The pincam strategy's instance serialiser handed to the serialise module by its class node type (native only,
// unmarked: the guest's table of them is constant data).
void entityStrategyPincamSerialiseInstall() {
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(kDefIdEntityStrategyPincam)), serialise::SerialiseFuncOf<entityStrategyPincamInst_s, entityStrategyPincamInst_Serialise>);
}

}  // namespace detip::native::entity
