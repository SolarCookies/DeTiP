#pragma once

// entity strategy, native: what the id02 part's strategy files (entity_strategy_pinata_animal_id,
// dastardosgiveorderstoruffians to dragonleavegarden: Dastardos, Dedos, the directed commands, the doctor and the
// dragon) call that is not native yet (one part of the module's pending declarations, gathered into
// entity_strategy_pending.h when the module is done). Each is declared with its stage 1 symbol; declarations other
// pending headers already have are repeated word for word.
//
// Fields the original reads inline from structures with no native layout yet (the garden's Dastardos workspace and
// its controller, the doctor's controller, the juice's stats, a model's volume) are accessors with the offset the
// original uses.

#include <cstdint>

#include "game/asset/asset.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_doctor.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/player/player.h"
#include "game/scene/scene_region.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorMindInst_s;
struct actorBodyInst_s;

}  // namespace detip::native::actor

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarData_s;
struct aStarInst_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::assetman {

struct assetManUnit_s;  // an open asset unit

}  // namespace detip::native::assetman

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorMain_s;    // a scene's cursors
struct cursorMarker_s;  // a cursor's marker

}  // namespace detip::native::cursor

namespace detip::native::db {

struct dbModelVolume_s;

}  // namespace detip::native::db

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace

}  // namespace detip::native::garden

namespace detip::native::generator2 {

struct generator2Generator_s;  // the garden's visitor generator

}  // namespace detip::native::generator2

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct scenePathObject_s;
struct sceneMainPinataWorkspace_s;
struct sceneRegion_s;
struct sceneRegionWorkspace_s;
struct scenePartitionCubeWorkspace_s;
struct sceneControlObjInst_s;
using sceneControl_s = sceneControlObjInst_s;

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::ui {

struct uiLocTextArgList_s;

}  // namespace detip::native::ui

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an entity pinata body, which a pinata actor's body is in the game
struct entityFeelings_s;      // a pinata body's feelings (+2592)
struct entityHappyMeter_s;    // a pinata body's happy meter (+1976)
struct entityMindPinataAnimalInst_s;

// A node of the Dastardos controller's lists (its sick animals, the flowers of the two gardens, the pests to reward
// and rewarded, the interruptions): linked by prev and next, the avatar at +8, then what each list keeps. A view of the
// scene control module's records, laid out here as the strategies read them until that module has them.
struct entityStrategyDastardosNode_s {
  Ptr<entityStrategyDastardosNode_s> prev;  // +0x00
  Ptr<entityStrategyDastardosNode_s> next;  // +0x04
  Ptr<avatar::avatarInst_s> avatar;         // +0x08
  int32_t handled;                          // +0x0C the interruptions: nonzero once Dastardos dealt with it
  uint8_t unknown_10[4];                    // +0x10
  float rewardedTime;                       // +0x14 the pests rewarded: the controller's time then
  float time;                               // +0x18 the interruptions: how long it holds him
  int32_t kind;                             // +0x1C the interruptions: what kind it is
};

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataDastardosWorkspace_s;  // the garden's Dastardos workspace (the scene control module's)

// The garden's Dastardos workspace (+19228 of the garden, 140 bytes), as the strategies read and write it inline: its
// controller (+0), the flag cleared once the door was clawed (+12), whether orders are due (+16), the pest being
// rewarded (+28), the grave he visits (+32, cleared as he walks home), the two points of a walk through an obstacle
// (+36, +48), his mode and the one before (+88, +92), his anim timer (+112, blended to +116 from +120 over +124
// seconds, +128 elapsed) and whether his hits are off (+136).
scene::sceneControl_s* entitySceneControlPinataDastardosWorkspaceGetController(entitySceneControlPinataDastardosWorkspace_s* workspace);
uint32_t* entitySceneControlPinataDastardosWorkspaceGetDoorFlag(entitySceneControlPinataDastardosWorkspace_s* workspace);
int32_t* entitySceneControlPinataDastardosWorkspaceGetOrdersDue(entitySceneControlPinataDastardosWorkspace_s* workspace);
Ptr<avatar::avatarInst_s>* entitySceneControlPinataDastardosWorkspaceGetRewardedPest(entitySceneControlPinataDastardosWorkspace_s* workspace);
Ptr<avatar::avatarInst_s>* entitySceneControlPinataDastardosWorkspaceGetGrave(entitySceneControlPinataDastardosWorkspace_s* workspace);
ml::mlVec* entitySceneControlPinataDastardosWorkspaceGetPointA(entitySceneControlPinataDastardosWorkspace_s* workspace);
ml::mlVec* entitySceneControlPinataDastardosWorkspaceGetPointB(entitySceneControlPinataDastardosWorkspace_s* workspace);
int32_t* entitySceneControlPinataDastardosWorkspaceGetMode(entitySceneControlPinataDastardosWorkspace_s* workspace);
int32_t* entitySceneControlPinataDastardosWorkspaceGetPreviousMode(entitySceneControlPinataDastardosWorkspace_s* workspace);
float* entitySceneControlPinataDastardosWorkspaceGetAnimTime(entitySceneControlPinataDastardosWorkspace_s* workspace);
float* entitySceneControlPinataDastardosWorkspaceGetAnimEnd(entitySceneControlPinataDastardosWorkspace_s* workspace);
float* entitySceneControlPinataDastardosWorkspaceGetAnimFrom(entitySceneControlPinataDastardosWorkspace_s* workspace);
float* entitySceneControlPinataDastardosWorkspaceGetAnimSeconds(entitySceneControlPinataDastardosWorkspace_s* workspace);
float* entitySceneControlPinataDastardosWorkspaceGetAnimElapsed(entitySceneControlPinataDastardosWorkspace_s* workspace);
uint32_t* entitySceneControlPinataDastardosWorkspaceGetHitsDisabled(entitySceneControlPinataDastardosWorkspace_s* workspace);

// The Dastardos controller's fields the strategies read inline: Dastardos (+160), its clock (+212), the place he heads
// for (+240), and the first node of its lists: the sick animals (+424), the flowers of Dedos' garden (+432, which the
// orders strategy reads as the ruffians), the flowers of his own garden (+448), the pests to reward (+456) and the
// interruptions (+472); the rewarded pests follow the sentinel node at +460.
avatar::avatarInst_s* entitySceneControlPinataDastardosGetActor(const scene::sceneControl_s* controller);
float* entitySceneControlPinataDastardosGetTime(scene::sceneControl_s* controller);
ml::mlVec* entitySceneControlPinataDastardosGetDestination(scene::sceneControl_s* controller);
entity::entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstSickAnimal(scene::sceneControl_s* controller);
entity::entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstFlowerInDedosGarden(scene::sceneControl_s* controller);
entity::entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstFlowerInDastardosGarden(scene::sceneControl_s* controller);
entity::entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstPestToReward(scene::sceneControl_s* controller);
entity::entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetPestsRewardedSentinel(scene::sceneControl_s* controller);
entity::entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstInterruption(scene::sceneControl_s* controller);

// entitySceneControlPinataDastardosDoSomething(workspace) (sub_823C2A28): Dastardos' next deed picked.
uint32_t entitySceneControlPinataDastardosDoSomething(entitySceneControlPinataDastardosWorkspace_s* workspace);

// entitySceneControlPinataDastardosGetNextPestWithinRange(workspace): the next pest to reward in range, or null.
avatar::avatarInst_s* entitySceneControlPinataDastardosGetNextPestWithinRange(entitySceneControlPinataDastardosWorkspace_s* workspace);

// entitySceneControlPinataDastardosRemoveFlowerFromLists(workspace, flower) and
// entitySceneControlPinataDastardosWalkToFlower(workspace, flower).
int32_t entitySceneControlPinataDastardosRemoveFlowerFromLists(entitySceneControlPinataDastardosWorkspace_s* workspace, avatar::avatarInst_s* flower);
uint32_t entitySceneControlPinataDastardosWalkToFlower(entitySceneControlPinataDastardosWorkspace_s* workspace, avatar::avatarInst_s* flower);

// entitySceneControlPinataDoctorGetNextAnimalToHeal(garden, wasCurrent): the next animal the doctor heals, null for
// none; wasCurrent says whether it is one the player marked.
avatar::avatarInst_s* entitySceneControlPinataDoctorGetNextAnimalToHeal(garden::gardenMain_s* garden, uint32_t* wasCurrent);

// entitySceneControlDoctorTrappedHandler(garden) (nonzero when the doctor control took the trapped doctor over) and
// entitySceneControlDoctorAddToHeadOfHealList(avatar, a).
int32_t entitySceneControlDoctorTrappedHandler(garden::gardenMain_s* garden);
void entitySceneControlDoctorAddToHeadOfHealList(avatar::avatarInst_s* avatar, uint32_t a);

// The doctor's controller's flag of driving to her first patient (+216, written by the call out) and her heal time
// (+220). Read and written inline.
void entitySceneControlPinataDoctorSetDrivingToFirstPatient(scene::sceneControlObjInst_s* controller, int32_t driving);
float entitySceneControlPinataDoctorGetHealTime(const scene::sceneControlObjInst_s* controller);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

// The feelings table (0x82BD4B08, 160 bytes a feeling, constant data of the entity body module): the byte of the
// pinata body's flags (from body +1040) each feeling sets. Feeling 0 has 35, feeling 13 has 139.
inline constexpr uint32_t kFeelingFlagByte0 = 35;
inline constexpr uint32_t kFeelingFlagByte13 = 139;

// entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, will) (sub_82396488). (As in
// entity_mind_pinata_animal_achievegoal_pending.h.)
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t will);

// meAdjustSurfaceCosts(mind, willCrossReluctant, willCrossBoundary, willCrossExterior) (sub_823966A0). (As in
// entity_scenecontrol_pinata_dastardos_pending.h.)
struct entityMindPinataAnimalInst_s;
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior);

}  // namespace detip::native::entity

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08) and avatarRotGetPYR(avatar, rot) (sub_821EBFB0). (As in
// actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);
void avatarRotGetPYR(const avatarInst_s* avatar, ml::mlRot_s* rot);

// avatarPosGetDistanceToPointSqr(inst, point) (native in game/avatar; avatar.h clashes with actor_pending.h in one
// translation unit, so it is declared again here word for word).
float avatarPosGetDistanceToPointSqr(avatarInst_s* inst, const ml::mlVec* point);

}  // namespace detip::native::avatar

namespace detip::native::app {

// The scene a scene slot in the state holds (the five units of g_appSceneWorkspace, 0x83D26F70), null when none is.
// Inlined by the original. (As in avatar_pending.h.)
appScene_s* appSceneGetSceneInState(int32_t state);

// The scene's pinata workspace (+18944). (As in entity_scenecontrol_pending.h.)
scene::sceneMainPinataWorkspace_s* appSceneGetPinata(const appScene_s* scene);

// The pinata workspace's visitor generator (game +2488). (As in entity_strategy_pending_id03.h.)
generator2::generator2Generator_s* appSceneGetGenerator(const appScene_s* scene);

// The scene's partition (+0xA58). (As in scene_access.h, which clashes with actor_pending.h in one translation unit.)
scene::scenePartitionCubeWorkspace_s* appSceneGetPartitionCubeWorkspace(appScene_s* scene);

// The scene's A* data (+212). (As in entity_scenecontrol_pinata_dastardos_pending.h.)
astar::aStarData_s* appSceneGetAStarData(const appScene_s* scene);

// The scene's first background (pinatabgInst_s): its node at +1644 is 2400 into it; null when there is none. (As in
// bif_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// The app workspace's garden reference's scene (g_appSceneWorkspace +3172, its +4), null without one. Read inline.
appScene_s* appSceneWorkspaceGetGardenScene();

}  // namespace detip::native::app

namespace detip::native::cursor {

// cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor of a session key, null for none. (As in
// pinataactor_accessory_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// A cursor's marker (+224). Read inline. cursorMarkerShopHandleItemOnListBeingRemoved(marker, data, avatar,
// service): the marker told a shop list item goes. (As in cursor_marker_shop.h.)
cursorMarker_s* cursorInstGetMarker(cursorInst_s* cursor);
void cursorMarkerShopHandleItemOnListBeingRemoved(cursorMarker_s* marker, int32_t data, avatar::avatarInst_s* avatar, uint32_t service);

}  // namespace detip::native::cursor

namespace detip::native::db {

// The size word of a model's first volume record the doctor reads (+36 of it). Read inline.
float dbModelVolumeGetShapeSize(const dbModelVolume_s* volume);

}  // namespace detip::native::db

namespace detip::native::game {

// gameEventSendCharacterFromTableArgList(character, line, avatar, ingame, subject, args, keepOpen) (sub_824CB508): a
// character's line with its text arguments; the alert it raised. (As in game_event_send.h.)
uint32_t gameEventSendCharacterFromTableArgList(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, void* ingame, void* subject, ui::uiLocTextArgList_s* args, uint32_t keepOpen);

}  // namespace detip::native::game

namespace detip::native::garden {

// The garden's scene (+0). (As in other pending headers.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's Dastardos workspace (+19228, 140 bytes in place: the controller, then its runtime). (As in
// entity_scenecontrol_pinata_dastardos_pending.h.)
entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* gardenMainGetDastardosWorkspace(gardenMain_s* garden);

// The garden's doctor controller (+19408). (As in entity_scenecontrol_pinata_dastardos_pending.h.)
scene::sceneControl_s* gardenMainGetDoctorController(const gardenMain_s* garden);

// The garden's ruffians (+19368). (As in actor_mind_pending.h.)
entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffians(gardenMain_s* garden);

// meFindEntryPointAsset(aid, tag) (sub_824DE4F0). (As in entity_scenecontrol_pinata_dastardos_pending.h.)
void meFindEntryPointAsset(uint8_t* aid, int32_t tag);

// gardenWayPointsGetUnusedSpawnPoint(garden, allowed, pos, hub, type, tag, found) (sub_824E94D0): an unused spawn point
// of the hubs allowed (256 bytes, one per hub), its position and hub, and the handle of the target found; 0 when there
// is none. (entity_scenecontrol_pinata_dastardos_pending.h has the last parameter as a word; stage 1's is the handle
// out.)
int32_t gardenWayPointsGetUnusedSpawnPoint(gardenMain_s* garden, const uint8_t* allowed, ml::mlVec* pos, int32_t* hub, uint32_t type, int32_t tag, Ptr<ds::dsHandleUnit_s>* found);


}  // namespace detip::native::garden

namespace detip::native::live {

// liveSessionInstIsUserLocal(session, key) (sub_821C2210). (As in pinatajuice_pending.h.)
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

// liveUserGroupIsUserSet(user) and liveUserGroupGetSessionKey(user, sessionKey). (As in asset_pending.h.)
int32_t liveUserGroupIsUserSet(uint32_t user);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// The current session (g_liveSessions +20): whether it runs (+12) without a host yet (+484 clear), the case in which
// the juice's interaction possible message is not sent. Read inline.
uint32_t liveSessionsCurrentWaitsForHost();

}  // namespace detip::native::live

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendInteractionPossible(avatar, possible, a) (sub_82520A68). (As in
// pinataactor_accessory_pending.h.)
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

// The player the pinata code talks to (the player workspace at 0x83DBED4C). (As in entity_scenecontrol_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

// playerCreditsDebit(player, amount).
void playerCreditsDebit(playerInst_s* player, uint32_t amount);

}  // namespace detip::native::player

namespace detip::native::scene {

// The scene's region workspace (+2824). (As in actor_pending.h.)
sceneRegionWorkspace_s* appSceneGetRegionWorkspace(app::appScene_s* scene);

// A region workspace's list of regions (+4, sceneRegion_s blocks) and a region's id (+0), which the strategies search
// inline (scene_region_types.h has the structures but clashes with actor_pending.h in one translation unit).
ds::dsList2_s* sceneRegionWorkspaceGetRegionList(sceneRegionWorkspace_s* regions);
uint32_t sceneRegionGetRegionId(const sceneRegion_s* region);  // scene_access.h

// sceneRegionGetRandomPosInRegion(regions, region, excludeRegion, out) (native in scene_region.h; declared again here
// word for word for the same reason).
int32_t sceneRegionGetRandomPosInRegion(sceneRegionWorkspace_s* regions, const sceneRegion_s* region, const sceneRegion_s* excludeRegion, ml::mlVec* out);

// The pinata workspace's garden (+2276). (As in entity_scenecontrol_pending.h.)
garden::gardenMain_s* scenePinataGetGardenMain(const sceneMainPinataWorkspace_s* pinata);

// A scene path object's A* search (+32). (As in entity_scenecontrol_pinata_dastardos_pending.h.)
astar::aStarInst_s* scenePathObjectGetAStarInstance(const scenePathObject_s* pathObject);

struct scenePartitionInst_s;

}  // namespace detip::native::scene

namespace detip::native::stats {

// statsActorMovementGetAnimAid2(stats, aid) (sub_8254AC70): the check a hungry directed animal gives meSendAlert
// (support_pinata_world.h). It copies 8 bytes from the stats into aid; stats_actor_movement_runtime_speeds.cpp says why
// it has no native version yet.
int32_t statsActorMovementGetAnimAid2(const statsCommon_s* stats, uint8_t* aid);

}  // namespace detip::native::stats

namespace detip::native::support {

// supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, avatar, time) and
// supportPinataActorMindGoalAdd_TurnToFacePointX(mind, pos, flag): a turn goal added to the mind. (As in
// entity_strategy_pending_id01.h.)
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t flag);

// supportPinataActorMindGoalAdd_SetHitsEnabledX(mind, enabled) and _FlyToDestinationX(mind, height): goals added to the
// mind.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_SetHitsEnabledX(actor::actorMindInst_s* mind, uint32_t enabled);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyToDestinationX(actor::actorMindInst_s* mind, float height);

// supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, radius, a): what the actor can break through is ignored by
// its paths.
void supportPinataActorPathIgnoreAddAllCanBreakThrough(avatar::avatarInst_s* actor, float radius, uint32_t a);

// supportPinataActorPosWarp(avatar, pos) (sub_82558B28). (As in entity_scenecontrol_pinata_dastardos_pending.h.)
void supportPinataActorPosWarp(avatar::avatarInst_s* avatar, const ml::mlVec* pos);

// supportPinataActorStrategyStandQuick(strategy).
actor::actorMindGoal_s* supportPinataActorStrategyStandQuick(entity::entityStrategyPinataAnimalInst_s* strategy);

// supportPinataActorGetStandSpaceForFreeSpace(actor): the room the actor needs to stand.
float supportPinataActorGetStandSpaceForFreeSpace(avatar::avatarInst_s* actor);

// The messages: supportPinataMsg_Send_AbilityModify(avatar, ability, state) (sub_82588BF8),
// _ActorInteruptDastardos(actor, seconds) (sub_8258BC10), _Die(avatar, a, time), _GetDizzy(actor, out),
// _GetHeartbroken(actor, a), _GetTargetGroup(avatar), _IsAvailableForCursorInteraction(avatar),
// _IsAvailableForInteraction(avatar), _IsPestSour(actor), _QueryAutoPlayerStat(stat, tag, player),
// _QueryPlayerStatForPlayer(stat, player), _SetDizzy(actor, time) and _SetResident(avatar, resident, a).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);
uint32_t supportPinataMsg_Send_ActorInteruptDastardos(avatar::avatarInst_s* actor, float seconds);
uint32_t supportPinataMsg_Send_Die(avatar::avatarInst_s* avatar, uint32_t a, float time);
int32_t supportPinataMsg_Send_GetDizzy(avatar::avatarInst_s* actor, float* out);
int32_t supportPinataMsg_Send_GetHeartbroken(avatar::avatarInst_s* target);
ds::dsHandleUnit_s* supportPinataMsg_Send_GetTargetGroup(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_IsAvailableForCursorInteraction(avatar::avatarInst_s* avatar);
int32_t supportPinataMsg_Send_IsAvailableForInteraction(avatar::avatarInst_s* avatar);
int32_t supportPinataMsg_Send_IsPestSour(avatar::avatarInst_s* actor);
uint32_t supportPinataMsg_Send_QueryAutoPlayerStat(uint32_t stat, int32_t tag, player::playerInst_s* player);
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);
uint32_t supportPinataMsg_Send_SetDizzy(avatar::avatarInst_s* actor, float time);
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* avatar, uint32_t resident, uint32_t a);

// The shop: supportPinataShopMarkAvatarForCallout(avatar, service), supportPinataShopUnmarkAvatarForCallout(avatar,
// service), supportPinataShopDeleteItemFromList(avatar, outIndex, service) and
// supportPinataShopNetSync_meSendRemoveCalloutItem(key, avatar) and supportPinataShopNetSyncHelpersSendQuote(key,
// service, cost, avatar) (sub_825966E0).
void supportPinataShopMarkAvatarForCallout(avatar::avatarInst_s* avatar, uint32_t service);
void supportPinataShopUnmarkAvatarForCallout(avatar::avatarInst_s* avatar, uint32_t service);
uint32_t supportPinataShopDeleteItemFromList(avatar::avatarInst_s* avatar, int32_t* outIndex, uint32_t service);
void supportPinataShopNetSync_meSendRemoveCalloutItem(uint32_t key, avatar::avatarInst_s* avatar);
void supportPinataShopNetSyncHelpersSendQuote(uint32_t key, uint32_t service, uint32_t cost, avatar::avatarInst_s* avatar);

// supportPinataAlertCreateAlertWithAvatarNameAsArg(alert, tag, avatar) (sub_82558EB0).
void supportPinataAlertCreateAlertWithAvatarNameAsArg(uint32_t alert, uint32_t event, avatar::avatarInst_s* avatar);

// The tags: supportPinataTagGetNumberOfLamps(tag) (sub_825A1DE0), supportPinataTagIsHiredHelp(tag) (sub_825A1CF8) and
// supportPinataTagIsPest(tag) (sub_825A1CA8). (As in other pending headers.)
uint32_t supportPinataTagGetNumberOfLamps(int32_t tag);
uint32_t supportPinataTagIsHiredHelp(int32_t tag);
int32_t supportPinataTagIsPest(int32_t tag);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameAlertCheckViewed(alert) (sub_825AD8E0). (As in bif_pending.h.)
int32_t uiGameAlertCheckViewed(uint32_t alert);

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128) and
// uiLocTextArgListRelease(list) (sub_825B4F78). (As in bif_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// The signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C). (As in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();

// uiGameShopCalloutGetCost(avatar): what calling the doctor out to the avatar costs.
uint32_t uiGameShopCalloutGetCost(avatar::avatarInst_s* avatar);

// The ui's shared text buffer (g_uiTextBuffer, 0x83E9F4B0, 2048 wide characters).
char16_t* uiGetTextBuffer();

}  // namespace detip::native::ui

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null. (As in
// bif_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi

namespace detip::native::player {

// The player main workspace's fields read inline (0x83DBED4C): the player (+4), the guest (+24) and whether a guest's
// garden is played (+48 and +52). (As in entity_strategy_pending_id01.h; the doctor's call out reads them.)
playerInst_s* playerMainGetPlayer();
playerInst_s* playerMainGetGuest();
uint32_t playerMainGetGuestGardenPlayed(uint32_t which);

}  // namespace detip::native::player

namespace detip::native::cursor {

// cursorMainGetWorkspace(scene) (sub_821F6840): the scene's cursors (its pinata workspace's +2280), null without a
// scene; the doctor's call out inlines it. (As in support_pinata_shop_pending.h.)
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);

}  // namespace detip::native::cursor
