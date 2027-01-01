// entity_mind_pinata_animal_achievegoal, native: the animal mind's achieve goal step: each goal id runs its goal's
// code (the flying, landing, destination, turning and walking goals), any other goal the basic pinata mind's.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal.h"

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_flyaround.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_generatelandtarget.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_landanywhere.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_landattarget.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_meandertodest.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_randomdest.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_reformatposition.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_turntofaceavatar.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_turntofacedirection.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_walktodest.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_walktodestignoreobstructions.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_walktodestsurfaceaware.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"
#include "game/scene/scene_astar.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;

constexpr uint32_t kGoalProcessing = 1;
constexpr uint32_t kGoalSucceeded = 2;
constexpr uint32_t kGoalFailed = 5;

// The landing on the body's personal target group: the goal remembers the garden region of the mind's destination
// (its fly region), and the group's first target takes the destination with its height put on the A* map's floor.
// False without a group. Retail quirk: a group without targets writes the destination through guest address 8;
// natively nothing is written then.
bool PlaceLandingNode(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_LandAtTarget_Extra_s* extra, avatar::avatarInst_s* actor, entityBodyPinataInst_s* body) {
  const ml::mlVec* destination = Destination(mind);
  scene::sceneAStarWorkspace_s* aStar = &actor->scene->aStar;
  ds::dsHandleUnit_s* landing = body->personalTargetGroup;
  if (landing == nullptr) {
    return false;
  }
  auto* group = static_cast<scene::scenePinataTargetGroupUnit_s*>(landing->object.get());
  if (group == nullptr) {
    return false;
  }
  extra->_common.flyRegion = garden::gardenRegionGetRegionIdFromPosition(Garden(actor), destination);
  const auto* targets = reinterpret_cast<const Ptr<ds::dsHandleUnit_s>*>(group->targetList.base.get());
  ds::dsHandleUnit_s* first = targets != nullptr ? targets[0].get() : nullptr;
  auto* node = first != nullptr ? static_cast<scene::scenePinataTargetUnion_s*>(first->object.get()) : nullptr;
  if (node == nullptr) {
    return true;
  }
  node->target.pos = *destination;
  scene::sceneAStarGetFloorY(aStar, &node->target.pos, &node->target.pos.y);
  return true;
}

}  // namespace

// _entityMindPinataAnimalAchieveGoal(mind, goal): the animal mind's goals by id: flying around, the landings, the
// random and set destinations, turning, reforming, waiting and the walks (whose goals first run the animal's sounds,
// entityMindPinataAnimalSfxTick); any other goal goes to the basic pinata mind. Returns the goal's status.
uint32_t _entityMindPinataAnimalAchieveGoal(actor::actorMindInst_s* mindBase, actor::actorMindGoal_s* goal) {
  entityMindPinataAnimalInst_s* mind = EntityAnimalMindOf(mindBase);
  avatar::avatarInst_s* actor = Actor(mind);
  entityBodyPinataInst_s* body = Body(actor);
  pad::padInfo_s* pad = Pad(actor);
  switch (goal->id) {
    case actor::actorMindGoalId_FlyAround:
      return entityMindPinataAnimalAchieveGoal_FlyAroundRuntime(mind, &As<actor::actorMindGoal_FlyAround_s>(goal)->runtime);
    case actor::actorMindGoalId_FlyToDestination: {
      auto* flyTo = As<actor::actorMindGoal_FlyToDestination_s>(goal);
      if (!PlaceLandingNode(mind, &flyTo->extra._landAtTarget, actor, body)) {
        return kGoalFailed;
      }
      return static_cast<uint32_t>(entityMindPinataAnimalAchieveGoal_LandAtTarget(mind, &flyTo->extra._landAtTarget, &flyTo->runtime._landAtTarget));
    }
    case actor::actorMindGoalId_GenerateLandTarget: {
      auto* generate = As<actor::actorMindGoal_GenerateLandTarget_s>(goal);
      return entityMindPinataAnimalAchieveGoal_GenerateLandTarget(mind, &generate->extra);
    }
    case actor::actorMindGoalId_GenerateRandomDestination:
      return entityMindPinataAnimalAchieveGoal_GenerateRandomDestination(mind, As<actor::actorMindGoal_GenerateRandomDestination_s>(goal));
    case actor::actorMindGoalId_GenerateRandomDestinationInFront:
      return entityMindPinataAnimalAchieveGoal_GenerateRandomDestinationInFront(mind, As<actor::actorMindGoal_GenerateRandomDestinationInFront_s>(goal));
    case actor::actorMindGoalId_LandAnywhere:
      return entityMindPinataAnimalAchieveGoal_LandAnywhere(mind, As<actor::actorMindGoal_LandAnywhere_s>(goal));
    case actor::actorMindGoalId_LandAtPoint: {
      auto* landAt = As<actor::actorMindGoal_LandAtPoint_s>(goal);
      if (landAt->extra.useDestinationPtr != 0 && !PlaceLandingNode(mind, &landAt->extra._landAtTarget, actor, body)) {
        return kGoalFailed;
      }
      return static_cast<uint32_t>(entityMindPinataAnimalAchieveGoal_LandAtTarget(mind, &landAt->extra._landAtTarget, &landAt->runtime._landAtTarget));
    }
    case actor::actorMindGoalId_LandAtTarget: {
      auto* landAt = As<actor::actorMindGoal_LandAtTarget_s>(goal);
      return static_cast<uint32_t>(entityMindPinataAnimalAchieveGoal_LandAtTarget(mind, &landAt->extra, &landAt->runtime));
    }
    case actor::actorMindGoalId_MeanderToDestination:
      entityMindPinataAnimalSfxTick(mind);
      return entityMindPinataAnimalAchieveGoal_MeanderToDest(mind, As<actor::actorMindGoal_MeanderToDestination_s>(goal));
    case actor::actorMindGoalId_MeanderWait:
      // Done once the goal's time has reached its wait; a NaN counts as done.
      entityMindPinataAnimalSfxTick(mind);
      return goal->time < As<actor::actorMindGoal_MeanderWait_s>(goal)->runtime.waitDuration ? kGoalProcessing : kGoalSucceeded;
    case actor::actorMindGoalId_ReformAtPosition: {
      auto* reform = As<actor::actorMindGoal_ReformAtPosition_s>(goal);
      return entityMindPinataAnimalAchieveGoal_ReformAtPosition(actor, pad, &reform->runtime, &reform->extra.targetPosition);
    }
    case actor::actorMindGoalId_SetDestinationToPoint: {
      // The goal's position becomes the destination, checked for safety first unless the goal says not to.
      auto* set = As<actor::actorMindGoal_SetDestinationToPoint_s>(goal);
      if (set->extra.disableSafePosCheck == 0 && support::supportPinataAStarIsWpSafeForActorX(actor, &set->extra.targetPosition, 0u) == 0) {
        return kGoalFailed;
      }
      ml::mlVec* destination = Destination(mind);
      *destination = set->extra.targetPosition;
      return kGoalSucceeded;
    }
    case actor::actorMindGoalId_TurnToFaceAvatar:
      return entityMindPinataAnimalAchieveGoal_TurnToFaceAvatar(mind, body, pad, As<actor::actorMindGoal_TurnToFaceAvatar_s>(goal));
    case actor::actorMindGoalId_TurnToFaceDestination:
      return entityMindPinataAnimalAchieveGoal_TurnToFaceDirection(body, pad, &As<actor::actorMindGoal_TurnToFaceDestination_s>(goal)->runtime.direction);
    case actor::actorMindGoalId_TurnToFacePoint:
      return entityMindPinataAnimalAchieveGoal_TurnToFaceDirection(body, pad, &As<actor::actorMindGoal_TurnToFacePoint_s>(goal)->runtime.direction);
    case actor::actorMindGoalId_TurnToFaceTarget:
      return entityMindPinataAnimalAchieveGoal_TurnToFaceDirection(body, pad, &As<actor::actorMindGoal_TurnToFaceTarget_s>(goal)->runtime.direction);
    case actor::actorMindGoalId_WalkToDestination:
      entityMindPinataAnimalSfxTick(mind);
      return entityMindPinataAnimalAchieveGoal_WalkToDest(mind, As<actor::actorMindGoal_WalkToDestination_s>(goal));
    case actor::actorMindGoalId_WalkToDestinationIgnoreObstructions:
      entityMindPinataAnimalSfxTick(mind);
      return entityMindPinataAnimalAchieveGoal_WalkToDestIgnoreObstructions(mind, As<actor::actorMindGoal_WalkToDestinationIgnoreObstructions_s>(goal));
    case actor::actorMindGoalId_WalkToDestinationSurfaceAware:
      entityMindPinataAnimalSfxTick(mind);
      return entityMindPinataAnimalAchieveGoal_WalkToDestSurfaceAware(mind, As<actor::actorMindGoal_WalkToDestinationSurfaceAware_s>(goal));
    case actor::actorMindGoalId_WalkToPoint:
      // The original passes two more words (the default node query and 0), which the walk ignores.
      entityMindPinataAnimalSfxTick(mind);
      return support::supportActorMindAchieveGoalWalkToPoint(mindBase, goal, pad);
    case actor::actorMindGoalId_WalkToTarget:
      entityMindPinataAnimalSfxTick(mind);
      return kGoalSucceeded;
    default:
      return _entityMindPinataBasicAchieveGoal(mindBase, goal);
  }
}
DETIP_NATIVE(sub_82394150, _entityMindPinataAnimalAchieveGoal);

}  // namespace detip::native::entity
