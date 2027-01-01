#pragma once

// obj net sync, native: what the obj module's net sync message files call that has no native version yet. Declared
// only, with the guest symbol each stands for. Signatures repeat the ones other pending headers already have.

#include <cstdint>

#include "game/obj/obj_types.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an avatar, an object of class 2 (its objInst_s first)

}  // namespace detip::native::avatar

namespace detip::native::game {

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

}  // namespace detip::native::game
