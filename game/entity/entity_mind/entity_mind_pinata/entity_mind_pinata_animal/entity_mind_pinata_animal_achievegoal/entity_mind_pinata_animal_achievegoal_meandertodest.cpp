// entity_mind_pinata_animal_achievegoal_meandertodest, native: the animal mind's meander to destination goal:
// wandering toward its destination along usable points.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_meandertodest.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/astar/astar.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_misc.h"
#include "math/math_trig.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;
using MeanderGoal = actor::actorMindGoal_MeanderToDestination_s;

// actorMindGoal_Status_e
constexpr uint32_t kStatusAchieved = 2;
constexpr uint32_t kStatusFailed = 5;
constexpr uint32_t kStatusProcessingRestart = 7;

// The A* overlay's work on the scene's nodes (supportPinataAStarDoExclusionZoneLine's second word): apply, clean.
constexpr uint32_t kZoneApply = 8;
constexpr uint32_t kZoneClean = 9;

// Constants of the original, with their addresses.
constexpr float kTurningCircleScale = std::bit_cast<float>(0x3F8CCCCDu);      // 8212E10C: 1.1
constexpr float kStepMargin = std::bit_cast<float>(0x3FC00000u);              // 820F5AA8: 1.5
constexpr float kNearlyEqualTolerance = std::bit_cast<float>(0x3456BF95u);    // 82161288: 0.0000002
constexpr double kNearlyHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 821611A0: 0.49999999

// The surface table the animal's searches cost the A* data with: its path object's A* instance's (+32 of the path
// object, +52 of the instance), null without one.
const astar::aStarSurfaceTable_s* SurfaceTable(avatar::avatarInst_s* actor) {
  astar::aStarInst_s* instance = actor->_pathObject.pathObject->aStarInstance;
  return instance != nullptr ? &instance->surfaces : nullptr;
}

// actorMindInstPushDestinationPosition and entityMindPinataAnimalInstSetDestinationPosition, inlined: position pushed
// as the new destination.
void PushDestination(entityMindPinataAnimalInst_s* mind, const ml::mlVec* position) {
  const int32_t top = mind->mind.destinationPositionIndex + 1;
  mind->mind.destinationPositionIndex = top;
  mind->mind.destinationPositionStack[top] = *position;
}

// actorMindInstPopDestinationPosition, inlined.
void PopDestination(entityMindPinataAnimalInst_s* mind) {
  const int32_t top = mind->mind.destinationPositionIndex;
  if (top > 0) {
    mind->mind.destinationPositionIndex = top - 1;
  }
}

// entityMindPinataAnimalIMapAStarOverlayApply and Clean, inlined: the overlay's extra cost added to the A* nodes of
// its mind's scene (kind 8), or taken off again with the scale negated (9), when it has a mind and nodes.
void ApplyAStarOverlay(entityMindPinataAnimalInst_s* mind, bool apply) {
  const entityMindPinataAnimalIMapAStarOverlay_s& overlay = mind->_imap.aStarOverlay;
  entityMindPinataAnimalInst_s* overlayMind = overlay.mindAnimal;
  if (overlayMind == nullptr) {
    return;
  }
  astar::aStarNodeList_s* nodes = overlay.extraCostNodeList;
  if (nodes == nullptr) {
    return;
  }
  avatar::avatarInst_s* overlayActor = Actor(overlayMind);
  const float scale = overlay.extraCostScale;
  const float cost = apply ? scale : scale * -1.0f;
  support::supportPinataAStarDoExclusionZoneLine(overlayActor->scene, nodes, 0u, apply ? kZoneApply : kZoneClean, 0u, cost);
}

// A path's unit at an index (the list's blocks).
const astar::aStarPathUnit_s* PathUnit(const ds::dsList_s* path, int32_t index) {
  return reinterpret_cast<const astar::aStarPathUnit_s*>(path->base.get() + static_cast<uint32_t>(path->blockSize) * static_cast<uint32_t>(index));
}

// meIsDestinationPosUsable(position, scene, actor, surfaceTable, legalRegion, testVisibility): whether the animal may
// head for position: inside its legal garden region, on a node of the scene's A* data, a waypoint safe for it (with
// the animal's own A* effect taken away while it is tested), and when asked visible from the animal (through the
// scene's visibility test, when it has one).
uint32_t meIsDestinationPosUsable(const ml::mlVec* position, app::appScene_s* scene, avatar::avatarInst_s* actor, const astar::aStarSurfaceTable_s* surfaceTable, int32_t legalRegion, uint32_t testVisibility) {
  if (garden::gardenRegionContainsPosition(GardenRegions(actor), position, static_cast<uint32_t>(legalRegion)) == 0) {
    return 0;
  }
  if (scene::sceneAStarGetNodeFromPosition(&scene->aStar, position) == -1) {
    return 0;
  }
  pinataobj::pinataobjAffectAStar(actor, 0u);
  uint32_t usable = support::supportPinataAStarIsWpSafeForActorX(actor, position, 0u) != 0 ? 1u : 0u;
  if (testVisibility != 0 && usable != 0) {
    const scene::sceneVisibilityCheckFromAvatarFunc check = scene::sceneVisibilityGetStaticWorkspace()->checkFromAvatarFn;
    if (check != nullptr && check(actor, position, 1u, nullptr, surfaceTable) == 0) {  // sceneVisibilityCheckFromAvatar
      usable = 0;
    }
  }
  pinataobj::pinataobjAffectAStar(actor, 1u);
  return usable;
}
DETIP_NATIVE(sub_82393048, meIsDestinationPosUsable);

// meWalkPathToNextUsableDestinationPos(position, index, path, start, scene, actor, surfaceTable, legalRegion): the
// first node of path from start on that the animal may head for (meIsDestinationPosUsable without the visibility test,
// inlined, its A* node from the closest node to the position): its position in position, its index in index, 1; 0
// when none is.
uint32_t meWalkPathToNextUsableDestinationPos(ml::mlVec* position, int32_t* index, const ds::dsList_s* path, int32_t start, app::appScene_s* scene, avatar::avatarInst_s* actor, [[maybe_unused]] const astar::aStarSurfaceTable_s* surfaceTable, int32_t legalRegion) {
  int32_t closest = 0;
  const int32_t count = static_cast<int32_t>(path->listSize);
  for (int32_t node = start; node < count; ++node) {
    const astar::aStarPathUnit_s* entry = PathUnit(path, node);
    scene::sceneRegionWorkspace_s* regions = GardenRegions(actor);
    *position = entry->position;
    if (garden::gardenRegionContainsPosition(regions, position, static_cast<uint32_t>(legalRegion)) == 0) {
      continue;
    }
    const astar::aStarData_s* data = scene->aStar.data;
    if (data == nullptr) {
      continue;
    }
    if (!astar::aStarDataPPGetClosestNodeToPosition(data, position, &closest) || closest == -1) {
      continue;
    }
    pinataobj::pinataobjAffectAStar(actor, 0u);
    const bool usable = support::supportPinataAStarIsWpSafeForActorX(actor, position, 0u) != 0;
    pinataobj::pinataobjAffectAStar(actor, 1u);
    if (usable) {
      *index = node;
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82393140, meWalkPathToNextUsableDestinationPos);

// meGoStraightToDestination(mind, avatar, goal): the mind's destination pushed again as it is (actorMindInstGet,
// PushDestinationPosition and entityMindPinataAnimalInstSetDestinationPosition, inlined) and the goal's final step
// script pushed: 7 (the script runs), noting the avatar's tick; without the script the destination is popped again
// and 5 (failed).
uint32_t meGoStraightToDestination(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* avatar, MeanderGoal* goal) {
  const int32_t top = mind->mind.destinationPositionIndex;
  mind->mind.destinationPositionIndex = top + 1;
  mind->mind.destinationPositionStack[top + 1] = mind->mind.destinationPositionStack[top];
  goal->runtime.hasPushedFinalStepDestination = 1;
  if (actor::actorMindScriptPush(&mind->mind, goal->extra.finalStepScript) != 0) {
    goal->runtime.hasPushedFinalStepScript = 1;
    goal->runtime.lastPushedScriptTick = avatar->_lifetime.ticks;
    return kStatusProcessingRestart;
  }
  PopDestination(mind);
  goal->runtime.hasPushedFinalStepDestination = 0;
  goal->runtime.hasPushedFinalStepScript = 0;
  return kStatusFailed;
}
DETIP_NATIVE(sub_82392C38, meGoStraightToDestination);

// meCalculateDeviationDestinationPositions(actor, deviation, returnPosition, current, path, cycle, cycleStep,
// minAngle, maxAngle, legalRegion, scene, surfaceTable): the point to wander to and the one to come back to. The return
// point is two steps further along the path; the deviation point is the one step ahead turned by a random angle
// between the two (either side), at the distance that keeps the detour's corner (never past the diagonal), put on the
// floor and adjusted to a waypoint. An unusable deviation point is replaced by the next usable path point, and an
// unusable return point by the path point after it, else by the deviation point.
void meCalculateDeviationDestinationPositions(avatar::avatarInst_s* actor, ml::mlVec* deviation, ml::mlVec* returnPosition, const ml::mlVec* current, const ds::dsList_s* path, float cycle, float cycleStep, float minAngle, float maxAngle, int32_t legalRegion, app::appScene_s* scene, const astar::aStarSurfaceTable_s* surfaceTable) {
  float yaw = 0.0f;
  ml::mlVec offset{};
  int32_t index = 0;
  ml::mlVec ahead{};
  scene::sceneAStarWorkspace_s* aStar = &scene->aStar;
  float angle = minAngle + (maxAngle - minAngle) * RandomUnit();
  if (!(RandomUnit() > 0.5f)) {
    angle *= -1.0f;
  }
  const float nextCycle = cycle + cycleStep;
  astar::aStarPathGetInterpolatedPosAtCycle(path, nextCycle, &ahead);
  astar::aStarPathGetInterpolatedPosAtCycle(path, nextCycle + cycleStep, returnPosition);
  const ml::mlVec delta = ahead - *current;
  ahead = delta;
  const float distance = Length(delta);
  const float diagonal = distance * std::numbers::sqrt2_v<float>;
  const float cosine = math::mathCos(angle);
  const float stretched = distance / cosine;
  ml::mlVecGetYaw(&ahead, &yaw);
  ahead = {};
  ml::mlVecMeAddYawDist(&ahead, yaw + angle, distance);
  const float offsetLength = std::min(std::max(0.0f, stretched), diagonal);
  ml::mlVecSetLength(&offset, &ahead, offsetLength);
  *deviation = *current + offset;
  scene::sceneAStarGetFloorY(aStar, deviation, &deviation->y);
  support::supportPinataAStarNodeAdjustWpForActor(deviation, actor, 0u);

  // The path index of the deviation point: the cycle's, or the next usable point's when it is not usable.
  index = 0;
  const bool usable = meIsDestinationPosUsable(deviation, scene, actor, surfaceTable, legalRegion, 1u) != 0;
  const int32_t count = static_cast<int32_t>(path->listSize);
  int32_t cycleIndex = fpu::ConvertToInt32TowardZero(static_cast<float>(count) * nextCycle);
  if (cycleIndex == count) {
    cycleIndex = count - 1;
  }
  int32_t pathIndex = cycleIndex;
  if (!usable) {
    meWalkPathToNextUsableDestinationPos(deviation, &index, path, cycleIndex, scene, actor, surfaceTable, legalRegion);
    pathIndex = index;
  }

  if (meIsDestinationPosUsable(returnPosition, scene, actor, surfaceTable, legalRegion, 0u) != 0) {
    return;
  }
  if (pathIndex != static_cast<int32_t>(path->listSize) - 1 && meWalkPathToNextUsableDestinationPos(returnPosition, &index, path, pathIndex + 1, scene, actor, surfaceTable, legalRegion) != 0) {
    return;
  }
  *returnPosition = *deviation;
}
DETIP_NATIVE(sub_82392CF8, meCalculateDeviationDestinationPositions);

}  // namespace

// entityMindPinataAnimalAchieveGoal_MeanderToDest(mind, goal): the animal wanders toward its destination instead of
// walking straight there. A deviation script that ran is unwound first, and a final step script that ran ends the goal
// (2 when the last goal achieved, else 5). Otherwise the destination (moved onto a usable waypoint) must be usable and
// reachable over the A* data with the animal's overlay cost added; the path is kept, and a path too winding (below the
// directness minimum) fails. A path shorter than the step length, or one taken again in the same tick, goes straight
// on; else a deviation point a random angle off the path and the point to return to are pushed as destinations and the
// deviation script runs (7).
uint32_t entityMindPinataAnimalAchieveGoal_MeanderToDest(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_MeanderToDestination_s* goal) {
  actor::actorMindGoal_MeanderToDestination_Runtime_s& runtime = goal->runtime;
  const actor::actorMindGoal_MeanderToDestination_Extra_s& extra = goal->extra;
  ml::mlVec unadjusted{};
  ml::mlVec adjusted{};
  ml::mlVec destination{};
  ml::mlVec returnPosition{};
  ml::mlVec deviation{};
  ml::mlVec position{};
  avatar::avatarInst_s* actor = Actor(mind);
  bool repeated = false;
  const astar::aStarSurfaceTable_s* surfaceTable = SurfaceTable(actor);
  entityBodyPinataInst_s* body = Body(actor);
  app::appScene_s* scene = actor->scene;
  if (runtime.hasPushedDeviationScript != 0) {
    runtime.hasPushedDeviationScript = 0;
    if (runtime.hasPushedDeviationDestination != 0) {
      PopDestination(mind);
      runtime.hasPushedDeviationDestination = 0;
    }
    repeated = runtime.lastPushedScriptTick == actor->_lifetime.ticks;
  }
  if (runtime.hasPushedFinalStepScript != 0) {
    runtime.hasPushedFinalStepScript = 0;
    if (runtime.hasPushedFinalStepDestination != 0) {
      PopDestination(mind);
      runtime.hasPushedFinalStepDestination = 0;
    }
    return mind->mind._goal.lastExitStatus == kStatusAchieved ? kStatusAchieved : kStatusFailed;
  }

  // The destination must be usable, and so must the waypoint it adjusts to (which becomes the destination).
  destination = *Destination(mind);
  if (meIsDestinationPosUsable(&destination, scene, actor, surfaceTable, extra.legalRegionId, 0u) == 0) {
    return kStatusFailed;
  }
  const ml::mlVec* current = Destination(mind);
  adjusted = *current;
  unadjusted = *current;
  // The original leaves its caller's r5 for the adjust's third word; natively it is 0.
  support::supportPinataAStarNodeAdjustWpForActor(&adjusted, actor, 0u);
  if (!ml::mlVecIsNearlyEqual(&adjusted, &unadjusted, kNearlyEqualTolerance)) {
    if (meIsDestinationPosUsable(&adjusted, scene, actor, surfaceTable, extra.legalRegionId, 0u) == 0) {
      return kStatusFailed;
    }
    *Destination(mind) = adjusted;
  }

  // The path there, planned with the overlay's extra cost in the A* data.
  ApplyAStarOverlay(mind, true);
  avatar::avatarPosGet(actor, &position);
  ds::dsList_s* path = nullptr;
  const uint32_t reachable = support::supportPinataAStarReachCanPathFromActorToPosition(&path, actor, &position, &destination, 1u);
  ApplyAStarOverlay(mind, false);
  if (reachable == 0) {
    return kStatusFailed;
  }
  ds::dsList_s* oldPath = runtime.path;
  if (oldPath != nullptr) {
    gl::glMemFree(oldPath);
    runtime.path = nullptr;
  }
  ds::dsList_s* idealPath = ds::dsListCloneX(path);
  runtime.path = idealPath;

  // aStarPathGetDirectnessMetric, inlined: the straight distance between the ends over the path's length, 0 to 1.
  const int32_t last = static_cast<int32_t>(idealPath->listSize) - 1;
  const astar::aStarPathUnit_s* first = PathUnit(idealPath, 0);
  const astar::aStarPathUnit_s* end = PathUnit(idealPath, last);
  const float length = astar::aStarPathGetLength(idealPath);
  float directness = 1.0f;
  if (length != 0.0f) {
    const float straight = Distance(first->position, end->position);
    const float ratio = straight / length;
    directness = std::min(std::max(0.0f, ratio), 1.0f);
  }
  if (extra.directnessMetricMin > directness) {
    return kStatusFailed;
  }

  // The step: at least the ideal step length, and at least 1.5 times twice the body's reach (its turning circle
  // radius scaled by 1.1 plus 2, times its avatar's scale, never below 2).
  const float turningRadius = body->_turningCircle.currentRadius;
  const avatar::avatarInst_s* bodyAvatar = BodyAvatar(body);
  const float stepLength = extra.idealPathStepLength;
  const float reach = (turningRadius * kTurningCircleScale + 2.0f) * bodyAvatar->scale.z;
  const float atLeastTwo = std::max(2.0f, reach);
  const float minimumStep = (atLeastTwo * 2.0f) * kStepMargin;
  const float step = std::max(minimumStep, stepLength);
  const float pathLength = astar::aStarPathGetLength(idealPath);
  if (pathLength == 0.0f) {
    return kStatusAchieved;
  }
  if (!(step < pathLength)) {
    return meGoStraightToDestination(mind, actor, goal);
  }

  // The path in whole steps (rounded to nearest, as a 16 bit count), and the share of the path one step takes.
  const double rounded = static_cast<double>(fpu::ConvertToInt64(static_cast<double>(pathLength / step) - kNearlyHalf));
  const uint32_t steps = static_cast<uint16_t>(fpu::ConvertToInt64TowardZero(rounded));
  const float fraction = 1.0f / static_cast<float>(steps);
  runtime.cycleStepFraction = fraction;
  if (repeated || !(fraction * 2.0f < 1.0f)) {
    return meGoStraightToDestination(mind, actor, goal);
  }

  // The deviation: the point to return to and the deviation point pushed, and the deviation script run.
  avatar::avatarPosGet(actor, &position);
  const float currentCycle = runtime.currentCycle;
  const float cycleStep = runtime.cycleStepFraction;
  const float minAngle = extra.minDeviationAngle;
  const float maxAngle = extra.maxDeviationAngle;
  meCalculateDeviationDestinationPositions(actor, &deviation, &returnPosition, &position, runtime.path, currentCycle, cycleStep, minAngle, maxAngle, extra.legalRegionId, scene, surfaceTable);
  runtime.currentCycle = 0.0f;
  PushDestination(mind, &returnPosition);
  PushDestination(mind, &deviation);
  runtime.hasPushedDeviationDestination = 1;
  if (actor::actorMindScriptPush(&mind->mind, extra.deviationScript) != 0) {
    runtime.hasPushedDeviationScript = 1;
    runtime.lastPushedScriptTick = actor->_lifetime.ticks;
    return kStatusProcessingRestart;
  }
  PopDestination(mind);
  runtime.hasPushedDeviationDestination = 0;
  return kStatusFailed;
}
DETIP_NATIVE(sub_823926B8, entityMindPinataAnimalAchieveGoal_MeanderToDest);

}  // namespace detip::native::entity
