// entity_avatar_pinata_surface, native: the garden's surfaces as pinata avatars (their class, the pinata avatar's own
// functions with nothing of their own), with the store's open and close the linker placed before them.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

constexpr const char* kAnimOpenOut = "openout";    // 0x8212D894
constexpr const char* kAnimCloseOut = "closeout";  // 0x8212D89C

// The surface's class has no part of its own; its table is told apart by this tag.
struct SurfaceClassTag;

void Tick(avatarInst_s* surface) {
  pinataavatar::pinataavatarInstTick(surface);  // j_pinataavatarInstTick (8236EBF0) on the guest
}

}  // namespace

// entityAvatarPinataStoreClose(store): an opened store closes.
void entityAvatarPinataStoreClose(avatarInst_s* store) {
  entityAvatarPinataStoreInst_s* part = StoreOf(store);
  if (part->openOut != 1) {
    return;
  }
  part->openOut = 0;
  store::PlayAnim(store, kAnimCloseOut);
}
DETIP_NATIVE(sub_8236EA78, entityAvatarPinataStoreClose);

// entityAvatarPinataStoreOpen(store): a closed store opens.
void entityAvatarPinataStoreOpen(avatarInst_s* store) {
  entityAvatarPinataStoreInst_s* part = StoreOf(store);
  if (part->openOut != 0) {
    return;
  }
  part->openOut = 1;
  store::PlayAnim(store, kAnimOpenOut);
}
DETIP_NATIVE(sub_8236EAE8, entityAvatarPinataStoreOpen);

// entityAvatarPinataSurfaceClassFuncGet(): the surface's function table, filled on the first call (the init is
// inlined): the pinata avatar's size, messages, tick and draw, a constructor that only returns 1 and no destructor.
obj::objFunc_s* entityAvatarPinataSurfaceClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<SurfaceClassTag>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarClassFuncInit(table.funcs);
    obj::objFunc_s& objFuncs = table.funcs->avatar.objFunctions;
    objFuncs.getSize = pinataavatar::pinataavatar_meGetSize;
    objFuncs.constructor = store::ConstructNothing;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    objFuncs.message = avatar_support::MessageSlot<pinataavatar::_pinataavatarMessageHandler>;  // j__pinataavatarMessageHandler
    table.funcs->avatar.tickX = Tick;
    table.funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_8236EB58, entityAvatarPinataSurfaceClassFuncGet);

}  // namespace detip::native::entity
