// actor_strategy_class, native: the actor strategy class: its size and its function table.

#include "game/actor/actor_mind.h"
#include "game/actor/actor_support.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::actor {

namespace {

// The strategy class's table (0x83EB2168) and whether actorStrategyClassFuncInit has filled it (the byte at
// 0x83EB221C).
ClassFuncTable<actorStrategyFunc_s>& StrategyFuncs() {
  static ClassFuncTable<actorStrategyFunc_s> table{New<actorStrategyFunc_s>(), false};
  return table;
}

// The strategy's functions in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return _actorStrategyInstConstruct(reinterpret_cast<actorStrategyInst_s*>(inst), reinterpret_cast<const actorStrategyParams_s*>(params), fromStream);
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return _actorStrategyMessageHandler(reinterpret_cast<actorStrategyInst_s*>(inst), msg);
}

}  // namespace

// A strategy that starts or ends doing nothing (nullsub_1, 0x8249E9D0, on the guest).
void actorStrategyNullChange([[maybe_unused]] actorStrategyInst_s* strategy, [[maybe_unused]] uint32_t id, [[maybe_unused]] uint32_t otherId) {}

// actorStrategy_meGetSize(sizeInfo): the sizes of a strategy and of its parameters (128 and 576 bytes on the guest).
void actorStrategy_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(actorStrategyInst_s);
  sizeInfo->parameters = sizeof(actorStrategyParams_s);
}
DETIP_NATIVE(sub_821BECB8, actorStrategy_meGetSize);

// actorStrategyClassFuncGet(): the strategy class's function table, filled on the first call.
obj::objFunc_s* actorStrategyClassFuncGet() {
  ClassFuncTable<actorStrategyFunc_s>& table = StrategyFuncs();
  return ClassFuncGet(table, [&table] { actorStrategyClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_821BECD0, actorStrategyClassFuncGet);

// actorStrategyClassFuncInit(funcs): the strategy class's object functions (no destructor), no net sync (the create,
// update and destroy sets and the two calls cleared), its tick, and strategies that start and end without doing
// anything (the region update is left as it was).
void actorStrategyClassFuncInit(actorStrategyFunc_s* funcs) {
  for (uint32_t set = obj::kSetCreate; set <= obj::kSetDestroy; ++set) {
    ClearNetSync(funcs->obj.netsync[set]);
  }
  funcs->obj.netSyncShouldSync = nullptr;
  funcs->obj.netSyncRemove = nullptr;
  funcs->obj.getSize = actorStrategy_meGetSize;
  funcs->obj.constructor = Construct;
  funcs->obj.destructor = obj::objNullDestructor;
  funcs->obj.message = Message;
  funcs->tick = _actorStrategyTick;
  funcs->initialiseStrategy = actorStrategyNullChange;
  funcs->releaseStrategy = actorStrategyNullChange;
}
DETIP_NATIVE(sub_821BED30, actorStrategyClassFuncInit);

}  // namespace detip::native::actor
