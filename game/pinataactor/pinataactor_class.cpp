// pinataactor_class, native: the pinata actor class, an actor with the pinata's construction, messages, tick, drawing
// and net syncs; and the hand over of the pinata classes' getters to the class table.
//
// The net sync sets take the net sync files' packers, unpackers, bit sizes, params sizes and executes, and the should
// sync call, as the guest's class init puts them there (pinataactor_netsync.cpp and its version 1 and 2 files).

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinataactor/pinataactor_netsync.h"
#include "game/pinataactor/pinataactor_pending.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/serialise/serialise.h"

namespace detip::native::pinataactor {

namespace {

// The pinata actor's function table (0x83EE1248) and whether pinataactorClassFuncInit has filled it (the byte at
// 0x83EE1308).
actor::ClassFuncTable<pinataactorFunc_s>& PinataActorFuncs() {
  static actor::ClassFuncTable<pinataactorFunc_s> table{New<pinataactorFunc_s>(), false};
  return table;
}

// The class slots in the obj and avatar table types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return static_cast<int32_t>(_pinataactorInstConstruct(actor::AsAvatar(inst), params, fromStream));
}

void Destruct(obj::objInst_s* inst) {
  _pinataactorInstDestruct(actor::AsAvatar(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return _pinataactorMessageHandler(actor::AsAvatar(inst), msg);
}

void Tick(avatar::avatarInst_s* actor) {
  _pinataactorTickInst(actor);
}

// The pre and post draw slots: nullsub_1 (0x8249E9D0) on the guest.
void NullPrePostDraw([[maybe_unused]] avatar::avatarInst_s* actor, [[maybe_unused]] int32_t view) {}

// The net sync executes in the obj slot types: the create (0), update (1) and dynamic object version 1 (4) and 2 (5)
// messages' unpacked params applied to the actor (the net sync files').
obj::objInst_s* CreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  return actor::AsObj(_pinataactorNetSyncCreateExecute(inst, reinterpret_cast<pinataactorNetSyncCreateParams_s*>(params)));
}

obj::objInst_s* UpdateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  return actor::AsObj(_pinataactorNetSyncUpdateExecute(actor::AsAvatar(inst), reinterpret_cast<pinataactorNetSyncUpdateParams_s*>(params)));
}

obj::objInst_s* DOV1CreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  return actor::AsObj(_pinataactorDOV1NetSyncCreateExecute(inst, reinterpret_cast<pinataactorDOV1CreateParams_s*>(params)));
}

obj::objInst_s* DOV2CreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  return actor::AsObj(_pinataactorDOV2NetSyncCreateExecute(inst, reinterpret_cast<pinataactorDOV2CreateParams_s*>(params)));
}

// The params size of the version 1 dynamic object create: a getter the guest folds with an unrelated one (IDA:
// precipitation_SizeOf, 0x8229F0A0) that answers 0x208, the guest size of the unpacked params.
uint32_t DOV1CreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(pinataactorDOV1CreateParams_s));
}

}  // namespace

// pinataactor_meGetSize(sizeInfo): a pinata actor's instance and parameter sizes (4464 and 1288 bytes on the guest).
void pinataactor_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = PinataActorInstanceSize();
  sizeInfo->parameters = PinataActorParamsSize();
}
DETIP_NATIVE(sub_825055C0, pinataactor_meGetSize);

// pinataactorClassFuncGet(): the pinata actor's function table, filled on the first call.
obj::objFunc_s* pinataactorClassFuncGet() {
  actor::ClassFuncTable<pinataactorFunc_s>& table = PinataActorFuncs();
  return actor::ClassFuncGet(table, [&table] { pinataactorClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_825055D8, pinataactorClassFuncGet);

// pinataactorClassFuncInit(funcs): the actor's table with the pinata actor's own functions over it: its size,
// constructor, destructor and messages, its tick and draw, empty pre and post draws and the juice's team data
// destructor; the create (0), update (1) and dynamic object version 1 (4) and 2 (5) executes and params sizes, and the
// should sync call. The original always fills the class's own table, whatever it is passed.
void pinataactorClassFuncInit([[maybe_unused]] pinataactorFunc_s* funcs) {
  pinataactorFunc_s* table = PinataActorFuncs().funcs;
  actor::actorClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->obj;
  objFuncs.getSize = pinataactor_meGetSize;
  objFuncs.constructor = Construct;
  objFuncs.destructor = Destruct;
  objFuncs.message = Message;
  table->tick = Tick;
  table->draw = _pinataactorInstDraw;
  table->preDraw = NullPrePostDraw;
  table->postDraw = NullPrePostDraw;
  table->teamDataDestruct = pinatajuice::pinatajuiceTeamDataDestruct;
  actor::SetNetSync(objFuncs.netsync[obj::kSetCreate], _pinataactorNetSyncPackCreate, _pinataactorNetSyncUnpackCreate, _pinataactorNetSyncGetCreateSize, _pinataactorNetSyncGetCreateParamsSize, CreateExecute);
  actor::SetNetSync(objFuncs.netsync[obj::kSetUpdate], _pinataactorNetSyncPackUpdate, _pinataactorNetSyncUnpackUpdate, _pinataactorNetSyncGetUpdateSize, _pinataactorNetSyncGetUpdateParamsSize, UpdateExecute);
  objFuncs.netSyncShouldSync = pinataavatar::_pinataavatarNetSyncCanSync;
  actor::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _pinataactorDOV1NetSyncPackCreate, _pinataactorDOV1NetSyncUnpackCreate, _pinataactorDOV1NetSyncGetCreateSize, DOV1CreateParamsSize, DOV1CreateExecute);
  actor::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], _pinataactorDOV2NetSyncPackCreate, _pinataactorDOV2NetSyncUnpackCreate, _pinataactorDOV2NetSyncGetCreateSize, _pinataactorDOV2NetSyncGetCreateParamsSize, DOV2CreateExecute);
}
DETIP_NATIVE(sub_82505638, pinataactorClassFuncInit);

// The pinata classes' getters handed to the class table (native only, unmarked: the guest's table has them from the
// start): the pinata actor (19), its body (20) and its strategy (21). Runs once before the first pinata actor is made.
void pinataactorClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataActor, pinataactorClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdPinataActorBody, pinataactorBodyClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdPinataActorStrategy, pinataactorStrategyClassFuncGet);
}

namespace {

// The pinata strategy's class serialiser: the guest's table gives it ReturnOne (0x8237ACF8), so it saves nothing.
int32_t SerialiseNothing([[maybe_unused]] serialise::serialiseStream_s* stream, [[maybe_unused]] void* structure) {
  return 1;
}

}  // namespace

// The pinata classes' instance serialisers handed to the serialise module by their class node types (10000 and the
// class id: the pinata actor 10019, its body 10020 and its strategy 10021). Native only, unmarked: the guest's table
// of them (0x82BE9D38) is constant data. Runs once before a native load, after actor::actorSerialiseInstall.
void pinataactorSerialiseInstall() {
  constexpr uint32_t kClassNodeTypeBase = 10000;
  auto install = [](int32_t defId, serialise::serialiseFunc function) { serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(defId)), function); };
  install(kDefIdPinataActor, serialise::SerialiseFuncOf<avatar::avatarInst_s, pinataactorInst_Serialise>);
  install(kDefIdPinataActorBody, serialise::SerialiseFuncOf<pinataactorBodyInst_s, pinataactorBodyInst_Serialise>);
  install(kDefIdPinataActorStrategy, SerialiseNothing);
}

}  // namespace detip::native::pinataactor
