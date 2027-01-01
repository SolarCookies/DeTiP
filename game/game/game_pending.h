#pragma once

// game, native: what the game module's core services call that has no native version yet.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "platform/platform_online.h"
#include "platform/platform_win32.h"

namespace detip::native::live {

// liveSessionObjSyncAddId(id) (sub_8223A930): the owner of another box's id asked for over the session.
void liveSessionObjSyncAddId(const obj::gameIdComplete_s* id);

}  // namespace detip::native::live

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in cursor_inst_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::app {

// DeTiP's frame step (DeltaTick, 0x83D30254). (As in actor_pending.h.)
float appGetDeltaTick();

// The game's asset prefix (g_appMainWorkspace +8, the word at 0x83D26F6C), which the asset reference tables' pattern
// takes. Read inline. (As in actor_body_pending.h.)
const char* appMainGetAssetPrefix();

}  // namespace detip::native::app
