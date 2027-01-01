#pragma once

// entity scenecontrol pinata mate, native: what the mate, meet and house interior controllers (group 3) call that has
// no native version yet, on top of entity_scenecontrol_pending.h and the actor pending headers common.h brings in.
// Declared only, with the guest symbol each stands for.
//
// Fields the original reads inline from structures with no native layout here (the entity pinata animal strategy and
// body, which the entity agents convert; the cursor, the garden, the music player, the scene's streams, the stats
// records, the house and the live sessions) are accessors with the offset or address the original uses. Calls into
// another group of this module carry "(native in this module: <stage 1 file>)".

#include <cstdint>

#include "core/native_ptr.h"
#include "game/audio/audio.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::audio {

struct audioMusicPlayer_s;  // the music player's tune (g_musicPlayer's +0 and +4)

}  // namespace detip::native::audio

namespace detip::native::cam {

struct camVirt_s;  // a virtual camera (game/cam)

}  // namespace detip::native::cam

namespace detip::native::cursor {

struct cursorInst_s;
struct cursorMarker_s;

}  // namespace detip::native::cursor

namespace detip::native::cutscene {

struct cutsceneStackNode_s;       // a playing cutscene (stage 1 game/cutscene)
struct cutsceneMainWorkspace_s;  // a scene's cutscenes (+3144 of the scene)

}  // namespace detip::native::cutscene

namespace detip::native::entity {

struct entityBodyPinataAnimalInst_s;
struct entityBodyPinataAnimalFeelings_s;
struct entityMindPinataAnimalInst_s;
struct entityBodyPinataAnimalDragonTexture_s;

struct entityStrategyPinataAnimalInst_s;    // an entity pinata animal strategy (game/entity/entity_strategy)
struct entityStrategyPinataSelector_s;      // its selector (+0x80)
struct interruptMask_s;                     // two words of interrupt bits

}  // namespace detip::native::entity

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

}  // namespace detip::native::live

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::scene {

using scenePinataTargetHandle_s = Ptr<ds::dsHandleUnit_s>;  // as scene_pinata_target.h
struct sceneStreamStack_s;

struct sceneMainPinataWorkspace_s;
struct sceneStreamWorkspace_s;
struct scenePinataTargetWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsCommon_s;
struct statsActorAnimal_s;
struct statsActorAnimal_MateData_s;
struct statsManagerUnit_s;

}  // namespace detip::native::stats

namespace detip::native::support {

struct supportPinataStage_s;

}  // namespace detip::native::support

// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::avatar {

// Native in avatar.h, repeated word for word: avatar.h cannot be included beside actor_pending.h, whose stale
// avatarAnimTable declarations differ from it in their return types.
const char* avatarAnimGetAnimationNameForStream(avatarInst_s* inst, uint32_t stream);
int32_t avatarModelSetDbModel(avatarInst_s* inst, const uint8_t* aid);
void avatarModelSetSwitchState(avatarInst_s* inst, uint32_t index, uint32_t state);
void avatarModelCopyColourDisplacements(avatarInst_s* inst, avatarInst_s* other);
void avatarModelSetColourDisplacementForVariant(avatarInst_s* inst, int32_t variant, float blend);
void avatarDeflectAddIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);
void avatarDeflectRemoveIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);
avatarInst_s* avatarInstFromListNode(ds::dsLinkedListNode_s* node);

}  // namespace detip::native::avatar

namespace detip::native::app {

// appSceneGetDrawnScene() (sub_821C9958): the scene being drawn.
appScene_s* appSceneGetDrawnScene();

// appScenePush(parent, label, id, startMode, load, makeActive, tickIfNotActive) (sub_821C9DC0). (As in
// scene_region_pending.h.)
appScene_s* appScenePush(appScene_s* parent, const char* label, int32_t id, int32_t startMode, int32_t load, int32_t makeActive, int32_t tickIfNotActive);

// The scene's first avatar list node (+1620; the nodes are at avatar +2320, avatarListNode). Read inline.
ds::dsLinkedListNode_s* appSceneGetFirstAvatarNode(const appScene_s* scene);
ds::dsLinkedListNode_s* appSceneGetFirstWaitingAvatarNode(const appScene_s* scene);  // native in app_access.cpp

// The scene's streams (+3832, sceneStreamWorkspace_s) and cutscenes (+3144). Read inline.
scene::sceneStreamWorkspace_s* appSceneGetStreams(appScene_s* scene);
cutscene::cutsceneMainWorkspace_s* appSceneGetCutscenes(appScene_s* scene);

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. (As in obj_pending.h.)
appScene_s* appSceneGetActiveScene();

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// first word (nonzero while the unit is in use). Read inline. (The first as in scene_control_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitInUse(uint32_t unit);

}  // namespace detip::native::app

namespace detip::native::asset {

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// assetIdGetNameCopy(name, aid) (sub_82241B20): the name of the asset aid names copied to name (128 bytes). (As in
// marker_pending.h.)
int32_t assetIdGetNameCopy(char* name, const uint8_t* aid);

}  // namespace detip::native::asset

namespace detip::native::audio {

// The cue functions are native, on uint32_t sound handles: game/audio/audio.h (included above).

// The music player's functions are native: entity_scenecontrol_pinata_ambienttune.h.

}  // namespace detip::native::audio

namespace detip::native::cursor {

// cursorInstHijack(cursor, a, b, c, d) (sub_822CA860): the cursor taken over for a camera.
void cursorInstHijack(cursorInst_s* cursor, uint32_t a, uint32_t b, uint32_t c, uint32_t d);

// The cursor's hijack count (+3660) and its marker (+224, nonzero while it has one). Read and written inline.
uint32_t* cursorInstGetHijackCount(cursorInst_s* cursor);
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);

// The end of a cursor hijack once the last hijack goes, which the original inlines here (stage 1
// entity_scenecontrol_pinata_mate.cpp UnhijackCursor): the held flag and its count (+3716, +3832), the tool shown again
// (+4040), the marker's two tokens lit again and its can do released for the scene (+224), the carried avatars' parts
// drawn again (+228), the target mode put back (+3664, +220), the bag's targets ticked and the avatar display shown in
// the active scene, and for this box's cursor the can do sets' hijack counts (0x83DC23E8 +80 and +244) and the
// controller's rumble users (0x82C4E5A0) given back. It is the cursor module's own code; its native version is the
// cursor module's.
void cursorInstUnhijackInlined(cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::cutscene {

// cutsceneInstCreate(ws, aid, flags, scale, virt, avatar, useCamera) (sub_821F6988), cutsceneInstFree(cutInst, ws)
// (sub_821F6CC8), cutsceneInstTick(cutscene, camera, step) (sub_821F7130; nonzero once it ends), cutsceneInstSetCycle
// (cutInst, a, b, c) (sub_821F8428), cutsceneInstAdjustVirtualCam(cutInst, virt) (sub_821F6F10), cutsceneInstSetWp
// (cutInst, pos) (sub_821F82D8) and cutsceneInstSetPYR(cutInst, rot) (sub_821F8380).
cutsceneStackNode_s* cutsceneInstCreate(cutsceneMainWorkspace_s* ws, const uint8_t* aid, uint32_t flags, float scale, cam::camVirt_s* virt, avatar::avatarInst_s* avatar, int32_t useCamera);
void cutsceneInstFree(cutsceneStackNode_s* cutInst, cutsceneMainWorkspace_s* ws);
uint32_t cutsceneInstTick(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt, float delta);
void cutsceneInstSetCycle(cutsceneStackNode_s* cutInst, float cycle, float tweenTime, int32_t catchUp);
void cutsceneInstAdjustVirtualCam(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt);
void cutsceneInstSetWp(cutsceneStackNode_s* cutInst, const ml::mlVec* pos);
void cutsceneInstSetPYR(cutsceneStackNode_s* cutInst, const ml::mlRot_s* rot);

// A cutscene's actors (+68 the count, +72 the actors, 120 bytes each with the avatar first). Read inline.
int32_t cutsceneInstGetActorCount(const cutsceneStackNode_s* cutInst);
avatar::avatarInst_s* cutsceneInstGetActor(const cutsceneStackNode_s* cutInst, int32_t index);

// How many bedroom and mating cutscenes are open (the word at 0x83DC25E0). Read and written inline.
int32_t* cutsceneMainGetRoomCount();

}  // namespace detip::native::cutscene

namespace detip::native::entity {

// entityStrategyPinataAnimalControllerSet(strategy, controller) (sub_82436E60), InterruptHandleMask(strategy, mask)
// (sub_824A7720), entityStrategyPinataSelectorDoSomething(strategy, selector) (sub_824C01A0), and the home walk:
// HomeFailX (sub_8243C758), HomeStrategyChanged (sub_8243D4D8), HomeEnterOrLeaveTickX (sub_8243C008), HomeAtHomeTickX
// (sub_8243C6C0), Home_meSetSubState (sub_8243CBD8), HomeMoveToEntrance (sub_8243BCA0), MoveTickX (sub_824ABFC8),
// meApproachOrLoiter (sub_8243D5A0) and meGetAndReserveHomeTarget (sub_8243DBA0). (As the entity strategy's own
// declarations have them.)
void entityStrategyPinataAnimalControllerSet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* controller);
int32_t entityStrategyPinataAnimalInterruptHandleMask(entityStrategyPinataAnimalInst_s* strategy, const interruptMask_s* mask);
int32_t entityStrategyPinataSelectorDoSomething(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector);
void entityStrategyPinataAnimalHomeFailX(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalHomeStrategyChanged(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalHomeEnterOrLeaveTickX(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalHomeAtHomeTickX(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalHome_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);
int32_t entityStrategyPinataAnimalHomeMoveToEntrance(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home, uint32_t a, uint32_t takeOver, float speed);
int32_t entityStrategyPinataAnimalMoveTickX(entityStrategyPinataAnimalInst_s* strategy, uint32_t* out);
void meApproachOrLoiter(entityStrategyPinataAnimalInst_s* strategy);
ds::dsHandleUnit_s* meGetAndReserveHomeTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home, uint32_t releaseLost);

// The strategy's fields the controllers write inline: its controller (+1764, with +2696 cleared beside it) and its
// selector (+0x80). (As in entity_strategy_decl_animal.h, where the home walk's fields are too.)
void entityStrategyPinataAnimalTakeController(entityStrategyPinataAnimalInst_s* strategy, void* controller);
const void* entityStrategyPinataAnimalGetController(const entityStrategyPinataAnimalInst_s* strategy);
entityStrategyPinataSelector_s* entityStrategyPinataAnimalGetSelector(entityStrategyPinataAnimalInst_s* strategy);


// entityBodyPinataAnimalFeelingsClear(body, feelings, feeling, networked) (sub_8237E820) and FeelingsSet(body,
// feelings, feeling, time, networked) (sub_8237E668). (As in pinataactor_pending.h and pinataactor_accessory_pending.h.)
void entityBodyPinataAnimalFeelingsClear(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelings_s* feelings, uint32_t feeling, uint32_t endHalo);
void entityBodyPinataAnimalFeelingsSet(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelings_s* feelings, uint32_t feeling, float time, app::appScene_s* scene);

// The animal body's feelings (+2592; as pinataactor_pending.h). Its home walk speed and model switch words are in
// entity_body_pinata_fields.h.
entityBodyPinataAnimalFeelings_s* entityBodyGetFeelings(entityBodyPinataAnimalInst_s* body);

// entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, will) (sub_82396488).
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t willCross);

// entityAvatarPinataHomeNetSyncSendAnimalLeft(home, animal) (sub_82345318), and the home's fields: a romance goes on
// inside (+3832), its mating marks (+3944 a byte set to 0xFE, +4044 a short, +4046 to +4048 bytes), its stats unit
// (+2468) and its five residents (+3856). Read and written inline.
void entityAvatarPinataHomeNetSyncSendAnimalLeft(avatar::avatarInst_s* home, avatar::avatarInst_s* animal);

// entityAvatarPinataHomeSetMatingByUser(home, byUser, controller) (sub_82347D60): the home takes the mating of the
// controller for the user. (Native in entity_avatar_pinata_home.h, which cannot be included beside the actor pending
// headers; declared here as it is defined.)
void entityAvatarPinataHomeSetMatingByUser(avatar::avatarInst_s* home, uint32_t byUser, const obj::gameIdComplete_s* controller);
uint32_t* entityAvatarPinataHomeGetMating(avatar::avatarInst_s* home);
void entityAvatarPinataHomeClearMatingMarks(avatar::avatarInst_s* home);
stats::statsManagerUnit_s* entityAvatarPinataHomeGetStatsUnit(const avatar::avatarInst_s* home);
avatar::avatarInst_s* entityAvatarPinataHomeGetResident(const avatar::avatarInst_s* home, uint32_t index);

}  // namespace detip::native::entity

namespace detip::native::scene {

struct sceneControlObjInst_s;

}  // namespace detip::native::scene

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataMateInst_s;

// entitySceneControlPinataMate_meSetMode(inst, mode) (sub_823EA6B8) and entitySceneControlPinataMateHandleMinigameResult
// (inst, success, a, b, c) (sub_823EC280): the mate controller's own, not decompiled in stage 1.
void entitySceneControlPinataMate_meSetMode(entitySceneControlPinataMateInst_s* inst, uint32_t mode);
void entitySceneControlPinataMateHandleMinigameResult(entitySceneControlPinataMateInst_s* inst, uint32_t success, uint32_t a, uint32_t b, uint32_t c);

// entitySceneControlPinataAmbientTuneSetEvent(event) (sub_823A3F60) and StartRomanceDanceTune(cue, volume)
// (sub_823A40F0). (native in this module: entity_scenecontrol_pinata_ambienttune.cpp)
void entitySceneControlPinataAmbientTuneSetEvent(uint32_t event);
uint32_t entitySceneControlPinataAmbientTuneStartRomanceDanceTune(const uint32_t* cue);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in
// scene_control_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t requestIfMissing, uint32_t skipDestroyed);

// gameIdComplete_Serialise(stream, id) (sub_822224D8). (As in pinatajuice_pending.h.)
int32_t gameIdComplete_Serialise(serialise::serialiseStream_s* stream, obj::gameIdComplete_s* id);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMateLaunchMateMiniGame(garden, mating) (sub_824E2FF8).
void gardenMateLaunchMateMiniGame(gardenMain_s* garden, void* mating);

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModelTexOverride_s;

// glStringCompare(a, b) (sub_822276D0; as in actor_body_pending.h) and glStringCompareMaxLengthWildCards(a, b,
// lengthA, lengthB, wildcard) (sub_822273C0; as in asset_pending.h): 0 when the strings match.
int32_t glStringCompare(const char* a, const char* b);
int32_t glStringCompareMaxLengthWildCards(const char* a, const char* b, uint32_t lengthA, uint32_t lengthB, int32_t wildcard);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsUserLocal(session, key) (sub_821C2210). (As in pinatajuice_pending.h.)
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20. A session's state at +12 (0 idle)
// and its word at +484 (set on the box that hosts it). Read inline. (As in pinataactor_accessory_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

}  // namespace detip::native::live

namespace detip::native::model {

// A drawn model's asset id (its first 8 bytes) and its fade (+680 the amount, +676 on). Read and written inline.
const uint8_t* glModelGetAid(const modelInst_s* model);
float* glModelGetFadeAmount(modelInst_s* model);
uint32_t* glModelGetFadeOn(modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::gl {

// glModelSetColourDisplacementBlendByName(model, name, blend) (sub_822263D0; native in gl_model.cpp).
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend);

}  // namespace detip::native::gl

namespace detip::native::pad {

// The pad's user slot (its function at +264): the pad given to a user.
void padInfoSetUser(padInfo_s* pad, uint32_t user);

}  // namespace detip::native::pad

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendInteractionPossible(avatar, possible, a) (sub_82520A68). (As in pinataactor_accessory_pending.h.)
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

// playerMainGetHost() (sub_8252ECD0). (As in scene_pinata_foodsource_pending.h.)
playerInst_s* playerMainGetHost();

// The romances the player had of a species (its profile +7792, from +52 a word per tag from 3). Read inline.
uint32_t playerInstGetSpeciesRomances(const playerInst_s* player, int32_t tag);

}  // namespace detip::native::player

namespace detip::native::post {

// postSetDarknessTint(r, g, b, desaturation, gain, instant) (sub_822065B0). (As in scene_sfx_pending.h.)
void postSetDarknessTint(float r, float g, float b, float desaturation, float gain, uint32_t instant);

}  // namespace detip::native::post

namespace detip::native::scene {

// The scene's pinata workspace's target groups (+2004; scene_pinata.h has it, but that header brings in scene_types.h)
// and the groups' handle workspace (+96). Read inline.
scenePinataTargetWorkspace_s* scenePinataGetTargetGroups(sceneMainPinataWorkspace_s* pinata);
ds::dsHandleWorkspace_s* scenePinataTargetGroupsGetHandles(scenePinataTargetWorkspace_s* groups);

// A cursor of the pinata workspace's ui game block (+2280: slot 0 its +20, slot 1 its +24), as scene_pinata_access.cpp
// gives it.
cursor::cursorInst_s* scenePinataGetUiGameCursor(const sceneMainPinataWorkspace_s* pinata, uint32_t slot);

// scenePinataTargetGroupHandleCopy(group, target, handle) (sub_82547BF8): a handle on the target taken into `handle`.
void scenePinataTargetGroupHandleCopy(scenePinataTargetWorkspace_s* targets, const scenePinataTargetHandle_s* src, scenePinataTargetHandle_s* dst);

// sceneTimerCountDown(time, timer) (sub_8226EF18): nonzero when it ran out. (As in fx_pending.h.)
int32_t sceneTimerCountDown(sceneTimerWorkspace_s* time, float* timer);

// sceneCutsceneSetBlendState(state) (sub_822609A0). (As in scene_control_pending.h.)
void sceneCutsceneSetBlendState(int32_t state);

// sceneStreamStackPushTune(streams, cueId, volume, muteAmbient) (sub_8226E530) and mePopRefAtHeadOfStack(streams,
// stack) (sub_8226E958). (As in scene_pinata_pending.h and scene_main_pending.h.)
int32_t sceneStreamStackPushTune(sceneStreamWorkspace_s* streams, uint32_t* cueId, float volume, int32_t muteAmbient);
int32_t mePopRefAtHeadOfStack(sceneStreamWorkspace_s* streams, sceneStreamStack_s* stack);

// The streams' tune stack, its count and top are native (scene_sfx.h).

}  // namespace detip::native::scene

namespace detip::native::stats {

// meLoadStats(tag) (sub_8254C750): the stats of a tag, one use counted. (stats.h has it natively.)

}  // namespace detip::native::stats

namespace detip::native::support {

// The stage between two actors: supportPinataStageAlloc(first, second, a) (sub_8259E910; the original passes three
// of its five), supportPinataStageFree(stage, exclusion) (sub_8259EA18), supportPinataStageTickBuild(stage)
// (sub_8259EA80; nonzero once built), supportPinataStage_Serialise(stream, stage) (sub_8259F6A0) and its size (136
// bytes on the guest, from the support module). Its slots' avatars (+0 and +36), and its path: +132 set while it is
// built, +112 the path's start, +116 the path built (supportPinataAStarBuildPathToActor(path, first, second),
// sub_8255F040). Read and written inline.
supportPinataStage_s* supportPinataStageAlloc(avatar::avatarInst_s* first, avatar::avatarInst_s* second, uint32_t a);
void supportPinataStageFree(supportPinataStage_s* stage, uint32_t exclusion);
int32_t supportPinataStageTickBuild(supportPinataStage_s* stage);
int32_t supportPinataStage_Serialise(serialise::serialiseStream_s* stream, supportPinataStage_s* stage);
uint32_t supportPinataStageGetSize();
avatar::avatarInst_s* supportPinataStageGetActor(const supportPinataStage_s* stage, uint32_t slot);
void supportPinataStageSetActor(supportPinataStage_s* stage, uint32_t slot, avatar::avatarInst_s* avatar);

// The stage's path built again when it is being built (+132): +116 = supportPinataAStarBuildPathToActor(+112, the
// first slot's avatar, the second's), as the mate controller's restore inlines it.
void supportPinataStageRebuildPath(supportPinataStage_s* stage);

// supportPinataSceneCanLaunchMinigame() (sub_82592AC0), supportPinataSceneGetUidForMateMinigame(uid) (sub_82592BF8),
// supportPinataSceneGetMateControllerForUser(uid) (sub_82592680; native in support_pinata_garden.h, declared here as it
// is defined: the original's callers leave a second register it does not read), supportPinataHouseEndMating(scene,
// uid) (sub_8257DCC0), supportPinataHouseRetextureApply(scene) (sub_8257DE10) and supportPinataHouseRetextureRemove(scene)
// (sub_8257E0D8).
int32_t supportPinataSceneCanLaunchMinigame();
void supportPinataSceneGetUidForMateMinigame(obj::gameIdComplete_s* uid);
scene::sceneControlObjInst_s* supportPinataSceneGetMateControllerForUser(const obj::gameIdComplete_s* uid);
void supportPinataHouseEndMating(app::appScene_s* scene);
void supportPinataHouseRetextureApply(app::appScene_s* scene);
void supportPinataHouseRetextureRemove();

// supportPinataSceneInterruptMateCutScene(uid, secondPlayer) (sub_82592738) and
// supportPinataHouseLoadInteriorForMating(house, a, b, unused, controller, answer) (sub_8257DB28), the mate net sync's:
// native in support_pinata_garden.h (which cannot be included beside the actor pending headers), declared here as they
// are defined.
void supportPinataSceneInterruptMateCutScene(const obj::gameIdComplete_s* uid, uint32_t secondPlayer);
uint32_t supportPinataHouseLoadInteriorForMating(avatar::avatarInst_s* house, avatar::avatarInst_s* a, avatar::avatarInst_s* b, uint32_t unused, const obj::gameIdComplete_s* controller, uint32_t* answer);

// The house mating workspace (0x83D1B9A4): the two tags (+0, +4), the two animals (+12, +16), the house (+20), whether
// the interior is only viewed (+24) and the mate controller's uid (+0x2316, 6 bytes at 0x83D1DCBA). Native in
// support_pinata_house.cpp (support_pinata_garden.h).
int32_t supportPinataHouseMatingGetTag(uint32_t index);
avatar::avatarInst_s* supportPinataHouseMatingGetAnimal(uint32_t index);
avatar::avatarInst_s* supportPinataHouseMatingGetHouse();
void supportPinataHouseMatingClearHouse();
uint32_t supportPinataHouseMatingIsViewing();
const obj::gameIdComplete_s* supportPinataHouseMatingGetControllerUid();

// QueryPlayerStatForPlayer (sub_8258ABE8) and supportPinataAnimalTryToFight (sub_8255D210); the other pinata messages
// and supportPinataObjIsDecoy are native (support_pinata_msg.h).
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);
obj::objInst_s* supportPinataAnimalTryToFight(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, int32_t reason);

// The animals' looks: supportPinataLabelGetCurrentTexture (sub_825807B8), supportPinataLabelCreateTextureOverride
// (sub_82580428; as in pinataactor_accessory_pending.h), supportPinataAnimalDragonCopySwitches(target, source)
// (sub_82559B50), GetTextureVariant (sub_8255A458), GetTextureVariantIndex (sub_8255A278), SetTextureVariantForTag
// (variants, avatar, tag, out) (sub_8255A308) and meLoadTextureVariant(avatar, name, stats name, variant)
// (sub_8255A3A8).
db::dbTexture_s* supportPinataLabelGetCurrentTexture(avatar::avatarInst_s* inst);
gl::glModelTexOverride_s* supportPinataLabelCreateTextureOverride(avatar::avatarInst_s* inst, db::dbTexture_s* texture);
void supportPinataAnimalDragonCopySwitches(avatar::avatarInst_s* target, avatar::avatarInst_s* source);
int32_t supportPinataAnimalGetTextureVariant(avatar::avatarInst_s* avatar);
uint32_t supportPinataAnimalGetTextureVariantIndex(avatar::avatarInst_s* avatar);
void supportPinataAnimalSetTextureVariantForTag(uint32_t variant, avatar::avatarInst_s* avatar, int32_t tag, entity::entityBodyPinataAnimalDragonTexture_s* unit);
void meLoadTextureVariant(avatar::avatarInst_s* avatar, const char* format, const char* speciesName, entity::entityBodyPinataAnimalDragonTexture_s* variant);

// supportPinataAudioNetSyncSendAmbientTuneSet(box, event) (sub_825606E8): the ambient tune's event sent to a box.
void supportPinataAudioNetSyncSendAmbientTuneSet(uint32_t box, uint32_t event);

// supportSceneIsThisTheMainGardenScene(scene) (sub_8228D090). (As in award_pending.h.)
int32_t supportSceneIsThisTheMainGardenScene(const app::appScene_s* scene);

// supportPinataLabelReleaseTextureOverride is native (support_pinata_label.h).

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiXuiSystem_s;

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8: two of 248 bytes) and the one in use (the word at
// 0x83DC25D8): a set's hold count at `offset` (+120 the room holds, +244 the hijacks). Read and written inline.
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// The xui system (MeUiSystemInst +40, the word at 0x83DBD4E8) and uiXuiSystemSceneClose(system, handle, owner)
// (sub_82298080).
uiXuiSystem_s* uiGetXuiSystem();
uint32_t uiXuiSystemSceneClose(uiXuiSystem_s* system, uint32_t* handle);

// uiGameShowFightRemoteCamera(owner, fighterA, fighterB) (sub_825B4068, native in ui_game.cpp): the fight camera's scene
// handle.
uint32_t uiGameShowFightRemoteCamera(void* owner, avatar::avatarInst_s* fighterA, avatar::avatarInst_s* fighterB);

// uiGameAlertCheckViewed(alert) (sub_825AD8E0). (As in bif_pending.h.)
int32_t uiGameAlertCheckViewed(uint32_t alert);

// The first scene of the xui handle manager's list (handle manager +140, its entries +8, the first +4), -1 for none.
uint32_t uiHandleManagerGetFirstListedHandle();

}  // namespace detip::native::ui
