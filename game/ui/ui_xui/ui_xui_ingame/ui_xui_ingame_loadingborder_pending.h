#pragma once

// ui_xui_ingame_loadingborder, native: what the loading border calls that has no native version yet, besides the border
// files' pending header. Declared only, with the guest symbol each stands for; fields the original reads inline from
// structures with no native layout yet (the game session, the live sessions, the save and load manager, the live game's
// main state) are accessors with the address and offset the original uses.

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::ds {
struct dsMemoryContainer_s;
}  // namespace detip::native::ds

namespace detip::native::avatar {

// Whether the avatar has been taken out of its scene (+2336). Read inline. (As in bif_pending.h.)
uint32_t avatarInstGetIsRemoved(const avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line of the
// event table sent. (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

// meGameProfileSetMode(mode) (sub_824DA050) and whether a profile is signed in (g_gameProfileWorkspace, the word at
// 0x83A5A820, read inline). (As in entity_scenecontrol_pinata_frontend_pending.h.)
void meGameProfileSetMode(uint32_t mode);
int32_t gameProfileGetSignedIn();

// meGameSessionSetMode(mode) (sub_824DACE8). (As in entity_scenecontrol_pinata_frontend_pending.h.) The game session's
// mode (the word at 0x83A5A880, 2 while the garden is played; as in player_pending.h), and its flags (+4), user (+8),
// multiplayer word (+12) and kind (+24), written inline (the frontend's gameSession_s fields).
void meGameSessionSetMode(uint32_t mode);
int32_t gameSessionGetMode();
uint32_t& gameSessionFlags();
uint32_t& gameSessionUser();
uint32_t& gameSessionMultiplayer();
uint32_t& gameSessionKind();

// gameLiveSessionIsActive(session) (sub_824D7190; as in entity_avatar_pinata_spade_pending.h), gameLiveSessionIsInactive
// (session) (sub_824D7200; as in entity_scenecontrol_pinata_frontend_pending.h) and gameLiveSessionSyncBegin()
// (sub_824D51E0; as in entity_scenecontrol_misc_pending.h).
int32_t gameLiveSessionIsActive(uint32_t session);
uint32_t gameLiveSessionIsInactive(uint32_t session);
void gameLiveSessionSyncBegin();

// A word of the live game's main loop (0x83A59028, set while it waits) that turns the source texts off. Read inline.
// (As in player_pending.h.)
int32_t gameLiveMainGetWaiting();

// gameLiveMainForgetAll(): the wait for joining players (0x83A59028) forgets every announcement, as a panic over a
// failed save does inline (its count at +0x04 cleared, both announcement lists at +0x14 and +0x28 emptied). Native,
// game_live.h.
void gameLiveMainForgetAll();

}  // namespace detip::native::game

namespace detip::native::gl {

// glTickerWorkspace_s.secs (the float at 0x83D30254): the frame's length in seconds. Read inline. (As in
// asset_pending.h.)
float glTickerGetSecs();

}  // namespace detip::native::gl

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

// liveSessionInstIsHosting(session) (sub_821C2158; as in bif_pending.h), liveSessionInstIsMultiplayerGame(session)
// (sub_8223A0D0; as in app_pending.h), liveSessionInstCanStartSession(user, kind) (sub_82239E58; as in
// entity_scenecontrol_pinata_competition_pending.h) and liveSearchInstEnd() (sub_82233B90; as in
// ui_xui_ingame_competition_lobby_pending.h).
uint32_t liveSessionInstIsHosting(uint32_t session);
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);
uint32_t liveSessionInstCanStartSession(uint32_t user, uint32_t kind);
void liveSearchInstEnd();

// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30; as in asset_pending.h); a user of the live user group
// (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16; as in
// entity_avatar_pinata_home_pending.h); and the local user group (the word at 0x82C4AC70 +4; as in cursor_pending.h).
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);
uint32_t liveUserGroupGetMember(uint32_t user);
int32_t liveGetLocalUserGroup();

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 and the current group's (101) at
// +28; a session's state (+12), its word at +484 (set on the box that hosts it) and its word at +492 (set while it is
// up). Read inline. (As in avatar_pending.h, the last new.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
liveSessionInst_s* liveSessionsGetCurrentGroup();
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);
uint32_t liveSessionInstGetWord492(const liveSessionInst_s* session);

// The live inbox's session flags (0x83D3C938), written inline. (As in entity_scenecontrol_pinata_competition_pending.h.)
uint32_t* liveMsgsInboxGetSessionFlags();

}  // namespace detip::native::live

namespace detip::native::loc {

// The loc settings' language (0x82BF18D8 +256). Read inline. (As in ui_xui_ingame_competition_pending.h.)
int32_t locGetLanguage();

}  // namespace detip::native::loc

namespace detip::native::pad {

// The pad hardware's rumble pause flag (Me_116.pause, the word at 0x82C4E638). Written inline. (As in app_pending.h.)
uint32_t& padHardwareRumblePause();

}  // namespace detip::native::pad

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::serialise {

// serialiseManagerReset() (sub_8227E468), serialiseManagerLoadFromData(data, size, newGarden, loadType) (sub_8227E588)
// and serialiseManagerClearSavedGardenInMemory() (sub_8227E660).
void serialiseManagerReset();
int32_t serialiseManagerLoadFromData(const void* data, uint32_t size, uint32_t newGarden, uint32_t loadType);
void serialiseManagerClearSavedGardenInMemory();

// The save and load manager's workspace (0x82C54BF8) as far as a load sets it up: its serialise type (+0x00), save flag
// (+0x08) and stage (+0x0C) (as in scene_pinata_saving_pending.h), its read tree (+0x7C), the save data and its size
// (+0x88, +0x8C), the new garden flag (+0x90), the saved garden in memory (+0x98) and that garden's data (+0xF8, inside
// the workspace). Read and written inline.
uint32_t& serialiseManagerSerialiseType();
uint32_t& serialiseManagerSave();
uint32_t& serialiseManagerStage();
Ptr<void>& serialiseManagerReadTree();
Ptr<void>& serialiseManagerSaveData();
uint32_t& serialiseManagerSaveDataSize();
uint32_t& serialiseManagerNewGarden();
ds::dsMemoryContainer_s* serialiseManagerGetSavedGardenInMemory();
void* serialiseManagerGetSavedGardenData();

// A word of a save file's header as the file holds it (big endian): the loading border reads +36 of a read save's data
// as the load's new garden flag. A raw read of the save's bytes.
uint32_t serialiseSaveDataGetHeaderWord(const void* data, uint32_t offset);

}  // namespace detip::native::serialise

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in cursor_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// g_happy_meter_events_frozen_flag (0x83DC25EC): nonzero while the happy meter's events are frozen. Read inline. (As in
// cursor_cookiecutter_pending.h.)
int32_t supportPinataGetHappyMeterEventsFrozen();

}  // namespace detip::native::support

namespace detip::native::ui {

// The reason of the last panic (the word at 0x83DC25E4). Written inline. (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
void uiGameCanDoSetPanicReason(uint32_t reason);

// uiGameGotoFrontendEx(a) (sub_825B3CA0). (As in support_pinata_garden_pending.h.)
void uiGameGotoFrontendEx(uint32_t a);

}  // namespace detip::native::ui
