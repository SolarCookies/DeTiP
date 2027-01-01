#pragma once

// cursor_inst, native: what the second part of cursor_inst.cpp (the construct and destruct, handing back, placing and
// moving the cursor, its level tools and menus, the message handler, the tick, being busy and hijacked, the action
// locks and the mode changes; cursor_inst_tick.cpp, cursor_inst_move.cpp and cursor_inst_message.cpp) calls that has no
// native version yet. Declared only, with the guest symbol each stands for; they get their definitions when their
// modules go native. Signatures repeat the ones other pending headers already have, word for word, where one exists.
//
// Fields the original reads or writes inline in structures of modules that are not native (the pad, its current frame
// and the pad hardware's rumble workspace, the tutorial's words, the ui system and its can do sets, the app's pause
// switch, the live sessions, the marker) are declared as accessors with the offset or address they stand for. The
// cursor's own pending declarations (the marker's mode, cursor, wedges, help mode, active token and carried avatar,
// the player keys, the app's scene units) are in cursor_pending.h, which this header includes.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFrontendInst_s;  // the frontend scene controller (entity_scenecontrol_pinata_frontend_types.h)

// entitySceneControlPinataFrontendNotifyNavigation(inst, direction, pos) (sub_823D32C0): the frontend asked for the
// item next to the cursor's in a direction, its position into pos; 1 when there is one. Native in
// entity_scenecontrol_pinata_frontend.cpp; its signature copied here, as its header's types clash with the garden's
// (both define kGuestLoadUnitSize).
int32_t entitySceneControlPinataFrontendNotifyNavigation(entitySceneControlPinataFrontendInst_s* inst, uint32_t direction, ml::mlVec* pos);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

// Whether pausing is allowed (the word at 0x83D28D70). Read inline. (As in
// entity_scenecontrol_pinata_mateminigame_pending.h.)
uint32_t appMainGetPauseEnabled();

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

// The sessions by key (g_liveSessions: the word at 0x82C4A4EC + 4 * key). Read inline. (As in
// cursor_cookiecutter_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);

// liveSessionInstIsActive(session) (sub_82239F10). (As in player_pending.h.)
int32_t liveSessionInstIsActive(uint32_t session);

// liveSessionInstRemoveBox(session, key) (sub_82238F80): a box taken out of the session. (As in
// ui_xui_ingame_competition_lobby_pending.h.)
void liveSessionInstRemoveBox(liveSessionInst_s* session, uint32_t key);

}  // namespace detip::native::live

namespace detip::native::net {

struct netDeadReckoningInst_s;  // game/actor/actor_types.h

// netDeadReckoningGenerateNewPos(reckoning, pos, out) (sub_8224D040): the position the dead reckoning gives now, and
// whether it is away from pos in x or z (by more than 0.1). The original takes no time: the 0.1 stage 1 passes in f1 is
// a constant of its own. (As in net_deadreckoning.h.)
int32_t netDeadReckoningGenerateNewPos(const netDeadReckoningInst_s* reckoning, const ml::mlVec* pos, ml::mlVec* out);

}  // namespace detip::native::net

namespace detip::native::pad {

// The user a pad's class reports (its function at +260 called with the pad). Called inline. (As in
// cursor_inst_pending.h.)
uint32_t padInfoGetUser(padInfo_s* pad);

// The next pad of a pad's chain (+4) and its clear function (+252) called with it. Read and called inline.
padInfo_s* padInfoGetNext(const padInfo_s* pad);
void padInfoClear(padInfo_s* pad);

// padManagerPush(pad, name) (sub_82254690) and padManagerPop(pad) (sub_82254720). (As in actor_pending.h.)
void padManagerPush(padInfo_s* pad, const char* name);
void padManagerPop(padInfo_s* pad);

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its buttons pressed
// (its +4), the word at its +12 (padHistoryPage_s.held), the buttons down (its +16) and its two sticks (four floats
// from its +20). Read inline. (As in cursor_camera_pending.h and the pinata mind's pending headers.)
uint32_t padInfoGetCurrentFrameButtonsPressed(const padInfo_s* pad);
uint32_t padInfoGetCurrentFramePressed(const padInfo_s* pad);
uint32_t padInfoGetCurrentFrameButtonsDown(const padInfo_s* pad);
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);

// The pad hardware's rumble workspace (padHardwareRumbleWorkspace_s at 0x82C4E5A0): a controller's count of users
// (+20 + 36 * controller, its meController_s.active), its two motor powers (+32 and +36 + 36 * controller, powerBass
// and powerTreble), and the word after the workspace (+156) that, set, leaves the counts alone. Read and written
// inline. (As in cursor_camera_pending.h.)
uint32_t* padHardwareRumbleGetControllerUsers(uint32_t controller);
float* padHardwareRumbleGetControllerPower(uint32_t controller);
uint32_t padHardwareRumbleGetLocked();

// The same workspace's position of a controller's rumble (three floats at +8 + 36 * controller, where its cursor is)
// and the word at +152 set while the birds eye camera holds the rumble. Written inline.
ml::mlVec* padHardwareRumbleGetControllerPos(uint32_t controller);
uint32_t& padHardwareRumbleCameraHeld();

}  // namespace detip::native::pad

namespace detip::native::support {

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0). (As in diggablesurface_pending.h.)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

}  // namespace detip::native::support

namespace detip::native::game {

// meGameIdPatchupRemoveTaskThorough(avatar) (sub_82221CC8): the garden's tasks let go of a removed avatar. (As in
// scene_obj_pending.h; the original takes the tasks' callback context, any object.)
int32_t meGameIdPatchupRemoveTaskThorough(avatar::avatarInst_s* avatar);

// The callback a character's line calls when it is answered: its context, a word and whether the user signed in. (As
// in entity_avatar_pinata_spade_pending.h.)
using gameEventCallbackFunc = void (*)(void* context, uint32_t unused, uint32_t signedIn);

// gameEventSendCharacterFromTableWithArgs(character, line, a, avatar, b, c, callback, context, d, user) (sub_824CB3D0):
// a character's line said, its answer handed to the callback. (As in entity_avatar_pinata_spade_pending.h.)
uint32_t gameEventSendCharacterFromTableWithArgs(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, uint32_t b, uint32_t c, gameEventCallbackFunc callback, void* context, uint32_t d, uint32_t user);

}  // namespace detip::native::game

namespace detip::native::ui {

struct uiXuiSystem_s;        // the XUI system
struct uiXuiHandleManager_s;  // an XUI system's handle manager
struct IngameAlertsBar_s;    // the alerts bar scene

// Whether the tutorial is frozen (the guest word at 0x83DC25EC) and released (0x83DC25F0). (As in
// cursor_camera_pending.h.)
uint32_t uiTutorialGetFrozen();
uint32_t uiTutorialGetReleased();

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8: two of 248 bytes) and the one in use (the word at
// 0x83DC25D8): a set's hold count at `offset`. Read and written inline. (As in cursor_tool_bag_pending.h.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8) and the index of its signed in user (+0x2C,
// 0x83DBD4EC), the default pad of a local cursor. Read inline. (As in entity_mind_pincam_pending.h and
// cursor_camera_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8). (As in cursor_inst_pending.h.)
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8). (As in
// cursor_tool_bag_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// uiXuiSystemSceneClose(system, handle) (sub_82298080): the scene of *handle closed. Native in game/ui
// (ui_xui_system_wrapper.cpp); its signature copied.
uint32_t uiXuiSystemSceneClose(uiXuiSystem_s* system, uint32_t* handle);

// uiSystemMessageHandler(msg) (sub_8228E258). (As in app_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// uiGameIsFreeForFirstCursor() (sub_825AF9B0): whether nothing of the ui holds the first cursor.
int32_t uiGameIsFreeForFirstCursor();

// uiGameAvatarShowDisplay(cursor, avatar) (sub_825ADA88) and uiGameAvatarCloseDisplay(cursor, avatar, a)
// (sub_825ADF50). (As in pinatajuice_pending.h.)
void uiGameAvatarShowDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void uiGameAvatarCloseDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t a);

// uiGameCanDoReleaseForScene88(scene) (sub_825AF1B0). (As in entity_scenecontrol_pinata_frontend_pending.h.)
void uiGameCanDoReleaseForScene88(app::appScene_s* scene);

// IngameAlertsBar__GetObjectFromHandle (sub_825B37D0, stage 1 ui_game). (As in ui_xui_ingame_journal_alerts_pending.h.)
IngameAlertsBar_s* IngameAlertsBar__GetObjectFromHandle(uint32_t handle);

}  // namespace detip::native::ui

namespace detip::native::cursor {

// cursorCameraTick(camera, controls, pos, rot) (rex_cursorCameraTick_822C1E88): the main cursor's camera moved with
// it. Not decompiled in stage 1.
void cursorCameraTick(cursorCamera_s* camera, cursorControls_s* controls, const ml::mlVec* pos, const ml::mlRot_s* rot);

// ---------------------------------------------------------------------------------------------------------------------
// The marker (stage 1 cursor_marker.cpp and cursor_marker/): its functions and the fields the cursor reads, for the
// marker's agent to define over its native cursorMarker_s
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerKill(holder) (sub_822DA408): the marker taken apart and freed, *holder read for it.
void cursorMarkerKill(Ptr<cursorMarker_s>* holder);

// cursorMarkerCrateRelease(cursor) (sub_822CD548): the crate the cursor unpacks let go.
void cursorMarkerCrateRelease(cursorInst_s* cursor);

// cursorMarkerSetPosRot(marker, pos, rot) (sub_822DB5B8): the marker placed with its cursor.
void cursorMarkerSetPosRot(cursorMarker_s* marker, const ml::mlVec* pos, const ml::mlRot_s* rot);

// cursorMarkerMove(marker, dest, rot, outDest, outRot, moved) (sub_822DB408): the destination the marker gives the
// cursor this tick (outDest and outRot start as the cursor's own).
void cursorMarkerMove(cursorMarker_s* marker, const ml::mlVec* dest, const ml::mlRot_s* rot, ml::mlVec* outDest, ml::mlRot_s* outRot, uint32_t moved);

// cursorMarkerCloseStarMenu(marker) (sub_822E09B8). (As in support_pinata_shop_pending.h.)
void cursorMarkerCloseStarMenu(cursorMarker_s* marker);

// cursorMarkerIsCarrying(marker) (sub_822E0938). (As in support_pinata_garden_pending.h.)
uint32_t cursorMarkerIsCarrying(cursorMarker_s* marker);

// cursorMarkerShopExit(marker, a) (sub_822D8658): the shop left. (As in cursor_cookiecutter_pending.h.)
void cursorMarkerShopExit(cursorMarker_s* marker, uint32_t a);

// cursorMarkerGetEverythingBrentNeedsForCursorDeflection(marker, pos, dest, size, carrySize) (sub_822E0E48): where the
// marker's cursor is and where it heads, and its tokens' sizes. Returns whether it stays put.
uint32_t cursorMarkerGetEverythingBrentNeedsForCursorDeflection(cursorMarker_s* marker, ml::mlVec* pos, ml::mlVec* dest, float* size, float* carrySize);

// cursorMarkerMessage(marker, msg) (sub_822CDB48), cursorMarkerTick(marker) (sub_822DA750) and
// cursorMarkerEndOfScene(marker) (sub_822DA650).
void cursorMarkerMessage(cursorMarker_s* marker, obj::objMsg_s* msg);
void cursorMarkerTick(cursorMarker_s* marker);
void cursorMarkerEndOfScene(cursorMarker_s* marker);

// The scene of the marker's star menu (+1028, -1 while the star menu is shut). Read inline. (As in
// cursor_inst_pending.h.)
int32_t cursorMarkerGetStarMenuScene(const cursorMarker_s* marker);

// The marker's holding word (+16, set while it holds its path and its tokens are stopped) and the word at +28 cleared
// and set with it. Read and written inline.
int32_t* cursorMarkerGetHolding(cursorMarker_s* marker);
int32_t* cursorMarkerGetHeldNode(cursorMarker_s* marker);

// Whether the marker is attached to (carries) an avatar (+1012) and the frontend controller it steps between the menu's
// items (+1404). Read inline.
int32_t cursorMarkerGetAttachedToAvatar(const cursorMarker_s* marker);
entity::scenecontrol::entitySceneControlPinataFrontendInst_s* cursorMarkerGetFrontend(const cursorMarker_s* marker);

}  // namespace detip::native::cursor
