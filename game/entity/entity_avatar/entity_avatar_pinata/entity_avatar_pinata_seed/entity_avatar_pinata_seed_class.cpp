// entity_avatar_pinata_seed_class, native: the seed's class: its size and its function table, the pinata avatar's with
// the seed's own functions and net syncs over it (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_class.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

int32_t ConstructSlot(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return static_cast<int32_t>(_entityAvatarPinataSeedInstConstruct(avatar_support::AsAvatar(inst), params, fromStream));
}

void TickSlot(avatarInst_s* seed) {
  _entityAvatarPinataSeedInstTick(seed);
}

// The version 1 create params share the fertiliser pile's size (320 bytes on the guest, the seed's own).
static_assert(sizeof(entityAvatarPinataSeedDOV1CreateParams_s) <= sizeof(entityAvatarPinataFertiliserPileCreateParams_s));

}  // namespace

// entityAvatarPinataSeed_meGetSize(sizeInfo): a seed's instance and parameter sizes (5288 and 872 bytes on the guest).
void entityAvatarPinataSeed_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataSeedInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataSeedParams_s>();
}
DETIP_NATIVE(sub_8235B9D8, entityAvatarPinataSeed_meGetSize);

// entityAvatarPinataSeedClassFuncGet(): the seed's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataSeedClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataSeedInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataSeedClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_8235B9F0, entityAvatarPinataSeedClassFuncGet);

// entityAvatarPinataSeedClassFuncInit(funcs): the pinata avatar's table with the seed's slots over it: its size,
// constructor, destructor, messages, tick and draw (the pinata avatar's), and the create (0), version 1 (4, its params
// size the fertiliser pile's) and version 2 (5) net sync sets. It always fills the seed's own table, whatever it is
// given.
void entityAvatarPinataSeedClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataSeedInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataSeed_meGetSize;
  objFuncs.constructor = ConstructSlot;
  objFuncs.destructor = avatar_support::DestructSlot<_entityAvatarPinataSeedInstDestruct>;
  objFuncs.message = avatar_support::MessageSlot<_entityAvatarPinataSeedMessageHandler>;
  table->avatar.tickX = TickSlot;
  table->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataSeedNetSyncPackCreate, _entityAvatarPinataSeedNetSyncUnpackCreate, _entityAvatarPinataSeedNetSyncGetCreateSize, _entityAvatarPinataSeedNetSyncGetCreateParamsSize, _entityAvatarPinataSeedNetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _entityAvatarPinataSeedDOV1NetSyncPackCreate, _entityAvatarPinataSeedDOV1NetSyncUnpackCreate, _entityAvatarPinataSeedDOV1NetSyncGetCreateSize, _entityAvatarPinataFertiliserPileNetSyncGetCreateParamsSize, _entityAvatarPinataSeedDOV1NetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], _entityAvatarPinataSeedDOV2NetSyncPackCreate, _entityAvatarPinataSeedDOV2NetSyncUnpackCreate, _entityAvatarPinataSeedDOV2NetSyncGetCreateSize, _entityAvatarPinataSeedDOV2NetSyncGetCreateParamsSize, _entityAvatarPinataSeedDOV2NetSyncCreateExecute);
}
DETIP_NATIVE(sub_8235BA50, entityAvatarPinataSeedClassFuncInit);

}  // namespace detip::native::entity
