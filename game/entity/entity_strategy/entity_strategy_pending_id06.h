#pragma once

// entity strategy, native: what the id06 part's strategy files (entity_strategy_pinata_animal_id, helpergiveprop to
// move) call that is not native yet (one part of the module's pending declarations, gathered into
// entity_strategy_pending.h when the module is done). Each is declared with its stage 1 symbol; where another pending
// header already has the function, the signature is the same.

#include <cstdint>

#include "game/cursor/cursor.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_region.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_animal.h"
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

namespace detip::native::player {

// The just for fun mode (the player workspace's +52): set, the requirements take their just for fun programs and any
// food is allowed. (Native in player_access.h.)
int32_t playerWorkspaceGetJustForFun();

}  // namespace detip::native::player

namespace detip::native::astar {

struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::imap {

struct imapInst_s;
struct imapCoord_s;

}  // namespace detip::native::imap

namespace detip::native::ml {

struct mlRot_s;

}  // namespace detip::native::ml

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::table {

struct tableMainWorkspace_s;

}  // namespace detip::native::table

namespace detip::native::scene {

struct sceneAStarWorkspace_s;
struct sceneObjHitWorkspace_s;
struct sceneObjHitWorkspaceMain_s;
struct scenePartitionCubeWorkspace_s;
struct scenePartitionInst_s;
struct scenePathObject_s;
struct sceneRegionWorkspace_s;
struct scenePinataCursorTargets_s;

// The scene's workspaces these strategies reach (scene_types.h has them, but it cannot be included beside the actor's
// pending headers yet, whose forward declarations of the scene's types clash with its aliases): the pinata workspace's
// cursors (+0x4A00, its +2280), garden (its +2276) and tables (its +0x20), the regions (+0xB08), the A* workspace (+0xD4), the partition
// (+0xA58) and the object hits (+0x718). Native only.
scenePinataCursorTargets_s* appSceneGetPinataCursorTargets(app::appScene_s* scene);
garden::gardenMain_s* appSceneGetPinataGarden(app::appScene_s* scene);
table::tableMainWorkspace_s* appSceneGetPinataTables(app::appScene_s* scene);
sceneRegionWorkspace_s* appSceneGetRegions(app::appScene_s* scene);
scenePartitionCubeWorkspace_s* appSceneGetPartition(app::appScene_s* scene);
sceneObjHitWorkspaceMain_s* appSceneGetObjHits(app::appScene_s* scene);

// Native scene functions declared again with the same signatures, for the same reason: sceneAStarIsPositionRadiusAllClear
// (scene_astar.h), sceneObjHitLock, sceneObjHitTestMovingSphereVol, meRecursiveRemove and meRemoveInst (scene_obj.h).
int32_t sceneAStarIsPositionRadiusAllClear(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float radius, const astar::aStarSurfaceTable_s* surfaceTable);
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* objHitWorkspaceMain);
int32_t sceneObjHitTestMovingSphereVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, float radius, uint32_t mask);
void meRecursiveRemove(ds::dsTreeNode_s* node, avatar::avatarInst_s* parent);
void meRemoveInst(avatar::avatarInst_s* avatar);

// sceneObjHitUnlock(hits), inlined: the workspace's result list emptied and its lock cleared. (As in avatar_pending.h.)
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

// The hit workspace's ignore list (+268 of the workspace), read inline. (As in entity_strategy_pending_id05.h.)
Ptr<ds::dsList_s>* sceneObjHitWorkspaceGetIgnoreList(sceneObjHitWorkspace_s* hits);

}  // namespace detip::native::scene

namespace detip::native::garden {

struct gardenMain_s;  // the garden a juice belongs to (gardenMainWorkspace_s), its scene at +0

// gardenRegionContainsPosition(regions, pos, region) (sub_824E7E58): whether pos is in the garden region (3: any). The
// strategies pass the regions of the garden's scene (scene +0xB08).
int32_t gardenRegionContainsPosition(const scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// The garden's scene (+0). Read inline. (As in entity_strategy_pending_id02.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's Dastardos workspace (+19228, 140 bytes in place: the controller, then its runtime). Read inline. (As in
// entity_strategy_pending_id02.h.)
entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* gardenMainGetDastardosWorkspace(gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::cursor {

struct cursorInst_s;        // a player's cursor (stage 1 game/cursor)
struct cursorTargetList_s;  // a cursor's target list

}  // namespace detip::native::cursor

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08), avatarRotGetPYR and avatarRotSetPYR. (Also in other
// pending headers.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);
void avatarRotGetPYR(const avatarInst_s* avatar, ml::mlRot_s* rot);
void avatarRotSetPYR(avatarInst_s* avatar, const ml::mlRot_s* rot);

// avatarAnimSetAnimDefault and avatarPosGetDistanceToPoint are native (game/avatar/avatar.h); declared again here
// with the same signatures, as avatar.h cannot be included beside actor_body_pending.h yet (their avatarAnimTable
// declarations differ).
uint32_t avatarAnimSetAnimDefault(avatarInst_s* inst, const uint8_t* aid, const uint8_t* eventsAid);
float avatarPosGetDistanceToPoint(avatarInst_s* inst, const ml::mlVec* point);

}  // namespace detip::native::avatar

namespace detip::native::stats {

struct statsActorAnimal_s;

}  // namespace detip::native::stats

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags) (sub_82565B48). (As in marker_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

// pinatajuiceGetPickedUp(juice): the avatar holding what the juice belongs to. (As in pinatajuice_pending.h.)
avatar::avatarInst_s* pinatajuiceGetPickedUp(pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice

namespace detip::native::pinataactor {

// pinataactorNetSyncSendFlag157(actor, on) (rex_pinataactorNetSyncSendFlag157): the immobilised flag sent to the other
// box.
void pinataactorNetSyncSendFlag157(avatar::avatarInst_s* actor, uint32_t on);

}  // namespace detip::native::pinataactor

namespace detip::native::support {

// The influence map grounds' default astar avoidance and cell search. (supportPinataAnimalIMapBuildFeedingGround is
// native: support_pinata_animal.h.)
void supportPinataAnimalIMapSetAstarAvoidanceRegionsDefault(actor::actorMindInst_s* mind);
int32_t supportPinataIMapCellGetUnoccupiedAStarWp(const imap::imapInst_s* imap, const imap::imapCoord_s* cell, ml::mlVec* outPos, uint32_t mode, float radius, const astar::aStarSurfaceTable_s* filter, app::appScene_s* scene);

// The astar tests of an actor.
uint32_t supportPinataActorIsOnSurfaceWithPreference(avatar::avatarInst_s* actor, uint32_t a);

// The goals the support module adds: turns, and the landing at a target (its native signature, support_pinata_actor.h).
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* point, uint32_t a);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float time);
actor::actorMindGoal_s* supportActorMindGoalAdd_TurnToFaceDestination(actor::actorMindInst_s* mind);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtTargetX(actor::actorMindInst_s* mind, int32_t mode, const Ptr<ds::dsHandleUnit_s>* target, uint32_t hover, int32_t region, float minTime, float maxTime, float approach);

// The strategy moves: supportPinataActorStrategyMoveToFrontOfTarget(strategy, target, face, turn, run, arrived) and
// supportPinataActorStrategyStandQuick(strategy). (The destinations are native: support_pinata_actor.h.)
uint32_t supportPinataActorStrategyMoveToFrontOfTarget(entity::entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, uint32_t face, uint32_t turn, uint32_t run, uint32_t* arrived);
actor::actorMindGoal_s* supportPinataActorStrategyStandQuick(entity::entityStrategyPinataAnimalInst_s* strategy);

// supportPinataActorTryToAttack(actor, target, strategyId, a) (rex_supportPinataActorTryToAttack): nonzero when the
// actor goes for the target.
obj::objInst_s* supportPinataActorTryToAttack(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, uint32_t strategyId, uint32_t a);

// supportPinataActorMoveSetOptionalGravity(body, enabled). (As in pinataactor_body_pending.h.)
void supportPinataActorMoveSetOptionalGravity(actor::actorBodyInst_s* body, uint32_t enabled);

// The animal's homes, tricks and the hunt: the closest home meeting its requirements, a random learnt trick (0 for
// none) and the controller a hunt runs under (null when none could be made).
avatar::avatarInst_s* supportPinataAnimalFindClosestHomeMeetingRequirements(avatar::avatarInst_s* actor);
uint32_t supportPinataAnimalTricksSelectRandomLearntTrick(avatar::avatarInst_s* actor);
avatar::avatarInst_s* supportPinataHuntCreateController(avatar::avatarInst_s* hunter, avatar::avatarInst_s* prey);

// supportPinataAvatarGetGardenRegionAtPosition(avatar): the garden region the avatar stands in (3 the garden).
uint32_t supportPinataAvatarGetGardenRegionAtPosition(avatar::avatarInst_s* avatar);

// supportPinataMemoryAddExperienceEx(pinata, hours, kind, a, b, needed, kept, replace). (As in
// entity_scenecontrol_pinata_dastardos_pending.h.)
void supportPinataMemoryAddExperienceEx(avatar::avatarInst_s* pinata, float hours, uint32_t kind, avatar::avatarInst_s* a, uint32_t b, uint32_t needed, uint32_t kept, uint32_t replace);

// The supportPinataMsg_Send_ messages these strategies send (each builds the message and sends it to the avatar). They
// are native (game/support/support_pinata_msg.h), which cannot be included beside the pinata actor's pending headers yet
// (their return types differ); the parameters here are the native ones, some return types are not.
uint32_t supportPinataMsg_Send_Close(avatar::avatarInst_s* avatar);
int32_t supportPinataMsg_Send_GetHeartbroken(avatar::avatarInst_s* target);
int32_t supportPinataMsg_Send_GetIsOpen(avatar::avatarInst_s* home, uint32_t* out);
uint32_t supportPinataMsg_Send_InteractionStatus(avatar::avatarInst_s* avatar, uint32_t status);
int32_t supportPinataMsg_Send_IsAvailableForInteraction(avatar::avatarInst_s* avatar);
int32_t supportPinataMsg_Send_IsPestSour(avatar::avatarInst_s* avatar);                                       // sub_8258AF50
uint32_t supportPinataMsg_Send_Open(avatar::avatarInst_s* avatar, uint32_t a);
uint32_t supportPinataMsg_Send_SetHealth(avatar::avatarInst_s* avatar, float health, uint32_t a, uint32_t b);     // sub_82588798
uint32_t supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(avatar::avatarInst_s* avatar, uint32_t set);   // sub_8258BE38
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* avatar, uint32_t resident, uint32_t a);
uint32_t supportPinataMsg_Send_SetScared(avatar::avatarInst_s* actor, const ml::mlVec* pos, avatar::avatarInst_s* from, uint32_t b, float seconds);  // sub_82589E10
uint32_t supportPinataMsg_Send_TurnOff(avatar::avatarInst_s* avatar);                                           // sub_82588928

// The support module's tests of tags and scripts.
uint32_t supportPinataObjGetMaturity(avatar::avatarInst_s* avatar);
int32_t supportPinataScriptGetNothingHappens();
int32_t supportPinataScriptTutorialPreventsSickness(int32_t tag, app::appScene_s* scene);
uint32_t supportPinataTagIsHiredHelp(int32_t tag);
int32_t supportPinataTagClassify(int32_t tag);
const char* supportPinataTagGetShortestName(int32_t tag);

// supportPinataSurfaceGetTagFromType, inlined: the surface tag of an A* surface type (the guest table
// SurfaceTypeToTagTable, 0x820D37B8). (As in entity_mind_pinata_animal_pending.h.)
int32_t supportPinataSurfaceGetTagFromType(uint32_t type);

}  // namespace detip::native::support

namespace detip::native::entity {

// The scene controls the strategies hand over to (the Seedos and Dastardos controllers) and the animal mind's surface
// costs (its reluctant and boundary surfaces and entityMindPinataAnimal_meAdjustSurfaceCosts) are native: their
// headers are included above.

// meIsHouseBlockAcceptable(context, block) (sub_82442C28), meFindClose's filter of a house block not yet taken. Owned
// by the id01 part (entity_strategy_pinata_animal_id_build.cpp).
int32_t meIsHouseBlockAcceptable(void* context, avatar::avatarInst_s* block);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataBuilderLeftBuildingSite(garden, avatar) (sub_823A8F98): native in
// entity_scenecontrol_pinata_builder.h, declared here with the same signature because that header brings in
// entity_scenecontrol_pending.h, which clashes with the pinata actor's pending headers for now.
void entitySceneControlPinataBuilderLeftBuildingSite(garden::gardenMain_s* garden, avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity::scenecontrol
