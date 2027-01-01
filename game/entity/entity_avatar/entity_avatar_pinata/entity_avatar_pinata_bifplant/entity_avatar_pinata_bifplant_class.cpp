// entity_avatar_pinata_bifplant_class, native: the plant class: its sizes and its function table (the pinata avatar's,
// with the plant's construction, messages, tick and its create net syncs).

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"

namespace detip::native::entity {

namespace {

using avatar_support::ConstructSlot;
using avatar_support::DestructSlot;
using avatar_support::MessageSlot;

// The tick slot: the plant's tick (a void tick of the avatar).
void Tick(avatar::avatarInst_s* plant) {
  _entityAvatarPinataBifPlantInstTick(plant);
}

}  // namespace

// entityAvatarPinataBifPlant_meGetSize(sizeInfo): a plant's instance and parameter sizes (5872 and 744 bytes on the
// guest).
void entityAvatarPinataBifPlant_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataBifPlantInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataBifPlantParams_s>();
}
DETIP_NATIVE(sub_82307F58, entityAvatarPinataBifPlant_meGetSize);

// entityAvatarPinataBifPlantClassFuncGet(): the plant's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataBifPlantClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataBifPlantInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataBifPlantClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_82307F70, entityAvatarPinataBifPlantClassFuncGet);

// entityAvatarPinataBifPlantClassFuncInit(funcs): the pinata avatar's table with the plant's functions over it: its
// size, constructor, destructor and messages, its tick and draw, and the create (0), version 1 (4) and version 2 (5)
// net sync sets. The original fills the plant's own table whatever it is given.
void entityAvatarPinataBifPlantClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataBifPlantInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataBifPlant_meGetSize;
  objFuncs.constructor = ConstructSlot<_entityAvatarPinataBifPlantInstConstruct>;
  objFuncs.destructor = DestructSlot<_entityAvatarPinataBifPlantInstDestruct>;
  objFuncs.message = MessageSlot<_entityAvatarPinataBifPlantMessageHandler>;
  table->avatar.tickX = Tick;
  table->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataBifPlantNetSyncPackCreate, _entityAvatarPinataBifPlantNetSyncUnpackCreate, _entityAvatarPinataBifPlantNetSyncGetSizeInBitsCreate, _entityAvatarPinataBifPlantNetSyncGetParamsSizeCreate, _entityAvatarPinataBifPlantNetSyncExecuteCreate);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _entityAvatarPinataBifPlantDOV1NetSyncPackCreate, _entityAvatarPinataBifPlantDOV1NetSyncUnpackCreate, _entityAvatarPinataBifPlantDOV1NetSyncGetSizeInBitsCreate, _entityAvatarPinataBifPlantDOV1NetSyncGetParamsSizeCreate, _entityAvatarPinataBifPlantDOV1NetSyncExecuteCreate);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], _entityAvatarPinataBifPlantDOV2NetSyncPackCreate, _entityAvatarPinataBifPlantDOV2NetSyncUnpackCreate, _entityAvatarPinataBifPlantDOV2NetSyncGetSizeInBitsCreate, _entityAvatarPinataBifPlantDOV2NetSyncGetParamsSizeCreate, _entityAvatarPinataBifPlantDOV2NetSyncExecuteCreate);
}
DETIP_NATIVE(sub_82307FD0, entityAvatarPinataBifPlantClassFuncInit);

}  // namespace detip::native::entity
