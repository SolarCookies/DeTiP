// entity_strategy_pinata_animal_id_pestremovesurface, native: the PestRemoveSurface strategy: a pest tears up the laid
// surface (paths and the like) around it.

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/astar/astar_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStrategyPestRemoveSurface = 1164;
constexpr uint32_t kSurfaceLaid = 0x00180050;  // the surface types sceneAStarListGrabNodesWithSurfaceType keeps
constexpr float kSearchRadius = 200.0f;        // 8212D02C
constexpr float kApproachRadius = 16.0f;       // 8200843C

constexpr uint32_t kStateWalk = 3;  // to the target surface
constexpr uint32_t kStateCheer = 24;
constexpr uint32_t kStateGiveUp = 40;
constexpr uint32_t kStateTearUp = 121;
constexpr uint32_t kStateFindSurface = 134;
constexpr uint32_t kStateInterrupted = 151;

constexpr uint32_t kInterruptPest = 0x10000080;
constexpr uint32_t kBodyInGarden = 1139;  // body flag
constexpr float kWaitMinSeconds = 1.0f;   // 0x8215C734
constexpr float kWaitMaxSeconds = 2.0f;   // 0x820E6F80
constexpr float kReachBase = 20.0f;       // 0x8215C718
constexpr float kReachLess = 8.0f;        // 0x82152408
constexpr float kReachMin = 24.0f;        // 0x821611D8

void SetState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  entityStrategyPinataAnimalIdPestRemoveSurface_meSetSubState(strategy, state);
}

// How near the pest has to be to tear a surface up: the body's size scaled plus 20, less 8, and at least 24.
float Reach(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorBodyInst_s* body = Body(strategy);
  const float size = body->actor->scale.z * body->radius + kReachBase;
  const float radius = size - kReachLess;
  return std::max(kReachMin, radius);
}

// meBuildTargetSurfaceNodeList(strategy): the aStar nodes of laid surface within 200 of the actor, as the strategy's
// node list (the old one freed first). Returns whether there are any.
int32_t meBuildTargetSurfaceNodeList(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  astar::aStarNodeList_s* old = strategy->_pestRemoveSurface.targetSurfaceNodeList;
  if (old != nullptr) {
    ds::dsList2Destruct(&old->nodeList);
    gl::glMemFree(old);
  }
  astar::aStarNodeList_s* nodes = scene::sceneAStarListGrabNodesWithSurfaceType(app::appSceneGetAStar(actor->scene), &pos, kSearchRadius, kSurfaceLaid);
  strategy->_pestRemoveSurface.targetSurfaceNodeList = nodes;
  return nodes != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_8247DA10, meBuildTargetSurfaceNodeList);

// entityStrategyPinataAnimalIdPestRemoveSurface_meBeginApproach(strategy): a point near the target surface (within the
// pest's reach) and the walk to it, finishing close and without the close enough check.
void meBeginApproach(entityStrategyPinataAnimalInst_s* strategy) {
  const float approach = Reach(strategy);
  ml::mlVec pos;
  if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &pos, &strategy->_pestRemoveSurface.targetNodeWp, 1, 3, 1, 0, kApproachRadius, approach) == 0) {
    return;
  }
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.moveCloseWhenFail = 1;
  context.ignoreCloseEnoughCheck = 1;
  meMoveToPosition(&context, &pos);
}
DETIP_NATIVE(sub_8247DA90, meBeginApproach);

// entityStrategyPinataAnimalIdPestRemoveSurface_meDoSomething(strategy): the item list dropped, the pest harm
// strategies and this one blocked, a secondary behaviour counted, and unless the pest leaves it picks something else.
void meDoSomething(entityStrategyPinataAnimalInst_s* strategy) {
  DropItemList(strategy);
  BlockHarmStrategies(strategy);
  strategy->_pestSelectBehaviour.numTimesSecondaryBehavioursDone += 1;
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyPestRemoveSurface, 1.0f);
  if (entityStrategyPinataAnimalIdPestExitGardenIfNeeded(strategy, 1) == 0) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
}
DETIP_NATIVE(sub_8247DBA8, meDoSomething);

// The surface is torn up while any of the pest's amount is left, else the pest is done (meDoSomething).
void TearUpOrFinish(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_pestRemoveSurface.attemptsRemaining == 0) {
    meDoSomething(strategy);
    return;
  }
  SetState(strategy, kStateTearUp);
}

}  // namespace

// entityStrategyPinataAnimalIdPestRemoveSurfaceIntendToDo(strategy): 1 when there is laid surface around, else 0.
float entityStrategyPinataAnimalIdPestRemoveSurfaceIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = meBuildTargetSurfaceNodeList(strategy);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8247CF90, entityStrategyPinataAnimalIdPestRemoveSurfaceIntendToDo);

// entityStrategyPinataAnimalIdPestRemoveSurfaceInit(strategy): no target yet, the amount from the stats, then looking
// for a surface.
void entityStrategyPinataAnimalIdPestRemoveSurfaceInit(entityStrategyPinataAnimalInst_s* strategy) {
  const stats::statsActorAnimal_s* stats = AnimalStats(Actor(strategy));
  const float far = std::bit_cast<float>(0x7F7FFFFFu);  // 82161304: FLT_MAX
  ml::mlVec& target = strategy->_pestRemoveSurface.targetNodeWp;
  target = {far, far, far};
  strategy->_pestRemoveSurface.attemptsRemaining = statsActorAnimalGetPestSurfaceCount(stats);
  entityStrategyPinataAnimalIdPestRemoveSurface_meSetSubState(strategy, kStateFindSurface);
}
DETIP_NATIVE(sub_8247CFD8, entityStrategyPinataAnimalIdPestRemoveSurfaceInit);

// entityStrategyPinataAnimalIdPestRemoveSurfaceRelease(strategy): the node list freed.
void entityStrategyPinataAnimalIdPestRemoveSurfaceRelease(entityStrategyPinataAnimalInst_s* strategy) {
  astar::aStarNodeList_s* nodes = strategy->_pestRemoveSurface.targetSurfaceNodeList;
  if (nodes != nullptr) {
    ds::dsList2Destruct(&nodes->nodeList);
    gl::glMemFree(nodes);
    strategy->_pestRemoveSurface.targetSurfaceNodeList = nullptr;
  }
}
DETIP_NATIVE(sub_8247D018, entityStrategyPinataAnimalIdPestRemoveSurfaceRelease);

// entityStrategyPinataAnimalIdPestRemoveSurfaceTick(strategy): out of the garden the pest is done. It finds the nearest
// laid surface node, walks there unless it is already within reach, tears it up while its amount lasts and cheers,
// then looks for more; a surface that is gone sends it looking again, an interruption makes it wait and walk again.
void entityStrategyPinataAnimalIdPestRemoveSurfaceTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptPest);
  if (BodyFlag(ActorBody(actor), kBodyInGarden) == 0) {
    meDoSomething(strategy);
    return;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateWalk: {
      const uint32_t type = scene::sceneAStarGetSurfaceTypeAtPosition(app::appSceneGetAStar(Actor(strategy)->scene), &strategy->_pestRemoveSurface.targetNodeWp) & 0xFFu;
      // slw: a shift of 32 or more leaves no bit.
      const uint32_t shift = type & 0x3Fu;
      const uint32_t bit = shift >= 32 ? 0u : 1u << shift;
      if ((bit & kSurfaceLaid) == 0) {
        SetState(strategy, meBuildTargetSurfaceNodeList(strategy) != 0 ? kStateFindSurface : kStateGiveUp);
        return;
      }
      const int32_t arrived = entityStrategyPinataAnimalMoveTickX(strategy, &result);
      if (interrupted != 0) {
        SetState(strategy, kStateInterrupted);
        return;
      }
      if (arrived == 0) {
        return;
      }
      if (result == 0) {
        SetState(strategy, kStateGiveUp);
        return;
      }
      TearUpOrFinish(strategy);
      return;
    }
    case kStateCheer:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (strategy->_pestRemoveSurface.attemptsRemaining == 0 || meBuildTargetSurfaceNodeList(strategy) == 0) {
        meDoSomething(strategy);
        return;
      }
      SetState(strategy, kStateFindSurface);
      return;
    case kStateGiveUp:
      if (GoalListEmpty(mind)) {
        meDoSomething(strategy);
      }
      return;
    case kStateTearUp:
      if (GoalListEmpty(mind)) {
        SetState(strategy, kStateCheer);
      }
      return;
    case kStateFindSurface: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      const float reach = Reach(strategy);
      const float distance = avatar::avatarPosGetDistanceToPoint(Actor(strategy), &strategy->_pestRemoveSurface.targetNodeWp);
      if (reach < distance) {
        SetState(strategy, kStateWalk);
        return;
      }
      TearUpOrFinish(strategy);
      return;
    }
    case kStateInterrupted:
      if (GoalListEmpty(mind)) {
        SetState(strategy, kStateWalk);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8247D070, entityStrategyPinataAnimalIdPestRemoveSurfaceTick);

// entityStrategyPinataAnimalIdPestRemoveSurface_meSetSubState(strategy, state): the walk to the surface, the cheer, the
// disappointment, the tearing up (one of the amount used, the body looking at the target while it faces it and plays
// the transition), the search for the nearest laid node and the short wait after an interruption.
void entityStrategyPinataAnimalIdPestRemoveSurface_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  entityStrategyPinataAnimalPestRemoveSurface_s& surface = strategy->_pestRemoveSurface;
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateWalk:
      meBeginApproach(strategy);
      return;
    case kStateCheer:
      AddCheerGoals(mind);
      return;
    case kStateGiveUp:
      AddDisappointGoals(mind);
      return;
    case kStateTearUp:
      --surface.attemptsRemaining;
      reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->targetPosition = surface.targetNodeWp;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &surface.targetNodeWp, 0);
      AddTransitionThenStand(mind, kTransitionRemoveSurface);
      return;
    case kStateFindSurface: {
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      avatar::avatarInst_s* self = Actor(strategy);
      ml::mlVec pos;
      avatar::avatarPosGet(self, &pos);
      scene::sceneAStarListGetNearestNodePos(app::appSceneGetAStar(self->scene), surface.targetSurfaceNodeList, &pos, &surface.targetNodeWp);
      return;
    }
    case kStateInterrupted:
      AddWaitGoal(mind, kWaitMinSeconds, kWaitMaxSeconds);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8247D538, entityStrategyPinataAnimalIdPestRemoveSurface_meSetSubState);

}  // namespace detip::native::entity
