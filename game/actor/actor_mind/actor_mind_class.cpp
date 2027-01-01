// actor_mind_class, native: the actor mind class: its size and its function table.

#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_pending.h"
#include "game/actor/actor_support.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::actor {

namespace {

// The mind class's table (0x83EDEA30) and whether actorMindClassFuncInit has filled it (the byte at 0x83EDEAE4).
ClassFuncTable<actorMindFunc_s>& MindFuncs() {
  static ClassFuncTable<actorMindFunc_s> table{New<actorMindFunc_s>(), false};
  return table;
}

// The mind's functions in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return _actorMindInstConstruct(reinterpret_cast<actorMindInst_s*>(inst), reinterpret_cast<const actorMindParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  _actorMindInstDestruct(reinterpret_cast<actorMindInst_s*>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  _actorMindMessageHandler(reinterpret_cast<actorMindInst_s*>(inst), msg);
  return 0;
}

// A goal released does nothing (nullsub_1, 0x8249E9D0, on the guest).
void NullReleaseGoal([[maybe_unused]] actorMindInst_s* mind, [[maybe_unused]] actorMindGoal_s* goal) {}

}  // namespace

// actorMind_meGetSize(sizeInfo): the sizes of a mind and of its parameters (264 and 336 bytes on the guest).
void actorMind_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(actorMindInst_s);
  sizeInfo->parameters = sizeof(actorMindParams_s);
}
DETIP_NATIVE(sub_821A7B20, actorMind_meGetSize);

// actorMindClassFuncGet(): the mind class's function table, filled on the first call.
obj::objFunc_s* actorMindClassFuncGet() {
  ClassFuncTable<actorMindFunc_s>& table = MindFuncs();
  return ClassFuncGet(table, [&table] { actorMindClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_821A7B38, actorMindClassFuncGet);

// actorMindClassFuncInit(funcs): the mind class's object functions, no net sync (the create, update and destroy sets
// and the two calls cleared), its tick and its goal steps (a goal released does nothing).
void actorMindClassFuncInit(actorMindFunc_s* funcs) {
  for (uint32_t set = obj::kSetCreate; set <= obj::kSetDestroy; ++set) {
    ClearNetSync(funcs->obj.netsync[set]);
  }
  funcs->obj.netSyncShouldSync = nullptr;
  funcs->obj.netSyncRemove = nullptr;
  funcs->obj.getSize = actorMind_meGetSize;
  funcs->obj.constructor = Construct;
  funcs->obj.destructor = Destruct;
  funcs->obj.message = Message;
  funcs->tick = _actorMindTick;
  funcs->achieveGoal = _actorMindAchieveGoal;
  funcs->initialiseGoal = _actorMindInitialiseGoal;
  funcs->releaseGoal = NullReleaseGoal;
}
DETIP_NATIVE(sub_821A7B98, actorMindClassFuncInit);

}  // namespace detip::native::actor
