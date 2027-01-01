#pragma once

// The game's avatars as the mods' scripts and graphs name them, "tip.Avatar" (fabric/game_api.h): by a number made of the
// game id, so a script may keep one after its avatar is gone and is told so.

#include <cstdint>

#include "fabric/game_api.h"

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding {

// The handle of an avatar; never 0.
uint64_t HandleOf(const avatar::avatarInst_s* inst);
// The avatar of a handle; null once it is gone, and for a number that is no handle.
avatar::avatarInst_s* AvatarOfHandle(uint64_t handle);
// The avatar as a script gets it.
fabric::Object ObjectOf(const avatar::avatarInst_s* inst);

// The type's own side: whether a handle's avatar is there. Before the mods are read.
void DeclareHandles();

}  // namespace detip::native::modding
