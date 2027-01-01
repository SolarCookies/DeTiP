// entity_avatar_pinata_spade_class, native: the spade class: its sizes and its function table (the pinata avatar's,
// with the spade's construction, messages, tick and its update net sync), and the fields the support module reads.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_support.h"

namespace detip::native::entity {

namespace {

using avatar_support::ConstructSlot;
using avatar_support::DestructSlot;
using avatar_support::MessageSlot;

// The tick slot: the spade's tick (a void tick of the avatar).
void Tick(avatar::avatarInst_s* spade) {
  entityAvatarPinataSpade_meInstTick(spade);
}

}  // namespace

// entityAvatarPinataSpade_meGetSize(sizeInfo): a spade's instance and parameter sizes (4088 and 616 bytes on the
// guest).
void entityAvatarPinataSpade_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataSpadeInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_823687B8, entityAvatarPinataSpade_meGetSize);

// entityAvatarPinataSpadeClassFuncGet(): the spade's function table, the pinata avatar's with the spade's size,
// constructor, destructor, draw, messages, tick and update net sync (set 1) over it, filled on the first call (the init
// is inlined).
obj::objFunc_s* entityAvatarPinataSpadeClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataSpadeInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataSpade_meGetSize;
    objFuncs.constructor = ConstructSlot<entityAvatarPinataSpade_meInstConstruct>;
    objFuncs.destructor = DestructSlot<entityAvatarPinataSpade_meInstDestruct>;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw
    objFuncs.message = MessageSlot<entityAvatarPinataSpade_meInstMessage>;
    funcs->avatar.tickX = Tick;
    avatar_support::SetNetSync(objFuncs.netsync[obj::kSetUpdate], _entityAvatarPinataSpadeNetSyncPackUpdate, _entityAvatarPinataSpadeNetSyncUnpackUpdate, _entityAvatarPinataSpadeNetSyncGetSizeInBitsUpdate, _entityAvatarPinataSpadeNetSyncGetUpdateDataSize, _entityAvatarPinataSpadeNetSyncUpdateExecute);
  });
}
DETIP_NATIVE(sub_823687D0, entityAvatarPinataSpadeClassFuncGet);

// The spade's cursor and pond hole as the support module's action queue reads them (native only, unmarked).
cursor::cursorInst_s* entityAvatarPinataSpadeGetCursor(avatar::avatarInst_s* spade) {
  return SpadeOf(spade)->parentCursor;
}

float* entityAvatarPinataSpadeGetPondHole(avatar::avatarInst_s* spade) {
  return &SpadeOf(spade)->pondHole.depth;
}

}  // namespace detip::native::entity
