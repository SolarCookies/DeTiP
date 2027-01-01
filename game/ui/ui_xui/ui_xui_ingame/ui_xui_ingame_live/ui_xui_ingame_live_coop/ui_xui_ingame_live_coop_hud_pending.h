#pragma once

// ui_xui_ingame_live_coop_hud, native: what CoOpHud calls that has no native version yet, or whose native version sits
// in a header that can not be included beside these (copied word for word, as noted). Declared only, with the guest
// symbol each stands for. Fields of structures with no native layout yet (the live sessions and their members, the
// cursor's marker, the ui game's pad huds) are accessors with the offset the original uses.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;

// A marker's fields read and written inline (native in cursor_marker_access.cpp): its cursor (+8), whether its tokens
// are hidden (+16, set while a joined player's cursor is taken over) and whether that holds a ui game count (+28), and
// its two wedge avatars (+36, +40, as in ui_xui_ingame_buttonmenu_pending.h).
cursorInst_s* cursorMarkerGetCursor(const cursorMarker_s* marker);
int32_t* cursorMarkerGetHidden(cursorMarker_s* marker);
int32_t* cursorMarkerGetHideHeld(cursorMarker_s* marker);
avatar::avatarInst_s* cursorMarkerGetWedge(const cursorMarker_s* marker, uint32_t index);

}  // namespace detip::native::cursor

namespace detip::native::live {

struct liveConnection_s;    // a session member's connection (+4 of its 68 bytes)
struct liveSessionGroup_s;  // a session's members (+176)
struct liveSessionInst_s;   // a live session

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 and the current group's (101,
// +28). Read inline. (As in ui_xui_ingame_competition_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A live session's fields read inline: its kind (+0), its state (+12), its members (+176) and whether this box hosts it
// (+484, the hud's joining allowed). (As in ui_xui_ingame_competition_pending.h.)
uint32_t liveSessionInstGetKind(const liveSessionInst_s* session);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// A member's connection (+4 of its 68 bytes, null for none) and its flags (+12; bit 0 present, bit 1 a guest). (As in
// ui_xui_ingame_competition_pending.h.)
const liveConnection_s* liveSessionGroupGetConnection(liveSessionGroup_s* members, int8_t member);
uint32_t liveConnectionGetFlags(const liveConnection_s* connection);

// A connection's voice state the hud reads inline: the own player's headset (+240), muted (+244) and talking volume
// (+248), a remote player's talking (+384), headset (+388) and muted (+392) words, and whether a local user muted it
// (+396, two words a user, 8 bytes apart). The competition reads the same words as its race and show state
// (ui_xui_ingame_competition_pending.h).
uint32_t liveConnectionGetOwnHeadset(const liveConnection_s* connection);
int32_t liveConnectionGetOwnMuted(const liveConnection_s* connection);
float liveConnectionGetOwnVolume(const liveConnection_s* connection);
uint32_t liveConnectionGetTalking(const liveConnection_s* connection);
uint32_t liveConnectionGetHeadset(const liveConnection_s* connection);
int32_t liveConnectionGetMuted(const liveConnection_s* connection);
uint32_t liveConnectionGetMutedBy(const liveConnection_s* connection, uint32_t user, uint32_t word);

// liveUserGroupGetSessionKey(user, key) (sub_8223EA30). (As in ui_xui_ingame_competition_lobby_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t key);

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16). (As in
// entity_avatar_pinata_home_pending.h.)
uint32_t liveUserGroupGetMember(uint32_t user);

// The box's live user group (the word at 0x82C4AC74). (As in ui_xui_ingame_competition_pending.h.)
int32_t liveUserGroupGetDefault();

// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0). (As in ui_xui_pinata_pending.h.)
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// liveSessionGroupUserGetId(session, key) (sub_8223A2D8): the user's xuid. (As in
// entity_scenecontrol_pinata_show_pending.h.)
uint64_t liveSessionGroupUserGetId(uint32_t session, uint32_t key);

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8). (As in entity_state_pinata_anim2stand_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::platform::online {

// XShowGamerCardUI(user, xuid) (sub_82AFD150). (As in ui_xui_ingame_competition_pending.h.)
uint32_t ShowGamerCardUI(uint32_t user, uint64_t xuid);

}  // namespace detip::native::platform::online

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::d3dx {

// D3DXQuaternionRotationYawPitchRoll(out, yaw, pitch, roll) (sub_82712728). (As in ui_xui_ingame_experiencebar_pending.h.)
ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll);

}  // namespace detip::native::d3dx

namespace detip::native::ui {

// The pads' huds (the scene words from 0x83E9A1BC) and their count (the byte at 0x83E9A1C0), read and written inline.
// The getters as in player_pending.h; the setters are this group's. (On the guest the second hud's word overlaps the
// count byte; the hud only ever pushes one.)
uiXuiScene_s* uiGamePadHudGet(uint32_t pad);
uint8_t uiGamePadHudGetCount();
void uiGamePadHudSet(uint32_t pad, uiXuiScene_s* hud);
void uiGamePadHudSetCount(uint8_t count);

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8: two of 248 bytes) and the one in use (+496): a set's count
// at `offset`. Read and written inline. (As in cursor_inst_pending.h.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// uiGameCanDoReleaseForScene88(scene) (sub_825AF1B0) and uiGameAvatarShowDisplay(cursor, avatar) (sub_825ADA88). (As in
// cursor_inst_tick_pending.h.)
void uiGameCanDoReleaseForScene88(app::appScene_s* scene);
void uiGameAvatarShowDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);

// uiGameGetScene456Instance() (sub_825B47D0, stage 1 ui_game.cpp): the owner (+12) of the first scene of the ui system's
// list at +0x1C8, null for none.
obj::objInst_s* uiGameGetScene456Instance();

// XuiClass_Scene_Pinata__GetCurrentPlayer() (sub_825C59E0). (As in entity_scenecontrol_pinata_show_pending.h.)
player::playerInst_s* XuiClass_Scene_Pinata__GetCurrentPlayer();

// XuiClassPinataGamerTag::_MeEnsureXuiClassPinataGamerTag(handle) (sub_8261B858): native in
// ui_xui_ingame_competition_hud.cpp. (As in ui_xui_ingame_competition.h, which can not be included beside these.)
uiXuiGamerTag_s* XuiClassPinataGamerTag___MeEnsureXuiClassPinataGamerTag(uiXuiHandle handle);

}  // namespace detip::native::ui
