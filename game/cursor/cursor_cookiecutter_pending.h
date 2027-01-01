#pragma once

// cursor_area, cursor_cookiecutter and cursor_couchsocial, native: what the area, its rasterizer, the cookie cutter and
// the couch social steps call that has no native version yet. Declared only, with the guest symbol each stands for;
// they get their definitions when their modules go native. Signatures repeat the ones other pending headers already
// have where those match what the original passes.
//
// Fields the original reads or writes inline in structures of modules that are not native (the live sessions and
// users, the ui system and its can do sets, the app's scene units, the challenge requirements, a model's switch states)
// are declared as accessors with the offset they stand for. The cursor's own pending declarations (the marker's fields,
// the player keys, the app's scene units) are in cursor_pending.h, which this header includes.

#include <cstdint>

#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"
#include "platform/platform_online_types.h"

namespace detip::native::anim {

struct animPose_s;  // a model's pose (stage 1 game/anim)

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;
struct diggablesurfaceFinVertex_s;

// diggableSurfaceLockVB(surface, index, out) (sub_82301AE8) and diggableSurfaceUnlockVB(surface, index) (sub_82301B70).
// (As in diggablesurface_pending.h.)
void diggableSurfaceLockVB(diggablesurfaceInst_s* surface, uint32_t index, diggablesurfaceFinVertex_s** out);
void diggableSurfaceUnlockVB(diggablesurfaceInst_s* surface, uint32_t index);

}  // namespace detip::native::diggablesurface

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

// The app's scene units (appSceneWorkspace_s at 0x83D26F70, five of 504 bytes from +144): a unit's state (+8, 0 while
// it shows). Read inline. The word the couch join reads at the workspace's +7540 (0x83D28CE4) is the count of the
// game's own cutscenes allocated, native in game/cutscene (appGetAllocatedCutscenes).
int32_t appSceneWorkspaceGetUnitState(uint32_t unit);
uint32_t appGetAllocatedCutscenes();

}  // namespace detip::native::app

namespace detip::native::scene {

// The scene's diggable surface avatar (the word at +1644 points 2400 bytes into it; null when the word is 0). Read
// inline. (As in avatar_pending.h.)
avatar::avatarInst_s* sceneMainGetDiggableSurfaceAvatar(const app::appScene_s* scene);

}  // namespace detip::native::scene

namespace detip::native::avatar {

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (Also in bif_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// The model's switch states (+212, two bits a switch). Read and written inline. (As in avatar_pending.h.)
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::garden {

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero when the garden budget takes one more of tag.
// (As in bif_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

}  // namespace detip::native::garden

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in support_pinata_avatar_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::challenge {

struct challengeRequirementInst_s;  // a player's challenge requirements (stage 1 game/challenge)

// The challenge requirements' size (1904 bytes on the guest), and meInitReqsInst(reqs, aid) (sub_822BEDD8). (As in
// player_pending.h.)
uint32_t challengeRequirementInstSize();
void meInitReqsInst(challengeRequirementInst_s* reqs, const uint8_t* aid);

// The requirements' own aid (+0, an assetId_s of 8 bytes) and the word at +1900 a load sets to -1. Read and written
// inline.
uint8_t* challengeRequirementInstGetAid(challengeRequirementInst_s* reqs);
uint32_t* challengeRequirementInstGetWord1900(challengeRequirementInst_s* reqs);

}  // namespace detip::native::challenge

namespace detip::native::platform::online {

struct XnAddr_s;  // a box's title address (below)

}  // namespace detip::native::platform::online

namespace detip::native::live {

struct liveSessionGroup_s;    // a session's member group, as game/live has it
struct liveNetworkAddress_s;  // a box's address, as game/live has it

struct liveSessionInst_s;    // a live session
struct liveMsgAddress_s;     // a box's address
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
struct liveSessionUser_s;    // a member's user (its connection)

// The sessions by key (g_liveSessions: the word at 0x82C4A4EC + 4 * key), a session's key (+4), the word at +52 (its
// kind), its state (+12, 0 idle), public places (+144), whether this box hosts it (+484), its own member (+508), its
// host's address (+116), its member table (+176), member count (+460) and member keys (+468, a byte each). Read and
// written inline. (As in ui_xui_ingame_competition_lobby_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
uint32_t liveSessionInstGetKey(const liveSessionInst_s* session);
uint32_t liveSessionInstGetKind(const liveSessionInst_s* session);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetPublicPlaces(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);
uint8_t liveSessionInstGetOwnMember(const liveSessionInst_s* session);
liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session);
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);

// A session's private places (+136, read beside the public ones), its places and places in use (+452, +456) and its
// word at +492 (set once this box has joined; the lobby header has its setter). Read inline.
int32_t liveSessionInstGetPrivatePlaces(const liveSessionInst_s* session);
uint32_t liveSessionInstGetPlaces(const liveSessionInst_s* session);
uint32_t liveSessionInstGetPlacesUsed(const liveSessionInst_s* session);
uint32_t liveSessionInstGetWord492(const liveSessionInst_s* session);

// A member's user (its +4, null for none), a user's flags (+12: bit 0 connected, bit 1 a local guest) and whether it is
// set up (+24). Read inline. (As in ui_xui_ingame_competition_lobby_pending.h.)
liveSessionUser_s* liveSessionGroupGetUser(liveSessionGroup_s* group, int32_t member);
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);
uint32_t liveSessionUserGetSetUp(const liveSessionUser_s* user);

// The users (0x82C4AC70, 72 bytes each): the gamertag (+28) and the gamer id (+64). Read inline. (As in
// ui_xui_ingame_competition_lobby_pending.h.)
const char16_t* liveUserGroupGetName(uint32_t user);
uint64_t liveUserGroupGetXuid(uint32_t user);

// liveSessionGroupFindFreeSlotId(members) (sub_82235610), liveSessionGroupAdd(members, a, kind, xuid, gamertag, user,
// slot, address, b, c, private, d, e) (sub_822343D8) and liveSessionGroupGetAddress(members, member) (sub_82235540).
// (As in ui_xui_ingame_competition_lobby_pending.h.)
int32_t liveSessionGroupFindFreeSlotId(liveSessionGroup_s* group);
uint32_t liveSessionGroupAdd(liveSessionGroup_s* group, uint32_t key, uint32_t flags, const uint64_t* xuid, const char16_t* gamertag, uint32_t userIndex, uint32_t slotUser, const platform::online::XnAddr_s* xnaddr, uint32_t wait, uint32_t unused9, uint32_t privateSlot, const liveNetworkAddress_s* unused11, uint32_t nat);  // as live.h
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// liveSessionInstIsHosting(session) (sub_821C2158). (As in ui_xui_ingame_competition_lobby_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveSessionGetNatType() (sub_8223A430): the NAT type (1 moderate, 2 strict). (As in support_pinata_msg_pending.h.)
int32_t liveSessionGetNatType();

// liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel, header, buffer, bits, address, c, d, e, f) (sub_82230E28).
// (As in ui_xui_ingame_competition_lobby_pending.h.)
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

}  // namespace detip::native::live

namespace detip::native::game {

// gameLiveSessionGet(sessionKey) (sub_824D7268; native in game_live_session.cpp, as game_live.h declares it): the game's
// live session of a key, and its kind (its word at +0x34, which the original reads inline).
struct gameLiveSession_s;
gameLiveSession_s* gameLiveSessionGet(uint32_t sessionKey);
uint32_t gameLiveSessionGetKind(const gameLiveSession_s* session);

}  // namespace detip::native::game

namespace detip::native::platform::online {

uint32_t GetTitleXnAddr(XnAddr_s* address);

}  // namespace detip::native::platform::online

namespace detip::native::ui {

struct uiXuiSystem_s;  // the XUI system

// The signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C). (As in entity_avatar_pinata_signpost_pending.h.)
uint32_t uiSystemInstGetUserIndex();

// g_uiXuiSecondCursorPending (0x83D21714): set when a scene switch leaves the second cursor to come back. (As in
// entity_avatar_pinata_signpost_pending.h.)
uint32_t& uiXuiGetSecondCursorPending();

// Whether the tutorial has released the game it froze (the guest word at 0x83DC25F0). (As in
// entity_avatar_pinata_prop_pending.h.)
uint32_t uiTutorialGetReleased();

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8: two of 248 bytes) and the one in use (the word at
// 0x83DC25D8): a set's hold count at `offset`. Read and written inline. (As in cursor_tool_bag_pending.h.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// uiGameCanDoCreateSecondCursor() (sub_825AF750): nonzero while the game lets a second cursor be made.
uint32_t uiGameCanDoCreateSecondCursor();

// The XUI system's time since the last couch join was started (+392). Read inline.
float uiXuiSystemGetJoinTimer(const uiXuiSystem_s* system);

// Whether the XUI system has a menu open: its handle manager (+84) has a menu list (+560) whose list (+8) holds
// entries (+8 nonzero) and whose first entry (+4) is not -1. Read inline.
uint32_t uiXuiSystemIsMenuOpen(const uiXuiSystem_s* system);

}  // namespace detip::native::ui

namespace detip::native::support {

// g_happy_meter_events_frozen_flag (0x83DC25EC): nonzero while the happy meter's events are frozen. Read inline. (As
// in entity_avatar_pinata_bifplant_pending.h.)
int32_t supportPinataGetHappyMeterEventsFrozen();

}  // namespace detip::native::support

namespace detip::native::cursor {

// cursorControlsSetType(controls, type) (sub_822C2B20, stage 1 cursor_controls.cpp): the control scheme set.
void cursorControlsSetType(cursorControls_s* controls, uint32_t type);

// cursorNetSyncSendAreaAction(cursor, action) (sub_822E4398, stage 1 cursor_netsync.cpp): an area action sent to the
// other boxes.
void cursorNetSyncSendAreaAction(cursorInst_s* cursor, uint32_t action);

// cursorCookieCutterStepState(cursor, a) (sub_822C5388): the cookie cutter's state stepped on. Stage 1 decompiles it
// in game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.cpp.
void cursorCookieCutterStepState(cursorInst_s* cursor, uint32_t a);

// cursorMarkerShopUndoAll(marker, target) (sub_822D7E20) and cursorMarkerShopExit(marker, a) (sub_822D8658): a shop's
// purchases undone and the shop left. (As in entity_scenecontrol_pinata_garden_pending.h.)
void cursorMarkerShopUndoAll(cursorMarker_s* marker, void* target);
void cursorMarkerShopExit(cursorMarker_s* marker, uint32_t a);

}  // namespace detip::native::cursor
