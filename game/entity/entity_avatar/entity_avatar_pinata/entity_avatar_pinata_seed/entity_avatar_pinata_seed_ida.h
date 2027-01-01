#pragma once

// entity avatar pinata seed (from the IDB), native (stage 2): spawn_plant (retail 0x8235DE98, never decompiled in stage
// 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed.cpp, converted straight from the IDB),
// and the calls it makes that are declared elsewhere.

#include <cstdint>

#include "game/avatar/avatar_types.h"

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // a diggable surface (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::spawn {

int32_t spawn_plant(avatar::avatarInst_s* seed);

}  // namespace detip::native::spawn

namespace detip::native::avatar {

// A background's diggable surface (+0xE80). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::live {

// Whether the user group's slot of a user holds a user (0x82C4AC80, 72 bytes a user), and liveUserGroupGetSessionKey
// (user, key) (sub_8223EA30). (As in cursor_netsync_pending.h and avatar_pending.h.)
int32_t liveUserGroupIsUserSet(uint32_t user);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t key);

}  // namespace detip::native::live
