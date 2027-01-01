// actor_state_class, native: the body state class: its size and its function table.

#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_netsync/actor_netsync_support.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::actor {

namespace {

// The state class's table (0x83EB2220) and whether actorStateClassFuncInit has filled it (the byte at 0x83EB22D0).
ClassFuncTable<actorStateFunc_s>& StateFuncs() {
  static ClassFuncTable<actorStateFunc_s> table{New<actorStateFunc_s>(), false};
  return table;
}

// The state's functions in the obj and table slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return _actorStateInstConstruct(reinterpret_cast<actorStateInst_s*>(inst), reinterpret_cast<const actorStateParams_s*>(params), fromStream);
}

obj::objInst_s* ExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  actorStateNetSyncExecuteUpdate(reinterpret_cast<actorStateInst_s*>(inst), reinterpret_cast<actorStateNetSyncUpdateParams_s*>(params));
  return inst;
}

// The size of a state's update parameters: the guest's table points at a constant getter the linker shares with other
// classes (0x822A3118, 44 bytes).
uint32_t UpdateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return sizeof(actorStateNetSyncUpdateParams_s);
}

// The empty post anim and draw steps (nullsub_1 on the guest).
void NullPostAnim([[maybe_unused]] actorStateInst_s* state) {}

void NullDraw([[maybe_unused]] actorStateInst_s* state, [[maybe_unused]] uint32_t flags) {}

}  // namespace

// actorState_meGetSize(sizeInfo): the sizes of a state and of its parameters (128 and 200 bytes on the guest).
void actorState_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(actorStateInst_s);
  sizeInfo->parameters = sizeof(actorStateParams_s);
}
DETIP_NATIVE(sub_821BE468, actorState_meGetSize);

// actorStateClassFuncGet(): the state class's function table, filled on the first call.
obj::objFunc_s* actorStateClassFuncGet() {
  ClassFuncTable<actorStateFunc_s>& table = StateFuncs();
  return ClassFuncGet(table, [&table] { actorStateClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_821BE480, actorStateClassFuncGet);

// actorStateClassFuncInit(funcs): the state class's size and constructor (the shared empty destructor and message
// handler), only the update net sync (set 1), and its anim steps (nothing after the anim, nothing drawn).
void actorStateClassFuncInit(actorStateFunc_s* funcs) {
  ClearNetSync(funcs->obj.netsync[obj::kSetCreate]);
  ClearNetSync(funcs->obj.netsync[obj::kSetDestroy]);
  funcs->obj.netSyncShouldSync = nullptr;
  funcs->obj.netSyncRemove = nullptr;
  funcs->obj.getSize = actorState_meGetSize;
  funcs->obj.constructor = Construct;
  funcs->obj.destructor = obj::objNullDestructor;
  funcs->obj.message = obj::objNullMessage;
  funcs->preAnim = _actorStateInstPreAnim;
  funcs->postAnim = NullPostAnim;
  funcs->draw = NullDraw;
  SetNetSync(funcs->obj.netsync[obj::kSetUpdate], actorStateNetSyncPackUpdate, actorStateNetSyncUnpackUpdate, actorStateNetSyncGetUpdateSize, UpdateParamsSize, ExecuteUpdate);
}
DETIP_NATIVE(sub_821BE4E0, actorStateClassFuncInit);

}  // namespace detip::native::actor
