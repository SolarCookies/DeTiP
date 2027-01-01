#pragma once

// ui_xui_ingame_avatar, native: what the avatar scenes call that has no native version yet, other than the XUI side
// (ui_xui_ingame_avatar_xui_pending.h). Declared only, with the guest symbol each stands for. Fields the original reads
// inline from structures with no native layout yet (the cursor, the scene, the render globals, the juice's callbacks)
// are accessors with the offset the original uses.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::stats {
struct statsCommon_s;  // a stats record (game/stats)
}  // namespace detip::native::stats

namespace detip::native::app {

struct appScene_s;  // a scene's main workspace (sceneMainWorkspace_s)

// The current scene (the holder at g_appSceneWorkspace + 0xC64, 0x83D27BD4, its +4), null without a holder. Read
// inline. (As in entity_scenecontrol_pinata_store_pending.h.)
appScene_s* appSceneGetCurrentScene();

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said.
// (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::libcmt {

// wcsncpy_s(dst, size, src, count) (sub_82ADE758). (As in entity_scenecontrol_pinata_competition_pending.h.)
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

// wcscoll(a, b) (sub_82AE0770): the guest C runtime's. (As in pinatajuice_pending.h.)
int32_t wcscoll(const char16_t* a, const char16_t* b);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// The box's live user group (the word at 0x82C4AC74, -1 for none) and liveUserGroupGetSessionKey(user, key)
// (sub_8223EA30): its member in the key's session. (As in avatar_pending.h.)
int32_t liveUserGroupGetDefault();
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t key);

// liveSessionGroupUserIsActive(session, key) (sub_8223A138) and liveSessionGroupUserGetTag(session, key)
// (sub_8223A330): whether the session's user of a key is active, and its gamertag.
uint32_t liveSessionGroupUserIsActive(uint32_t session, uint32_t key);
const char16_t* liveSessionGroupUserGetTag(uint32_t session, uint32_t key);

}  // namespace detip::native::live

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (game/cursor)
struct cursorMain_s;    // the scene's cursors (+2280 of the pinata workspace)
struct cursorMarker_s;  // a cursor's marker

// A cursor's marker (+224) and whether it is driven remotely (+1280). Read inline. (As in
// entity_body_pincam_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
int32_t cursorInstGetRemote(const cursorInst_s* cursor);

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the other cursor of the same player box, or null. (As in
// entity_avatar_pinata_signpost_pending.h.)
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// The avatar of the camera a cursor looks through (its +216 record's +0). Read inline. (As in
// scene_region_pending.h.)
avatar::avatarInst_s* cursorInstGetCameraAvatar(const cursorInst_s* cursor);

// cursorMarkerGetActiveToken(marker) (sub_822DF958): the wedge avatar the marker holds active. (As in
// cursor_pending.h.)
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);

// A marker's mode (+968; 3 while it uses the cursor's interact radius). Read inline. (As in
// entity_avatar_pinata_cursor_pending.h.)
int32_t cursorMarkerGetMode(const cursorMarker_s* marker);

// A marker's wedges (+36 for 0, +40 for 1). Read inline. (As in entity_avatar_pinata_cursor_pending.h.)
avatar::avatarInst_s* cursorMarkerGetWedge(const cursorMarker_s* marker, uint32_t which);

// The scene's cursors (the pinata workspace +18944, its +2280) and their first cursor (+20). Read inline.
cursorMain_s* appSceneGetCursorMain(const app::appScene_s* scene);
cursorInst_s* cursorMainGetFirstCursor(const cursorMain_s* cursors);

}  // namespace detip::native::cursor

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38), pinataobjGetLocNameOfStats(stats) (sub_82523B88) and
// pinataobjGetInteractionPossible(avatar) (sub_825236F0): a tag's localised name, a species' name, and whether the
// avatar can be interacted with now. (The first two as in entity_avatar_pinata_bag_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);
const char16_t* pinataobjGetLocNameOfStats(const stats::statsCommon_s* stats);
uint32_t pinataobjGetInteractionPossible(avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinataobj

namespace detip::native::pinatajuice {

// The juice's display callbacks (its +448 to +456, three words of pinatajuiceInst_s.unknown_1C0): the meter's value
// (called with the juice's avatar), the function told when its list changes, and the list's entry getter (called with
// the juice's avatar and an index). Read and written inline; the juice's struct should name them as Fn fields. (The
// meter's type as in pinataactor_pending.h.)
using pinatajuiceGetMeterValueFunc = uint32_t (*)(avatar::avatarInst_s* avatar);
using pinatajuiceListChangedFunc = void (*)(avatar::avatarInst_s* avatar, void* entry, uint32_t added);
using pinatajuiceListEntryFunc = void* (*)(avatar::avatarInst_s* avatar, uint32_t index);
pinatajuiceGetMeterValueFunc pinatajuiceInstGetGetMeterValue(const pinatajuiceInst_s* juice);
void pinatajuiceInstSetListChanged(pinatajuiceInst_s* juice, pinatajuiceListChangedFunc changed);
pinatajuiceListEntryFunc pinatajuiceInstGetListEntry(const pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

// The player the pinata code talks to (the player workspace at 0x83DBED4C: +4, +24, +48 and +52). Inlined by the
// original. (As in entity_avatar_pinata_egg_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

}  // namespace detip::native::player

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in
// entity_avatar_pinata_bag_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::d3dx {

// D3DXQuaternionRotationYawPitchRoll(out, yaw, pitch, roll) (sub_82712728). (As in support_pinata_service_pending.h.)
ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll);

}  // namespace detip::native::d3dx

namespace detip::native::render {

// The render globals' back buffer size (0x83A560A8: +180 its width, +184 its height). Read inline.
int32_t renderGetBackBufferWidth();
int32_t renderGetBackBufferHeight();

}  // namespace detip::native::render

namespace detip::native::ui {

// uiGameCanShowAvatarDisplay() (sub_825AF860): whether the avatar displays may show now.
uint32_t uiGameCanShowAvatarDisplay();

// uiGameGetImageFromTag(tag, image) (sub_825B4698): the aid of a tag's image. (As in
// entity_avatar_pinata_bag_pending.h.)
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);

}  // namespace detip::native::ui
