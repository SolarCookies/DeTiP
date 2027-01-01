#pragma once

// scene, native: what the pinata area of the scene module (scene_main_pinata.cpp, scene_main_pinata/,
// scene_pinata_loading.cpp, scene_pinata_pause.cpp, scene_pinata_lighting.cpp) calls that has no native version yet.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
// Declarations other pending headers already have are repeated here word for word.
//
// A few are not guest functions but fields the original reads or writes inline in structures that have no native
// layout yet (the garden, the player, the app's scene stack, the render manager's sync flags). They are declared as
// accessors, with the guest address or offset the original uses; an accessor returning a reference is one the original
// writes through. The app's scene callbacks and the render manager's sync flags are laid out here as far as the pinata
// game fills them.

#include <cstdint>
#include <mutex>

#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate/entity_scenecontrol_pinata_mate_netsync.h"
#include "game/entity/entity_strategy/entity_strategy_pincam_types.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_pinata_types.h"
#include "game/scene/scene_sfx.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (stage 1 game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // a background's diggable ground

}  // namespace detip::native::diggablesurface

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an actor's body (stage 1 game/entity)

}  // namespace detip::native::entity

namespace detip::native::stats {

struct statsCommon_s;        // a stats asset's data
struct statsManagerUnit_s;   // an opened stats asset

}  // namespace detip::native::stats

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state

}  // namespace detip::native::pinata

namespace detip::native::support {

struct supportPinataLabelWorkspace_s;  // a garden's name labels

}  // namespace detip::native::support

namespace detip::native::player {

struct playerInst_s;     // a player
struct playerHistory_s;  // a player's history of events

}  // namespace detip::native::player

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::thread {

struct threadMsg_s;  // a message between game threads: a 16 byte header, then its payload

}  // namespace detip::native::thread

namespace detip::native::scene {

struct sceneRenderManagerWorkspace_s;  // the scene's render jobs (scene_main_types.h)
struct scenePinataFencePanels_s;      // a garden's fence panels (scene_pinata_fence)
struct scenePinataTriggerWorkspace_s;  // a garden's triggers (scene_pinata_trigger)

// The callback each avatar's draw asks how to light the avatar (avatar, pass), the guest's word at 0x82C4EAD8, which
// sceneMainPinataConstruct installs. The draw that calls it is not decompiled; written inline.
using sceneAvatarPreRenderFunc = void (*)(avatar::avatarInst_s* avatar, uint32_t pass);
Fn<sceneAvatarPreRenderFunc>& sceneAvatarPreRenderCallback();

}  // namespace detip::native::scene

namespace detip::native::app {

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// scene type at +16. Read inline. (Also in obj_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The app scene id of a scene (the unit of the scene stack holding it), 29 when none does or for no scene. Inlined.
// (Also in diggablesurface_pending.h.)
int32_t appSceneGetId(const appScene_s* scene);

// The scene's first background (pinatabgInst_s): its node at +1644 (obj.backgroundListSentinel.nextPtr) is 2400 into
// it; null when there is none. (Also in scene_obj_pending.h and others.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// appSceneGetIsTheDrawnScene(scene) (sub_821C9908). (Also in pinatajuice_pending.h.)
int32_t appSceneGetIsTheDrawnScene(appScene_s* scene);

// Whether the guide is up (g_appMainGuideInst, the word at 0x82C33E58). Read inline. (Also in scene_main_pending.h.)
uint32_t appMainGetGuideActive();

// appSceneGetCount() (sub_821C9FF0): the scenes on the stack.
uint32_t appSceneGetCount();

// appSceneLoad(label, id) (sub_821C9EC8): the scene an assetId_s names loaded as app scene id (as game/app/app_scene.h
// has it; the label is the assetId_s bytes).
appScene_s* appSceneLoad(const char* label, int32_t id);

// The app's scene callbacks (appSceneWorkspace_s +0xC70 to +0xC98, 0x83D26F70): what the app calls around the scene
// stack. The two kill callbacks and the demote callback are given the scene's name (the scene starts with it).
using appSceneCallbackFunc = void (*)(appScene_s* scene);
using appSceneNameCallbackFunc = void (*)(const char* sceneName);
struct appSceneCallbacks_s {
  Fn<appSceneCallbackFunc> sceneLoadCallback;
  Fn<appSceneNameCallbackFunc> sceneKillCallback;
  Fn<appSceneNameCallbackFunc> sceneFinalKillCallback;
  Fn<appSceneCallbackFunc> initCallback;
  Fn<appSceneCallbackFunc> tickCallback;
  Fn<appSceneCallbackFunc> postTickCallback;
  Fn<appSceneCallbackFunc> preDrawCallback;
  Fn<appSceneCallbackFunc> drawCallback;
  Fn<appSceneCallbackFunc> postDrawCallback;
  Fn<appSceneCallbackFunc> promotedCallback;
  Fn<appSceneNameCallbackFunc> demotedCallback;
};
appSceneCallbacks_s* appSceneGetCallbacks();

// meSceneLoadCallback(scene) (sub_822AFDA0), meAppInitCallback(scene) (sub_822AFE88) and meAppTickCallback(scene)
// (sub_822B0068): the pinata game's scene load, app init and app tick callbacks (stage 1 app_scene_pinata.cpp).
void meSceneLoadCallback(appScene_s* scene);
void meAppInitCallback(appScene_s* scene);
void meAppTickCallback(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::award {

// meLiveSystemsTickCallback() (sub_822B00E0) and meLiveSystemsCallLastSlot() (sub_822B00E8): the Xbox Live systems'
// passes and callbacks, installed as the app's post tick and draw callbacks.
int32_t meLiveSystemsTickCallback();
void meLiveSystemsCallLastSlot();

}  // namespace detip::native::award

namespace detip::native::garden {

// The bytes of a gardenMain_s (29024 on the guest), for the construct's allocation.
uint32_t gardenMainWorkspaceSize();

// The garden's scene (+0). Read inline. (Also in bif_pending.h, fx_pending.h and others.) The construct writes it.
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);
void gardenMainSetScene(gardenMain_s* garden, app::appScene_s* scene);

// The garden's size (+4, an int; above 0 once the garden is made) and the perimeter's fixed half width (+28). Read
// inline.
int32_t gardenMainGetSize(const gardenMain_s* garden);
int32_t gardenMainGetPerimeterFixedHalfWidth(const gardenMain_s* garden);

// Whether the strategy tables are set up for the garden (+92). Read inline.
uint32_t gardenMainGetTablesSetUp(const gardenMain_s* garden);

// The garden's fields the construct sets and the play tick clears: two words set to -1 (+52, +56), the width reset flag
// (+64), the active for save flag (+68), the clock's start time (+100, seconds), the challenges controller (+19400), the
// shop border's handle id (+19948, -1 for none), the seconds played (+19964), and the tag table cache's recount flag
// (+29008), next recount tick (+29012) and crates on their way (+29016, a dsList2 of 12 byte blocks). Written inline.
int32_t& gardenMainUnknown34(gardenMain_s* garden);
int32_t& gardenMainUnknown38(gardenMain_s* garden);
int32_t& gardenMainWidthResetFlag(gardenMain_s* garden);
int32_t& gardenMainActiveForSave(gardenMain_s* garden);
float& gardenMainTimeStart(gardenMain_s* garden);
Ptr<void>& gardenMainChallenges(gardenMain_s* garden);
int32_t& gardenMainShopBorderId(gardenMain_s* garden);
float& gardenMainPlayedSeconds(gardenMain_s* garden);
int32_t& gardenMainTagCacheDirty(gardenMain_s* garden);
uint32_t& gardenMainTagCacheNext(gardenMain_s* garden);
Ptr<ds::dsList2_s>& gardenMainPendingCrates(gardenMain_s* garden);

// The garden's modules made after the background: the fence's panels (the fence at +19196, its panels at its +4), the
// triggers (+19200), the clock (+19204) and the animal generator (+19216). Read inline. (Its labels are
// garden::gardenMain_s.label and mainLabel, game/garden/garden_types.h.)
scene::scenePinataFencePanels_s* gardenMainGetFencePanels(const gardenMain_s* garden);
scene::scenePinataTriggerWorkspace_s* gardenMainGetTriggers(const gardenMain_s* garden);
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);
generator2::generator2Generator_s* gardenMainGetGenerator(const gardenMain_s* garden);

// The bytes of one of the crates on their way (12 on the guest), the block size of gardenMainPendingCrates' list.
uint32_t gardenMainPendingCrateSize();

// The players' session keys (0x83DC1F70, 13 bytes, 0xFE for none; the garden's settings of gardenMainGetSettings).
// Written inline.
uint8_t* gardenMainGetPlayerKeys();

// gardenPerimeterTick(garden) (sub_824E40E8): the garden's perimeter ticked.
void gardenPerimeterTick(gardenMain_s* garden);

// meCalculateForestHalfWidth(garden) (sub_824E0580): half the width of the forest around the garden.
int32_t meCalculateForestHalfWidth(const gardenMain_s* garden);

// gardenMainPostBackgroundConstruct(garden, fromSave) (sub_824E05E0): the garden's modules made once the background is,
// as a save had them or new.
void gardenMainPostBackgroundConstruct(gardenMain_s* garden, uint32_t fromSave);

// gardenMainDestruct(garden, last) (sub_824E0A30): the garden released, the game wide parts too with the last scene.
void gardenMainDestruct(gardenMain_s* garden, uint32_t last);

// gardenMainWorkspace_Serialise(stream, garden) (sub_824E18B0).
int32_t gardenMainWorkspace_Serialise(serialise::serialiseStream_s* stream, gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::pinata {

// The clock state's seconds of the last tick (+12). Read inline.
float pinataClockStateGetTickSeconds(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::support {

// supportPinataLabelWorkspaceTick(labels) (sub_8257FAA0) and supportPinataTimeTick(clock) (sub_825A45B8).
void supportPinataLabelWorkspaceTick(supportPinataLabelWorkspace_s* labels);
void supportPinataTimeTick(pinata::pinataClockState_s* clock);

// supportPinataHappyMeterInit() (sub_82579728) and supportPinataSweetNSourMeterInit() (sub_825A0378): the meters'
// tables made.
void supportPinataHappyMeterInit();
void supportPinataSweetNSourMeterInit();

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (Also in generator2_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataTagGroupRelease() (sub_825A1880): every opened tag group released.
void supportPinataTagGroupRelease();

// supportCameronReleaseAssets() (sub_8254C840): the camera assets the stats opened released.
void supportCameronReleaseAssets();

}  // namespace detip::native::support

namespace detip::native::player {

// playerMainTickAllPlayers(garden) (sub_8252EAD0): every player of the garden ticked.
void playerMainTickAllPlayers(garden::gardenMain_s* garden);

// A player's play time in ticks (+44, a float), history (+64) and garden's value (+7796). Read inline. (The history
// also in generator2_pending.h.)
float playerInstGetPlayTimeTicks(const playerInst_s* player);
playerHistory_s* playerInstGetHistory(const playerInst_s* player);
uint32_t playerInstGetGardenValue(const playerInst_s* player);

// playerHistoryGetEventCount(history, event, tag) (sub_8252BC00). (Also in generator2_pending.h.)
uint32_t playerHistoryGetEventCount(const playerHistory_s* history, uint32_t event, int32_t tag);

}  // namespace detip::native::player

namespace detip::native::avatar {

// avatarInst_s fields read inline: tag (+132), type (+136), scene (+248) and model (+596). (Also in bif_pending.h.)
int32_t avatarInstGetTag(const avatarInst_s* avatar);
uint32_t avatarInstGetType(const avatarInst_s* avatar);
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);
model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar);

// The avatar's body (+2416). Read inline. (Also in pinatajuice_pending.h.)
entity::entityBodyPinataInst_s* avatarInstGetBody(const avatarInst_s* avatar);

// The stats unit of an object that is no actor (the avatarInst_s word at +2468), null without one. (Also in
// stats_pending.h.)
stats::statsManagerUnit_s* avatarInstGetObjectStatsUnit(const avatarInst_s* object);

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (Also in scene_obj_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

// The avatar whose tick tree node (+0x938) is node, and the one whose subclass list node (+0x960, a background's in
// the scene's background list) is node. Read inline. (Also in scene_obj_pending.h and scene_misc_pending.h.)
avatarInst_s* avatarInstFromTickTreeNode(ds::dsTreeNode_s* node);
avatarInst_s* avatarInstFromSceneListNode(ds::dsLinkedListNode_s* node);

// avatarAnimUpdateAnimation(avatar) (sub_821DE248), avatarSkeletonTick(avatar) (sub_821ECC70),
// avatarAnimBuildAnimation(avatar) (sub_821DE430) and avatarModelTick(avatar) (sub_821E9B00): an avatar's animation
// stepped, its skeleton ticked, its pose built and its model ticked.
void avatarAnimUpdateAnimation(avatarInst_s* avatar);
void avatarSkeletonTick(avatarInst_s* avatar);
void avatarAnimBuildAnimation(avatarInst_s* avatar);
void avatarModelTick(avatarInst_s* avatar);

// meTickAnim(manager) (sub_821DD570, native in avatar_anim_manager.cpp): the animation manager's newly registered
// avatars animated and moved to the shorter list. The pinata workspace mirrors the manager as scenePinataRenderJobs_s.
struct avatarAnimManagerWorkspace_s;
void meTickAnim(avatarAnimManagerWorkspace_s* manager);

}  // namespace detip::native::avatar

namespace detip::native::model {

// The model's pose copy request (glModel_s +732): set, the model's next pose is copied over the scene's. Written inline.
void modelInstRequestPoseCopy(modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::entity {

// The two tricks an actor's body has learnt (the words at +4112 and +4116, 1 once learnt). Read inline.
int32_t entityBodyGetTrickLearnt(const entityBodyPinataInst_s* body, uint32_t trick);

entityPincamCameraReset_s* entityStrategyPincamGetCameraReset();

}  // namespace detip::native::entity

namespace detip::native::gl {

// glTickerWorkspace_s.secs (the float at 0x83D30254): the frame's length in seconds. Read inline. (Also in
// avatar_pending.h.)
float glTickerGetSecs();

}  // namespace detip::native::gl

namespace detip::native::serialise {

// The serialise manager's stage (0x82C54BF8 + 12): 2 and on while a save is loaded. Read inline. (Also in
// marker_pending.h.)
int32_t serialiseManagerGetStage();

}  // namespace detip::native::serialise

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8). (Also in bif_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0).
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// liveSessionGetCurrentKey() (sub_82239C40): this box's key in the session.
uint32_t liveSessionGetCurrentKey();

}  // namespace detip::native::live

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8): the token of a cue's name. (Also in fx_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::thread {

// threadMsgCreate(msgId, destination, msgPtr) (sub_8228D690): a new message to the thread, its mailbox left locked.
// threadMsgSend(msg), inlined by the original: the destination mailbox's nested lock released and its event set. The
// payload after the header (+16). (All also in imap_pending.h.)
void threadMsgCreate(uint32_t msgId, uint32_t destination, threadMsg_s** msg);
void threadMsgSend(threadMsg_s* msg);
void* threadMsgGetPayload(threadMsg_s* msg);

}  // namespace detip::native::thread

namespace detip::native::rendermanager {

rendermanagerSyncFlags_s* rendermanagerGetSyncFlags();

// rendermanagerSystemPinataWaitForAllJobsToFinish(manager, jobs, flags) (sub_825342E0),
// rendermanagerSystemPinataFlushPendingVisQueries(manager) (sub_825347B8) and
// rendermanagerSystemPinataPurgeJobsOnSceneDestruct(scene) (sub_82534428).
void rendermanagerSystemPinataWaitForAllJobsToFinish(rendermanagerScreenMaskManager_s* manager, scene::sceneRenderManagerWorkspace_s* jobs, uint32_t flags);
void rendermanagerSystemPinataFlushPendingVisQueries(rendermanagerScreenMaskManager_s* manager);
void rendermanagerSystemPinataPurgeJobsOnSceneDestruct(app::appScene_s* scene);

// rendermanagerSystemCommonExecuteAndSpawn(scene, type, slot, useTiling, renderedAnything) (sub_82257708): the tick
// before's job run into the frame and this tick's spawned. (As in rendermanager.h, native in rendermanager_capture.cpp.)
uint32_t rendermanagerSystemCommonExecuteAndSpawn(app::appScene_s* scene, uint32_t type, uint32_t slot, uint32_t useTiling, uint32_t* renderedAnything);

}  // namespace detip::native::rendermanager

namespace detip::native::render {

// The renderer (docs/native_renderer.md 3.3): a texture released, and the frames in flight waited for (the guest's
// D3DResource_Release and D3DDevice_BlockUntilIdle). (As in scene_main_pending.h.)
void Release(TextureId texture);
void WaitIdle();

}  // namespace detip::native::render

namespace detip::native::cutscene {

struct cutsceneMainWorkspace_s;  // a scene's cutscenes (game/cutscene/cutscene_types.h)

// sceneCutsceneTick(ws) (sub_821F8B80): the scene's cutscene workspace (sceneMainWorkspace_s +0xC48) ticked.
void sceneCutsceneTick(cutsceneMainWorkspace_s* ws);

}  // namespace detip::native::cutscene

namespace detip::native::cursor {

// cursorTargetListClear(list) (sub_822E5708): every node of a target list freed.
void cursorTargetListClear(cursorTargetList_s* list);

}  // namespace detip::native::cursor

namespace detip::native::pad {

// padInfoInit(slot, kind, flags) (sub_82254150): a virtual pad made into slot. padInfoRelease(pad) (sub_82254400).
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t kind, uint32_t flags);
void padInfoRelease(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::ui {

struct uiXuiSystem_s;  // the XUI system the ui draws its scenes with

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8) and the index of the signed in user (+0x2C,
// 0x83DBD4EC). Read inline. (The user also in fs_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// The XUI system's in game ui scene (its +100). Read inline.
app::appScene_s* uiXuiSystemGetIngameScene(const uiXuiSystem_s* system);

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8): a ui scene opened.
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// uiGameGetIngameAllsObj() (sub_825B4C30): the in game ui's object the pause menu belongs to.
void* uiGameGetIngameAllsObj();

// Whether the tutorial is frozen (the guest word at 0x83DC25EC) and released (0x83DC25F0; while set the pause plays no
// tune). (The first also in pinatajuice_pending.h.)
uint32_t uiTutorialGetFrozen();
uint32_t uiTutorialGetReleased();

// VisionCard::meVisionTick(scene) (sub_8264AF98): the vision card of the drawn scene ticked.
void meVisionTick(app::appScene_s* scene);

}  // namespace detip::native::ui
