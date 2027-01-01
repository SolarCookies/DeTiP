#pragma once

// entity mind pinata basic, native: what the native basic pinata mind and pad control mind files call that has no
// native version yet. Declared only, with the guest symbol each stands for; they get their definitions when their
// modules go native. Fields the original reads inline from structures with no native layout yet (the stats, a vertex
// path node record, the pad's frame) are accessors with the offset they stand for. Declarations other pending headers
// already have are repeated here word for word, and the avatar functions game/avatar/avatar.h declares are
// repeated as it has them (it cannot be included beside the actor's pending headers).

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_types.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarNodeList_s;  // the A* nodes a list holds (game/astar)

}  // namespace detip::native::astar

namespace detip::native::avatar {

struct avatarInst_s;
struct avatarVertexPathNode_s;
struct avatarVertexPathBranch_s;

}  // namespace detip::native::avatar

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::stats {

struct statsCommon_s;  // a stats asset's data (game/stats)

}  // namespace detip::native::stats

namespace detip::native::avatar {

// avatar_hit.cpp, avatar_vertexpath.cpp and avatar_vertexpath_branch.cpp (native, game/avatar/avatar.h).
void avatarHit_meInitialiseHits(avatarInst_s* inst);
avatarVertexPathNode_s* avatarVertexPathGetNodePosPtr(avatarInst_s* avatar, int32_t node);
int32_t avatarVertexPathBranchIsAvailable(const avatarVertexPathBranch_s* branch, int32_t direction);
void avatarVertexPathFindAndStoreInFrontAvatar(avatarInst_s* actor);

}  // namespace detip::native::avatar

namespace detip::native::scene {

// The scene's structures as the actor's pending headers name them (game/scene has their layouts, but its headers cannot
// be included beside the actor's pending headers yet, which forward declare some of its aliases as structures).
struct scenePathObject_s;            // an object of the scene's path system (game/scene/scene_region_types.h)
struct sceneObjHitWorkspace_s;       // a hit test workspace (game/scene/scene_obj_types.h)
struct sceneObjHitWorkspaceMain_s;   // a scene's hit workspaces (+1816 of the scene)
struct scenePinataTrigger_s;         // a garden trigger
struct sceneRegion_s;                // a region of the scene (64 bytes)
struct sceneRegionWorkspace_s;       // a scene's regions (+2824 of the scene)

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's A* (+212), regions (+2824), object hits (+1816), handle page list (+3784) and pinata workspace (+18944).
// Read inline. (Also in the actor's, the pinata actor's and the avatar's pending headers.)
scene::sceneAStar_s* appSceneGetAStar(appScene_s* scene);
scene::sceneRegionWorkspace_s* appSceneGetRegionWorkspace(appScene_s* scene);
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);
ds::dsHandleWorkspace_s* appSceneGetHandles(appScene_s* scene);
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::scene {

// The A* graph of the scene's A* (its +0, sceneAStarWorkspace_s.data), the region list of the scene's regions (+4,
// sceneRegionWorkspace_s.regionList, 64 byte sceneRegion_s blocks), a region's id (+0) and the handle page list of the
// pinata workspace's targets (+0x834, scenePinataTargetWorkspace_s.handleWorkspace). Read inline.
astar::aStarData_s* sceneAStarGetData(sceneAStar_s* aStar);
ds::dsList2_s* sceneRegionWorkspaceGetRegionList(sceneRegionWorkspace_s* regions);
uint32_t sceneRegionGetRegionId(const sceneRegion_s* region);  // scene_access.h
ds::dsHandleWorkspace_s* scenePinataGetTargetHandles(scenePinata_s* pinata);

// The path search of a path object (+0x20, scenePathObject_s.aStarInstance). Read inline.
astar::aStarInst_s* scenePathObjectGetAStarInstance(scenePathObject_s* pathObject);

// sceneObjHitLock(hits) (sub_82265D30): a hit workspace of the scene's object hits, locked. (Also in other pending
// headers.)
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* hits);

// sceneObjHitUnlock(hits), inlined: the workspace's ignore list emptied and its partition lock slot given back. (Also in
// other pending headers.)
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

// sceneObjHitTestStaticSphere(hits, wp, radius, mask, ignoreMask) (sub_822660F8): the sphere tested against the
// background; the number of objects hit. (Also in pinataactor_body_pending.h.)
int32_t sceneObjHitTestStaticSphere(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wp, float radius, uint32_t mask, uint32_t ignoreMask);

// sceneObjHitTestStaticSphereVol(hits, centre, radius, mask) (sub_822665F8): the objects whose volumes meet the
// sphere. (Also in bif_pending.h.)
int32_t sceneObjHitTestStaticSphereVol(sceneObjHitWorkspace_s* hits, const ml::mlVec* centre, float radius, uint32_t mask);

// sceneAStarGetUnoccupiedCylinderWithinRadiusSource and sceneAStarListGrabNodesLine, native in game/scene, as
// game/scene/scene_astar.h declares them, through the sceneAStar_s name the actor's pending headers give its workspace.
int32_t sceneAStarGetUnoccupiedCylinderWithinRadiusSource(sceneAStar_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* source, float radiusMin, float radiusMax, float cylinderRadius, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable, int32_t preferNearest, int32_t needVisibility);
astar::aStarNodeList_s* sceneAStarListGrabNodesLine(sceneAStar_s* aStarWorkspace, const ml::mlVec* from, const ml::mlVec* to);

}  // namespace detip::native::scene

namespace detip::native::garden {

struct gardenMain_s;  // the pinata garden (stage 1 game/garden)

// The garden's scene (its +0). Read inline. (Also in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::pad {

// padInfoSetButtonsManual(pad, buttons) (sub_822544F0): the buttons the pad reads as pressed next. (Also in
// actor_pending.h.)
void padInfoSetButtonsManual(padInfo_s* pad, uint32_t buttons);

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its two sticks (four
// floats from its +20) and its two triggers (two floats from its +36). Written inline. (Also in actor_pending.h.)
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);

// The buttons pressed in the pad's current frame (its +4; padInfoGetButtonsPressed, inlined).
uint32_t padInfoGetCurrentFrameButtonsPressed(const padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::support {

// The name of a state transition (supportPinataActorStateTransition_e): the support module's constant table of names
// at 0x820D6048, 128 bytes each. Read inline.
const char* supportPinataActorStateTransitionGetName(uint32_t transition);

// supportPinataActorStateGetTransitionFromDb(name) (sub_82553BF0): the id of the state transition called name, 0 when
// there is none.
uint32_t supportPinataActorStateGetTransitionFromDb(const char* name);

// supportPinataActorPathIsNodeAvailable(actor, node, path, excluded, sharing) (sub_82551CA0): nonzero when node is free
// for the actor: not one of the movement's six excluded nodes, and no other actor on its branch stands on it.
uint32_t supportPinataActorPathIsNodeAvailable(avatar::avatarInst_s* actor, int32_t node, entity::entityBodyPinataPath_s* path, entity::entityBodyPinataPathMovement_s* excluded, uint32_t sharing);

// supportPinataActorPathCheckProximity(mind, body, cache, force, moved) (sub_82551220): the pinatas in the way of a
// body walking a path; nonzero when one is.
uint32_t supportPinataActorPathCheckProximity(actor::actorMindInst_s* mind, actor::actorBodyInst_s* body, int32_t* cache, uint32_t force, uint32_t* moved);

// supportPinataActorPathFindAndSetNextNode(actor, next, path, mode, target) (sub_82551970): the node the actor walks to
// next from its current path node, into next; nonzero when there is one.
uint32_t supportPinataActorPathFindAndSetNextNode(avatar::avatarInst_s* actor, entity::entityBodyPinataPathMovement_s* next, entity::entityBodyPinataPath_s* path, int32_t mode, int32_t target);

// supportPinataActorPosWarp(actor, pos) (sub_82558B28): the actor moved to pos at once.
void supportPinataActorPosWarp(avatar::avatarInst_s* actor, const ml::mlVec* pos);

// supportPinataActorGetNearestSafeInRegion(actor, out, region, unused, clearSpace) (sub_82558510): the nearest safe
// place in the garden region, into out.
uint32_t supportPinataActorGetNearestSafeInRegion(avatar::avatarInst_s* actor, ml::mlVec* out, int32_t region, uint32_t unused, uint32_t clearSpace);

// supportPinataActorIsOnSurfaceWithPreference(actor, likes) (sub_82558D28): nonzero when the actor stands on a surface
// it dislikes, or likes when likes is set. (Also in entity_strategy_pending_animal.h.)
uint32_t supportPinataActorIsOnSurfaceWithPreference(avatar::avatarInst_s* actor, uint32_t likes);

// supportPinataActorGetStandSpaceForFreeSpace(actor) (sub_825582E8): the space the actor needs to stand.
float supportPinataActorGetStandSpaceForFreeSpace(avatar::avatarInst_s* actor);

// supportAStarGetUnoccupiedLineFromPoint(scene, point, tries, angle, out, distance) (sub_82287DE8): out set to the point
// distance away from point along the yaw *angle, turned up to 20 times until the line to it is clear; 1 with *angle
// the clear line's yaw, else 0. tries is not read.
uint32_t supportAStarGetUnoccupiedLineFromPoint(app::appScene_s* scene, const ml::mlVec* point, float* angleOut, ml::mlVec* out, float distance);

// supportPinataAStarDoExclusionZoneLine(scene, nodes, width, enable, colour) (sub_8255F688): the cost of a line of A*
// nodes changed by width (negative takes it back).
void supportPinataAStarDoExclusionZoneLine(app::appScene_s* scene, astar::aStarNodeList_s* nodes, uint32_t a, uint32_t b, uint32_t c, float cost);

// supportPinataActorMindGoalAdd_TurnToFacePointX(mind, point, atHead) (sub_82550720): a turn to face point goal added.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* point, uint32_t atHead);

// supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX(mind, value, atHead, speed) (sub_825508F8): a surface
// aware walk to the destination added, value at its +164. The original's r4 to r6 (the reluctant and preferred surface
// anim names the callers pass) are not read.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX(actor::actorMindInst_s* mind, uint32_t value, uint32_t atHead, float speed);

}  // namespace detip::native::support

namespace detip::native::entity {

// Entity functions converted alongside (their headers replace these once they land).

// entityBodyPinataDeflectSetPriorityFromLogicalSize(body) (sub_823859F0, entity_body_pinata_deflect): the avatar's
// deflect priority from its logical size.
void entityBodyPinataDeflectSetPriorityFromLogicalSize(entityBodyPinataInst_s* body);

// entityBodyPinataPathSetOccupied(actor, body, occupied) (sub_82388D60, entity_body_pinata_path): the pinata takes up
// or gives up its place on its path. (Also in scene_pinata_target_pending.h.)
uint32_t entityBodyPinataPathSetOccupied(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, uint32_t occupied);

// entityMindPinataAnimalStuckTick(mind) (sub_82398FE8, entity_mind_pinata_animal_stuck): the stuck test ticked.
void entityMindPinataAnimalStuckTick(entityMindPinataAnimalInst_s* mind);

// entityMindActorMindTick(mind, pad) (sub_8238F858, entity_mind_pinata_animal_achievegoal_flyaround): the actor mind's
// tick, which the pad control and pincam minds use as their own.
void entityMindActorMindTick(actor::actorMindInst_s* mind, pad::padInfo_s* pad);

}  // namespace detip::native::entity
