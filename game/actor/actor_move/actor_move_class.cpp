// actor_move_class, native: the move controller class (what moves a body in a state): its size and its function
// table.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::actor {

namespace {

// The move class's table (0x83EB22D8) and whether actorMoveClassFuncInit has filled it (the byte at 0x83EB2384).
ClassFuncTable<actorMoveFunc_s>& MoveFuncs() {
  static ClassFuncTable<actorMoveFunc_s> table{New<actorMoveFunc_s>(), false};
  return table;
}

int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return _actorMoveInstConstruct(reinterpret_cast<actorMoveInst_s*>(inst), reinterpret_cast<const actorMoveParams_s*>(params), fromStream);
}

}  // namespace

// The move class's sizes (native only, unmarked): the guest's table points at a size getter the linker shares with
// other classes (0x8220DAB0), which reports 112 and 192 bytes, the sizes of a move controller and its parameters.
void actorMove_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(actorMoveInst_s);
  sizeInfo->parameters = sizeof(actorMoveParams_s);
}

// actorMoveClassFuncGet(): the move class's function table, filled on the first call.
obj::objFunc_s* actorMoveClassFuncGet() {
  ClassFuncTable<actorMoveFunc_s>& table = MoveFuncs();
  return ClassFuncGet(table, [&table] { actorMoveClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_821BCCC8, actorMoveClassFuncGet);

// actorMoveClassFuncInit(funcs): the move class's size and constructor (the shared empty destructor and message
// handler), no net sync (the create, update and destroy sets and the two calls cleared), and its anim steps.
void actorMoveClassFuncInit(actorMoveFunc_s* funcs) {
  funcs->obj.getSize = actorMove_meGetSize;
  funcs->obj.constructor = Construct;
  funcs->obj.destructor = obj::objNullDestructor;
  funcs->obj.message = obj::objNullMessage;
  funcs->preAnim = _actorMoveInstPreAnim;
  for (uint32_t set = obj::kSetCreate; set <= obj::kSetDestroy; ++set) {
    ClearNetSync(funcs->obj.netsync[set]);
  }
  funcs->obj.netSyncShouldSync = nullptr;
  funcs->obj.netSyncRemove = nullptr;
  funcs->postAnim = _actorMoveInstPostAnim;
}
DETIP_NATIVE(sub_821BCD28, actorMoveClassFuncInit);

}  // namespace detip::native::actor
