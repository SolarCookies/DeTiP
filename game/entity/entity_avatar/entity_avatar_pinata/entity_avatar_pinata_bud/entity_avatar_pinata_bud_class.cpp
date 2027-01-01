// entity_avatar_pinata_bud_class, native: the bud's class: its size and its function table, the pinata avatar's with the
// bud's own functions and net syncs over it (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_class.cpp, which also
// holds the end of the bouncer board's class: native keeps the board in entity_avatar_pinata_bud_bouncerboard.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead/entity_avatar_pinata_flowerhead.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"

namespace detip::native::pinataavatar {

// _entityAvatarPinataFruitDOV2NetSyncGetCreateParamsSize(params) (sub_823407D8, stage 1 pinataavatar_donetsync.cpp: 260
// bytes, the fruit's version 2 create params, which the bud's share). (As in entity_avatar_pinata_fruit_class.cpp.)
uint32_t _entityAvatarPinataFruitDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::pinataavatar

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

int32_t ConstructSlot(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return static_cast<int32_t>(_entityAvatarPinataBudInstConstruct(avatar_support::AsAvatar(inst), params, fromStream));
}

void TickSlot(avatarInst_s* bud) {
  _entityAvatarPinataBudInstTick(bud);
}

}  // namespace

// entityAvatarPinataBud_meGetSize(sizeInfo): a bud's instance and parameter sizes (4736 and 872 bytes on the guest).
void entityAvatarPinataBud_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataBudInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataBudParams_s>();
}
DETIP_NATIVE(sub_8231BE38, entityAvatarPinataBud_meGetSize);

// entityAvatarPinataBudClassFuncGet(): the bud's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataBudClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataBudInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataBudClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_8231BE50, entityAvatarPinataBudClassFuncGet);

// entityAvatarPinataBudClassFuncInit(funcs): the pinata avatar's table with the bud's slots over it: its size,
// constructor, destructor, messages, tick and draw (the pinata avatar's), and the create (0, its params size the
// egg's), version 1 (4, the flower head's) and version 2 (5, the fruit's) net sync sets. It always fills the bud's own
// table, whatever it is given.
void entityAvatarPinataBudClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataBudInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataBud_meGetSize;
  objFuncs.constructor = ConstructSlot;
  objFuncs.destructor = avatar_support::DestructSlot<_entityAvatarPinataBudInstDestruct>;
  objFuncs.message = avatar_support::MessageSlot<_entityAvatarPinataBudMessageHandler>;
  table->avatar.tickX = TickSlot;
  table->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], entityAvatarPinataBudNetSyncPackCreate, entityAvatarPinataBudNetSyncUnpackCreate, entityAvatarPinataBudNetSyncGetCreateSize, _entityAvatarPinataEggNetSyncGetCreateParamsSize, entityAvatarPinataBudNetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], entityAvatarPinataBudDOV1NetSyncPackCreate, entityAvatarPinataBudDOV1NetSyncUnpackCreate, entityAvatarPinataBudDOV1NetSyncGetCreateSize, _entityAvatarPinataFlowerHeadNetSyncGetCreateParamsSize, entityAvatarPinataBudDOV1NetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], entityAvatarPinataBudDOV2NetSyncPackCreate, entityAvatarPinataBudDOV2NetSyncUnpackCreate, entityAvatarPinataBudDOV2NetSyncGetCreateSize, pinataavatar::_entityAvatarPinataFruitDOV2NetSyncGetCreateParamsSize, entityAvatarPinataBudDOV2NetSyncCreateExecute);
}
DETIP_NATIVE(sub_8231BEB0, entityAvatarPinataBudClassFuncInit);

}  // namespace detip::native::entity
