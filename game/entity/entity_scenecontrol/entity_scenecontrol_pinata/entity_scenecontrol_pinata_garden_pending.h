#pragma once

// entity scenecontrol pinata garden and ambient tune, native: what entity_scenecontrol_pinata_garden.cpp and
// entity_scenecontrol_pinata_ambienttune.cpp call that has no native version yet, beyond entity_scenecontrol_pending.h.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures with no native layout yet (the garden, the player, the cursor and
// its marker and tool, the live sessions and their users, the session properties, the serialise manager, the clock
// state, the ui's XUI objects) and guest globals other modules own are declared as accessors with the offset or
// address the original uses. Declarations other pending headers already have are repeated word for word. The XUI
// calls are the ui layer's by names of our own, each with the guest function it stands for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/audio/audio.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::cursor {

struct cursorMain_s;    // the scene's cursors (stage 1 game/cursor)
struct cursorMarker_s;  // a cursor's marker
struct cursorTool_s;    // a cursor's tool

}  // namespace detip::native::cursor

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // a garden's diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::live {

struct liveMsg_s;               // a received live message
struct liveMsgsInboxHandler_s;  // a handler registered with the live messages' inbox
struct liveSessionInst_s;       // a live session
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
struct liveSessionUser_s;       // a member's user
struct netPackInst_s;           // a net pack description

}  // namespace detip::native::live

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state (stage 1 game/pinata)

}  // namespace detip::native::pinata

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::ui {

struct uiCompetitionLobby_s;

struct uiHandleManager_s;        // an XUI system's handle manager
struct JournalPlayerPhotos_s;    // the journal's player photos page (ui_xui_ingame_journal_playerstatus.h)
struct uiLocTextArgList_s;       // the arguments a localised text is filled with
struct uiXuiFocusManager_s;      // an XUI system's focus manager
struct uiXuiObject_s;            // a C++ instance of an XUI scene or element the ui made
struct uiXuiSystem_s;            // the XUI system the ui draws its scenes with

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataAmbientTuneInst_s;  // the ambient tune controller (this group)
struct entitySceneControlPinataFactoryInst_s;      // the factory controller (entity_scenecontrol_pinata_factory)
struct entitySceneControlPinataFight2Inst_s;       // the fight controller (entity_scenecontrol_pinata_fight2)

// entitySceneControlPinataFactoryGetParams(factory, kind) (sub_823C8B90): a fresh copy of the parameters of a kind the
// factory makes; the caller frees it. (native in this module: entity_scenecontrol_pinata_factory.cpp)
obj::objParams_s* entitySceneControlPinataFactoryGetParams(entitySceneControlPinataFactoryInst_s* factory, uint32_t kind);

// entitySceneControlPinataFactoryAddNewObject(factory, params, kind) (sub_823C8BF0): the object made from the
// parameters. (native in this module: entity_scenecontrol_pinata_factory.cpp)
obj::objInst_s* entitySceneControlPinataFactoryAddNewObject(entitySceneControlPinataFactoryInst_s* factory, obj::objParams_s* params, uint32_t kind);

// CompetitionLobby__GetObjectFromHandle(handle) (sub_823D55A8): the competition lobby object of an XUI handle. (native
// in this module: entity_scenecontrol_pinata_frontend.cpp)
void* CompetitionLobby__GetObjectFromHandle(uint32_t handle);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::app {

// The cutscenes allocated (the guest word at 0x83D28CE4). (As in scene_pinata_saving_pending.h.)
uint32_t appGetAllocatedCutscenes();

// The app's save file system's saving switch (appMainFileWorkspace_s +0x00 at 0x82BF6130). Read inline. (As in
// scene_pinata_saving_pending.h.)
int32_t appMainFileGetEnableSaving();

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. (As in obj_pending.h.)
appScene_s* appSceneGetActiveScene();

// The scene's game clock state: its +18944, that one's +2276, that one's +19204. Read inline. (As in bif_pending.h.)
pinata::pinataClockState_s* appSceneGetClockState(appScene_s* scene);

// The scene's first background (pinatabgInst_s): its node at +1644 is 2400 into it; null when there is none. (As in
// bif_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// The scene's mode (sceneMainWorkspace_s +0x84, sceneMode_e; 9 while it quits). Read inline.
int32_t appSceneGetMode(const appScene_s* scene);

// The scene's stream stacks (sceneMainWorkspace_s +3832). Read inline. (As in entity_scenecontrol_pinata_mate_pending.h.)
scene::sceneStreamWorkspace_s* appSceneGetStreams(appScene_s* scene);

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// app scene id at +16. Read inline. (As in scene_control_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// appScenePop(scene, a) (sub_821C9C38): the scene popped off the app's scene stack.
uint32_t appScenePop(appScene_s* scene, uint32_t a);

}  // namespace detip::native::app

namespace detip::native::audio {

// The cue functions are native, on uint32_t sound handles: game/audio/audio.h (included above).

}  // namespace detip::native::audio

namespace detip::native::avatar {

// A pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in bif_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// cursorMainGetWorkspace(scene) (sub_821F6840): the scene's cursors.
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);

// cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor of a session key, null for none. (As in
// pinataactor_accessory_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// The two players' cursors of the cursors' workspace (+20 the first, +24 the second). Read inline.
cursorInst_s* cursorMainGetPlayerCursor(cursorMain_s* cursors, uint32_t player);

// A cursor's marker (+224). Read inline. (As in pinataactor_accessory_pending.h.)
cursorMarker_s* cursorInstGetMarker(cursorInst_s* cursor);

// cursorMarkerIsCarrying(marker) (sub_822E0938). (As in scene_pinata_saving_pending.h.)
uint32_t cursorMarkerIsCarrying(cursorMarker_s* marker);

// cursorToolBagCancel() (sub_822E9330): the bag tool cancelled.
void cursorToolBagCancel();

// cursorMarkerShopUndoAll(marker, target) (sub_822D7E20) and cursorMarkerShopExit(marker, a) (sub_822D8658): a shop's
// purchases undone and the shop left (the target the avatar the cursor's target info names, read inline).
void cursorMarkerShopUndoAll(cursorMarker_s* marker, void* target);
void cursorMarkerShopExit(cursorMarker_s* marker, uint32_t a);

// A cursor's tool (the slot at +4040), its kind (+4) and state (+72), and the cursor's words the shop's exit sets
// (+4056 the tool is to reopen, +4052 cleared). Read and written inline.
Ptr<cursorTool_s>* cursorInstGetToolSlot(cursorInst_s* cursor);
int32_t cursorToolGetKind(const cursorTool_s* tool);
int32_t cursorToolGetState(const cursorTool_s* tool);
uint32_t* cursorInstGetToolReopen(cursorInst_s* cursor);
uint32_t* cursorInstGetToolReopenKind(cursorInst_s* cursor);

// cursorToolKill(slot, a) (sub_822EE198), cursor_meSetCursorMode(cursor, mode, a) (sub_822CA210) and
// cursorOpenTool(cursor, tool, a) (sub_822CC638).
void cursorToolKill(Ptr<cursorTool_s>* slot, uint32_t a);
void cursor_meSetCursorMode(cursorInst_s* cursor, uint32_t mode, uint32_t a);
uint32_t cursorOpenTool(cursorInst_s* cursor, uint32_t type);

// cursorMarkerSetWaitingForLiveReply(marker, waiting, a) (sub_822E05D0); the marker's busy and replyAction fields are
// read and cleared inline.
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a);

}  // namespace detip::native::cursor

namespace detip::native::game {

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760): a character's
// line said with text arguments (the ninth argument). (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

// The callback a character's line calls when it is answered: its context, a word and whether the user signed in.
using gameEventCallbackFunc = void (*)(void* context, uint32_t unused, uint32_t signedIn);

// gameEventSendCharacterFromTableWithArgs(character, line, a, avatar, b, c, callback, context, d, user) (sub_824CB3D0):
// a character's line said, its answer handed to the callback.
uint32_t gameEventSendCharacterFromTableWithArgs(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, uint32_t b, uint32_t c, gameEventCallbackFunc callback, void* context, uint32_t d, uint32_t user);

// gameLiveSessionPropertiesSetMode(mode) (sub_824CF4E8) and
// gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts() (sub_824D1E90).
void gameLiveSessionPropertiesSetMode(uint32_t mode);
void gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();

// The session properties' workspace (0x83A59068) as the garden reads and writes it inline: its mode (+0), the
// competition's owner (+12), the online state (the byte at +3644: 0 offline, 1 online), the join flag (+3648), the sign
// in change (+3664) and the joining word (+3668). The game session's flags (0x83A5A884, +4 of the game session at
// 0x83A5A880; game_live.h's gameSessionFlags).
int32_t* gameLiveSessionPropertiesMode();
uint32_t* gameLiveSessionPropertiesOwner();
uint8_t* gameLiveSessionPropertiesOnline();
uint32_t* gameLiveSessionPropertiesJoinFlag();
uint32_t* gameLiveSessionPropertiesSignInChanged();
uint32_t* gameLiveSessionPropertiesJoining();
uint32_t& gameSessionFlags();

// gameProfileIsAvailableForSave() (sub_824D9ED8), meGameProfileSetMode(mode) (sub_824DA050) and whether a profile is
// active (g_gameProfileWorkspace, the word at 0x83A5A820, read inline).
int32_t gameProfileIsAvailableForSave();
void meGameProfileSetMode(uint32_t mode);
int32_t gameProfileGetActive();

}  // namespace detip::native::game

namespace detip::native::garden {

using gardenPerimeterList_s = ds::dsLinkedListNode_s;  // a list of the garden's perimeter links

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in scene_pinata_saving_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's active for save flag (+68). Read inline. (As in scene_pinata_saving_pending.h.)
int32_t& gardenMainActiveForSave(gardenMain_s* garden);

// The players' session keys (0x83DC1F70, 13 bytes, 0xFE for none). Written inline. (As in
// scene_pinata_saving_pending.h.)
uint8_t* gardenMainGetPlayerKeys();

// A garden's scene (+0). (As in bif_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenMainGetGardenScene() (sub_824E1120) and gardenMainGetTopMostGardenScene() (sub_824E1158). (As in
// pinataactor_accessory_pending.h.)
app::appScene_s* gardenMainGetGardenScene();
app::appScene_s* gardenMainGetTopMostGardenScene();

// The garden's clock state (+19204). Read inline. (As in other pending headers.)
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);

// gardenMainUpdateGardenWidthFromProfile(garden) (sub_824E1050): the width saved in the active player's profile
// applied; 1 when it was. (As in scene_region_pending.h.)
int32_t gardenMainUpdateGardenWidthFromProfile(gardenMain_s* garden);

// gardenPerimeterReturnStrayStones(garden) (native only): the border stones a save left out of place moved to it.
void gardenPerimeterReturnStrayStones(gardenMain_s* garden);

// gardenTotemPoleTryAddHeads(garden) (sub_824E8C70), gardenTotemPoleRemoveHead(garden, avatar) (sub_824E9008) and
// gardenObstacle_meRemovePassable(garden) (sub_824E3918).
void gardenTotemPoleTryAddHeads(gardenMain_s* garden);
void gardenTotemPoleRemoveHead(gardenMain_s* garden, avatar::avatarInst_s* avatar);
void gardenObstacle_meRemovePassable(gardenMain_s* garden);

// The garden's four perimeter link lists (8 bytes each from +104; side 0 at +104), and
// gardenPerimeterRemoveLinkWithKey(list, avatar) (sub_824E5E28).
gardenPerimeterList_s* gardenMainGetPerimeterList(gardenMain_s* garden, uint32_t side);
void gardenPerimeterRemoveLinkWithKey(gardenPerimeterList_s* list, avatar::avatarInst_s* avatar);

// The garden's name id (+19960, -1 for none) and gardenNameShowBorder(garden) (sub_824E3108).
int32_t gardenMainGetNameId(const gardenMain_s* garden);
void gardenNameShowBorder(gardenMain_s* garden);

// The jukebox loops a garden allows (+23360), 0 or less for none. Read inline.
int32_t gardenMainGetLoopsAllowed(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::live {

// The header pack of a live message (liveMsgsInst, 0x83D3C9B8), whose first field is the message id. (As in
// asset_pending.h.)
netPackInst_s* liveMsgsInstGetHeaderPack();

// liveSessionInstIsActive(session) (sub_82239F10), liveSessionInstIsHosting(session) (sub_821C2158) and
// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0). (The last two as in bif_pending.h and
// scene_pinata_pending.h.)
int32_t liveSessionInstIsActive(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// liveSessionGroupUserIsSet(session, key) (sub_8223A208) and liveSessionGroupUserIsLocal(session, key, a)
// (sub_8223A278).
int32_t liveSessionGroupUserIsSet(uint32_t session, uint32_t key);
uint32_t liveSessionGroupUserIsLocal(uint32_t sessionKey, uint32_t userKey);

// liveSessionGroupRemoveByKeyOrAddress(group, key, address, reason) (sub_82234858) and
// liveSessionGroupGetSessionKeyFromId(group, id) (sub_822351D8), on a session's member table.
uint32_t liveSessionGroupRemoveByKeyOrAddress(liveSessionGroup_s* group, uint32_t key, const liveNetworkAddress_s* address, uint32_t reason);
uint32_t liveSessionGroupGetSessionKeyFromId(liveSessionGroup_s* group, uint64_t id);

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 the running one, key 1 a
// pending one), the current group's (101) at +28. Read inline. (As in avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A session's word at +4 (its low byte its kind), its member table (+176), a member's user (+4 of a 68 byte member)
// and a user's owner (+60), and its ending flag (+664). Read and written inline. (The first three as in obj_pending.h
// and avatar_pending.h.)
uint32_t liveSessionInstGetLocalUser(const liveSessionInst_s* session);
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
liveSessionUser_s* liveSessionGroupGetUser(liveSessionGroup_s* group, int32_t member);
uint32_t liveSessionUserGetOwner(const liveSessionUser_s* user);
uint32_t* liveSessionInstGetEnding(liveSessionInst_s* session);

// A user's join of a session (92 bytes a user from +48 of g_liveSessions), as the garden fills it: pending, the
// session's 64 bit id, a second id, a word, 60 bytes of details and whether it is ready.
struct liveSessionJoin_s {
  uint32_t pending;       // +0
  uint32_t sessionId[2];  // +4 high word first
  uint32_t secondId[2];   // +12 high word first
  uint32_t extra;         // +20
  uint8_t details[60];    // +24
  uint32_t ready;         // +84
  uint8_t unknown_58[4];  // +88
};
liveSessionJoin_s* liveSessionsGetJoin(uint32_t user);

// The name of a user of the user groups (+12 of the user, 0x82C4AC80 + user * 72; 16 wide characters) and the user
// groups' float at +324 (0x82C4ADB4), above 0 while the garden may not save. Read inline.
const char16_t* liveUserGroupGetUserName(uint32_t user);
float liveUserGroupGetTimer();

}  // namespace detip::native::live

namespace detip::native::net {

// netPackInstCompressFrom(pack, buffer, data, a, bitOffset) (sub_8224EAE0): a value unpacked from a message buffer at a
// bit offset. (As in asset_pending.h.)
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);

}  // namespace detip::native::net

namespace detip::native::pad {

// The pushes of the pad lock (g_padManager_Me +24, 0x83DBCCA8). Read and written inline.
int32_t* padManagerGetLockPushes();

}  // namespace detip::native::pad

namespace detip::native::pinata {

// The clock state's seconds of the day (+4) and the last frame's (+8). (As in generator2_pending.h.)
float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state);
float pinataClockStateGetSecondsOfDayBefore(const pinataClockState_s* state);

// The clock state's real seconds a garden day lasts (+16). Read inline.
float pinataClockStateGetDayLength(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::player {

// The award being shown (Me_280.pendingAward, the 136 bytes at 0x83DBECC0), cleared inline by the garden.
void* playerAwardsGetPendingAwardRecord();

// A player's garden: the player stats the garden gives it (the profile at +7792, its +24, that one's +4), its garden
// time (+60), and its words set while it plays a garden (+32 and +7788). Read and written inline.
Ptr<ds::dsBitArray_s>* playerInstGetGardenPlayerStats(playerInst_s* player);
float* playerInstGetGardenTime(playerInst_s* player);
int32_t* playerInstGetInGarden(playerInst_s* player);
int32_t* playerInstGetHasGarden(playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::scene {

// The pinata workspace's controllers (+4), the factory scene controller. Read inline.
entity::scenecontrol::entitySceneControlPinataFactoryInst_s* scenePinataGetFactory(const sceneMainPinataWorkspace_s* pinata);

}  // namespace detip::native::scene

namespace detip::native::serialise {

// The save and load manager's workspace (0x82C54BF8) as far as the garden reads it: its serialise type (+0x00, nonzero
// while busy), stage (+0x0C), the save memory in use (+0x98), the load's data (+0xC0) and the save memory (+0xB4). Read and
// written inline. (Type, stage and save game as in scene_pinata_saving_pending.h.)
uint32_t& serialiseManagerSerialiseType();
uint32_t& serialiseManagerStage();
uint32_t& serialiseManagerSaveMemoryInUse();
Ptr<void>& serialiseManagerLoadData();
Ptr<ds::dsMemoryContainer_s>& serialiseManagerSaveGame();

// meFreeSaveMemory(save) (sub_82280220): the save memory *save points at destroyed and freed, *save cleared. (As in
// scene_pinata_saving_pending.h.)
void meFreeSaveMemory(Ptr<ds::dsMemoryContainer_s>* save);

}  // namespace detip::native::serialise

namespace detip::native::support {

// supportPinataShop_meClearPlayersList(scene, player) (sub_8259DDC0).
void supportPinataShop_meClearPlayersList(app::appScene_s* scene, uint32_t player);

// supportPinataSaveGameCanSaveDataSafely(gardenOk, profileOk, gardenWait, profileWait) (sub_82591B70) and
// supportPinataSaveGameAutoSaveToDefaultSpot(garden, profile, flags, force) (sub_825914D0). (As in
// scene_pinata_saving_pending.h.)
uint32_t supportPinataSaveGameCanSaveDataSafely(uint32_t* gardenOk, uint32_t* profileOk, uint32_t* gardenWait, uint32_t* profileWait);
uint32_t supportPinataSaveGameAutoSaveToDefaultSpot(uint32_t garden, uint32_t profile, uint32_t flags, uint32_t force);

// The shops and services (supportPinataService): supportPinataServiceClientHandleBeingKickedFromShop(service, key)
// (sub_82596610), supportPinataServiceLeavingShop(shop, key, a) (sub_82596490), supportPinataServiceSetServiceInUse(
// inUse, service, a) (sub_82595D60) and supportPinataService_meLeaveService(service, popScene, key) (sub_82596238).
void supportPinataServiceClientHandleBeingKickedFromShop(uint32_t service, uint32_t key);
void supportPinataServiceLeavingShop(uint32_t shop, uint32_t key, uint32_t a);
void supportPinataServiceSetServiceInUse(uint32_t inUse, uint32_t service, uint32_t a);
void supportPinataService_meLeaveService(uint32_t service, uint32_t popScene, uint32_t key);

// supportPinataSceneGetFightController() (sub_825929E0): the fight running in the scene, null for none. (As in
// entity_scenecontrol_pinata_fight_pending.h.) supportPinataSceneSetAmbientTuneController(tune, mode) (sub_82592560):
// the scene's ambient tune controller of the mode.
scene::sceneControlObjInst_s* supportPinataSceneGetFightController();
void supportPinataSceneSetAmbientTuneController(scene::sceneControlObjInst_s* controller, int32_t kind);


}  // namespace detip::native::support

namespace detip::native::traps {

// trapsManagerSceneEnded(scene) (sub_825ABD58): the scene's traps ended.
void trapsManagerSceneEnded(app::appScene_s* scene);

}  // namespace detip::native::traps

namespace detip::native::ui {

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8) and the index of the signed in user (+0x2C,
// 0x83DBD4EC). Read inline. (As in scene_pinata_saving_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// The XUI system's focus manager (+88, null for none) and its word at +4, set while it is busy. Read inline. (As in
// scene_pinata_saving_pending.h.)
uiXuiFocusManager_s* uiXuiSystemGetFocusManager(const uiXuiSystem_s* system);
int32_t uiXuiFocusManagerGetBusy(const uiXuiFocusManager_s* manager);

// The XUI system's handle manager (+84; the original reads it through a null system too, natively the null system is
// handed over as it is).
uiHandleManager_s* uiXuiSystemGetUiHandleManager(uiXuiSystem_s* system);

// The first scene handle of a list of the handle manager (the list at `listOffset` of the manager: its entries at +8,
// their count at +8 and the first at +4), -1 when the list is missing or empty. Read inline.
uint32_t uiHandleManagerGetFirstHandleOfList(uiHandleManager_s* manager, uint32_t listOffset);

// The C++ instance of a handle in the system's handle manager (XuiSystem_c::GetInstance(system +84, handle),
// sub_82297D28), null when unknown; the object of a handle of a handle manager (XuiHandleManager_c_GetObj, sub_82297CC8);
// the scenes of a list destroyed (XuiSystem_c::meDestroyScenesInList, sub_82297D90).
void* uiXuiSystemGetInstance(uiXuiSystem_s* system, uint32_t handle);
uint32_t uiHandleManagerGetObject(uiHandleManager_s* manager, uint32_t handle);
void uiHandleManagerDestroyScenesInList(uiHandleManager_s* manager, uint32_t list);

// An XUI object's transitions interrupted (XuiSceneInterruptTransitions, sub_826B36E0). (The object is then destroyed
// with the runtime's uiXuiDestroyObject.)
void uiSceneInterruptTransitions(uint32_t object);

// A ui scene closed (XuiClass_Scene::Close, sub_82293290) and closed from its handle
// (XuiClass_Scene::_MeCloseFromHandle, sub_822933B8); its handle manager (+32, that one's +84) and its child's handle
// (+376), read inline.
void uiSceneClose(uiXuiObject_s* scene);
void uiSceneCloseFromHandle(uiXuiObject_s* scene);
uiHandleManager_s* uiXuiSceneGetHandleManager(uiXuiObject_s* scene);
uint32_t uiXuiSceneGetChildHandle(const uiXuiObject_s* scene);

// The garden timer scene's function at +136 of its class table, called with 0 when the garden's save timer runs out.
void uiXuiSceneOnGardenTimer(uiXuiObject_s* scene, uint32_t a);

// The journal: its open player photos page (the word at 0x83E9A184, null for none; as in
// ui_xui_ingame_journal_pages_pending.h, the slot the journal sets) and JournalPlayerPhotos::_MeOnPhotosChecked(photos)
// (sub_82614D68, as in ui_xui_ingame_journal_playerstatus.h).
JournalPlayerPhotos_s** uiJournalPhotosGetOpenPage();
void JournalPlayerPhotos___MeOnPhotosChecked(JournalPlayerPhotos_s* self);

// CompetitionLobby::Close(lobby, a) (sub_825F1550).
void CompetitionLobby__Close(uiCompetitionLobby_s* self, uint32_t leave);

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128) and
// uiLocTextArgListRelease(list) (sub_825B4F78). (As in bif_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiGameOpenLoadingBorder() (sub_825B4B50): the loading border opened. (As in scene_main_pending.h.)
void uiGameOpenLoadingBorder();

// uiGameAlertCheckViewed(alert) (sub_825AD8E0): nonzero once the alert has been seen. (As in bif_pending.h.)
int32_t uiGameAlertCheckViewed(uint32_t alert);

// Whether the tutorial is frozen (the guest word at 0x83DC25EC) and released (0x83DC25F0). (As in
// scene_pinata_pending.h.)
uint32_t uiTutorialGetFrozen();
uint32_t uiTutorialGetReleased();

// The reason of the garden's last panic (the word at 0x83DC25E4), written inline.
uint32_t* uiGameGetPanicReason();

}  // namespace detip::native::ui
