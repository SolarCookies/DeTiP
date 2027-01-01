// actor_body_class, native: the actor body class: its size and its function table.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::actor {

namespace {

// The body class's table (0x83EDEBB0) and whether actorBodyClassFuncInit has filled it (the byte at 0x83EDEC70).
ClassFuncTable<actorBodyFunc_s>& BodyFuncs() {
  static ClassFuncTable<actorBodyFunc_s> table{New<actorBodyFunc_s>(), false};
  return table;
}

// The body's functions in the obj and table slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return _actorBodyInstConstruct(reinterpret_cast<actorBodyInst_s*>(inst), reinterpret_cast<const actorBodyParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  _actorBodyInstDestruct(reinterpret_cast<actorBodyInst_s*>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return _actorBodyMessageHandler(reinterpret_cast<actorBodyInst_s*>(inst), msg);
}

}  // namespace

// actorBody_meGetSize(sizeInfo): the sizes of a body and of its parameters (1040 and 624 bytes on the guest).
void actorBody_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(actorBodyInst_s);
  sizeInfo->parameters = sizeof(actorBodyParams_s);
}
DETIP_NATIVE(sub_821A1508, actorBody_meGetSize);

// actorBodyClassFuncGet(): the body class's function table, filled on the first call.
obj::objFunc_s* actorBodyClassFuncGet() {
  ClassFuncTable<actorBodyFunc_s>& table = BodyFuncs();
  return ClassFuncGet(table, [&table] { actorBodyClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_821A1520, actorBodyClassFuncGet);

// actorBodyClassFuncInit(funcs): the body class's object functions, no net sync (the create, update and destroy sets
// and the two calls cleared), and its anim, draw, hit and occupancy steps (hits resolve to nothing, with hits enabled
// or not).
void actorBodyClassFuncInit(actorBodyFunc_s* funcs) {
  for (uint32_t set = obj::kSetCreate; set <= obj::kSetDestroy; ++set) {
    ClearNetSync(funcs->obj.netsync[set]);
  }
  funcs->obj.netSyncShouldSync = nullptr;
  funcs->obj.netSyncRemove = nullptr;
  funcs->obj.getSize = actorBody_meGetSize;
  funcs->obj.constructor = Construct;
  funcs->obj.destructor = Destruct;
  funcs->obj.message = Message;
  funcs->preAnimUpdate = _actorBodyPreAnimUpdate;
  funcs->postAnimUpdate = _actorBodyPostAnimUpdate;
  funcs->postAnimBuild = _actorBodyPostAnimBuild;
  funcs->draw = _actorBodyDrawInst;
  funcs->resolveHits = _actorBodyInstResolveHitsNull;
  funcs->resolveHitsDisabled = _actorBodyInstResolveHitsNull;
  funcs->getOccupancyRadius = _actorBodyInstGetOccupancyRadius;
}
DETIP_NATIVE(sub_821A1580, actorBodyClassFuncInit);

}  // namespace detip::native::actor
