// entity_scenecontrol_fx, native: the fx scene controller: points placed around a position, each cycling a pair of
// effects on and off at random times.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_fx.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/fx/fx.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgInit = 163;

constexpr float kReleaseFade = -1.0f;                              // 0x820F5ABC, the period a released emitter is given
constexpr float kPreTickStep = std::bit_cast<float>(0x3C888889u);  // 0x82161294, a 60th of a second

// The op code runtime's fields set (dbOpCodeRunTime_s.flags) as the original builds them up.
constexpr uint32_t kRunTimeWp = 1;
constexpr uint32_t kRunTimeWpPyr = 5;
constexpr uint32_t kRunTimeWpPyrScale = 69;

// meGetSize(sizeInfo): an instance and its parameters (576 and 304 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlFxInst_s, entitySceneControlFxParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_8220E4B0, meGetSize);

// meSetOff(inst, unit): the unit's effects released (each running emitter fades out and lets go) and its off time drawn
// between offCycleMin and offCycleMax.
void meSetOff(entitySceneControlFxInst_s* inst, entitySceneControlFxUnit_s* unit) {
  unit->isOn = 0;
  const float min = inst->offCycleMin;
  const float max = inst->offCycleMax;
  unit->timer = min + (max - min) * RandomUnit();
  for (int32_t& handle : unit->handles) {
    if (handle == -1) {
      continue;
    }
    fx::fxNextGenEmitter_s* const emitter = FxEmitter(inst->base.scene, static_cast<uint32_t>(handle));
    const uint32_t flags = emitter->flags;
    emitter->spawnPeriod = kReleaseFade;
    emitter->flags = flags | fx::kEmitterDeleteWhenDone;
    handle = -1;
  }
}
DETIP_NATIVE(sub_8220E550, meSetOff);

// meSetOn(inst, unit, preTick): the unit switched on for an on time drawn between onCycleMin and onCycleMax, and each
// of its two effects (aidOn, aidOff; the second at the unit's position plus offset) started at the unit with the
// controller's scale. With a release rate range the emitter's period comes from a rate drawn from it, and with
// preTick the emitter is run on for preTickTime in 60ths of a second.
void meSetOn(entitySceneControlFxInst_s* inst, entitySceneControlFxUnit_s* unit, uint32_t preTick) {
  unit->isOn = 1;
  fx::fxNextGenSceneWorkspace_s* const fx = app::appSceneGetFxNextGen(inst->base.scene);
  {
    const float min = inst->onCycleMin;
    const float max = inst->onCycleMax;
    unit->timer = min + (max - min) * RandomUnit();
  }
  const uint8_t* const aids[kFxUnitEffects] = {inst->aidOn, inst->aidOff};
  avatar::dbOpCodeRunTime_s* const runTime = avatar::avatarGetFxRunTime();
  for (uint32_t i = 0; i < kFxUnitEffects; ++i) {
    const uint8_t* const aid = aids[i];
    uint64_t aidWord;
    std::memcpy(&aidWord, aid, sizeof(aidWord));
    if (aidWord == 0) {
      continue;
    }
    runTime->flags = 0;
    float x = unit->pos.x;
    float y;
    float z;
    if (i == 1) {
      x += inst->offset.x;
      y = inst->offset.y + unit->pos.y;
      z = inst->offset.z + unit->pos.z;
    } else {
      y = unit->pos.y;
      z = unit->pos.z;
    }
    runTime->flags = kRunTimeWp;
    runTime->wp.x = x;
    runTime->wp.y = y;
    runTime->wp.z = z;
    runTime->pyr.p = unit->pyr.p;
    runTime->pyr.y = unit->pyr.y;
    runTime->flags = kRunTimeWpPyr;
    runTime->pyr.r = unit->pyr.r;
    runTime->flags = kRunTimeWpPyrScale;
    runTime->scale = inst->scale;
    void* const data = asset::assetManOpen_821D1CD0(aid);
    int32_t handle = -1;
    if (data != nullptr) {
      const fx::fxNextGenOpCode_s* cursor = static_cast<const fx::fxNextGenOpCode_s*>(data);
      fx::fxNextGenEmitterOpcodeReExecEmitter(fx, nullptr, &cursor, nullptr, nullptr, nullptr, runTime);
      asset::assetManCloseUnitX(asset::meFindUnitByData(data));
      handle = fx->lastHandle;
    }
    unit->handles[i] = handle;
    if (handle == -1) {
      continue;
    }
    fx::fxNextGenEmitter_s* const emitter = FxEmitter(inst->base.scene, static_cast<uint32_t>(handle));
    if (inst->releaseRateMin != 0.0f && inst->releaseRateMax != 0.0f) {
      const float min = inst->releaseRateMin;
      const float max = inst->releaseRateMax;
      const float rate = min + (max - min) * RandomUnit();
      if (!(rate <= 0.0f)) {
        const float period = 1.0f / rate;
        emitter->spawnPeriod = period;
        emitter->timer = std::min(period, emitter->timer);
      } else {
        emitter->spawnPeriod = rate;
      }
    }
    if (preTick == 0 || inst->preTickTime <= 0.0f) {
      continue;
    }
    float ticked = 0.0f;
    do {
      fx::fxNextGenEmitterTickSecs(inst->base.scene, emitter, kPreTickStep);
      ticked += kPreTickStep;
    } while (ticked < inst->preTickTime);
  }
}
DETIP_NATIVE(sub_8220E658, meSetOn);

// meInstInit(inst): each point placed at pos, moved out by up to radius in a random direction on the ground, turned
// to pyr and started: on (and run on for its pre tick time) when either cycle is zero, else on or off at random.
void meInstInit(entitySceneControlFxInst_s* inst) {
  for (int32_t i = 0; i < inst->points; ++i) {
    entitySceneControlFxUnit_s* const unit = &inst->units[i];
    unit->handles[0] = -1;
    unit->handles[1] = -1;
    unit->pos = inst->pos;
    if (inst->radius != 0.0f) {
      const float radius = inst->radius;
      const float distance = RandomUnit() * radius;
      const float angle = RandomUnit() * ml::kTwoPi - ml::kPi;
      const float sine = math::mathSin(angle);
      const float cosine = math::mathCos(angle);
      unit->pos.x += sine * distance;
      unit->pos.z += cosine * distance;
    }
    unit->pyr = inst->pyr;
    const bool onCycleZero = inst->onCycleMin == 0.0f && inst->onCycleMax == 0.0f;
    const bool offCycleZero = inst->offCycleMin == 0.0f && inst->offCycleMax == 0.0f;
    if (onCycleZero || offCycleZero || !(RandomUnit() <= 0.5f)) {
      meSetOn(inst, unit, 1);
    } else {
      meSetOff(inst, unit);
    }
  }
}
DETIP_NATIVE(sub_8220EA48, meInstInit);

// meInstConstruct(inst, params): the fx points' settings, assets and placement copied from the params. Always 1.
int32_t meInstConstruct(entitySceneControlFxInst_s* inst, const entitySceneControlFxParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  inst->onCycleMin = params->onCycleMin;
  inst->onCycleMax = params->onCycleMax;
  inst->offCycleMin = params->offCycleMin;
  inst->offCycleMax = params->offCycleMax;
  inst->scale = params->scale;
  inst->releaseRateMin = params->releaseRateMin;
  inst->releaseRateMax = params->releaseRateMax;
  inst->points = params->points;
  inst->radius = params->radius;
  inst->preTickTime = params->preTickTime;
  CopyAssetId(inst->aidOn, params->aidOn);
  CopyAssetId(inst->aidOff, params->aidOff);
  inst->offset = params->offset;
  inst->pos = params->pos;
  inst->pyr = params->pyr;
  return 1;
}
DETIP_NATIVE(sub_8220E8F8, meInstConstruct);

// meInstMessage(inst, msg): the points placed and started on the init message, then the scene controller's handling.
void meInstMessage(entitySceneControlFxInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id == kMsgInit) {
    meInstInit(inst);
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_8220EC60, meInstMessage);

// meInstTick(inst): the controller's clock and net sync, then each point's timer runs down at the scene's step and
// switches the point on or off when it passes 0.
void meInstTick(entitySceneControlFxInst_s* inst) {
  SceneControlTick(&inst->base, SceneStepWhileRunning(inst->base.scene));
  const float step = SceneStepWhileRunning(inst->base.scene);
  for (int32_t i = 0; i < inst->points; ++i) {
    entitySceneControlFxUnit_s* const unit = &inst->units[i];
    float timer = unit->timer;
    if (timer <= 0.0f) {
      continue;
    }
    timer -= step;
    unit->timer = timer;
    if (!(timer < 0.0f)) {
      continue;
    }
    if (unit->isOn != 0) {
      meSetOff(inst, unit);
    } else {
      meSetOn(inst, unit, 0);
    }
  }
}
DETIP_NATIVE(sub_8220ECB0, meInstTick);

}  // namespace

// entitySceneControlFxClassFuncGet(): the class table, filled on the first call: the scene controller's functions,
// then the class's own.
obj::objFunc_s* entitySceneControlFxClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_8220E4C8, entitySceneControlFxClassFuncGet);

void entitySceneControlFxInstall() {
  obj::objDefSetClassFuncGet(kDefIdFx, entitySceneControlFxClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
