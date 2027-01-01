#pragma once

// entity scenecontrol, native: what every scene controller class shares. Each controller is a scene controller
// (scene::sceneControlObjInst_s, 0xA0 bytes on the guest) with the class's own fields after it, so its native instance
// struct starts with a sceneControlObjInst_s member named `base`; its class table is a scene::sceneControlObjFunc_s
// filled by sceneControlObjClassFuncInit and then the class's own slots. A controller's native functions take its own
// instance type; the slot adapters below put them in the table's slot types.
//
// Everything of the scene controllers lives in detip::native::entity::scenecontrol.

#include <cstdint>
#include <cstring>
#include <tuple>
#include <type_traits>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset_aid.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_types.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// The node type a class's _Serialise is installed at: its class id plus 10000 (objFactory's ClassNodeType).
inline constexpr uint16_t ClassNodeType(int32_t defId) {
  return static_cast<uint16_t>(10000 + defId);
}

// ---------------------------------------------------------------------------------------------------------------------
// Class tables
// ---------------------------------------------------------------------------------------------------------------------

// A controller class's function table (the guest's in its data section) and whether it is filled (the byte after it).
struct SceneControlClassTable {
  scene::sceneControlObjFunc_s* funcs;
  bool ready;
};

// A class's table, made on first use (every instance points at it, so in 32 bit mode it lives in the arena).
inline SceneControlClassTable MakeClassTable() {
  return SceneControlClassTable{New<scene::sceneControlObjFunc_s>(), false};
}

// The inlined XClassFuncGet of a controller class: on the first call the table gets the scene controller's functions
// (sceneControlObjClassFuncInit) and then the class's own (`fill(funcs)`); the ready flag marks it filled.
template <typename Fill>
obj::objFunc_s* SceneControlClassFuncGet(SceneControlClassTable& table, Fill fill) {
  if (!table.ready) {
    scene::sceneControlObjClassFuncInit(table.funcs);
    fill(*table.funcs);
    table.ready = true;
  }
  return &table.funcs->__objFunc;
}

// The argument types of a native function, for the slot adapters.
template <typename F>
struct FunctionTraits;

template <typename R, typename... Args>
struct FunctionTraits<R (*)(Args...)> {
  using Result = R;
  template <std::size_t I>
  using Arg = std::tuple_element_t<I, std::tuple<Args...>>;
};

// A pointer as the pointer type a native function takes (a controller's own instance, parameters or message type).
template <typename To, typename From>
inline To As(From* p) {
  return reinterpret_cast<To>(const_cast<std::remove_const_t<From>*>(p));
}

// The slot adapters: `table.__objFunc.constructor = ConstructSlot<meInstConstruct>;` and the like. Each passes the
// table's pointers on as the function's own types; a message handler that returns nothing answers 0.
template <auto F>
int32_t ConstructSlot(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  using T = FunctionTraits<decltype(F)>;
  return static_cast<int32_t>(F(As<typename T::template Arg<0>>(inst), As<typename T::template Arg<1>>(params), fromStream));
}

template <auto F>
void DestructSlot(obj::objInst_s* inst) {
  using T = FunctionTraits<decltype(F)>;
  F(As<typename T::template Arg<0>>(inst));
}

template <auto F>
uint32_t MessageSlot(obj::objInst_s* inst, obj::objMsg_s* msg) {
  using T = FunctionTraits<decltype(F)>;
  if constexpr (std::is_void_v<typename T::Result>) {
    F(As<typename T::template Arg<0>>(inst), As<typename T::template Arg<1>>(msg));
    return 0;
  } else {
    return static_cast<uint32_t>(F(As<typename T::template Arg<0>>(inst), As<typename T::template Arg<1>>(msg)));
  }
}

template <auto F>
void TickSlot(scene::sceneControlObjInst_s* inst) {
  using T = FunctionTraits<decltype(F)>;
  F(As<typename T::template Arg<0>>(inst));
}

template <auto F>
void DrawSlot(scene::sceneControlObjInst_s* inst, uint32_t drawParams) {
  using T = FunctionTraits<decltype(F)>;
  F(As<typename T::template Arg<0>>(inst), drawParams);
}

// The shared slots the guest tables point at: nullsub_1 (0x8249E9D0) for the destructor, message, tick and draw, the
// scene controller's message handler (j__sceneControlObjMessageHandler, 0x82415718) and tick
// (_sceneControlObjInstTick, 0x82415720).
inline void NullDestruct([[maybe_unused]] obj::objInst_s* inst) {}
inline uint32_t NullMessage([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] obj::objMsg_s* msg) {
  return 0;
}
inline void NullTick([[maybe_unused]] scene::sceneControlObjInst_s* inst) {}
inline void NullDraw([[maybe_unused]] scene::sceneControlObjInst_s* inst, [[maybe_unused]] uint32_t drawParams) {}
inline uint32_t SceneControlMessageSlot(obj::objInst_s* inst, obj::objMsg_s* msg) {
  scene::j__sceneControlObjMessageHandler(reinterpret_cast<scene::sceneControlObjInst_s*>(inst), msg);
  return 0;
}
inline constexpr scene::sceneControlObjTickFunc kSceneControlTick = scene::_sceneControlObjInstTick;

// What a class's getSize reports (every X_meGetSize): the bytes of an instance and of its parameters, from the native
// structs' sizeof.
template <typename Inst, typename Params>
inline void SetClassSizes(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = static_cast<uint32_t>(sizeof(Inst));
  sizeInfo->parameters = static_cast<uint32_t>(sizeof(Params));
}

// ---------------------------------------------------------------------------------------------------------------------
// The scene step and the end of a tick
// ---------------------------------------------------------------------------------------------------------------------

// The scene's step this frame: its time scale times the frame's seconds, 0 while its time stands still (a NaN pause
// steps too).
inline float SceneStep(app::appScene_s* scene) {
  const scene::sceneTime_s* const time = app::appSceneGetTime(scene);
  if (scene::sceneTimeGetPause(time) > 0.0f) {
    return 0.0f;
  }
  return scene::sceneTimeGetScale(time) * app::appGetDeltaTick();
}

// The same step as most controllers test it: only while the scene's time runs (a NaN pause stands still).
inline float SceneStepWhileRunning(app::appScene_s* scene) {
  const scene::sceneTime_s* const time = app::appSceneGetTime(scene);
  if (scene::sceneTimeGetPause(time) <= 0.0f) {
    return scene::sceneTimeGetScale(time) * app::appGetDeltaTick();
  }
  return 0.0f;
}

// The inlined _sceneControlObjInstTick at the end of a controller's tick: the clock steps on, then its net sync ticks.
inline void SceneControlTick(scene::sceneControlObjInst_s* inst, float step) {
  inst->clock += step;
  obj::objNetSyncTick(&inst->objInstance, inst->scene);
}

// ---------------------------------------------------------------------------------------------------------------------
// Small inlined pieces
// ---------------------------------------------------------------------------------------------------------------------

// The inlined assetIdCopy of an 8 byte asset id: nothing when the two are one, else the bytes copied.
inline void CopyAssetId(uint8_t* dst, const uint8_t* src) {
  if (dst != src) {
    std::memcpy(dst, src, obj::kAidSize);
  }
}

using asset::IsAid;
using obj::SendMsg;

// A message's payload type.
template <typename Msg>
inline Msg* AsMsg(obj::objMsg_s* msg) {
  return reinterpret_cast<Msg*>(msg);
}

}  // namespace detip::native::entity::scenecontrol
