#pragma once

// entity scenecontrol misc, native: what the misc scene controllers (entity_scenecontrol_bootsec, _fx, _ui, the test
// pad control and the pinata play, live, leaderboards, cursor control, factory, camera system, dummy player, digital
// objects, head camera, generator, net correct and intro video controllers) call that has no native version yet,
// beyond entity_scenecontrol_pending.h. Declared only, with the guest symbol each stands for; they get their
// definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the pad, the player, the cursor,
// the live sessions, the ui system, the movie player, the entity strategy and body the entity agents convert) and
// guest globals other modules own are declared as accessors with the offset or address the original uses.
// Declarations other pending headers already have are repeated word for word.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"

namespace detip::native::actor {

struct actorBodyInst_s;  // an actor's body (game/actor)

}  // namespace detip::native::actor

namespace detip::native::cutscene {

struct cutsceneStackNode_s;      // a playing cutscene (stage 1 game/cutscene)
struct cutsceneMainWorkspace_s;  // a scene's cutscenes (+3144 of the scene)

}  // namespace detip::native::cutscene

namespace detip::native::cursor {

struct cursorMain_s;    // the scene's cursors (+2280 of the pinata workspace)
struct cursorMarker_s;  // a cursor's marker (+224 of a cursor)
struct cursorTarget_s;  // a cursor's target info (+220 of a cursor)

}  // namespace detip::native::cursor

namespace detip::native::cam {

struct camVirt_s;  // a virtual camera (game/cam)

}  // namespace detip::native::cam

namespace detip::native::entity {

struct entityBodyPinataInst_s;

struct entityStrategyPinataAnimalInst_s;  // an animal's strategy (entity_strategy, converted alongside)
struct entityStrategyPinataSelector_s;    // the strategy's selector (+128 of it)
struct interruptMask_s;                   // two words of interrupt bits (entity_strategy_types.h)

}  // namespace detip::native::entity

namespace detip::native::fx {

struct fxNextGenSceneWorkspace_s;  // the scene's emitters (game/fx)

}  // namespace detip::native::fx

namespace detip::native::garden {

struct gardenMain_s;  // the pinata garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::generator2 {

struct generator2Generator_s;  // the animal generator (game/generator2)

}  // namespace detip::native::generator2

namespace detip::native::gpu {

struct D3DDevice;  // the Direct3D device

}  // namespace detip::native::gpu

namespace detip::native::platform {
struct XmvPlayer_s;  // a movie being played (game/net/net_deadreckoning.h)
}  // namespace detip::native::platform

namespace detip::native::movie {

struct moviePlayerWmv_s;  // a video player (stage 1 game/movie)
using xmvPlayer_s = platform::XmvPlayer_s;  // the console's XMV player a video player drives (its +12), natively the platform's

}  // namespace detip::native::movie

namespace detip::native::leaderboard {

struct leaderboardRead_s;  // a leaderboard read (stage 1 game/leaderboard)

}  // namespace detip::native::leaderboard

namespace detip::native::live {

struct liveSessionInst_s;  // a session of the session workspace (stage 1 game/live)
struct liveMsg_s;          // a received live message

}  // namespace detip::native::live

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the text arguments of a localised line (game/ui)

}  // namespace detip::native::ui

namespace detip::native::platform {

struct XmvPlayer_s;  // a movie being played (game/net/net_deadreckoning.h)

}  // namespace detip::native::platform

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataDigitalObjectsInst_s;  // the digital objects controller (its _types.h)
struct entitySceneControlPinataProfileShopLoadInst_s;  // the profile shop load controller (entity_scenecontrol_pinata_play_types.h)

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::scene {

using scenePinataTargetHandle_s = Ptr<ds::dsHandleUnit_s>;  // as scene_pinata_target.h

struct sceneObjHitWorkspace_s;      // a locked object hit workspace (scene_obj_types.h)
struct sceneObjHitWorkspaceMain_s;  // a scene's object hits (+1816 of the scene)

}  // namespace detip::native::scene

namespace detip::native::ui {

struct uiXuiSystem_s;  // the XUI system the ui draws its scenes with

}  // namespace detip::native::ui

namespace detip::native::app {

// The count of holds on pausing (appMainPauseDisable, the word at 0x83D26F60). Written inline. (As in
// scene_control_pending.h.)
int32_t* appMainGetPauseDisable();

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// app scene id at +16. Read inline. (As in scene_control_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The scene of the current app scene unit (the workspace's +3168, its +4), null without one. Read inline.
appScene_s* appSceneWorkspaceGetCurrentScene();

// appSceneLoad(aid, id, a, b) (sub_821C9EC8). (As in scene_pinata_pending.h.)
appScene_s* appSceneLoad(const char* label, int32_t id);

// The scene's emitters (+3072). (As in actor_body_pending.h.)
fx::fxNextGenSceneWorkspace_s* appSceneGetFxNextGen(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::pad {

// padInfoInit(slot, kind, flags) (sub_82254150): a virtual pad made into slot. padInfoRelease(pad) (sub_82254400).
// (As in actor_pending.h.)
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t kind, uint32_t flags);
void padInfoRelease(padInfo_s* pad);

// padManagerPush(pad, name) (sub_82254690) and padManagerPop(pad) (sub_82254720). (As in actor_pending.h.)
void padManagerPush(padInfo_s* pad, const char* name);
void padManagerPop(padInfo_s* pad);

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): the buttons held (its
// +8) and the buttons pressed this frame (its +12). Read inline.
uint32_t padInfoGetCurrentFrameButtons(const padInfo_s* pad);
uint32_t padInfoGetCurrentFramePressed(const padInfo_s* pad);

// The pad's current frame's two sticks (four floats from its +20). (As in actor_pending.h.)
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match. (As in actor_body_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

// glStringCompareI(a, b) (sub_822271E0): 0 when they match in any case. (As in actor_body_pending.h.)
int32_t glStringCompareI(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::ui {

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8) and the index of the signed in user (+0x2C,
// 0x83DBD4EC). Read inline. (As in scene_pinata_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8): a ui scene opened. (As in
// scene_pinata_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// XuiSystem_c::CreateScene(system, scene, created, init, a, b) (sub_82299D58): a ui scene made, its handle in created.
uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, uiXuiSceneCreateInit_s* init, uint32_t a, uint32_t b);

// The XUI system's root scene handle (its +8), which scenes are navigated from. Read inline.
uint32_t uiXuiSystemGetRootHandle(const uiXuiSystem_s* system);

// Whether the XUI system has no scene on top yet: its scene stack (+84, then +104) missing or empty, or its first
// entry's handle -1. Read inline.
int32_t uiXuiSystemHasNoScene(const uiXuiSystem_s* system);

// XuiSceneNavigateFirst(parent, scene, user) (sub_826B35A8, the ui runtime's): the scene shown first under parent for the
// user.
void uiXuiSceneNavigateFirst(uint32_t parent, uint32_t scene, uint32_t user);

// uiXuiSceneDbGetScene(name) (sub_8228E360): the scene of a name in the ui scene database.
int32_t uiXuiSceneDbGetScene(const char* name);

// uiXuiPackageManagerCache(scene, owner) (sub_822962B8): a package scene cached for an owner.
uint32_t uiXuiPackageManagerCache(uint32_t scene, void* owner);

// uiXuiPackageManagerHandleSceneRemoved(scene, owner, a) (sub_82296A20): the owner's cache of a package scene dropped.
void uiXuiPackageManagerHandleSceneRemoved(uint32_t scene, void* owner, uint32_t a);

// The scene name of a package (0x82BE9890), defined in ui_xui_packagemanager.cpp and declared in ui_xui_managers.h.
const char* uiXuiPackageManagerGetSceneName(int32_t index);

}  // namespace detip::native::ui

namespace detip::native::video {

// videoMainUpdateUILoadingScreen() (sub_8229B828): the loading screen drawn once more while something waits. (As in
// asset_pending.h.)
void videoMainUpdateUILoadingScreen();

// Whether the display is wide (the word at 0x83A561F0). Read inline.
int32_t videoMainIsWideScreen();

}  // namespace detip::native::video

namespace detip::native::cursor {

// cursorInstSetOwner(cursor, scene, key) (sub_822C9DE0): the cursor given to the box key's user.
void cursorInstSetOwner(cursorInst_s* cursor, app::appScene_s* scene, uint32_t key);

// cursorInstInitParts(cursor, scene) (sub_822C5C30): the cursor's parts made in the scene.
void cursorInstInitParts(cursorInst_s* cursor, app::appScene_s* scene);

// The owner's box key the cursor keeps (the byte at +173). Written inline.
void cursorInstSetOwnerKey(cursorInst_s* cursor, uint8_t key);

}  // namespace detip::native::cursor

namespace detip::native::entity::scenecontrol {

// The profile shop load controller's constructor (sub_823F69C0) and tick, meEnterShop (sub_823F69D8). (Native in this
// module: stage 1 entity_scenecontrol_pinata_ruffians/entity_scenecontrol_pinata_ruffians_appeartable.cpp.)
int32_t entitySceneControlPinataProfileShopLoad_meInstConstruct(entitySceneControlPinataProfileShopLoadInst_s* inst);
void entitySceneControlPinataProfileShopLoad_meEnterShop(entitySceneControlPinataProfileShopLoadInst_s* inst);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string label stands for, copied to aidText (128
// bytes); false with aidText empty when no table has it. (As in scene_region_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

// gameLiveSessionSyncBegin() (sub_824D51E0): the host's sync of the session begun.
void gameLiveSessionSyncBegin();

// The co-op session sync (0x83A5A770, game_live_types.h), whose state the live controller clears. (As
// game/game_live/game_live.h declares it.)
struct gameLiveSessionSync_s;
gameLiveSessionSync_s* gameLiveSessionSyncGetWorkspace();

}  // namespace detip::native::game

namespace detip::native::leaderboard {

// leaderboardReadClear(read) (sub_82228600): a read's results dropped.
void leaderboardReadClear(leaderboardRead_s* read);

}  // namespace detip::native::leaderboard

namespace detip::native::live {

// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0). (As in scene_pinata_pending.h.)
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// liveSessionInstIsHosting(session) (sub_821C2158). (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

// The session instance of a session key (the current one for 101; the session workspace 0x82C4A4D8, +28 the current
// one, +20 + 4 * key the others), null for none, as retail inlines it. (As in asset_pending.h.)
liveSessionInst_s* liveSessionsGetInstance(uint32_t key);

// A session's key (+4) and state (+12). (As in asset_pending.h.)
uint32_t liveSessionInstGetKey(const liveSessionInst_s* session);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);

// A session's fields the controllers read inline: whether it is a multiplayer game (+492), whether it lets a cursor in
// yet (+664), and its sync state (+496) and sync timer (+504, a float), which the live controller resets.
int32_t liveSessionInstGetMultiplayer(const liveSessionInst_s* session);
int32_t liveSessionInstGetCursorsAllowed(const liveSessionInst_s* session);
int32_t* liveSessionInstGetSyncState(liveSessionInst_s* session);
float* liveSessionInstGetSyncTimer(liveSessionInst_s* session);

}  // namespace detip::native::live

namespace detip::native::scene {

// The pinata workspace's controller slot (+4), the garden's factory while one is in the scene. Written inline.
void scenePinataSetFactory(sceneMainPinataWorkspace_s* pinata, void* factory);

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

// The serialise manager's stage (0x82C54BF8 + 12, Me_134.stage): 2 and on while a save is loaded. Read inline. (As in
// actor_pending.h.)
int32_t serialiseManagerGetStage();

}  // namespace detip::native::serialise

namespace detip::native::support {

// supportPinataLeaderboardsSetReadMode(state) (sub_82581D00) and supportPinataLeaderboardsSetWriteMode(state)
// (sub_82582A20): the leaderboards' reading or writing made idle (1) or busy (2).
uint32_t supportPinataLeaderboardsSetReadMode(int32_t mode);
uint32_t supportPinataLeaderboardsSetWriteMode(int32_t mode);

// The leaderboards' reading (the block at 0x83D1BFE8): its state, the readers in flight and its two reads. (As
// support_pinata_label.h declares them.)
int32_t* supportPinataLeaderboardsReadGetState();
int32_t* supportPinataLeaderboardsReadGetUsers();
leaderboard::leaderboardRead_s* supportPinataLeaderboardsReadGetRead(uint32_t index);

}  // namespace detip::native::support

namespace detip::native::ui {

// Whether the tutorial is frozen (the guest word at 0x83DC25EC; the cursor control reads it as a couch player joining).
// (As in scene_pinata_pending.h.)
uint32_t uiTutorialGetFrozen();

}  // namespace detip::native::ui

namespace detip::native::app {

// The state of the digital objects workspace (g_appMainDigitalObjectsWorkspace, the word at 0x83D26F3C: 0 none, 2
// ready). Read and written inline. (Its callbacks are app.h's appMainDigitalObjectsGetCallbacks.)
int32_t* appMainDigitalObjectsGetState();

// meAppMainDigitalObjectsSetMode(mode) (sub_821C5018).
void meAppMainDigitalObjectsSetMode(uint32_t mode);

// The scene's object hits (+1816). (As in avatar_pending.h.)
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::entity::scenecontrol {

// meEntitySceneControlPinataDigitalObjectsSetMode(inst, mode) (sub_823C6470): the digital objects controller's mode
// changed. It has no stage 1 version yet.
void meEntitySceneControlPinataDigitalObjectsSetMode(entitySceneControlPinataDigitalObjectsInst_s* inst, int32_t mode);

// entitySceneControlPinataDigitalObjectsRequestRetrieve() (sub_823C6790): the digital objects flagged to be retrieved.
// (Native in this module: stage 1 entity_scenecontrol_pinata_doctor.cpp.)
void entitySceneControlPinataDigitalObjectsRequestRetrieve();

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {

// The digital objects' globals (0x83A58970: +0 running, also the check pending flag; +4 retrieve on commit) and the
// count of digital objects added (the word at 0x83A58FB4). Read and written inline.
int32_t* gameDigitalObjectsGetRunning();
int32_t* gameDigitalObjectsGetRetrieveOnCommit();
int32_t* gameDigitalObjectsGetAddedCount();

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760): a character's
// line said with text arguments (the ninth argument). (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

// gameProfileIsAvailableForSave() (sub_824D9ED8).
int32_t gameProfileIsAvailableForSave();


}  // namespace detip::native::game

namespace detip::native::pinata {

// The clock's seconds a real second (+0x10; support_pinata_time.cpp).
struct pinataClockState_s;
float pinataClockStateGetTimeScale(const pinataClockState_s* clock);

}  // namespace detip::native::pinata

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played.
gardenMain_s* gardenMainGetGarden();

// The garden's clock (+19204). (As game/garden/garden_access.h declares it.)
const pinata::pinataClockState_s* gardenMainGetClock(const gardenMain_s* garden);

// The garden's visitor generator (+19216). Written inline.
void gardenMainSetGenerator(gardenMain_s* garden, generator2::generator2Generator_s* generator);

}  // namespace detip::native::garden

namespace detip::native::live {

// liveUserGroupIsDefaultUserSignedInLive() (sub_8223EB58).
int32_t liveUserGroupIsDefaultUserSignedInLive();

// liveUserPrivilegeCanCommunicate(user) (sub_8223F198) and liveUserPrivilegeCanViewUserCreateContent(user)
// (sub_8223F218): 1 when the privilege is denied.
int32_t liveUserPrivilegeCanCommunicate(uint32_t user);
int32_t liveUserPrivilegeCanViewUserCreateContent(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::player {

// playerInstAlloc(pad, a) (sub_8252BF70), playerInstFree(player) (sub_8252C148), playerMainReassessHighScores()
// (sub_8252EE00) and playerInst_Serialise(stream, player) (sub_8252DC38).
playerInst_s* playerInstAlloc(uint8_t pad, uint32_t a);
void playerInstFree(playerInst_s* player);
void playerMainReassessHighScores();
int32_t playerInst_Serialise(serialise::serialiseStream_s* stream, playerInst_s* player);

// A player's size (7828 bytes on the guest), for the dummy player a load makes.
uint32_t playerInstGetSize();

// A player's pad (its first byte), its demo value (the float at +36), and the word at `offset` of its settings (the
// block at +7792). Read and written inline.
uint8_t playerInstGetPad(const playerInst_s* player);
float playerInstGetDemoValue(const playerInst_s* player);
uint32_t* playerInstSettingsWord(playerInst_s* player, uint32_t offset);

// The player workspace (0x83DBED4C): its tutorial player (+24, tutorialPlayerPtr) set, and its level (+28). Written
// and read inline.
void playerInstSetTutorialPlayer(playerInst_s* player);
int32_t playerWorkspaceGetLevel();

}  // namespace detip::native::player

namespace detip::native::scene {

// sceneObjHitLock(hits) (sub_82265D30): a hit workspace of the scene's object hits, locked. (As in avatar_pending.h.)
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* hits);

// sceneObjHitUnlock(hits), inlined: the workspace's result list emptied and its owner's lock word for its slot
// cleared. (As in avatar_pending.h.)
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

// sceneObjHitTestMovingSphereVol(hit, from, to, radius, mask) (sub_822663C0), native in scene_obj.h; that header
// brings in scene_types.h, which clashes with avatar_types.h.
int32_t sceneObjHitTestMovingSphereVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, float radius, uint32_t mask);

// The pinata workspace's visitor generator (+2488). Written inline.
void scenePinataSetGenerator(sceneMainPinataWorkspace_s* pinata, generator2::generator2Generator_s* generator);

}  // namespace detip::native::scene

namespace detip::native::ui {

// uiGameOpenLoadingBorder() (sub_825B4B50): the loading border opened.
void uiGameOpenLoadingBorder();

}  // namespace detip::native::ui

namespace detip::native::cursor {

// cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor of a session key, null for none. (As in
// pinataactor_accessory_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// cursorMainGetCursorCarryingAvatar(avatar) (sub_822CC720): the cursor carrying the avatar, null for none.
cursorInst_s* cursorMainGetCursorCarryingAvatar(avatar::avatarInst_s* avatar);

// A cursor's player (+108), target info (+220) and marker (+224). Read inline.
player::playerInst_s* cursorInstGetPlayer(const cursorInst_s* cursor);
cursorTarget_s* cursorInstGetTarget(const cursorInst_s* cursor);
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);

// cursorMarkerDrop(marker, a) (sub_822DF000), cursorMarkerCarry(marker, avatar, a, b, c) (sub_822DEDC8),
// cursorMarkerRecoil(marker, a, b) (sub_822DDD20) and _cursorMarkerSelectTarget(marker) (sub_822DE198).
void cursorMarkerDrop(cursorMarker_s* marker, uint32_t release);
void cursorMarkerCarry(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t a, uint32_t b, uint32_t c);
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b);
uint32_t _cursorMarkerSelectTarget(cursorMarker_s* marker);

// cursorMarkerNetSyncSendDrop(cursor, avatar, a) (sub_822D3068): the drop of an avatar sent to the other boxes.
void cursorMarkerNetSyncSendDrop(cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t a);

// meFillTargetInfoStructureEx(target, actor, b, c, d) (sub_822E60A0): the target's info filled for the actor.
uint32_t meFillTargetInfoStructureEx(cursorTarget_s* targets, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t suckMarker, uint32_t force);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// entityAvatarPinataCursorSetTarget(token, target, a, b) (sub_823302D8).
uint32_t entityAvatarPinataCursorSetTarget(avatar::avatarInst_s* token, avatar::avatarInst_s* target, uint32_t a, uint32_t b);

// entityAvatarPinataPropTurnOn(avatar) (sub_82359590) and entityAvatarPinataPropSetMode(prop, mode) (sub_82356FD0).
void entityAvatarPinataPropTurnOn(avatar::avatarInst_s* avatar);
void entityAvatarPinataPropSetMode(avatar::avatarInst_s* prop, uint32_t mode);

// entityAvatarPinataToySetActions(toy, above) (sub_82376158), entityAvatarPinataToySetMode(toy, below) (sub_82375E10)
// and entityAvatarPinataToyNetSyncSendAllParts() (sub_82370B60).
void entityAvatarPinataToySetActions(avatar::avatarInst_s* toy, uint32_t above);
void entityAvatarPinataToySetMode(avatar::avatarInst_s* toy, uint32_t below);
void entityAvatarPinataToyNetSyncSendAllParts();

// A toy's actions (+3784), null for none. Read inline.
void* entityAvatarPinataToyGetActions(const avatar::avatarInst_s* toy);

}  // namespace detip::native::entity

namespace detip::native::live {

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40): a message data buffer, its 1264 bytes zeroed when clear is 1. (As in
// asset_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);

// meLiveMsgsInstReleaseDataBuffer(buffer): a data buffer let go (the outbox buffer's use count at +1264 lowered); inlined
// by its callers. (As in asset_pending.h.)
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0). (As in asset_pending.h.)
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

// liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel, header, buffer, bits, address, c, d, e, f) (sub_82230E28). (As in
// asset_pending.h.)
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// A session's member group (+176), member count (+460), the members' keys (+468, a byte each) and whether a member is
// connected. (As in asset_pending.h.)
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);
int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member);

// liveSessionGroupGetAddress(members, member) (sub_82235540): the address of a member, null for none. (As in
// asset_pending.h.)
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// The share of the network in use (the float at +12 of 0x82C4ABF0). Read inline.
float liveGetNetworkLoad();

}  // namespace detip::native::live

namespace detip::native::net {

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8): an object's game id; the bits written.
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);

// netPackCommonCompressSessionKeyTo(buffer, key, bit) (sub_8224E870) and netPackCommonCompressSessionKeyFrom(buffer,
// key, bit) (sub_8224E8C8): a session key; the bits written or read.
uint32_t netPackCommonCompressSessionKeyTo(uint8_t* buffer, uint32_t key, uint32_t bit);
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t bit);

// netPackPinataCompressBoolTo(buffer, value, bit) (sub_824F9E18) and netPackPinataCompressBoolFrom(buffer, value, bit)
// (sub_824F9E78): a flag; the bits written or read.
uint32_t netPackPinataCompressBoolTo(uint8_t* buffer, uint32_t value, uint32_t bit);
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);

}  // namespace detip::native::net

namespace detip::native::scene {

// The pinata workspace's cursors (+2280), native in scene_pinata_access.cpp; scene_pinata.h brings in scene_types.h.
cursor::cursorMain_s* scenePinataGetCursorMain(sceneMainPinataWorkspace_s* pinata);

// A cursor of the pinata workspace's ui game block (slot 0 the one at its +20, slot 1 the one at its +24), native in
// scene_pinata_access.cpp.
cursor::cursorInst_s* scenePinataGetUiGameCursor(const sceneMainPinataWorkspace_s* pinata, uint32_t slot);

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's next mode (nextSceneMode, +128), which a scene switched to is marked started with. Written inline.
void appSceneSetNextSceneMode(appScene_s* scene, int32_t mode);

// The scene's cutscenes (+3144). Read inline.
cutscene::cutsceneMainWorkspace_s* appSceneGetCutscenes(appScene_s* scene);

// appScenePush(parent, label, id, startMode, load, makeActive, tickIfNotActive) (sub_821C9DC0): the next scene set up.
// (As in scene_region_pending.h.)
appScene_s* appScenePush(appScene_s* parent, const char* label, int32_t id, int32_t startMode, int32_t load, int32_t makeActive, int32_t tickIfNotActive);

// appScenePopSceneId(id) (sub_821C9D60) and appSceneSwitchToThread(sceneState) (sub_821CABE0).
int32_t appScenePopSceneId(int32_t id);
int32_t appSceneSwitchToThread(int32_t id);

// appSceneIsScenePackageLoaded(scene) (sub_821CADA0): nonzero once the scene's unit's package is in. (As in
// scene_main_pending.h.)
int32_t appSceneIsScenePackageLoaded(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::cutscene {

// cutsceneInstCreate(workspace, aid, flags, scale, virt, avatar, useCamera) (sub_821F6988): a cutscene started. (As in
// entity_state_pinata_perch_pending.h.)
cutsceneStackNode_s* cutsceneInstCreate(cutsceneMainWorkspace_s* ws, const uint8_t* aid, uint32_t flags, float scale, cam::camVirt_s* virt, avatar::avatarInst_s* avatar, int32_t useCamera);

// cutsceneInstTick(cutscene, camera, step) (sub_821F7130): nonzero once the cutscene has finished. (As in
// entity_state_pinata_perch_pending.h.)
uint32_t cutsceneInstTick(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt, float delta);

// cutsceneInstFree(cutscene, workspace) (sub_821F6CC8). (As in entity_state_pinata_perch_pending.h.)
void cutsceneInstFree(cutsceneStackNode_s* cutscene, cutsceneMainWorkspace_s* workspace);

// cutsceneInstDraw(cutscene, a) (sub_821F7330).
void cutsceneInstDraw(cutsceneStackNode_s* cutInst, int32_t cam);

}  // namespace detip::native::cutscene

namespace detip::native::game {

// The cutscene blends running (the word at 0x83DC25E0) and the count kept beside it (0x83DC25EC, the word other modules
// read as uiTutorialGetFrozen). Read and written inline.
int32_t* gameCutsceneBlendCount();
int32_t* gameCutsceneBlendCountMirror();

}  // namespace detip::native::game

namespace detip::native::movie {

// moviePlayerWmvInit(a) (sub_8224C7F8): a video player made. moviePlayerWmvPlayFile(player, aid) (sub_8224C9F8),
// moviePlayerWmvStop(player, a) (sub_8224CE10), moviePlayerWmvRelease(player) (sub_8224CCE0) and
// moviePlayerWmvRenderFrame(player, a) (sub_8224CD90). The installed mp4 and the renderer's movie planes stand behind
// them natively (docs/native_renderer.md 3.11).
moviePlayerWmv_s* moviePlayerWmvInit(uint32_t a);
platform::XmvPlayer_s* moviePlayerWmvPlayFile(moviePlayerWmv_s* movie, const char* tag);
int32_t moviePlayerWmvStop(moviePlayerWmv_s* movie);
int32_t moviePlayerWmvRelease(moviePlayerWmv_s* player);
int32_t moviePlayerWmvRenderFrame(moviePlayerWmv_s* movie);

// A video player's XMV player (+12, null when none was made) and its status callback with its context (+44 and +48).
// Read and written inline.
xmvPlayer_s* moviePlayerWmvGetXmv(const moviePlayerWmv_s* player);
int32_t moviePlayerWmvSetStatusCallback(moviePlayerWmv_s* movie, void (*callback)(void* context), void* context);

// IXMediaXmvPlayer_GetStatus(player, status) (sub_82968390) and IXMediaXmvPlayer_SetCallback(player, kind, callback,
// context) (sub_829683F8): the console's video player, natively our own mp4 player.
void xmvPlayerGetStatus(xmvPlayer_s* xmv, int32_t* status);
void xmvPlayerSetCallback(xmvPlayer_s* xmv, uint32_t kind, void (*callback)(void* context), void* context);

}  // namespace detip::native::movie

namespace detip::native::player {

// The player's view given back after a cutscene: +32 and +7788 set to 1, the float at +60 to 0. Written inline.
void playerInstGiveViewBack(playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline. (As in scenegraph_pending.h.)
gpu::D3DDevice* renderGetDevice();

// drawCommonResetStateNoBlock(device) (sub_82202BD8): the device's render state reset without waiting for the GPU.
// (As in scenegraph_pending.h; docs/native_renderer.md 3.14 drops it, records carrying their whole state.)
void drawCommonResetStateNoBlock(gpu::D3DDevice* device);

}  // namespace detip::native::render

namespace detip::native::scene {

// scenePinataLightingStandardPreTilingPass(scene) (sub_82541F28): the scene's standard pre tiling draw.
void scenePinataLightingStandardPreTilingPass(app::appScene_s* scene);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataCutsceneGetFlags(aid) (sub_825768F8): the flags of a cutscene, 0 for one not in the table. (As in
// entity_state_pinata_perch_pending.h.)
uint32_t supportPinataCutsceneGetFlags(const uint8_t* aid);

}  // namespace detip::native::support

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// avatarRotGetPYR(avatar, rot) and avatarRotGetDirectionVector(avatar, dir), native in avatar.h; that header clashes
// with actor_body_pending.h, which the actor helpers bring in. (As in actor_body_pending.h and scene_sfx_pending.h.)
void avatarRotGetPYR(const avatarInst_s* avatar, ml::mlRot_s* rot);
void avatarRotGetDirectionVector(const avatarInst_s* avatar, ml::mlVec* dir);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the second cursor, or null.
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// A cursor's fields the pad control reads and writes inline: its pad (the object at +212, its +8), whether it has a
// partner (+1280), its camera lock (+3756) and lock count (+3832), and its camera's avatar (the object at +216, its +0).
pad::padInfo_s* cursorInstGetPad(const cursorInst_s* cursor);
int32_t cursorInstHasPartner(const cursorInst_s* cursor);
int32_t* cursorInstGetCameraLocked(cursorInst_s* cursor);
int32_t* cursorInstGetCameraLockCount(cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetCameraAvatar(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// entityStrategyPinataAnimalInterruptHandleMask(strategy, mask) (sub_824A7720). (As in entity_strategy_decl_interrupt.h.)
int32_t entityStrategyPinataAnimalInterruptHandleMask(entityStrategyPinataAnimalInst_s* strategy, const interruptMask_s* mask);

// entityStrategyPinataAnimalControllerSet(strategy, controller) (sub_82436E60) and
// entityStrategyPinataSelectorDoSomething(strategy, selector) (sub_824C01A0).
void entityStrategyPinataAnimalControllerSet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* controller);
int32_t entityStrategyPinataSelectorDoSomething(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector);

// The strategy's selector (+128). Read inline.
entityStrategyPinataSelector_s* entityStrategyPinataAnimalGetSelector(entityStrategyPinataAnimalInst_s* strategy);

// entityBodyPinataDeflectSetPriorityFromLogicalSize(body) (sub_823859F0).
void entityBodyPinataDeflectSetPriorityFromLogicalSize(entityBodyPinataInst_s* body);

// entityMindPincamGoalAvatarCamSetWantedYaw(avatar, yaw) (sub_8239FE50).
void entityMindPincamGoalAvatarCamSetWantedYaw(avatar::avatarInst_s* avatar, float yaw);

}  // namespace detip::native::entity

namespace detip::native::scene {

// meFindClose (sub_82547110) and its tests meMatchPinataClass (sub_825472B8) and scenePinataSearchIsFree (sub_82546C40)
// are native: game/scene/scene_pinata_foodsource.h.

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataActorPathFindNodeFromPos(path, node, from, pos, farthest, depth) (sub_82551830): the path node nearest
// pos.
int32_t supportPinataActorPathFindNodeFromPos(avatar::avatarInst_s* path, int32_t node, int32_t from, const ml::mlVec* pos, uint32_t farthest, int32_t depth);

// supportPinataFlightTargetFindNearestForward(out, actor, filter, minDot, maxHeight, region, foundAhead) (sub_82578A88):
// the nearest flight target ahead of the actor, into out; returns out. The found handle's object is the target (a
// scenePinataTargetUnion_s, read inline).
scene::scenePinataTargetHandle_s* supportPinataFlightTargetFindNearestForward(scene::scenePinataTargetHandle_s* out, avatar::avatarInst_s* actor, int32_t filter, float minDot, float maxHeight, uint32_t region, uint32_t* foundAhead);

}  // namespace detip::native::support
