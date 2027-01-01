// entity_avatar_pinata_fruit_class, native: the fruit's class: its size and its function table, the pinata avatar's
// with the fruit's own functions and net syncs over it (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_class.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"

namespace detip::native::pinataavatar {

// _entityAvatarPinataFruitDOV2NetSyncGetCreateParamsSize(params) (sub_823407D8, stage 1 pinataavatar_donetsync.cpp:
// 260 bytes, the fruit's version 2 create params; the bud's table shares it).
uint32_t _entityAvatarPinataFruitDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::pinataavatar

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

int32_t ConstructSlot(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return static_cast<int32_t>(_entityAvatarPinataFruitInstConstruct(avatar_support::AsAvatar(inst), params, fromStream));
}

void TickSlot(avatarInst_s* fruit) {
  _entityAvatarPinataFruitInstTick(fruit);
}

}  // namespace

// entityAvatarPinataFruit_meGetSize(sizeInfo): a fruit's instance and parameter sizes (4744 and 872 bytes on the
// guest).
void entityAvatarPinataFruit_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataFruitInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataFruitParams_s>();
}
DETIP_NATIVE(sub_8233FF18, entityAvatarPinataFruit_meGetSize);

// entityAvatarPinataFruitClassFuncGet(): the fruit's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataFruitClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataFruitInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataFruitClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_8233FF30, entityAvatarPinataFruitClassFuncGet);

// entityAvatarPinataFruitClassFuncInit(funcs): the pinata avatar's table with the fruit's slots over it: its size,
// constructor, destructor, messages and tick, and the create (0, its params size the egg's), version 1 (4) and version
// 2 (5) net sync sets. It always fills the fruit's own table, whatever it is given.
void entityAvatarPinataFruitClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataFruitInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataFruit_meGetSize;
  objFuncs.constructor = ConstructSlot;
  objFuncs.destructor = avatar_support::DestructSlot<_entityAvatarPinataFruitInstDestruct>;
  objFuncs.message = avatar_support::MessageSlot<_entityAvatarPinataFruitMessageHandler>;
  table->avatar.tickX = TickSlot;
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataFruitNetSyncPackCreate, _entityAvatarPinataFruitNetSyncUnpackCreate, _entityAvatarPinataFruitNetSyncGetCreateSize, _entityAvatarPinataEggNetSyncGetCreateParamsSize, _entityAvatarPinataFruitNetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _entityAvatarPinataFruitDOV1NetSyncPackCreate, _entityAvatarPinataFruitDOV1NetSyncUnpackCreate, _entityAvatarPinataFruitDOV1NetSyncGetCreateSize, _entityAvatarPinataFruitDOV1NetSyncGetCreateParamsSize, _entityAvatarPinataFruitDOV1NetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], _entityAvatarPinataFruitDOV2NetSyncPackCreate, _entityAvatarPinataFruitDOV2NetSyncUnpackCreate, _entityAvatarPinataFruitDOV2NetSyncGetCreateSize, pinataavatar::_entityAvatarPinataFruitDOV2NetSyncGetCreateParamsSize, _entityAvatarPinataFruitDOV2NetSyncCreateExecute);
}
DETIP_NATIVE(sub_8233FF90, entityAvatarPinataFruitClassFuncInit);

}  // namespace detip::native::entity
