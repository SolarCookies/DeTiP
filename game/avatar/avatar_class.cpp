// avatar_class, native: the avatar class: its sizes and its function table (the object functions, the net sync sets,
// and the avatar's own tick, draw and thread state slots).

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_netsync/avatar_netsync_support.h"
#include "game/avatar/avatar_pending.h"
#include "game/obj/obj.h"
#include "game/tags/tags_dormant.h"

namespace detip::native::avatar {

namespace {

// The avatar class's avatarFunc_s (the guest's at 0x83EDE968) and whether it has been filled (the byte at 0x83EDEA28).
struct AvatarFuncTable {
  avatarFunc_s* funcs;
  bool made;
};

AvatarFuncTable& AvatarFuncs() {
  static AvatarFuncTable table{New<avatarFunc_s>(), false};
  return table;
}

// The class's functions in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return _avatarInstConstruct(reinterpret_cast<avatarInst_s*>(inst), reinterpret_cast<const avatarParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  if (tags::GardenDormant().Any()) {  // native only: what waits for its mod may still name this one (game/tags/tags_dormant.h)
    obj::objSizeInfo_s sizes{};
    inst->func->getSize(&sizes);
    tags::GardenDormant().ForgetMemory(inst, sizes.instance);
  }
  _avatarInstDestruct(reinterpret_cast<avatarInst_s*>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return _avatarMessageHandler(reinterpret_cast<avatarInst_s*>(inst), msg);
}

// The execute slots retail fills with nullsub_1 (0x8249E9D0), which returns with r3 as it came: the instance.
obj::objInst_s* NoNetSyncExecute(obj::objInst_s* inst, [[maybe_unused]] obj::objNetSyncCreateParams_s* params) {
  return inst;
}

// The remove slot, sceneAvatarRemoveInstX (0x8225D888).
void NetSyncRemove(obj::objInst_s* inst) {
  scene::sceneAvatarRemoveInstX(reinterpret_cast<avatarInst_s*>(inst));
}

void SetNetSync(obj::objNetSyncFunctionSet_s& set, obj::objNetSyncPackFunc pack, obj::objNetSyncUnpackFunc unpack, obj::objNetSyncGetSizeFunc getSize, obj::objNetSyncGetParamsSizeFunc getParamsSize, obj::objNetSyncExecuteFunc execute) {
  set.netSyncPackGeneric = pack;
  set.netSyncUnpackGeneric = unpack;
  set.netSyncGetGenericSize = getSize;
  set.netSyncGetGenericParamsSize = getParamsSize;
  set.netSyncGenericExecute = execute;
}

}  // namespace

// avatar_meGetSize(sizes): the sizes of an avatar and of its parameters (0x960 and 0x1C8 bytes on the guest).
void avatar_meGetSize(obj::objSizeInfo_s* sizes) {
  sizes->instance = sizeof(avatarInst_s);
  sizes->parameters = sizeof(avatarParams_s);
}
DETIP_NATIVE(sub_821E00E8, avatar_meGetSize);

// avatarClassFuncGet(): the avatar class's function table, filled in on first use.
obj::objFunc_s* avatarClassFuncGet() {
  AvatarFuncTable& table = AvatarFuncs();
  if (!table.made) {
    avatarClassFuncInit(table.funcs);
    table.made = true;
  }
  return &table.funcs->objFunctions;
}
DETIP_NATIVE(sub_821E0100, avatarClassFuncGet);

// avatarClassFuncInit(funcs): the avatar's function table. Retail inlines objClassFuncInit, and the slots it would
// have cleared (net sync sets 3 and 6) are left as they are.
void avatarClassFuncInit(avatarFunc_s* funcs) {
  obj::objFunc_s& table = funcs->objFunctions;
  table.getSize = avatar_meGetSize;
  table.constructor = Construct;
  table.destructor = Destruct;
  table.message = Message;
  SetNetSync(table.netsync[obj::kSetCreate], _avatarNetSyncCreatePack, _avatarNetSyncCreateUnpack, _avatarNetSyncCreateGetInitialSizeInBits, _avatarNetSyncCreateGetParamsSize, NoNetSyncExecute);
  SetNetSync(table.netsync[obj::kSetUpdate], _avatarNetSyncUpdatePack, _avatarNetSyncUpdateUnpack, _avatarNetSyncUpdateGetInitialSizeInBits, scene::_sceneControlNetSyncUpdateGetParamsSize, NoNetSyncExecute);
  SetNetSync(table.netsync[obj::kSetDestroy], _avatarNetSyncDestroyPack, _avatarNetSyncDestroyUnpack, _avatarNetSyncDestroyGetInitialSizeInBits, entity::_entityAvatarPinataSpadeNetSyncGetUpdateDataSize, _avatarNetSyncDestroyExecute);
  SetNetSync(table.netsync[obj::kSetDOV1CreateSlave], _avatarNetSyncDOV1CreatePack, _avatarNetSyncDOV1CreateUnpack, _avatarNetSyncDOV1CreateGetInitialSizeInBits, _avatarNetSyncDOV1CreateGetParamsSize, NoNetSyncExecute);
  SetNetSync(table.netsync[obj::kSetDOV2Create], _avatarNetSyncDOV2CreatePack, _avatarNetSyncDOV2CreateUnpack, _avatarNetSyncDOV2CreateGetInitialSizeInBits, _avatarNetSyncDOV2CreateGetParamsSize, NoNetSyncExecute);
  table.netSyncShouldSync = nullptr;
  table.netSyncRemove = NetSyncRemove;
  funcs->tickX = _avatarTickInst;
  funcs->draw = _avatarDrawInst;
  funcs->preDraw = nullptr;
  funcs->postDraw = nullptr;
  funcs->teamDataDestruct = nullptr;
  funcs->threadStateCapture = _avatarThreadStateCapture;
  funcs->threadStateSize = _avatarThreadStateSize;
}
DETIP_NATIVE(sub_821E0160, avatarClassFuncInit);

// _avatarNetSyncCreateGetParamsSize(params): the bytes of the create params (56 on the guest). Not in stage 1: retail
// is `li r3, 0x38`.
uint32_t _avatarNetSyncCreateGetParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(netsync::avatarNetSyncCreateParams_s));
}
DETIP_NATIVE(_avatarNetSyncCreateGetParamsSize_821EA7C8, _avatarNetSyncCreateGetParamsSize);

// _avatarNetSyncDOV1CreateGetParamsSize(params): the bytes of the version 1 create params (52 on the guest). Not in
// stage 1: retail is `li r3, 0x34`.
uint32_t _avatarNetSyncDOV1CreateGetParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(netsync::avatarNetSyncDOV1CreateParams_s));
}
DETIP_NATIVE(_avatarNetSyncDOV1CreateGetParamsSize_821EAB40, _avatarNetSyncDOV1CreateGetParamsSize);

// The avatar class's getter handed to the obj class table, where the guest's constant table has it from the start.
// Native only: called once, before the first avatar is made.
void avatarClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(obj::kDefIdAvatar, avatarClassFuncGet);
}

}  // namespace detip::native::avatar
