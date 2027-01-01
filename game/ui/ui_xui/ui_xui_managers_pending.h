#pragma once

// ui_xui_managers, native: what the xui managers call that has no native version yet. Declared only, with the guest
// symbol each stands for; global state other modules own is reached through accessors, with the address it stands for.
// The UI service is in ui_xui_pending.h and the rest of the XUI layer's pending calls in ui_xui_module_pending.h.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"
#include "platform/platform_win32.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::ui {

// XuiSystem_c::GetInstance(manager, handle) (sub_82297D28, stage 1 ui_xui_system.cpp): the scene object of a handle
// manager id, null when it has none. (As in ui_xui_ingame_journal_alerts_pending.h.)
uiXuiScene_s* uiXuiSystemGetInstance(uiXuiHandleManager_s* manager, uint32_t handle);

// The package file comparisons (stage 1 ui_xui_class_scene_pinata.cpp): meCompareKeys(a, b) (sub_82296970), the qsort
// order of two file entries by their aid (-1 when a's is smaller, else 1), and meCompareKeyWith(file, aid)
// (sub_82296990), the binary search of a file entry against an aid (0 equal, 1 when the entry's is greater, 2 when
// smaller). Both compare the aids as big endian 64 bit numbers.
int32_t meCompareKeys(const void* a, const void* b);
int32_t meCompareKeyWith(void* file, void* aid);

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8: two of 248 bytes) and the one in use (the word at
// 0x83DC25D8): a set's count at `offset`. The focus manager counts +108 and +244 while the scene timer is paused. Read
// and written inline. (As in cursor_tool_bag_pending.h.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

}  // namespace detip::native::ui

namespace detip::native::pad {

// The pad hardware's rumble pause flag (Me_116.pause, the word at 0x82C4E638). Written inline. (As in app_pending.h.)
uint32_t& padHardwareRumblePause();

// The word at +8 of a pad manager unit (g_padManager_Me 0x83DBCC90 + 16 * unit + 8), which the focus manager counts
// up while a modal scene holds the pads (unit 0). Read and written inline. app_pending.h reads it as
// padManagerGetHoldCount(unit).
uint32_t& padManagerHolds(uint32_t unit);

}  // namespace detip::native::pad

namespace detip::native::live {

struct liveSessionInst_s;

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of the current group (101) at +28, null for none. (As in
// garden_pending.h.)
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A session's word at +492, set once this box has joined it (the scene time keeps running while the focus manager
// pauses the scene timer). Read inline. (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
uint32_t liveSessionInstGetWord492(const liveSessionInst_s* session);

}  // namespace detip::native::live

namespace detip::native::garden {

// gardenMainGetTopMostGardenScene() (sub_824E1158): the garden scene on top. (As in
// entity_avatar_pinata_crate_pending.h.)
app::appScene_s* gardenMainGetTopMostGardenScene();

}  // namespace detip::native::garden

namespace detip::native::movie {

struct moviePlayerWmv_s;  // a movie player (stage 1 game/movie)

// The XMV player of a movie player (+0x0C), null once it is gone. Read inline. (As in app_pending.h.)
platform::XmvPlayer_s* moviePlayerWmvGetXmvPlayer(const moviePlayerWmv_s* player);

// A movie player's first two words, as the shared video's status callback reads and writes them inline: +0 set while
// the video's owner wants its timer killed when the video starts, +4 set while the video plays.
uint32_t* moviePlayerWmvGetTimerWanted(moviePlayerWmv_s* player);
uint32_t* moviePlayerWmvGetPlaying(moviePlayerWmv_s* player);

}  // namespace detip::native::movie
