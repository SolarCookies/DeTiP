#pragma once

// entity strategy, native: what the animal move, move to sleep, vertex paths, garden, scout and look at files call that
// is not native yet (one part of the module's pending declarations, gathered into entity_strategy_pending.h when the
// module is done). Each is declared with its stage 1 symbol.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_region.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_world.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorMindInst_s;
struct actorMindGoal_s;
struct actorMindGoal_WalkTo_Common_s;

}  // namespace detip::native::actor

namespace detip::native::anim {

struct animMixer_s;

}  // namespace detip::native::anim

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarData_s;
struct aStarInst_s;
struct aStarNodeList_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::imap {

struct imapCoord_s;
struct imapInst_s;

}  // namespace detip::native::imap

namespace detip::native::scene {

struct sceneAStarWorkspace_s;
struct sceneLookAt_s;
struct sceneLookAtWorkspace_s;
struct sceneObjWorkspace_s;
struct scenePathObject_s;
struct scenePinataTargetWorkspace_s;
struct sceneRegion_s;
struct sceneRegionWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::table {

struct tableJointEffects_s;

}  // namespace detip::native::table

namespace detip::native::stats {

struct statsActorAnimal_s;
struct statsActorMovement_s;

}  // namespace detip::native::stats

namespace detip::native::entity {

struct entityMindPinataAnimalInst_s;

}  // namespace detip::native::entity

namespace detip::native::avatar {

struct avatarVertexPathBranch_s;

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The avatar module's functions these files call, as avatar.h declares them (avatar.h cannot be included beside the
// actor pending headers yet).
float avatarPosGetDistanceToPointSqr(avatarInst_s* inst, const ml::mlVec* point);
int32_t avatarSkeletonLookAtCanSee(avatarInst_s* inst, uint32_t index, const ml::mlVec* target, int32_t notify);
avatarVertexPathBranch_s* avatarVertexPathGetCurrentBranchForActor(avatarInst_s* actor);
int32_t avatarVertexPathBranchIsOccupantAheadOfActor(avatarVertexPathBranch_s* branch, avatarInst_s* actor, avatarInst_s* occupant);
void avatarVertexPathBranchUpdateDirection(avatarVertexPathBranch_s* branch);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// cursorInst_s fields read inline: its position (+3924; as in entity_scenecontrol_pinata_gardenparts_pending.h) and
// the look at point on it (+1268) the animals watch.
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);
scene::sceneLookAt_s* cursorInstGetLookAt(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::garden {

// The scene a garden belongs to (its +0). (As in generator2_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenRegionGetRegionIdFromPosition(garden, pos) (sub_824E7F70): the garden region pos lies in. (As in
// entity_mind_pinata_animal_achievegoal_pending.h.)
int32_t gardenRegionGetRegionIdFromPosition(gardenMain_s* garden, const ml::mlVec* pos);

// gardenRegionGetClosestBoundaryPoint(regions, type, pos, out, a) (sub_8226A2E0): the closest point of a boundary region
// of the type to pos into out; 0 when pos is inside it already. (As in entity_scenecontrol_pinata_hunt_pending.h.)
int32_t gardenRegionGetClosestBoundaryPoint(scene::sceneRegionWorkspace_s* regions, uint32_t type, const ml::mlVec* pos, ml::mlVec* out, uint32_t a);

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in the region. (As in
// imap_pending.h.)
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenRegionSetExclusionRegion(garden, id, exclude) (sub_8226A6F0): the garden's region of the id marked excluded or
// not.
void gardenRegionSetExclusionRegion(gardenMain_s* garden, int32_t id, uint32_t exclude);

// gardenAStarIsBoundaryNode(garden, node) (sub_824DB148): nonzero for an A* node on the garden's boundary. (As in
// diggablesurface_pending.h.)
int32_t gardenAStarIsBoundaryNode(gardenMain_s* garden, int32_t node);

}  // namespace detip::native::garden

namespace detip::native::app {

// The scene's parts read inline (sceneMainWorkspace_s; scene_types.h cannot be included beside the actor and pinata
// actor pending headers yet, whose names for some of its parts clash with the scene module's aliases): its A* (+212),
// look ats (+436), objects (+1568), regions (+2824; as in actor_pending.h), the tick count of its timer (+3128) and its
// pinata workspace (+18944; as in pinataactor_accessory_pending.h).
scene::sceneAStarWorkspace_s* appSceneGetAStarWorkspace(appScene_s* scene);
astar::aStarData_s* appSceneGetAStarData(const appScene_s* scene);
scene::sceneLookAtWorkspace_s* appSceneGetLookAtWorkspace(appScene_s* scene);
scene::sceneObjWorkspace_s* appSceneGetObj(appScene_s* scene);
scene::sceneRegionWorkspace_s* appSceneGetRegionWorkspace(appScene_s* scene);
uint32_t appSceneGetElapsedTicks(const appScene_s* scene);
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::live {

// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0). (As in scene_pinata_pending.h.)
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::scene {

// The pinata workspace's parts read inline: the scene again (+0x1C), the tables' joint effects (+0x20 +148), the
// garden (+0x8E4) and the local cursor (+0x8E8 +20; the last two as in pinataactor_pending.h).
app::appScene_s* scenePinataGetFlagsScene(const scenePinata_s* pinata);
table::tableJointEffects_s* scenePinataGetJointEffects(scenePinata_s* pinata);
garden::gardenMain_s* scenePinataGetGardenMain(const scenePinata_s* pinata);
cursor::cursorInst_s* scenePinataGetLocalCursor(scenePinata_s* pinata);

// The region set's list of regions (+4, 64 byte sceneRegion_s blocks) and its units' flags (+24), and a region's id
// (+0), flags (+4) and region set (+12): scene_region_types.h cannot be included yet (see above).
ds::dsList2_s* sceneRegionWorkspaceGetRegionList(sceneRegionWorkspace_s* regions);
uint32_t* sceneRegionWorkspaceGetAllUnitsFlags(sceneRegionWorkspace_s* regions);
uint32_t sceneRegionGetRegionId(const sceneRegion_s* region);  // scene_access.h
uint32_t* sceneRegionGetFlags(sceneRegion_s* region);
sceneRegionWorkspace_s* sceneRegionGetWorkspace(const sceneRegion_s* region);

// A path object's search (+0x20) and the nodes it occupies (+0x24).
astar::aStarInst_s* scenePathObjectGetAStarInstance(const scenePathObject_s* pathObject);
astar::aStarNodeList_s* scenePathObjectGetNodeList(const scenePathObject_s* pathObject);

// The scene module's functions these files call, as scene_astar.h and scene_region.h declare them (those headers
// cannot be included beside the actor and pinata actor pending headers yet).
int32_t sceneAStarGetNodeFromPosition(const sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position);
int32_t sceneAStarIsPositionRadiusAllClear(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float radius, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneAStarIsPositionRadiusNoneSolid(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float radius, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneAStarGetUnoccupiedCylinderWithinXZBoxSource(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* min, const ml::mlVec* max, float cylinderRadius, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneAStarGetUnoccupiedPositionWithinRegion(sceneAStarWorkspace_s* aStarWorkspace, const sceneRegion_s* region, const sceneRegion_s* excludeRegion, ml::mlVec* out, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneAStarGetUnoccupiedCylinderWithinRadiusSource(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* source, float radiusMin, float radiusMax, float cylinderRadius, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable, int32_t preferNearest, int32_t needVisibility);
astar::aStarNodeList_s* sceneAStarListGrabNodesLine(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* from, const ml::mlVec* to);
void scenePathObjectSetExtraCostZone(scenePathObject_s* pathObject);
void scenePathObjectClearExtraCostZone(scenePathObject_s* pathObject);
void scenePathObjectAStarRegister(scenePathObject_s* pathObject);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataTagClassify(tag) (sub_825A0818): the supportPinataTagClass_e of tag. (As in bif_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataActorIsCloseEnough(actor, pos) (sub_8254E6F0): nonzero when the actor is close enough to pos to count as
// there.
uint32_t supportPinataActorIsCloseEnough(avatar::avatarInst_s* actor, const ml::mlVec* pos);

// supportPinataActorIsCloserToTargetThanDestinationIs(actor, target, destination) (sub_8254E7A8).
uint32_t supportPinataActorIsCloserToTargetThanDestinationIs(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, const ml::mlVec* destination);

// supportPinataActorAvoidLogicalSizeUpdate(actor, sizes) (sub_8254E458): the size others avoid the actor by changed.
void supportPinataActorAvoidLogicalSizeUpdate(avatar::avatarInst_s* actor, int32_t sizes);

// supportPinataActorSensesIsPointInEyesightRange(actor, point) (sub_8255BC20).
uint32_t supportPinataActorSensesIsPointInEyesightRange(avatar::avatarInst_s* actor, const ml::mlVec* point);

// The goals of the support code (support_pinata_actor_mind_goal): each adds its goal to the mind and returns it.
// _GetWalkingX(mind, walking) (sub_825500E0), _FlyToDestinationX(mind, time) (sub_82550440), _WalkToDestinationX(mind,
// speed) (sub_82550820), _FlyAroundPursueX (sub_825502D8), _LandAtPointX (sub_825505C0), _WalkToDestinationSurfaceAwareX
// (sub_825508F8), _GenerateLandTarget (sub_82550B88), _SetPathTarget, _WaitForPathX, _LandAtTargetX, _TurnToFacePointX
// and supportActorMindGoalAdd_ClearGoalsIfExitStatus; the last ones as in entity_strategy_pending_eat.h and
// entity_scenecontrol_pinata_hunt_pending.h.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_GetWalkingX(actor::actorMindInst_s* mind, uint32_t walking);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyToDestinationX(actor::actorMindInst_s* mind, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_WalkToDestinationX(actor::actorMindInst_s* mind, float speed);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundPursueX(actor::actorMindInst_s* mind, avatar::avatarInst_s* target, float seconds);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtPointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t hover, float minTime, float maxTime);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX(actor::actorMindInst_s* mind, uint32_t value, uint32_t atHead, float speed);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* point, uint32_t a);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtTargetX(actor::actorMindInst_s* mind, int32_t mode, const Ptr<ds::dsHandleUnit_s>* target, uint32_t hover, int32_t region, float minTime, float maxTime, float approach);
actor::actorMindGoal_s* supportActorMindGoalAdd_ClearGoalsIfExitStatus(actor::actorMindInst_s* mind);

// meInitDefault_WalkToCommon(mind, walk, urgency) (sub_82550CA8): a walk's common settings at their defaults. (As in
// entity_scenecontrol_pinata_hunt_pending.h.)
void meInitDefault_WalkToCommon(actor::actorMindInst_s* mind, actor::actorMindGoal_WalkTo_Common_s* walk, float urgency);

// supportPinataActorGetStandSpaceForFreeSpace(actor) (sub_825582E8): the space the actor needs to stand. (As in
// entity_strategy_pending_id01.h.)
float supportPinataActorGetStandSpaceForFreeSpace(avatar::avatarInst_s* actor);

// supportActorMoveCalculateRequiredTurningCircle(actor, target, radius, flag) (sub_8254FAD8).
float supportActorMoveCalculateRequiredTurningCircle(avatar::avatarInst_s* actor, const ml::mlVec* target, float radius, uint32_t flag);

// The strategy destinations: supportPinataActorStrategyDestinationGetSafeFrontPosition (sub_825569F8; as in
// entity_strategy_pending_eat.h) and _SelectSafePointSectorExpand(strategy, out, point, exclusive, region, yaw, speed,
// radius) (sub_825562F8; the original's r6 to r8 and two stack slots are not read): 1 when they found a spot.
uint32_t supportPinataActorStrategyDestinationGetSafeFrontPosition(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, float* distance, avatar::avatarInst_s* target, uint32_t exclusive, int32_t region, float speed, float radius);

// supportPinataMsg_Send_GetBabyCount(avatar): how many babies the avatar has. (As in entity_strategy_pending_animal.h.)
int32_t supportPinataMsg_Send_GetBabyCount(avatar::avatarInst_s* avatar);

// supportPinataMsg_Send_GetTargetGroup(avatar) (sub_8258A7D0): message 622; the avatar's target group handle.
ds::dsHandleUnit_s* supportPinataMsg_Send_GetTargetGroup(avatar::avatarInst_s* avatar);

// supportPinataObjIsDecoy(avatar) (sub_8258D258). (As in entity_strategy_pending_animal.h.)
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);

// supportPinataAvatarIsObstruction(avatar) (sub_8256F2D8). (As in scene_pinata_foodsource_pending.h.)
uint32_t supportPinataAvatarIsObstruction(avatar::avatarInst_s* avatar);

// supportPinataAnimalIMapSetAstarAvoidanceRegionsDefault(mind) (sub_8257E9B0). (The sleeping ground's build is native:
// support_pinata_animal.h.)
void supportPinataAnimalIMapSetAstarAvoidanceRegionsDefault(actor::actorMindInst_s* mind);

// supportPinataIMapCellGetUnoccupiedAStarWp(imap, cell, outPos, mode, radius, filter, scene) (sub_8257E420): nonzero
// when the cell has an unoccupied A* spot, written to outPos. (As in imap_pending.h, whose filter is the surface
// table's guest address; natively the table.)
int32_t supportPinataIMapCellGetUnoccupiedAStarWp(const imap::imapInst_s* imap, const imap::imapCoord_s* cell, ml::mlVec* outPos, uint32_t mode, float radius, const astar::aStarSurfaceTable_s* filter, app::appScene_s* scene);

}  // namespace detip::native::support

namespace detip::native::entity {

// meAdjustSurfaceCosts(mind, willCrossReluctant, willCrossBoundary, willCrossExterior) (sub_823966A0): the animal's A*
// surface costs set for what it will cross. (As in entity_mind_pinata_animal_achievegoal_pending.h.)
struct entityMindPinataAnimalInst_s;
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior);

// entityMindPinataAnimalPathIgnoreAdd(mind, avatar): the avatar ignored by the animal's paths. (As in
// entity_strategy_pending_id11.h.)
void entityMindPinataAnimalPathIgnoreAdd(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* avatar);

// entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, will) (sub_82396488). (As in
// entity_mind_pinata_animal_achievegoal_pending.h.)
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t will);

// entityMindPinataAnimalInstGetWillCrossBoundarySurface(mind) (sub_82396440) and
// entityMindPinataAnimalInstSetReluctantSurfaceCosts(mind, willCross, cost) (sub_823964F8).
uint32_t entityMindPinataAnimalInstGetWillCrossBoundarySurface(entityMindPinataAnimalInst_s* mind);
void entityMindPinataAnimalInstSetReluctantSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCross);

}  // namespace detip::native::entity
