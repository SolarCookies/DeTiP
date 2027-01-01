// entity_avatar_pinata_vegetable_class, native: the vegetable's class: its size and its function table, the pinata
// avatar's with the vegetable's own functions and net syncs over it (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_class.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_pending.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

int32_t ConstructSlot(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return static_cast<int32_t>(_entityAvatarPinataVegetableInstConstruct(avatar_support::AsAvatar(inst), params, fromStream));
}

void TickSlot(avatarInst_s* veg) {
  _entityAvatarPinataVegetableInstTick(veg);
}

}  // namespace

// entityAvatarPinataVegetable_meGetSize(sizeInfo): a vegetable's instance and parameter sizes (4784 and 872 bytes on
// the guest).
void entityAvatarPinataVegetable_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataVegetableInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataVegetableParams_s>();
}
DETIP_NATIVE(sub_823778B0, entityAvatarPinataVegetable_meGetSize);

// entityAvatarPinataVegetableClassFuncGet(): the vegetable's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataVegetableClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataVegetableInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataVegetableClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_823778C8, entityAvatarPinataVegetableClassFuncGet);

// entityAvatarPinataVegetableClassFuncInit(funcs): the pinata avatar's table with the vegetable's slots over it: its
// size, constructor, destructor, messages and tick, and the create (0, its params size the toy's), version 1 (4) and
// version 2 (5) net sync sets. It always fills the vegetable's own table, whatever it is given.
void entityAvatarPinataVegetableClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataVegetableInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataVegetable_meGetSize;
  objFuncs.constructor = ConstructSlot;
  objFuncs.destructor = avatar_support::DestructSlot<_entityAvatarPinataVegetableInstDestruct>;
  objFuncs.message = avatar_support::MessageSlot<_entityAvatarPinataVegetableMessageHandler>;
  table->avatar.tickX = TickSlot;
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataVegetableNetSyncPackCreate, _entityAvatarPinataVegetableNetSyncUnpackCreate, _entityAvatarPinataVegetableNetSyncGetCreateSize, entityAvatarPinataToyNetSyncGetCreateParamsSize, _entityAvatarPinataVegetableNetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _entityAvatarPinataVegetableDOV1NetSyncPackCreate, _entityAvatarPinataVegetableDOV1NetSyncUnpackCreate, _entityAvatarPinataVegetableDOV1NetSyncGetCreateSize, _entityAvatarPinataVegetableDOV1NetSyncGetCreateParamsSize, _entityAvatarPinataVegetableDOV1NetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], _entityAvatarPinataVegetableDOV2NetSyncPackCreate, _entityAvatarPinataVegetableDOV2NetSyncUnpackCreate, _entityAvatarPinataVegetableDOV2NetSyncGetCreateSize, _entityAvatarPinataVegetableDOV2NetSyncGetCreateParamsSize, _entityAvatarPinataVegetableDOV2NetSyncCreateExecute);
}
DETIP_NATIVE(sub_82377928, entityAvatarPinataVegetableClassFuncInit);

}  // namespace detip::native::entity
