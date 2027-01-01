#pragma once

// ui_xui_ingame_competition_lobby, native: what the competition lobby and its slots call that has no native version
// yet, other than the XUI side of ui_xui_ingame_avatar_xui_pending.h. Declared only, with the guest symbol each stands
// for. Fields the original reads inline from structures with no native layout yet (the live sessions and users, the
// competition workspace, the scene table, the scrolly list, the journal cursor, the garden) are accessors with the
// offset or address the original uses. The lobby's ui params asset is a raw asset record: its fields come through the
// uiCompetitionLobbyData accessors, which a native loader fills from the installed json.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/game_live/game_live_types.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_data.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_types.h"
#include "ml/ml_types.h"
#include "platform/platform_online_types.h"
#include "render/render_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::pinataactor {
struct pinataactorAccessories_s;  // the accessories an actor wears (pinataactor_types.h)
}  // namespace detip::native::pinataactor

namespace detip::native::model {
struct modelInst_s;  // a model (glModel_s)
}  // namespace detip::native::model

namespace detip::native::stats {

struct statsCommon_s;  // a stats record (game/stats)

}  // namespace detip::native::stats

namespace detip::native::support {
struct supportPinataLabelWorkspace_s;  // the garden's labels (support_pinata_label_types.h)
}  // namespace detip::native::support

namespace detip::native::live {
struct liveSessionInst_s;  // a live session
struct netPackInst_s;      // a net pack

// The invites in flight (0x82C495D4, liveInviteUnit_s blocks), which a lobby slot's invite queues (native in
// live_workspace.cpp), and the fields of a unit the lobby fills: its mode, the friend's xuid and the invite's text
// (the head of liveInviteUnit_s, whose live_types.h clashes with this header).
struct liveInviteUnitHead_s {
  uint32_t mode;           // +0x00
  uint8_t unknown_04[4];   // +0x04
  uint64_t xuid;           // +0x08
  Ptr<char16_t> message;   // +0x10
};
ds::dsList2_s* liveInviteGetList();

}  // namespace detip::native::live

namespace detip::native::app {

struct appScene_s;      // a scene's main workspace
struct appSceneSlot_s;  // one of the app's five scene slots (504 bytes from 0x83D27000)

// The scene a scene slot in the state holds, null when none is; the active scene is in state 1. Inlined by the
// original. (As in avatar_pending.h.)
appScene_s* appSceneGetSceneInState(int32_t state);

// appSceneGetThreadWorkspace(id) (sub_821CAC58). (As in the garden pending headers.)
appScene_s* appSceneGetThreadWorkspace(int32_t id);

// The app's scene slots (0x83D27000, five of 504 bytes): the scene a slot holds (+4), a word the lobby sets (+12) and
// the slot's id (+16). Read and written inline.
inline constexpr uint32_t kAppSceneSlotCount = 5;
appSceneSlot_s* appSceneGetSlot(uint32_t index);
appScene_s* appSceneSlotGetScene(const appSceneSlot_s* slot);
void appSceneSlotSetWord12(appSceneSlot_s* slot, uint32_t value);
int32_t appSceneSlotGetId(const appSceneSlot_s* slot);

// An app scene's word at +132 (9 while it shows the kicked popup's scene). Read inline.
int32_t appSceneGetWord132(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorInst_s;   // a player's cursor (game/cursor)
struct cursorMain_s;   // the scene's cursors (+2280 of the pinata workspace)

// The scene's cursors (the pinata workspace +18944, its +2280) and their first (+20) and partner (+24) cursors; a
// cursor's position (+3924) and pad (the signed byte at +5016). Read inline. (The first two as in
// ui_xui_ingame_avatar_pending.h.)
cursorMain_s* appSceneGetCursorMain(const app::appScene_s* scene);
cursorInst_s* cursorMainGetFirstCursor(const cursorMain_s* cursors);
cursorInst_s* cursorMainGetPartnerCursor(const cursorMain_s* cursors);
const ml::mlVec* cursorInstGetPosition(const cursorInst_s* cursor);
int8_t cursorInstGetPadByte(const cursorInst_s* cursor);

// cursorCookieCutterRemoveSceneCursor(scene) (sub_822C3F80): native in game/cursor/cursor_cookiecutter.cpp. (As in
// cursor_cookiecutter.h.)
void cursorCookieCutterRemoveSceneCursor(app::appScene_s* scene);

}  // namespace detip::native::cursor

namespace detip::native::d3dx {

// D3DXQuaternionRotationYawPitchRoll(out, yaw, pitch, roll) (sub_82712728), D3DXQuaternionToAxisAngle(quaternion,
// axis, angle) (sub_827112D0) and D3DXQuaternionRotationAxis(out, axis, angle) (sub_82712520). (The first as in
// support_pinata_service_pending.h.)
ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll);
void D3DXQuaternionToAxisAngle(const ml::mlQuat* quaternion, ml::mlVec* axis, float* angle);
ml::mlQuat* D3DXQuaternionRotationAxis(ml::mlQuat* out, const ml::mlVec* axis, float angle);

}  // namespace detip::native::d3dx

namespace detip::native::ui {
struct uiLocTextArgList_s;  // the arguments a localised text is filled with
}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// CompetitionLobby__GetObjectFromHandle(handle) (sub_823D55A8): the competition lobby object of a handle. (As in
// entity_scenecontrol_pinata_frontend.h, where it is native.)
void* CompetitionLobby__GetObjectFromHandle(uint32_t handle);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

struct entityBodyPinataAnimalDragonTexture_s;  // a texture a dragon's or dinosaur's model swaps (entity_body_types.h)

// A competitor's own fields the lobby writes (entityAvatarPinataCompetitorInst_s, entity_avatar_pinata_cameratarget_types.h,
// whose header can not be included beside the scene control pending headers it brings in): its variant (+3012), its
// accessories (+3016) and its six textures (+5384). Written inline (native in entity_avatar_pinata_competitor_fields.cpp).
// entityAvatarPinataCompetitor_meSetRank(avatar, rank) (sub_82327980). (As in entity_avatar_pinata_competitor.h.)
int32_t* entityAvatarPinataCompetitorGetVariant(avatar::avatarInst_s* avatar);
pinataactor::pinataactorAccessories_s* entityAvatarPinataCompetitorGetAccessories(avatar::avatarInst_s* avatar);
entityBodyPinataAnimalDragonTexture_s* entityAvatarPinataCompetitorGetTextures(avatar::avatarInst_s* avatar);
void entityAvatarPinataCompetitor_meSetRank(avatar::avatarInst_s* inst, uint32_t rank);

}  // namespace detip::native::entity

namespace detip::native::game {

// What a popup or a character's line calls when it is done, with the context it was given; the callback a line calls
// when it is answered. (As in the scene control pending headers.)
using gameEventPopupFunc = void (*)(void* context);
using gameEventCallbackFunc = void (*)(void* context, uint32_t unused, uint32_t signedIn);

// gameEventSendCharacterFromTableEx(character, line, ...) (sub_824CB760), gameEventSendCharacterFromTableWithArgs
// (sub_824CB3D0), gameEventCreateButtonsAndPopup(handle, pip, owner, event, callback, context) (sub_824CC290) and
// gameEventDestroyButtonsAndPopup(handle, pip, a) (sub_824CC3B8). (As in the scene control pending headers.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, void* owner, uint32_t c, gameEventPopupFunc callback, void* context, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);
uint32_t gameEventSendCharacterFromTableWithArgs(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, uint32_t b, uint32_t c, gameEventCallbackFunc callback, void* context, uint32_t d, uint32_t user);
uint32_t gameEventCreateButtonsAndPopup(uint32_t* handle, uint32_t* pip, void* owner, uint32_t event, gameEventPopupFunc callback, void* context);
void gameEventDestroyButtonsAndPopup(uint32_t* handle, uint32_t* pip, uint32_t a);

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

gameLiveSession_s* gameLiveSessionGetCompetition();

// gameLiveSessionIsInactive(session) (sub_824D7200), gameLiveSessionShutdown(session) (sub_824D7120),
// gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts() (sub_824D1E90), gameLiveSessionSetMode(session,
// mode) (sub_824D79B0), gameLiveSessionPropertiesSetMode(mode) (sub_824CF4E8), gameLiveSessionGet(key) (sub_824D7268)
// and gameLiveMainBeginSearch(kind, type, a, b) (sub_824CD8E0).
uint32_t gameLiveSessionIsInactive(uint32_t session);
void gameLiveSessionShutdown(uint32_t session);
void gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
void gameLiveSessionSetMode(gameLiveSession_s* session, uint32_t mode);
void gameLiveSessionPropertiesSetMode(uint32_t mode);
gameLiveSession_s* gameLiveSessionGet(uint32_t sessionKey);  // as game_live.h, viewed as above
void gameLiveMainBeginSearch(uint32_t network, uint32_t mode, uint32_t kind, const uint32_t* params);  // as game_live.h

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;  // the garden being played (stage 1 game/garden)

// gardenMainGetGarden() (sub_824E10D8), and its label workspace (the word at +19208). Read inline.
gardenMain_s* gardenMainGetGarden();
support::supportPinataLabelWorkspace_s* gardenMainGetLabelWorkspace(const gardenMain_s* garden);

// The garden's played seconds (its +19964), read inline through the scene's garden. (Native in garden_access.cpp.)
float gardenMainGetPlayedSeconds(const gardenMain_s* garden);

// meSetTabEntryValue(scene, entry, value) (sub_825C58F0) on a pinata scene with tab entries. (As in garden.h.)
struct gardenTabScene_s;
int32_t meSetTabEntryValue(gardenTabScene_s* scene, uint32_t entry, int32_t value);

}  // namespace detip::native::garden

namespace detip::native::gl {

// A model's switch states (+212): two bits a switch. Written inline. (As in entity_avatar_pinata_fence_pending.h.)
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);

// glModelSetColourDisplacementBlendByName(model, name, blend) (sub_822263D0). (As in avatar_pending.h.)
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// The guest C runtime's: wcsncpy_s (sub_82ADE758), strncpy_s (sub_82ADE340), sprintf_s (sub_82ADE598), strstr
// (sub_82ADEBD8) and lstrlenW (sub_82B0A598). (As in the other pending headers.)
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);
const char* strstr(const char* haystack, const char* needle);
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::libcmt

namespace detip::native::platform::online {

struct XnAddr_s;  // a box's title address (below)

}  // namespace detip::native::platform::online

namespace detip::native::live {

struct liveSessionGroup_s;       // a session's member group, as game/live has it
struct liveMsg_s;                // a received live message
struct liveMsgAddress_s;         // a box's address
struct liveNetworkAddress_s;     // a box's address as game/live has it
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
struct liveSessionUser_s;        // a member's user (its connection)
struct liveSearchResultsUnit_s;  // a node of the live search's results
struct liveSearchResult_s;       // a search result

// The sessions by key (g_liveSessions: the word at 0x82C4A4EC + 4 * key, +28 for key 101), a session's key (+4), the
// word at +52 (its kind, which the add player message carries), its type (+0, 1 once the lobby runs), state (+12, 0 idle), public places (+144), whether this box hosts it (+484), its word at +492
// (set once this box has joined), its own member (+508), its host's address (+116), its requests (a page list at +612),
// its member table (+176), member count (+460) and member keys (+468, a byte each). Read and written inline. (The
// common ones as in avatar_pending.h and the scene control pending headers.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
uint32_t liveSessionInstGetKey(const liveSessionInst_s* session);
uint32_t liveSessionInstGetKind(const liveSessionInst_s* session);
int32_t liveSessionInstGetType(const liveSessionInst_s* session);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetPublicPlaces(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);
void liveSessionInstSetWord492(liveSessionInst_s* session, uint32_t value);
uint8_t liveSessionInstGetOwnMember(const liveSessionInst_s* session);
const liveNetworkAddress_s* liveSessionInstGetHostAddress(const liveSessionInst_s* session);  // live_access.cpp
ds::dsPageList_s* liveSessionInstGetRequests(liveSessionInst_s* session);
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);

// A member table's members in play (+276), a member's user (its +4, null for none) and invited word (its +12), and a
// user's flags (+12: bit 0 connected, bit 1 ready), whether it is set up (+24), its gamer id (+16), its gamertag (+28),
// its pad (+60), its box's key (the signed byte at +56104), its member key (+56105), whether its join was confirmed
// (+56100) and its join address (+56128, set when its +16 is). Read and written inline.
int32_t liveSessionGroupGetPlaying(const liveSessionGroup_s* group);
liveSessionUser_s* liveSessionGroupGetUser(liveSessionGroup_s* group, int32_t member);
uint32_t liveSessionGroupGetInvited(const liveSessionGroup_s* group, int32_t member);
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);
uint32_t liveSessionUserGetSetUp(const liveSessionUser_s* user);
uint64_t liveSessionUserGetXuid(const liveSessionUser_s* user);
const char16_t* liveSessionUserGetName(const liveSessionUser_s* user);
uint32_t liveSessionUserGetPad(const liveSessionUser_s* user);
int8_t liveSessionUserGetBoxKey(const liveSessionUser_s* user);
uint8_t liveSessionUserGetMemberKey(const liveSessionUser_s* user);
uint32_t* liveSessionUserGetConfirmed(liveSessionUser_s* user);
liveMsgAddress_s* liveSessionUserGetJoinAddress(liveSessionUser_s* user);
uint32_t liveMsgAddressIsSet(const liveMsgAddress_s* address);

// The users (0x82C4AC70, 72 bytes each): signed in (+16), the gamertag (+28), the gamer id (+64) and the session key
// byte (+77); the default user group (+4 of the first). The ui system's user (MeUiSystemInst +44). Read inline. (The
// common ones as in the other pending headers.)
int32_t liveUserGroupIsSignedIn(uint32_t user);
const char16_t* liveUserGroupGetName(uint32_t user);
uint64_t liveUserGroupGetXuid(uint32_t user);
uint8_t liveUserGroupGetSessionKeyByte(uint32_t user);
int32_t liveUserGroupGetDefault();
uint32_t liveUiSystemGetUser();

// liveUserGroupGetSessionKey(user, key) (sub_8223EA30) and liveUserGroupIsDefaultUserInSession(a) (sub_8223EAC8).
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t key);
int32_t liveUserGroupIsDefaultUserInSession(uint32_t a);

// The session group calls: liveSessionGroupUserIsSet(session, key) (sub_8223A208), liveSessionGroupUserIsLocal(session,
// key, a) (sub_8223A278), liveSessionGroupUserIsActive(session, key) (sub_8223A138), liveSessionGroupGetUser(session,
// key) (sub_8223A1B0), liveSessionGroupAreAllUsersAddedByAll(session) (sub_8223A388), liveSessionGroupFindFreeSlotId
// (members) (sub_82235610), liveSessionGroupAdd(members, a, kind, xuid, gamertag, user, slot, address, b, c, private,
// d, e) (sub_822343D8), liveSessionGroupRemoveByKeyOrAddress(members, key, address, reason) (sub_82234858),
// liveSessionGroupGetSessionKeyFromIdAndSlot(members, xuid, slot) (sub_82235300), liveSessionGroupGetSessionKeyFromId
// (members, xuid) (sub_822351D8) and liveSessionGroupGetAddress(members, member) (sub_82235540).
int32_t liveSessionGroupUserIsSet(uint32_t session, uint32_t key);
uint32_t liveSessionGroupUserIsLocal(uint32_t sessionKey, uint32_t userKey);
uint32_t liveSessionGroupUserIsActive(uint32_t session, uint32_t key);
liveSessionUser_s* liveSessionGroupGetUser(uint32_t session, uint32_t key);
int32_t liveSessionGroupAreAllUsersAddedByAll(uint32_t session);
int32_t liveSessionGroupFindFreeSlotId(liveSessionGroup_s* group);
uint32_t liveSessionGroupAdd(liveSessionGroup_s* group, uint32_t key, uint32_t flags, const uint64_t* xuid, const char16_t* gamertag, uint32_t userIndex, uint32_t slotUser, const platform::online::XnAddr_s* xnaddr, uint32_t wait, uint32_t unused9, uint32_t privateSlot, const liveNetworkAddress_s* unused11, uint32_t nat);  // as live.h
uint32_t liveSessionGroupRemoveByKeyOrAddress(liveSessionGroup_s* group, uint32_t key, const liveNetworkAddress_s* address, uint32_t reason);
uint32_t liveSessionGroupGetSessionKeyFromIdAndSlot(liveSessionGroup_s* group, uint64_t id, uint32_t slot);
uint32_t liveSessionGroupGetSessionKeyFromId(liveSessionGroup_s* group, uint64_t id);
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// The session calls: liveSessionInstIsActive(session) (sub_82239F10), liveSessionInstIsHosting (sub_821C2158),
// liveSessionInstIsClient (sub_821C21A8), liveSessionInstIsMultiplayerGame (sub_8223A0D0),
// liveSessionInstIsActiveOrInLobbyByKey(key) (sub_82239FF0), liveSessionInstSwapPublicForPrivate(session)
// (sub_82239DF8), liveSessionInstRemoveBox(session, key) (sub_82238F80), liveSessionInstJoinFromSearch(kind, group,
// index, places, a, channel, b, c) (sub_82239950), liveSessionGetNatType(session) (sub_8223A430),
// liveSessionObjSyncFindEntry(xuid) (sub_8223C620) and liveNetworkAddressAreEqual(a, b) (sub_82232400).
int32_t liveSessionInstIsActive(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);
uint32_t liveSessionInstIsClient(uint32_t session);
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);
int32_t liveSessionInstIsActiveOrInLobbyByKey(uint32_t key);
void liveSessionInstSwapPublicForPrivate(uint32_t session);
void liveSessionInstRemoveBox(liveSessionInst_s* session, uint32_t key);
uint32_t liveSessionInstJoinFromSearch(uint32_t network, uint32_t sessionKey, uint32_t result, uint32_t b, uint32_t c, uint32_t d, uint32_t e, void* startArg);  // as live.h
int32_t liveSessionGetNatType();
liveSessionUser_s* liveSessionObjSyncFindEntry(const uint64_t* xuid);
int32_t liveNetworkAddressAreEqual(const liveNetworkAddress_s* a, const liveNetworkAddress_s* b);  // native in game/live

// Sending: liveSessionGroupSendMessage(session, mode, target, a, msgId, channel, header, buffer, bits, b)
// (sub_82234160), liveSessionSendMessage(group, mode, key, a, msgId, kind, data, b, bits) (sub_822340F8),
// meLiveSessionGroupSendToSingleBox(session, a, address, b, msgId, channel, header, buffer, bits, c) (sub_822342A0)
// and liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel, header, buffer, bits, address, c, d, e, f) (sub_82230E28).
// Native in game/live, as live.h declares them.
struct liveMsgsStorage_s;
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* inst, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, uint32_t sendNow);
uint32_t liveSessionSendMessage(uint32_t sessionKey, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits);
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* inst, uint32_t memberKey, const liveNetworkAddress_s* address, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, uint32_t sendNow);
uint32_t liveMsgsOutboxSendEx(Ptr<liveMsgsStorage_s>* storagePtr, uint32_t from, uint32_t channel, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveNetworkAddress_s* address, uint32_t a, int32_t lock, int32_t terminate, uint32_t d);

// The inbox: liveMsgsInboxRegisterHandler(handler, min, max, iAmWhiteNoise, context) (sub_8222EF98),
// liveMsgsInboxUnregisterHandler(handler) (sub_8222F038) and liveMsgsInstUnpackUsingStaticBufferForEx(msg, header,
// buffer, a, msgOffset) (sub_822308F0). The handler reads the sending member's user and address. Native in game/live,
// as live.h and live_types.h declare them.
using liveMsgsInboxHandlerFunc = uint32_t (*)(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);
uint32_t liveMsgsInboxRegisterHandler(liveMsgsInboxHandlerFunc handler, uint32_t min, uint32_t max, int32_t iAmWhiteNoise, void* context);
void liveMsgsInboxUnregisterHandler(uint32_t id);
void liveMsgsInstUnpackUsingStaticBufferForEx(const uint8_t* src, void* data, uint8_t* extra, uint32_t* extraBitsPtr, uint32_t bitOffset);

// The friends list: liveFriendsListSetup(list, user, properties) (sub_8222CF58), liveFriendsListTick(list)
// (sub_8222D148) and liveFriendsListRelease(list) (sub_8222CEE8); made with RtlAllocateHeap (19852 bytes on the guest),
// natively liveFriendsListAllocate. Its state (+8, 2 ready), its count (+4) and a friend's gamer id (+56) and name (+64,
// ANSI) of its 196 byte entries. Read inline.
liveFriendsList_s* liveFriendsListAllocate();
void liveFriendsListSetup(liveFriendsList_s* list, uint32_t user, uint32_t properties);
int32_t liveFriendsListTick(liveFriendsList_s* list);
void liveFriendsListRelease(liveFriendsList_s* list);
int32_t liveFriendsListGetState(const liveFriendsList_s* list);
uint32_t liveFriendsListGetCount(const liveFriendsList_s* list);
uint64_t liveFriendsListGetXuid(const liveFriendsList_s* list, uint32_t index);
const char* liveFriendsListGetName(const liveFriendsList_s* list, uint32_t index);

// The live search (0x82C49630): its state (+4, 2 failed) and the places the next session asks for (+3716); its results
// (0x83D3CA3C: +4 the first node, +8 the count; a node's next at +4 and result at +8; a result's xuid at +32 and session
// at +52, its host's name at +0). liveSearchInstEnd() (sub_82233B90) and liveSearchResultsUnitRelease(node) (sub_82233CC8).
int32_t liveSearchInstGetState();
void liveSearchInstSetNumUsers(uint32_t users);  // the places the next session asks for (+3716; as live.h)
liveSearchResultsUnit_s* liveSearchResultsGetFirst();
int32_t* liveSearchResultsGetCount();
liveSearchResultsUnit_s* liveSearchResultsUnitGetNext(const liveSearchResultsUnit_s* node);
void liveSearchInstEnd();
void liveSearchResultsUnitRelease(liveSearchResultsUnit_s* node);

// The inbox's white noise word (0x83D3C938; the join sets bit 1, the competition session's) and the live main state
// (0x83D3C8A0; 2, signed in to Live, verifies names at once). Read and written inline.
uint32_t* liveMsgsInboxGetSessionFlags();
int32_t liveNetGetStringVerifyMode();

// The string verify: liveSupportStringVerifyReleaseData(verify) (sub_8223E230), liveSupportStringVerifyAddString
// (verify, text) (sub_8223E2E8), liveSupportStringVerifyHasFinishedProcessing(verify, done) (sub_8223E348) and
// meExecuteStringVerify(verify) (sub_8223E420); a verify's first string (the text of its strings' first block, at
// its +2) and the code of its reply (the reply's word at +2, 997 without one). Read inline.
void liveSupportStringVerifyReleaseData(liveSupportStringVerify_s* verify);
uint32_t liveSupportStringVerifyAddString(liveSupportStringVerify_s* verify, const char16_t* text);
uint32_t liveSupportStringVerifyHasFinishedProcessing(liveSupportStringVerify_s* verify, uint32_t* done);
uint32_t meExecuteStringVerify(liveSupportStringVerify_s* verify);
const char16_t* liveSupportStringVerifyGetString(const liveSupportStringVerify_s* verify);
int32_t liveSupportStringVerifyReplyGetResult(const void* reply);

}  // namespace detip::native::live

namespace detip::native::net {

// The header pack of a live message (liveMsgsInst, 0x83D3C9B8), whose first field is the message id, and
// netPackInstCompressFrom(pack, buffer, data, a, bitOffset) (sub_8224EAE0). (As in asset_pending.h.)
live::netPackInst_s* liveMsgsInstGetLiveHeaderPack();
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);

}  // namespace detip::native::net

namespace detip::native::pad {

// padInfoInit(slot, kind, flags) (sub_82254150) and padInfoRelease(pad) (sub_82254400). (As in actor_pending.h.)
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t kind, uint32_t flags);
void padInfoRelease(padInfo_s* pad);

// The pads connected (0x82C4AC54) and each pad's bit (0x820EA0E4, constant data). Read inline.
uint32_t padGetConnected();
uint32_t padGetBit(uint32_t pad);

}  // namespace detip::native::pad

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38) and pinataobjGetLocNameOfStats(stats) (sub_82523B88). (As in
// ui_xui_ingame_avatar_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);
const char16_t* pinataobjGetLocNameOfStats(const stats::statsCommon_s* stats);

}  // namespace detip::native::pinataobj

namespace detip::native::platform::online {

// XShowGamerCardUI(user, xuid) (sub_82AFD150) and XUserGetSigninState(user) (sub_82AFC5E8). (As in
// ui_xui_ingame_competition_pending.h.) The box's title address (XNADDR, 36 bytes) and XNetGetTitleXnAddr
// (sub_829387B0): 0 while it is still being found. (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
uint32_t ShowGamerCardUI(uint32_t user, uint64_t xuid);
uint32_t GetSigninState(uint32_t user);
uint32_t GetTitleXnAddr(XnAddr_s* address);

}  // namespace detip::native::platform::online

namespace detip::native::player {

struct playerInst_s;  // a player

// The player the pinata code talks to (the player workspace at 0x83DBED4C). (As in ui_xui_ingame_avatar_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

}  // namespace detip::native::player

namespace detip::native::render {

// A label's D3D texture let go (D3DResource_Release, natively the renderer's Release). (As in
// entity_scenecontrol_pinata_competition_pending.h.)
void Release(TextureId texture);

}  // namespace detip::native::render

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in ui_xui_ingame_avatar_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiXuiScrollyListItem_s;

// The UI classes conversion's that ui_xui.h does not declare yet: a pinata scene's ability (its table at +460, a word
// per ability; 0 without the table).
uint32_t XuiClass_Scene_PinataGetAbility(const uiXuiScenePinata_s* self, uint32_t ability);

// The XUI system's calls: XuiSystem_c::GetInstance(manager, id) (sub_82297D28) and meGetSceneWorkspace(system, a)
// (sub_8229A530); the handle manager's scene lists (+432 the scene stack, +504 and +544 two scene lists: their first
// handle, -1 for none). (As in the other UI pending headers.)
uiXuiScenePinata_s* uiXuiSystemGetSceneInstance(uiXuiHandleManager_s* manager, uint32_t id);
app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, uint32_t a);
uint32_t uiXuiHandleManagerGetListHead(const uiXuiHandleManager_s* manager, uint32_t list);

// Whether the competition border shows (its +12880). (Native in ui_xui_ingame_competition_border.cpp.)
struct uiCompetitionBorder_s;
int32_t CompetitionBorderGetShowing(const uiCompetitionBorder_s* self);


// meSessionUsersReady() (sub_825FC090, the UI classes conversion's ui_xui_class_dynamictexture.cpp).
uint32_t meSessionUsersReady();


// XuiFigureSetStroke(figure, width, colour) (sub_826B4BF0), a figure's path text (XuiCopyString (sub_826AAA30) into its
// +36, bit 0 of its +152 set) and the XUI figure class (0x83E9D294). Read inline.
int32_t uiXuiFigureSetStroke(uiXuiHandle figure, float width, uint32_t colour);
void uiXuiFigureSetPath(void* figure, const char16_t* text);
uiXuiClass_s* uiXuiFigureClass();

// The journal cursor (the journal's conversion, ui_xui_ingame_journal.h, which can not be included beside the scene
// stand in): JournalCursor::JournalCursor(self, control, data) (sub_8260B998), Tick (sub_8260BB18), SetWanted
// (sub_8260BD18); made with operator new and let go with operator delete (natively JournalCursor_Allocate and
// JournalCursor_Delete); its lit word (+16) and wanted opacity (+64). Written inline.
struct JournalCursor_s;
JournalCursor_s* JournalCursor_Allocate();
void JournalCursor_Delete(JournalCursor_s* cursor);
JournalCursor_s* JournalCursor__JournalCursor(JournalCursor_s* self, uiXuiHandle control, void* data);
void JournalCursor__Tick(JournalCursor_s* self, float seconds);
void JournalCursor__SetWanted(JournalCursor_s* self, uint32_t target, uint32_t shown, const ml::mlVec2* position, double width, double height, double rotation, double scale, uint32_t lit, uint32_t now, uint32_t inParent);
void JournalCursorSetLit(JournalCursor_s* cursor, uint32_t lit);
void JournalCursorSetWantedOpacity(JournalCursor_s* cursor, float opacity);

// The element each user's focus is on (0x83EB07C0, a word per user) and without a user (0x83E9E1C8);
// Xui::_XuiElementSetFocus(element, user) (sub_826B1F18), the ui runtime's uiXuiElementSetFocus natively. Read inline.
uiXuiHandle uiXuiGetUserFocus(uint32_t user);
uiXuiHandle uiXuiGetNoUserFocus();
int32_t uiXuiElementSetFocus(uiXuiHandle element, uint32_t user);

// The ui: uiLocTextGetText(aid, group, name) (sub_8228D9B8), the localised text arguments (sub_825B4F30, sub_825B5128,
// sub_825B4F78), uiSystemMessageHandler(msg) (sub_8228E258), uiGamePlayBackScene(a, handle) (sub_825B4210),
// uiGameCanDoRelease34() (sub_825AF050), uiGameGetImageFromTag(tag, image) (sub_825B4698) and
// UiSystemPinata::PlayShortDownSfx(scene) (sub_825B6DF8); the ui game's current can do set (0x83DC23E8 +496) and a
// set's counters by offset (+52 and +244 of its 248 bytes), which the lobby counts up (native in ui_game.cpp).
const char16_t* uiLocTextGetText(const char* aid, const char* group, const char* name);
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);
uint32_t uiSystemMessageHandler(void* msg);
void uiGamePlayBackScene(uint32_t a, uint32_t handle);
void uiGameCanDoRelease34();
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);
void uiSystemPinataPlayShortDownSfx(app::appScene_s* scene);
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// The competition border (native in this group: ui_xui_ingame_competition_border.cpp): CompetitionBorder::ReturnToGarden
// (border) (sub_825E8E40) and CompetitionBorder::_MeSetSubState(border, state) (sub_825E8F08).
struct uiCompetitionBorder_s;
void CompetitionBorder__ReturnToGarden(uiCompetitionBorder_s* border);
void CompetitionBorder___MeSetSubState(uiCompetitionBorder_s* border, uint32_t state);

}  // namespace detip::native::ui

namespace detip::native::game {

// The session properties' workspace (0x83A59068) as the lobby's leave callback reads and writes it: its mode (+0),
// whether the lobby is up (the byte at +3644: below 1 not yet, 1 up) and the leave asked for (+3664). Read and written
// inline. (As in entity_scenecontrol_pinata_garden_pending.h.)
int32_t* gameLiveSessionPropertiesMode();
uint8_t* gameLiveSessionPropertiesOnline();
uint32_t* gameLiveSessionPropertiesSignInChanged();

}  // namespace detip::native::game

namespace detip::native::ui {

// The word at 0x83DC25E4, which the garden writes as its last panic's reason and the lobby reads as the game being up
// (1) before it opens its kicked popup. Read inline. (As in entity_scenecontrol_pinata_garden_pending.h.)
uint32_t* uiGameGetPanicReason();

// An element object's parent (its +40, an element object whose first word is its handle), as a handle; 0 without a
// parent. Read inline.
uiXuiHandle uiXuiElementObjectGetParentHandle(const void* element);

}  // namespace detip::native::ui
