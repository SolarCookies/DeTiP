// actor_class, native: the actor class, an avatar class with the actor's own instance, tick, draw and net sync, and the
// hand over of every actor class's getter to the class table and of their instance serialisers to the serialise module.
//
// The net sync packers, unpackers and bit size getters of the actor's sets are not native (actor.h says why), so their
// slots are null; each set keeps its parameters' size and its execute.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_netsync/actor_netsync_support.h"
#include "game/actor/actor_pending.h"
#include "game/actor/actor_support.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"

namespace detip::native::actor {

namespace {

// The actor class's table (0x83EDEAE8) and whether actorClassFuncInit has filled it (the byte at 0x83EDEBA8).
ClassFuncTable<actorFunc_s>& ActorFuncs() {
  static ClassFuncTable<actorFunc_s> table{New<actorFunc_s>(), false};
  return table;
}

// The actor's functions in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return _actorInstConstruct(AsAvatar(inst), params, fromStream);
}

void Destruct(obj::objInst_s* inst) {
  _actorInstDestruct(AsAvatar(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return _actorMessageHandler(AsAvatar(inst), msg);
}

// The executes of the create sets (the guest's return nothing the caller reads; the slot's type returns the object).
obj::objInst_s* CreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  _actorNetSyncCreateExecute(AsAvatar(inst), reinterpret_cast<const actorNetSyncCreateParams_s*>(params));
  return inst;
}

obj::objInst_s* DOV1CreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  _actorNetSyncDOV1CreateExecute(AsAvatar(inst), reinterpret_cast<const actorNetSyncDOV1CreateParams_s*>(params));
  return inst;
}

obj::objInst_s* DOV2CreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  _actorNetSyncDOV2CreateExecute(AsAvatar(inst), reinterpret_cast<const actorNetSyncDOV2CreateParams_s*>(params));
  return inst;
}

obj::objInst_s* UpdateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  _actorNetSyncUpdateExecute(AsAvatar(inst), reinterpret_cast<const actorNetSyncUpdateParams_s*>(params));
  return inst;
}

// The parameter sizes of the sets. The create set's and version 2's are constant getters the linker folded with other
// classes' (0x822A1450, IDA: skyGlow_SizeOf, 0x3C bytes; 0x824FE4A0, _netSyncBifPartGetCreateParamsSize, 0x28 bytes);
// natively they are the sizes of the actor's parameter structures (unmarked).
uint32_t CreateGetParamsSize(const obj::objNetSyncCreateParams_s*) {
  return static_cast<uint32_t>(sizeof(actorNetSyncCreateParams_s));
}

uint32_t DOV1CreateGetParamsSize(const obj::objNetSyncCreateParams_s*) {
  return _avatarNetSyncCreateGetParamsSize();
}

uint32_t DOV2CreateGetParamsSize(const obj::objNetSyncCreateParams_s*) {
  return static_cast<uint32_t>(sizeof(actorNetSyncDOV2CreateParams_s));
}

uint32_t UpdateGetParamsSize(const obj::objNetSyncCreateParams_s*) {
  return _actorNetSyncUpdateGetUpdateParamsSize();
}

}  // namespace

// actorClass_meGetSize(sizeInfo): an actor instance and its parameters: the avatar's, then the actor's own part (2720
// and 1000 bytes on the guest).
void actorClass_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = ActorInstanceSize();
  sizeInfo->parameters = ActorParamsSize();
}
DETIP_NATIVE(sub_821A5B50, actorClass_meGetSize);

// actorClassFuncGet(): the actor class's function table, filled on the first call.
obj::objFunc_s* actorClassFuncGet() {
  ClassFuncTable<actorFunc_s>& table = ActorFuncs();
  return ClassFuncGet(table, [&table] { actorClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_821A5B68, actorClassFuncGet);

// actorClassFuncInit(funcs): the avatar class's table, then the actor's object functions, tick and draw, and its net
// sync: create (set 0), update (set 1), and the dynamic object creates of version 1 (set 4) and 2 (set 5).
void actorClassFuncInit(actorFunc_s* funcs) {
  avatar::avatarClassFuncInit(reinterpret_cast<avatar::avatarFunc_s*>(funcs));
  funcs->obj.getSize = actorClass_meGetSize;
  funcs->obj.constructor = Construct;
  funcs->obj.destructor = Destruct;
  funcs->obj.message = Message;
  funcs->tick = _actorTickInst;
  funcs->draw = _actorDrawInst;
  SetNetSync(funcs->obj.netsync[obj::kSetCreate], _actorNetSyncCreatePackCreate, _actorNetSyncCreateUnpackCreate, _actorNetSyncCreateGetCreateSize, CreateGetParamsSize, CreateExecute);
  SetNetSync(funcs->obj.netsync[obj::kSetUpdate], _actorNetSyncUpdatePackUpdate, _actorNetSyncUpdateUnpackUpdate, _actorNetSyncUpdateGetUpdateSize, UpdateGetParamsSize, UpdateExecute);
  SetNetSync(funcs->obj.netsync[obj::kSetDOV1CreateSlave], _actorNetSyncDOV1CreatePackDOCreate, _actorNetSyncDOV1CreateUnpackDOCreate, _actorNetSyncDOV1CreateGetDOCreateSize, DOV1CreateGetParamsSize, DOV1CreateExecute);
  SetNetSync(funcs->obj.netsync[obj::kSetDOV2Create], _actorNetSyncDOV2CreatePackDOCreate, _actorNetSyncDOV2CreateUnpackDOCreate, _actorNetSyncDOV2CreateGetDOCreateSize, DOV2CreateGetParamsSize, DOV2CreateExecute);
}
DETIP_NATIVE(sub_821A5BC8, actorClassFuncInit);

// The actor classes' getters handed to the class table (native only, unmarked: the guest's table has them from the
// start). Runs once before the first actor is made.
void actorClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(kDefIdActor, actorClassFuncGet);
  obj::objDefSetClassFuncGet(obj::kDefIdActorBody, actorBodyClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdActorMind, actorMindClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdActorStrategy, actorStrategyClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdActorState, actorStateClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdActorMove, actorMoveClassFuncGet);
}

// The actor classes' instance serialisers handed to the serialise module by their class node types (10000 and the
// class id: the actor 10005, body 10006, state 10009 and move 10010, the mind's and strategy's through
// actorMindSerialiseInstall), and every goal type's by its own (actorMindGoalSerialiseInstall). Native only, unmarked:
// the guest's table of them (0x82BE9D38) is constant data. Runs once before a native load.
void actorSerialiseInstall() {
  using serialise::SerialiseFuncOf;
  constexpr uint32_t kClassNodeTypeBase = 10000;
  auto install = [](int32_t defId, serialise::serialiseFunc function) { serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(defId)), function); };
  install(kDefIdActor, SerialiseFuncOf<avatar::avatarInst_s, actorInst_Serialise>);
  install(obj::kDefIdActorBody, SerialiseFuncOf<actorBodyInst_s, actorBodyInst_Serialise>);
  install(kDefIdActorState, SerialiseFuncOf<actorStateInst_s, actorStateInst_Serialise>);
  install(kDefIdActorMove, SerialiseFuncOf<actorMoveInst_s, actorMoveInst_Serialise>);
  actorMindSerialiseInstall();
  actorMindGoalSerialiseInstall();
}

}  // namespace detip::native::actor
