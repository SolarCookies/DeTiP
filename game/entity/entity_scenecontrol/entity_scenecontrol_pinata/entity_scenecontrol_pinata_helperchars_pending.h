#pragma once

// entity scenecontrol pinata helper characters, native: what the helper characters' scene controllers (the doctor, the
// builder, the tinker, Storkos, Dedos and the hunter) call that has no native version yet, beyond
// entity_scenecontrol_pending.h. Declared only, with the guest symbol each stands for; they get their definitions when
// their modules go native.
//
// Fields the original reads inline from structures with no native layout yet (the entity strategy, mind, body and
// avatar the entity agents convert, the garden, the cursor, the live sessions, the services' tables) and guest
// globals other modules own are declared as accessors with the offset or address the original uses. Declarations other
// pending headers already have are repeated word for word.

#include <cstdint>

#include "game/game_event/game_event_netsync.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorBodyInst_s;      // an actor's body (game/actor)
struct actorMindInst_s;      // an actor's mind (game/actor)
struct actorMindGoal_s;      // a mind goal (game/actor)

}  // namespace detip::native::actor

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)
struct cursorTool_s;  // a cursor's tool (game/cursor/cursor_types.h)

}  // namespace detip::native::cursor

namespace detip::native::ds {

struct dsList2_s;           // a growable list (game/ds)
struct dsLinkedListNode_s;  // a node of a doubly linked list (game/ds)

}  // namespace detip::native::ds

namespace detip::native::live {

struct liveSessionInst_s;  // a session of the session workspace (stage 1 game/live)
struct liveMsgAddress_s;   // a machine's address

}  // namespace detip::native::live

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct scenePathObject_s;  // an avatar's path object (game/scene)

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;  // a stats record (game/stats)

}  // namespace detip::native::stats

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with

}  // namespace detip::native::ui

namespace detip::native::entity {

struct entityStrategyPinataAnimalInst_s;  // a pinata animal's strategy (game/entity/entity_strategy, in progress)
struct entityStrategyPinataSelector_s;    // a strategy selector
struct interruptMask_s;                   // two interrupt masks (8 bytes)

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataBuilderInst_s;
struct entitySceneControlPinataDedosInst_s;
struct entitySceneControlPinataDoctorInst_s;
struct entitySceneControlPinataHunterInst_s;
struct entitySceneControlPinataStorkInst_s;
struct entitySceneControlPinataTinkerInst_s;

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::actor {

// actorBodyRotationClearWantedRotation(body) (sub_821A47B8 in actor_body.h, native): declared here as actor_body.h
// brings in actor_body_pending.h, whose avatar declarations clash with avatar.h.
void actorBodyRotationClearWantedRotation(actorBodyInst_s* body);

}  // namespace detip::native::actor

namespace detip::native::app {

// appSceneSendMsgToAllSceneControllersInAllScenes(msg) (sub_821CB878): msg sent to the controllers of every scene.
void appSceneSendMsgToAllSceneControllersInAllScenes(obj::objMsg_s* msg);

// The scene of the scene workspace's really active unit (+0xC64 of g_appSceneWorkspace, 0x83D26F70), the drawn one;
// null without one. Read inline. (As in award_pending.h.)
appScene_s* appSceneGetReallyActiveScene();

}  // namespace detip::native::app

namespace detip::native::audio {

// assetIdText_Serialise(stream, aid) (sub_821D9D90): an asset id kept as its text (128 bytes) read or written. (As in
// actor_body_pending.h.)
int32_t assetIdText_Serialise(serialise::serialiseStream_s* stream, char* aid);

}  // namespace detip::native::audio

namespace detip::native::avatar {

// avatarDeflectAddIgnoreAvatar(inst, other) (sub_821E0938, native in avatar.h): declared here as avatar.h clashes with
// actor_pending.h, which entity_scenecontrol_pinata_common.h brings in.
void avatarDeflectAddIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);

// avatarPosGet(avatar, pos) (sub_821EBC08). (As in actor_mind_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// Whether the avatar has been taken out of its scene (+2336). (As in bif_pending.h.)
uint32_t avatarInstGetIsRemoved(const avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the other cursor of the box. (As in pinataactor_pending.h.)
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// A cursor's fields: its tool (+4040, null for none) and the tool's type (+4), its marker (+224; the tinker reads its
// gift's ticket), whether it is the second player's (+1280) and the avatar it drives (the first word of its +216).
struct cursorMarker_s;
cursorTool_s* cursorInstGetTool(const cursorInst_s* cursor);
int32_t cursorToolGetType(const void* tool);
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
int32_t cursorInstIsSecondPlayer(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetAvatar(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// entity_strategy_pinata_animal (the entity strategy module, in progress; word for word its declarations).
void entityStrategyPinataAnimalControllerSet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* controller);           // sub_82436E60
int32_t entityStrategyPinataAnimalInterruptHandleMask(entityStrategyPinataAnimalInst_s* strategy, const interruptMask_s* mask);     // sub_824A7720
int32_t entityStrategyPinataSelectorTryToDo(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, entityStrategyPinataSelector_s* selector);  // sub_824C0288
int32_t entityStrategyPinataSelectorDoSomething(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector);  // sub_824C01A0
void entityStrategyPinataAnimalDirectedAccept(entityStrategyPinataAnimalInst_s* strategy);                                           // sub_82437110
void entityStrategyPinataAnimalHomeFailX(entityStrategyPinataAnimalInst_s* strategy);                                                // sub_8243C758
void entityStrategyPinataAnimalHomeStrategyChanged(entityStrategyPinataAnimalInst_s* strategy);                                      // sub_8243D4D8
int32_t entityStrategyPinataAnimalMoveTickX(entityStrategyPinataAnimalInst_s* strategy, uint32_t* out);                             // sub_824ABFC8

// entityStrategyPinataAnimalSelectorTryToDo(builder) (sub_823AAAB8, in entity_strategy_pinata_animal_selector.cpp): the
// builder controller's animal tries to become resident, else to build.
void entityStrategyPinataAnimalSelectorTryToDo(scenecontrol::entitySceneControlPinataBuilderInst_s* builder);

// An animal strategy's fields (entityStrategyPinataAnimalInst_s): its main selector (+0x80), the avatar a TryToDo is
// offered (_selectorTryToDoTargets.avatar, +0x68C), its unhandled interrupts (+0x69C, two words), the target of its
// now record (_now.target, +0x6BC), its controller (+0x6E4, a scene controller held as an object), the current
// directed command's type and target (_directed.current, +0xAC4 and +0xAC8), the approach garden mode (+0xED8), the
// doctor's heal flag (+0x1684) and the tinker's job, interrupted job avatar and job flag (+0x16CC, +0x16D0, +0x16D4).
entityStrategyPinataSelector_s* entityStrategyPinataAnimalGetSelector(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetSelectorTargetAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar);
const uint32_t* entityStrategyPinataAnimalGetUnhandledInterrupts(const entityStrategyPinataAnimalInst_s* strategy);
avatar::avatarInst_s* entityStrategyPinataAnimalGetNowTarget(const entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetNowTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target);
const void* entityStrategyPinataAnimalGetController(const entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalGetDirectedCurrentType(const entityStrategyPinataAnimalInst_s* strategy);
avatar::avatarInst_s* entityStrategyPinataAnimalGetDirectedCurrentTarget(const entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetApproachGardenMode(entityStrategyPinataAnimalInst_s* strategy, int32_t mode);
uint32_t* entityStrategyPinataAnimalHealIsCurrent(entityStrategyPinataAnimalInst_s* strategy);
uint32_t* entityStrategyPinataAnimalTinkerJob(entityStrategyPinataAnimalInst_s* strategy);
avatar::avatarInst_s* entityStrategyPinataAnimalGetTinkerInterrupted(const entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetTinkerInterrupted(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar);
uint32_t* entityStrategyPinataAnimalTinkerIsCurrent(entityStrategyPinataAnimalInst_s* strategy);

// An entity pinata avatar's egg fields (+4840 the wildcard flag, +4844 the wildcard switch id, +4848 the twin flag).
uint32_t* entityAvatarPinataEggIsWildcard(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataEggWildcardSwitchId(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataEggIsTwin(avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760). (As in
// bif_pending.h.) The stork passes its controller as the fifth argument, hence the overload with an object there.
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, void* owner, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

// gameLiveSessionPropertiesSetMode(mode) (sub_824CF4E8), and the session properties' state (0x83A59068,
// game_live_types.h), which the sub garden's leave reads and writes inline. (As game/game_live/game_live.h declares it.)
void gameLiveSessionPropertiesSetMode(uint32_t mode);
struct gameLiveSessionPropertiesState_s;
gameLiveSessionPropertiesState_s* gameLiveSessionPropertiesGetState();

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameIdComplete_Serialise(stream, id) (sub_822224D8): a game id read or written.
int32_t gameIdComplete_Serialise(serialise::serialiseStream_s* stream, obj::gameIdComplete_s* id);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// gardenBudgetSetException(tag, tagClass) (sub_824DC068): the garden budget lifted for the tag's class. (As in
// bif_pending.h.)
void gardenBudgetSetException(int32_t tag, int32_t tagClass);

// gardenWayPointsGetUnusedSpawnPoint(garden, allowed, pos, hub, a, tag, b) (sub_824E94D0): an unused spawn point of the
// allowed hubs (one byte each), its position and hub; 0 when there is none.
int32_t gardenWayPointsGetUnusedSpawnPoint(gardenMain_s* garden, const uint8_t* allowed, ml::mlVec* pos, int32_t* hub, uint32_t type, int32_t tag, Ptr<ds::dsHandleUnit_s>* found);

// gardenWayPointsSetHubInUse(garden, hub, user, inUse) (sub_824E9378). (As in bif_pending.h.)
void gardenWayPointsSetHubInUse(gardenMain_s* garden, int32_t hub, uint32_t user, uint32_t inUse);

// meFindEntryPointAsset(aid, tag) (sub_824DE4F0): the aid of the tag's entry point asset.
void meFindEntryPointAsset(uint8_t* aid, int32_t tag);

// CheckSpace() (sub_824DD4B0): nonzero when the garden is full; meUpdateOccupancyLevels() (sub_824DD0D8); SpaceCheck2(kind)
// (sub_824DD508): nonzero when the garden has no room for the kind. (SpaceCheck2 as in generator2_pending.h.)
int32_t CheckSpace();
void meUpdateOccupancyLevels();
int32_t SpaceCheck2(uint32_t kind);

// The garden budget (0x83A5A8A8): its occupancy levels are stale (+28012) and the occupancy (+28028). Read inline.
int32_t gardenBudgetGetOccupancyStale();
float gardenBudgetGetOccupancy();

// The players' session keys (0x83DC1F70, 13 bytes, 0xFE for none). Read inline. (As in scene_pinata_pending.h.)
uint8_t* gardenMainGetPlayerKeys();

// The garden's helper controllers, where each registers (the words at +19220 Storkos, +19396 Dedos, +19408 the
// doctor, +19412 the builder, +19416 the tinker and +19420 the hunter), and the rate a hunt counts down by (the float
// at +16 of the block the word at +19204 points to).
Ptr<entity::scenecontrol::entitySceneControlPinataStorkInst_s>* gardenMainGetStorkController(gardenMain_s* garden);
Ptr<entity::scenecontrol::entitySceneControlPinataDedosInst_s>* gardenMainGetDedosController(gardenMain_s* garden);
Ptr<entity::scenecontrol::entitySceneControlPinataDoctorInst_s>* gardenMainGetDoctorController(gardenMain_s* garden);
Ptr<entity::scenecontrol::entitySceneControlPinataBuilderInst_s>* gardenMainGetBuilderController(gardenMain_s* garden);
Ptr<entity::scenecontrol::entitySceneControlPinataTinkerInst_s>* gardenMainGetTinkerController(gardenMain_s* garden);
Ptr<entity::scenecontrol::entitySceneControlPinataHunterInst_s>* gardenMainGetHunterController(gardenMain_s* garden);
float gardenMainGetHuntRate(const gardenMain_s* garden);


}  // namespace detip::native::garden

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158). (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveSessionInstIsUserLocal(session, key) (sub_821C2210).
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0).
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// meLiveSessionGroupSendToSingleBox(session, a, address, b, msgId, channel, data, c, d, e) (sub_822342A0). (As in
// asset_pending.h.)
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, void* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* data, uint32_t c, uint32_t d, uint32_t e);

// The running session (the word at g_liveSessions + 20, 0x82C4A4EC), null for none, and a session's state (+12) and
// host's address (+116). Read inline. (The two fields as in asset_pending.h.)
liveSessionInst_s* liveSessionsGetRunning();
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session);

}  // namespace detip::native::live

namespace detip::native::scene {

// A cursor of the ui game block of a pinata workspace: slot 0 the one whose display is shown. Defined in
// scene_pinata_access.cpp (scene_pinata.h declares it too, but brings in scene_types.h).
cursor::cursorInst_s* scenePinataGetUiGameCursor(const sceneMainPinataWorkspace_s* pinata, uint32_t slot);

// The scene's avatar list (its first node at +1572, each an avatar's avatarListNode). Read inline. (As in
// avatar_pending.h.)
ds::dsLinkedListNode_s* sceneMainGetAvatarNodes(const app::appScene_s* scene);

// The avoid units of a path object (the dsList2_s at +124, scenePathObjectAvoidUnit_s blocks). (Native in scene_access.h.)
ds::dsList2_s* scenePathObjectGetInterests(scenePathObject_s* pathObject);

}  // namespace detip::native::scene

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags)
// (rex_spawn_supportPinataCreateGeneral_82575AB8): a new object of the tag, or null. (As in bif_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in generator2_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::support {

void supportPinataServiceSetServiceInUse(uint32_t inUse, uint32_t service, uint32_t a);                     // sub_82595D60
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);   // sub_82588BF8
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);                                                 // sub_8258B240
void supportPinataHelperSetAButtonToTalk(avatar::avatarInst_s* avatar);                                     // sub_8257CBF8
void supportPinataHelperRestrictMovementToGarden(avatar::avatarInst_s* avatar);                             // sub_8257BED8
void supportPinataHelperTryToGoHome(entity::entityStrategyPinataAnimalInst_s* strategy);                    // sub_8257BFD0
int32_t supportPinataActorTalkToPlayerIsWaitingToTalk(avatar::avatarInst_s* actor);                         // sub_82557C70
int32_t supportPinataActorTalkToPlayerIsTalking(avatar::avatarInst_s* actor);                               // sub_82557D38
void supportPinataShopMarkAvatarForCallout(avatar::avatarInst_s* avatar, uint32_t kind);                    // sub_8259D850
void supportPinataShopUnmarkAvatarForCallout(avatar::avatarInst_s* avatar, uint32_t kind);                  // sub_8259D900
int32_t supportPinataShopCanItemReallyBeMarkedForCallout(avatar::avatarInst_s* avatar, uint32_t kind);      // sub_8259D778
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);        // sub_8258ABE8
void supportPinataMsg_Send_CheekilySetPlayerStat(uint32_t stat, uint32_t value);                            // sub_8258AE40
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);                                 // sub_8258ADC8
void supportPinataMsg_Send_ActorMarkedForHeal(avatar::avatarInst_s* avatar);                                // sub_8258C2F0
uint32_t supportPinataMsg_Send_SendHelperFromShopToGarden(uint32_t helper, uint32_t key);                       // sub_8258C1B0
uint32_t supportPinataMsg_Send_TurnOff(avatar::avatarInst_s* avatar);                                           // sub_82588928
int32_t supportPinataTagIsUsable(int32_t tag);                                                              // sub_825A2168
void supportPinataActorPosWarp(avatar::avatarInst_s* avatar, const ml::mlVec* pos);                         // sub_82558B28
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* point, uint32_t a);  // sub_82550720
scene::sceneControlObjInst_s* supportPinataSceneGetTinkerController();  // sub_82592A50
void supportPinataService_meLeaveService(uint32_t slot, uint32_t popScene, uint32_t key);                    // sub_82596238
uint32_t supportMsg_Send_AvatarAttach(avatar::avatarInst_s* avatar, avatar::avatarInst_s* attachment);          // sub_8228CE28

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameAlertCheckViewed(alert) (sub_825AD8E0): nonzero once the alert has been seen.
int32_t uiGameAlertCheckViewed(uint32_t alert);

// uiGameShopHunterHasFetchedAnimal() (sub_825B0F48): nonzero while the hunter's animal waits in the shop.
int32_t uiGameShopHunterHasFetchedAnimal();

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

}  // namespace detip::native::entity::scenecontrol


namespace detip::native::entity {

// A pinata home's door timer (+3808 of entityAvatarPinataHome), which the builder reads as a word: only while it is
// zero does a destroyed house he was building get reported.
uint32_t entityAvatarPinataHomeGetDoorTimerWord(const avatar::avatarInst_s* home);

}  // namespace detip::native::entity
