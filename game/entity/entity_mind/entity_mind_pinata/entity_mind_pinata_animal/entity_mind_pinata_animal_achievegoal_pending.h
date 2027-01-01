#pragma once

// entity mind pinata animal achieve goal, native: what the animal mind's achieve goal files (the goal switch and the
// flying, landing, destination, turning and walking goals) call that has no native version yet. Declared only, with
// the stage 1 symbol each stands for; they get their definitions when their modules go native. Declarations other
// pending headers already have are repeated here word for word.
//
// Fields the original reads inline from structures with no native layout yet (the garden, the fly around stats) are
// declared as accessors or record views with the offset the original uses.

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_target.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"

namespace detip::native::astar {

struct aStarNodeList_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::pad {

struct padInfo_s;

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its two sticks (four
// floats from its +20) and its two triggers (two floats from its +36). Written inline. (Also in
// actor_mind_goal_pending.h.)
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::avatar {

struct avatarInst_s;

// avatarPosGet(avatar, pos) (sub_821EBC08): the avatar's world position. (Also in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenMain_s;

// The garden's scene (+0). Read inline. (Also in scene_pinata_pending.h and others.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's half width (the int at +8 of gardenMainWorkspace_s), the edge of its inner region along x and z. Read
// inline.
int32_t gardenMainGetHalfWidth(const gardenMain_s* garden);

// gardenRegionGetRegionIdFromPosition(garden, pos) (sub_824E7F70): the garden region pos lies in.
int32_t gardenRegionGetRegionIdFromPosition(gardenMain_s* garden, const ml::mlVec* pos);

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in the region. regions is
// the garden scene's region workspace (+2824 of the scene). (Also in scene_pinata_foodsource_pending.h.)
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenRegionGetClosestBoundaryPoint(regions, type, pos, out, a) (sub_8226A2E0): the point of the region's boundary
// closest to pos written to out; nonzero when there is one.
int32_t gardenRegionGetClosestBoundaryPoint(scene::sceneRegionWorkspace_s* regions, uint32_t type, const ml::mlVec* pos, ml::mlVec* out, uint32_t a);

// gardenRegionClipOffset(garden, kind, pos, inset) (sub_824E7DF8): pos pulled inside the garden's region, inset from
// its edge; nonzero when it had to move.
int32_t gardenRegionClipOffset(gardenMain_s* garden, uint32_t kind, ml::mlVec* pos, float inset);

// gardenRegionContainsPositionMutuallyExclusive(garden, region, pos) (sub_824E7EF0): nonzero when pos lies in the
// region and in none of the regions inside it. (Also in scene_pinata_foodsource_pending.h.)
int32_t gardenRegionContainsPositionMutuallyExclusive(gardenMain_s* garden, uint32_t region, const ml::mlVec* pos);

}  // namespace detip::native::garden


namespace detip::native::support {

// supportPinataAStarIsWpSafeForActorX(actor, wp, anywhere) (sub_8255FC70): nonzero when the actor can stand at wp
// (inside the garden's walkable region unless anywhere is set).
uint32_t supportPinataAStarIsWpSafeForActorX(avatar::avatarInst_s* actor, const ml::mlVec* wp, uint32_t anywhere);

// supportPinataAStarNodeAdjustWpForActor(wp, actor, a) (sub_8255FF50): wp moved onto an A* node with room for the
// actor; a is passed on to supportPinataAStarNodeAdjustWp as the original leaves it (whatever its caller's r5 held).
uint32_t supportPinataAStarNodeAdjustWpForActor(ml::mlVec* wp, avatar::avatarInst_s* actor, uint32_t a);

// supportPinataAStarReachCanPathFromActorToPosition(result, actor, from, to, recalculate) (sub_8255F4E8): nonzero when
// the actor can path from one position to the other, *result the path found (a dsList_s of A* path units).
uint32_t supportPinataAStarReachCanPathFromActorToPosition(ds::dsList_s** result, avatar::avatarInst_s* actor, const ml::mlVec* from, const ml::mlVec* to, uint32_t recalculate);

// supportPinataAStarDoExclusionZoneLine(scene, nodes, a, b, c, cost) (sub_8255F688): every node of the list made
// costlier by |cost| (cheaper for a negative cost), never below 1. The three words between are unused by the retail
// build (the original's callers pass a debug colour there or nothing).
void supportPinataAStarDoExclusionZoneLine(app::appScene_s* scene, astar::aStarNodeList_s* nodes, uint32_t a, uint32_t b, uint32_t c, float cost);

// supportPinataAStarAllActorsAffectAStar(scene, affect) (sub_8255F8A8): every actor of the scene put on the A* graph,
// or lifted off it.
void supportPinataAStarAllActorsAffectAStar(app::appScene_s* scene, uint32_t affect);

// supportAStarSearchForUnoccupiedWithSectorExpandEx(scene, pos, yaw, step, steps, near, far, radius, height, region,
// ownRegion, out, d, flags, tag, surfaceTable, closest) (sub_82287AD8): the first free spot in a fan of yaws around
// yaw (the facing first, then steps either side, the side picked at random once), between the near and far radii;
// region to surfaceTable go on to sceneAStarGetUnoccupiedPositionWithinRadiusSource. 1 when a spot was found.
uint32_t supportAStarSearchForUnoccupiedWithSectorExpandEx(app::appScene_s* scene, const ml::mlVec* pos, float yaw, float step, int32_t steps, float nearRadius, float farRadius, float radius, float height, const scene::sceneRegion_s* region, const scene::sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t d, uint32_t flags, uint32_t tag, const astar::aStarSurfaceTable_s* surfaceTable, uint32_t closest);

// supportActorMindAchieveGoalWalkToPoint(mind, goal, pad) (sub_82285D40): the walk to the goal's point. The original's
// callers pass two more words, which it ignores.
uint32_t supportActorMindAchieveGoalWalkToPoint(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal, pad::padInfo_s* pad);

// supportActorMindMoveShouldAbortWalkToDestination(mind, destination, distance, reason) (sub_82286020): whether the
// walk should stop; *distance gathers the distance walked while it is in trouble, *reason is set when it arrived.
int32_t supportActorMindMoveShouldAbortWalkToDestination(actor::actorMindInst_s* mind, const ml::mlVec* destination, float* distance, uint32_t* reason);

// supportActorMoveCalculateRequiredTurningCircle(avatar, target, minDistance, flatten) (sub_82286450): the radius of
// the circle the avatar must turn on to reach target.
float supportActorMoveCalculateRequiredTurningCircle(avatar::avatarInst_s* avatar, const ml::mlVec* target, float minDistance, uint32_t flatten);

// supportPinataActorMindInputGenerateWalkToPointXZ(mind, input, point, outerRadius, innerRadius, distThreshold,
// distBeforeDecel, fracTopSpeed, nodeQuery, nodeQueryData, a, b, c, done, d) (sub_82550D40): the pad driven along an A*
// route towards point; *done set. nodeQuery and nodeQueryData are unused (the callee uses the default node query
// itself, supportAvatarPathObjectInputInitNodeQueryDefault); a and b are unused; c, done and d go on to the turning
// circle walk (the plain walks pass c 1, the walk ignoring obstructions d 1). Returns the walk's goal status.
uint32_t supportPinataActorMindInputGenerateWalkToPointXZ(actor::actorMindInst_s* mind, pad::padInfo_s* input, const ml::mlVec* point, float tight, float least, float radius, float stopDistance, float tolerance, uint32_t a, uint32_t* done, uint32_t b);

// supportPinataActorIsOnSurfaceWithPreference(actor, preference) (sub_82558D28): nonzero when the actor stands on a
// surface it has that preference for (0 preferred, 1 reluctant).
uint32_t supportPinataActorIsOnSurfaceWithPreference(avatar::avatarInst_s* actor, uint32_t preference);

// supportPinataObjIsDecoy(avatar) (sub_8258D258). (Also in other pending headers.)
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);

// supportPinataFlightTargetFindNearestForward(out, actor, filter, minDot, maxHeight, region, foundAhead) (sub_82578A88)
// and supportPinataFlightTargetFindNearestForwardInGroup(out, actor, groupHandle, filter, minDot, maxHeight, kind,
// foundAhead) (sub_82578D50; it ignores kind): the nearest flight target ahead of the actor of the filter's type,
// within the angle and height, its handle written to *out (null for none); *foundAhead set when one was ahead. Return
// out.
scene::scenePinataTargetHandle_s* supportPinataFlightTargetFindNearestForward(scene::scenePinataTargetHandle_s* out, avatar::avatarInst_s* actor, int32_t filter, float minDot, float maxHeight, uint32_t region, uint32_t* foundAhead);
scene::scenePinataTargetHandle_s* supportPinataFlightTargetFindNearestForwardInGroup(scene::scenePinataTargetHandle_s* out, avatar::avatarInst_s* actor, const scene::scenePinataTargetHandle_s* groupHandle, int32_t filter, float minDot, float maxHeight, uint32_t kind, uint32_t* foundAhead);

// supportPinataFlightTargetGetTargetInfo(actor, handle, pos, forward, dir, dot, distance, inRange) (sub_82578F50): how
// the handle's target lies from the pinata at pos facing forward: the unit direction to it, the dot of that with
// forward, the flat distance less the flight's radius, and inRange (1, or 0.15 inside the turning circle). 0 for a
// target inside the tighter turn width, else 1.
int32_t supportPinataFlightTargetGetTargetInfo(avatar::avatarInst_s* actor, const scene::scenePinataTargetHandle_s* handle, const ml::mlVec* pos, const ml::mlVec* forward, ml::mlVec* dir, float* dot, float* distance, float* inRange);

// supportPinataActorMindGoalAdd_GenerateLandTarget(mind, cosAngleTolerance, filterType, target, atHead) (sub_82550B88):
// a generate land target goal added (at the head when atHead is set) for the avatar whose handle target holds.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_GenerateLandTarget(actor::actorMindInst_s* mind, int32_t region, const Ptr<ds::dsHandleUnit_s>* target, uint32_t atHead, float radius);

// supportPinataActorGetNearestSafeInRegion(actor, out, region, unused, clearSpace) (sub_82558510): the free A* node of
// the garden region nearest the actor with room for it to stand, written to out. 1 when one was found.
uint32_t supportPinataActorGetNearestSafeInRegion(avatar::avatarInst_s* actor, ml::mlVec* out, int32_t region, uint32_t unused, uint32_t clearSpace);

// supportPinataActorPosWarp(actor, pos) (sub_82558B28): the actor moved to pos at once.
void supportPinataActorPosWarp(avatar::avatarInst_s* actor, const ml::mlVec* pos);

}  // namespace detip::native::support

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// an errno. (Also in actor_mind_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::platform {

// The frame rate fixes of stage 1 (its support module's frame_rate): whether decompiled logic that steps a fixed amount
// each frame is scaled to the frame's length (on by default, off in a verify replay), the frame's seconds as the game
// steps by them, and a factor kept once per 30 Hz console frame as the factor kept over seconds (keep^frames). The
// native layer for them is still to come (game time, not the platform's clock); declared here until it exists.
bool FrameRateFixesEnabled();
float FrameRateFrameSeconds();
float FrameRateKeepOver(float keep, float seconds);

}  // namespace detip::native::platform

namespace detip::native::entity {

// Entity functions converted alongside: the other entity parts' native versions, declared here with the signature
// convention of the entity forks until their headers are included in their place.

// _entityMindPinataBasicAchieveGoal(mind, goal) (sub_8239B238): the basic pinata mind's goals (entity_mind_pinata_basic).
uint32_t _entityMindPinataBasicAchieveGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);

// entityMindPinataAnimalSfxTick(mind) (sub_82398AF0): the animal's sounds (entity_mind_pinata_animal_sfx).
void entityMindPinataAnimalSfxTick(entityMindPinataAnimalInst_s* mind);

// entityMindPinataAnimalStuckTick(mind) (sub_82398FE8): the stuck test (entity_mind_pinata_animal_stuck).
void entityMindPinataAnimalStuckTick(entityMindPinataAnimalInst_s* mind);

// entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, will) (sub_82396488): the surfaces the animal will
// cross (entity_mind_pinata_animal_inst).
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t will);

// entityBodyPinataSetLandTarget(body, handle) (sub_8238C5B0): the body's land target held through a copy of the handle
// (entity_body_pinata).
void entityBodyPinataSetLandTarget(entityBodyPinataInst_s* body, const scene::scenePinataTargetHandle_s* handle);

// entityBodyPinataGetMaxFlySpeed(body) (sub_8238C2A8): the body's top flying speed (entity_body_pinata).
float entityBodyPinataGetMaxFlySpeed(entityBodyPinataInst_s* body);

// entityBodyPinataAddHappyMeterEvent(body, meter, event, amount) (sub_82386EC0): an event added to the meter
// (entity_body_pinata_happymeter).
void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityBodyPinataHappyMeter_s* meter, uint32_t event, int32_t value);

// scenePinataTargetGroupHandleValidate(targets, handle) (sub_82549488): the handle let go when its target is gone
// (stage 1 keeps it in entity_body_pinata).
uint32_t scenePinataTargetGroupHandleValidate(scene::scenePinataTargetWorkspace_s* targets, scene::scenePinataTargetHandle_s* handle);

}  // namespace detip::native::entity
