// pinataactor_strategy_class, native: the pinata actor's strategy class, an actor strategy with the pinata's own
// initialisation and messages.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_mind.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_pending.h"
#include "game/pinataactor/pinataactor_support.h"

namespace detip::native::pinataactor {

namespace {

// The pinata actor strategy's function table (0x83EB2388) and whether it is filled (the byte at 0x83EB243C).
actor::ClassFuncTable<actor::actorStrategyFunc_s>& StrategyFuncs() {
  static actor::ClassFuncTable<actor::actorStrategyFunc_s> table{New<actor::actorStrategyFunc_s>(), false};
  return table;
}

// The constructor slot: a shared function that returns 1 (ReturnOne, 0x8237ACF8), so the strategy's own fields are
// left as the factory made them.
int32_t ConstructNothing([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return 1;
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return _pinataactorStrategyMessageHandler(reinterpret_cast<actor::actorStrategyInst_s*>(inst), msg);
}

// The release slot: nullsub_1 (0x8249E9D0) on the guest.
void NullRelease([[maybe_unused]] actor::actorStrategyInst_s* strategy, [[maybe_unused]] uint32_t id, [[maybe_unused]] uint32_t nextId) {}

}  // namespace

// pinataactorStrategyClassFuncGet(): the pinata actor strategy's function table, built on the first call (the retail
// build inlines its init here): the actor strategy's table with the actor strategy's size, a constructor that does
// nothing, the empty destructor, the pinata's message handler and initialise, and an empty release.
obj::objFunc_s* pinataactorStrategyClassFuncGet() {
  actor::ClassFuncTable<actor::actorStrategyFunc_s>& table = StrategyFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStrategyFunc_s* funcs = table.funcs;
    actor::actorStrategyClassFuncInit(funcs);
    funcs->obj.getSize = actor::actorStrategy_meGetSize;
    funcs->obj.constructor = ConstructNothing;
    funcs->obj.destructor = obj::objNullDestructor;
    funcs->obj.message = Message;
    funcs->initialiseStrategy = _pinataactorStrategyInstInitialiseStrategy;
    funcs->releaseStrategy = NullRelease;
  });
}
DETIP_NATIVE(sub_825115E0, pinataactorStrategyClassFuncGet);

}  // namespace detip::native::pinataactor
