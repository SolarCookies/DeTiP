#pragma once

// ui_xui_ingame_border, native: what the border scenes (Border, BootBorder, BouncerBoard and the grid cursor of
// ui_xui_ingame_builder.cpp, and the borders built on Border) call that has no native version yet, besides the shared
// stand ins of ui_xui_ingame_avatar_xui_pending.h. Declared only, with the guest symbol each stands for; fields the
// original reads inline from structures with no native layout yet are accessors with the offset the original uses.

#include <cstdint>

#include "core/native_ptr.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {
struct appScene_s;  // a scene (sceneMainWorkspace_s)
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;  // an object in the world (game/avatar)
}  // namespace detip::native::avatar

namespace detip::native::cursor {
struct cursorInst_s;    // a player's cursor (game/cursor)
struct cursorMarker_s;  // a cursor's marker (cursor +224, stage 1 cursor_marker.cpp)
}  // namespace detip::native::cursor

namespace detip::native::obj {
struct gameIdComplete_s;  // a game id with its box and save (game/obj)
}  // namespace detip::native::obj

namespace detip::native::pad {
struct padInfo_s;  // a pad (game/pad)
}  // namespace detip::native::pad

namespace detip::native::player {
struct playerInst_s;   // a player (game/player)
struct profileInst_s;  // a player's profile
}  // namespace detip::native::player

namespace detip::native::stats {
struct statsCommon_s;  // a stats asset's common part (game/stats)
}  // namespace detip::native::stats

namespace detip::native::cursor {

// cursorMarkerRefocus(marker) (sub_822DB8B8): the cursor told its target again.
uint32_t cursorMarkerRefocus(cursorMarker_s* marker);

// cursorMarkerRecoil(marker, a, b) (sub_822DDD20). (As in cursor_pending.h.)
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b);

// A cursor's marker's cursor (+8).
cursorInst_s* cursorMarkerGetCursor(const cursorMarker_s* marker);

}  // namespace detip::native::cursor

namespace detip::native::d3dx {

// D3DXQuaternionRotationYawPitchRoll(out, yaw, pitch, roll) (sub_82712728): the rotation of a yaw, a pitch and a roll.
// (As in support_pinata_service_pending.h.)
ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll);

}  // namespace detip::native::d3dx

namespace detip::native::game {

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string a label stands for, copied to aidText (128
// bytes). (As in audio_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

}  // namespace detip::native::game

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::pad {

// The user a pad's class reports (its function at +260 called with the pad). Called inline. (As in
// cursor_camera_pending.h.)
uint32_t padInfoGetUser(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::player {

// Native in player.h, which can not be included beside the scene's headers (award_types.h forward declares
// table::assetIdArray_s, which table_types.h makes an alias); declared here as player.h has them: the player the game
// treats as this machine's own, whether a player is local, a player's stage (+28), the local and tutorial players, the
// tutorial and just for fun flags, a player's profile and the helpers' talking flags (0x83DBEDA8).
playerInst_s* playerInstGetCurrentPlayer();
int32_t playerInstIsLocal(const playerInst_s* player);
int32_t playerInstGetStage(const playerInst_s* player);
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();
profileInst_s* playerInstGetProfile(const playerInst_s* player);
uint32_t* playerGetHelpersTalkingFlags();

}  // namespace detip::native::player

namespace detip::native::pinataobj {

// pinataobjGetLocNameOfStats(stats) (sub_82523B88): the localised name of a species. (As in
// ui_xui_class_pinata_lists_pending.h.)
const char16_t* pinataobjGetLocNameOfStats(const stats::statsCommon_s* stats);

}  // namespace detip::native::pinataobj

namespace detip::native::render {

// The render globals (0x83A560A8): the front buffer's users (+228, above 0 while nothing may show over the game), and
// the two words the first user clears (+232 and +236). Read and written inline.
int32_t* renderGetFrontBufferUsers();
uint32_t* renderGetFrontBufferWord232();
uint32_t* renderGetFrontBufferWord236();

}  // namespace detip::native::render

namespace detip::native::ui {

// uiGameCanDoRelease14() (sub_825AEF88): a hold of the current can do set's counter +0x14 let go. Native in
// ui_game/ui_game_avatar.cpp; its signature as ui_game.h declares it (support_pinata_garden_pending.h answers uint32_t).
void uiGameCanDoRelease14();

// uiGameCanDoReleaseForScene88(scene) (sub_825AF1B0): a hold of counter +0x88 let go for the scene. (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
void uiGameCanDoReleaseForScene88(app::appScene_s* scene);

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8: two of 248 bytes) and the one in use (the word at
// 0x83DC25D8): a set's hold count at `offset`. Read and written inline. (As in cursor_inst_pending.h.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

}  // namespace detip::native::ui
