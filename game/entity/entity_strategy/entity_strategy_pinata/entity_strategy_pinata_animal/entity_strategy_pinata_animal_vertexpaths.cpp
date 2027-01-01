// entity_strategy_pinata_animal_vertexpaths, native: animals on the vertex paths that lead into the garden (visitors
// walking up to an entry point): turning around in the middle of a path, the sub states of the approach, and getting
// on a path (stage 1
// game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_vertexpaths.cpp).

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/app/app_access.h"
#include "game/entity/entity_strategy/entity_strategy_support_move.h"
#include "game/pinatabg/pinatabg.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_pinata_target_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::move;

namespace {

// The sub states of the walk in and out and of the approach.
constexpr int32_t kStateWalkIn = 27;
constexpr int32_t kStateWalkOut = 28;
constexpr uint32_t kStateApproachIn = 144;
constexpr uint32_t kStateApproachOut = 145;
constexpr uint32_t kStateAtEntry = 146;
constexpr uint32_t kStateLeave = 147;
constexpr uint32_t kStateWaitAtEntry = 148;
constexpr uint32_t kStateLeaveOnFoot = 149;
constexpr uint32_t kStateFlyAway = 57;

constexpr float kWaitForPathForever = -1.0f;  // 0x820F5ABC
constexpr float kWaitShortest = 5.0f;         // 0x820E6E90
constexpr float kWaitLongest = 15.0f;         // 0x82109684

// The kinds of path an animal gets on: climbing down or up (the stats' walk path size as the target sizes, mask 32
// down and 16 up), flying (the climb size, mask 8) and the others (the fly path size, mask 128 first when the stats
// let the animal perch, else 1024).
constexpr uint32_t kPathClimbDown = 0;
constexpr uint32_t kPathFly = 2;
constexpr uint32_t kPathClimbUp = 3;

// The target a handle holds (its object), null without one.
scene::scenePinataTargetUnion_s* HandleTarget(ds::dsHandleUnit_s* handle) {
  return handle != nullptr ? static_cast<scene::scenePinataTargetUnion_s*>(static_cast<void*>(handle->object)) : nullptr;
}

// A path's target handle found by supportPinataTargetFindNearestInGroup.
ds::dsHandleUnit_s* FindNearest(const Ptr<ds::dsHandleUnit_s>* group, avatar::avatarInst_s* actor, uint32_t targets, uint32_t mask) {
  Ptr<ds::dsHandleUnit_s> result = nullptr;
  return *support::supportPinataTargetFindNearestInGroup(&result, group, actor, nullptr, targets, mask, 0u, 1);
}

// The handle's target is there and available for the target sizes.
bool TargetAvailable(ds::dsHandleUnit_s* handle, uint32_t targets) {
  return handle != nullptr && HandleTarget(handle) != nullptr && scene::scenePinataTargetIsAvailableEx(HandleTarget(handle), static_cast<int32_t>(targets)) != 0;
}

// The path goals: the path target set (through the handle kept at handleField), a wait for the path in the direction
// given unless none is, and the path transition.
void AddPathGoals(actor::actorMindInst_s* mind, Ptr<ds::dsHandleUnit_s>* handleField, ds::dsHandleUnit_s* handle, bool wait, uint32_t inward) {
  *handleField = handle;
  support::supportPinataActorMindGoalAdd_SetPathTarget(mind, handleField);
  if (wait) {
    support::supportPinataActorMindGoalAdd_WaitForPathX(mind, inward, kWaitForPathForever);
  }
  AddTransitionGoal(mind, kTransitionPath);
}

// The paths' targets: the target group of the scene's first background (its +3716), whose model holds the paths.
ds::dsHandleUnit_s* PathGroup(avatar::avatarInst_s* background) {
  return pinatabg::PinataBgOf(background)->targetGroup;
}

// The position at the path's other end nearest the actor, copied to out. Retail quirk: without a target there the
// original reads the position at guest address 8; here out is left as it is.
void OtherEndPos(app::appScene_s* scene, ds::dsHandleUnit_s* handle, ds::dsHandleUnit_s* group, avatar::avatarInst_s* actor, mlVec* out) {
  const Ptr<ds::dsHandleUnit_s> previous = handle;
  const Ptr<ds::dsHandleUnit_s> groupField = group;
  Ptr<ds::dsHandleUnit_s> result = nullptr;
  support::supportPinataTargetFindTargetAtOtherEndOfPathNearestToActor(&result, app::appSceneGetFirstBackground(scene), &groupField, &previous, actor, 0u);
  scene::scenePinataTargetUnion_s* target = HandleTarget(result);
  if (target != nullptr) {
    *out = target->target.pos;
  }
}

// The actors on a branch and how many there are, 0 without a list.
uint32_t OccupantCount(const avatar::avatarVertexPathBranch_s* branch) {
  const ds::dsList_s* occupants = branch->occupiedList;
  return occupants != nullptr ? occupants->listSize : 0u;
}

// A ClimbAround goal with both its directions set to value and its stop times 0.
void AddPathGoal(actor::actorMindInst_s* mind, int32_t value) {
  auto* goal = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
  goal->extra.direction = value;
  goal->extra.postEscapeDirection = value;
  goal->extra.stopMinTime = 0.0f;
  goal->extra.stopMaxTime = 0.0f;
}

}  // namespace

// entityStrategyPinataAnimalVertexPathCheckCanTurnAroundMidPath(strategy): 1 when the animal's branch has occupants and
// every other one that is not ahead of it walks the same way it would after turning, else 0.
int32_t entityStrategyPinataAnimalVertexPathCheckCanTurnAroundMidPath(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarVertexPathBranch_s* branch = avatar::avatarVertexPathGetCurrentBranchForActor(actor);
  const int32_t count = static_cast<int32_t>(OccupantCount(branch));
  if (count == 0) {
    return 0;
  }
  int32_t can = 1;
  if (count <= 1) {
    return can;
  }
  const ds::dsList_s* occupants = branch->occupiedList;
  auto* list = occupants != nullptr ? reinterpret_cast<Ptr<avatar::avatarInst_s>*>(static_cast<uint8_t*>(occupants->base)) : nullptr;
  const int32_t listed = occupants != nullptr ? static_cast<int32_t>(occupants->listSize) : 0;
  const int32_t direction = branch->currentDirection;
  for (int32_t i = 0; i < listed && can != 0; ++i) {
    avatar::avatarInst_s* other = list[i];
    if (other == actor || avatar::avatarVertexPathBranchIsOccupantAheadOfActor(branch, actor, other) != 0) {
      continue;
    }
    const int32_t state = ActorStrategy(list[i])->subState;
    if (direction == 0) {
      can = (state == kStateWalkIn || state == static_cast<int32_t>(kStateApproachIn)) ? 1 : 0;
    } else if (direction == 1) {
      can = (state == kStateWalkOut || state == static_cast<int32_t>(kStateApproachOut)) ? 1 : 0;
    } else {
      can = 0;
    }
  }
  return can;
}
DETIP_NATIVE(sub_824B3928, entityStrategyPinataAnimalVertexPathCheckCanTurnAroundMidPath);

// entityStrategyPinataAnimalVertexPathTurnAroundMidPath(strategy): the animal's next node and its path's current node
// swapped (the path's kept when the swap leaves none), the branch's direction flipped for a lone occupant (else it is
// closed to new occupants), the walk in or walk out sub state, and the branch's direction updated. Retail quirk: with
// an empty path list the swap reads and writes guest address 4; here it swaps with a blank path.
void entityStrategyPinataAnimalVertexPathTurnAroundMidPath(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarVertexPathBranch_s* branch = avatar::avatarVertexPathGetCurrentBranchForActor(actor);
  const int32_t direction = branch->currentDirection;
  const int32_t count = static_cast<int32_t>(OccupantCount(branch));
  auto* body = reinterpret_cast<entityBodyPinataInst_s*>(ActorBody(actor));
  ds::dsList2_s& paths = body->pathList;
  entityBodyPinataPath_s blank{};
  entityBodyPinataPath_s* last = &blank;
  if (static_cast<uint8_t*>(paths.top) != static_cast<uint8_t*>(paths.base)) {
    last = reinterpret_cast<entityBodyPinataPath_s*>(static_cast<uint8_t*>(paths.top) - paths.blockSize);
  }
  entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  const int32_t current = movement.nextNodeIdx;
  movement.nextNodeIdx = last->currentNodeIdx;
  last->currentNodeIdx = current;
  movement.prevNodeIdx[0] = current;
  movement.prevNodeIdx[1] = current;
  const int32_t swapped = movement.nextNodeIdx;
  if (swapped == -1) {
    movement.nextNodeIdx = last->currentNodeIdx;
  }
  int32_t state = kStateWalkIn;
  if (direction == 0) {
    if (count == 1) {
      branch->currentDirection = 1;
    } else {
      branch->allowNewOccupants = 0;
    }
  } else {
    if (count == 1) {
      branch->currentDirection = 0;
    } else {
      branch->allowNewOccupants = 0;
    }
    state = kStateWalkOut;
  }
  strategy->subState = state;
  avatar::avatarVertexPathBranchUpdateDirection(branch);
}
DETIP_NATIVE(sub_824B3A38, entityStrategyPinataAnimalVertexPathTurnAroundMidPath);

// entityStrategyPinataAnimalVertexPathsTickApproach(strategy, state): the approach sub state and its goals: walk in or
// out along the path, the approach at the entry cleared, or a wait of 5 to 15 seconds there.
void entityStrategyPinataAnimalVertexPathsTickApproach(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(state);
  switch (state) {
    case kStateApproachIn:
      AddPathGoal(mind, 1);
      return;
    case kStateApproachOut:
    case kStateLeave:
      AddPathGoal(mind, 0);
      return;
    case kStateAtEntry: {
      uint32_t* approach = pinataactor::PinataBodyOf(ActorBody(actor))->lastGoodHitResolverHeightIsValid;
      approach[0] = 0;
      approach[1] = 0;
      approach[2] = 0;
      return;
    }
    case kStateWaitAtEntry:
      AddWaitGoal(mind, kWaitShortest, kWaitLongest);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824B3B20, entityStrategyPinataAnimalVertexPathsTickApproach);

// entityStrategyPinataAnimalVertexPathsInitApproach(strategy): the approach ticked by its sub state once the goals ran
// out: walking in or out waits for the path and walks the next stretch while there is path ahead, else the animal is
// at the entry; leaving goes on to perching (148) or leaving on foot (149); a perch walks the last stretch out and
// flies away (57); leaving on foot is at the entry once it is off the path and stopped.
void entityStrategyPinataAnimalVertexPathsInitApproach(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t state = static_cast<uint32_t>(strategy->subState);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const bool goalsDone = GoalListEmpty(mind);
  switch (state) {
    case kStateApproachIn:
    case kStateApproachOut: {
      if (!goalsDone) {
        return;
      }
      if (ActorBodyFlags(actor)[kFlagOnPathAhead] == 0) {
        entityStrategyPinataAnimalVertexPathsTickApproach(strategy, kStateAtEntry);
        return;
      }
      const uint32_t inward = state == kStateApproachIn ? 1u : 0u;
      support::supportPinataActorMindGoalAdd_WaitForPathX(mind, inward, kWaitForPathForever);
      AddTransitionGoal(mind, kTransitionPath);
      AddPathGoal(mind, static_cast<int32_t>(inward));
      return;
    }
    case kStateLeave:
      if (goalsDone) {
        entityStrategyPinataAnimalVertexPathsTickApproach(strategy, ActorBodyFlags(actor)[kFlagWantsToPerch] != 0 ? kStateWaitAtEntry : kStateLeaveOnFoot);
      }
      return;
    case kStateWaitAtEntry:
      if (goalsDone) {
        AddTransitionGoal(mind, kTransitionPath);
        AddPathGoal(mind, 0);
        entityStrategyPinataAnimalVertexPathsTickApproach(strategy, kStateFlyAway);
      }
      return;
    case kStateLeaveOnFoot: {
      const uint8_t* flags = ActorBodyFlags(actor);
      if (flags[kFlagOnPath] == 0 && flags[kFlagMoving] == 0) {
        entityStrategyPinataAnimalVertexPathsTickApproach(strategy, kStateAtEntry);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824B3760, entityStrategyPinataAnimalVertexPathsInitApproach);

// entityStrategyPinataAnimalVertexPathsGetOnNearest(strategy, kind, unused, out): the animal gets on the nearest path
// of the kind in its garden's path group: the nearest climbing target (a climber already on a path put at the target),
// flying target or other target. Its mind gets the path target, a wait for the path (climbing up inward; none for the
// other paths) and the path transition; out (when given) gets the position at the path's other end nearest the animal.
// 1 when it got on, 0 when there is no such path or its target is not available.
int32_t entityStrategyPinataAnimalVertexPathsGetOnNearest(entityStrategyPinataAnimalInst_s* strategy, uint32_t kind, uint32_t unused, ml::mlVec* out) {
  (void)unused;
  avatar::avatarInst_s* actor = Actor(strategy);
  const stats::statsActorAnimal_s* stats = ActorStats(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  app::appScene_s* scene = actor->scene;
  avatar::avatarInst_s* background = app::appSceneGetFirstBackground(scene);
  if (background == nullptr) {
    return 0;
  }
  ds::dsHandleUnit_s* group = PathGroup(background);
  if (group == nullptr) {
    return 0;
  }
  Ptr<ds::dsHandleUnit_s> groupField = group;
  ds::dsHandleUnit_s* found;
  const stats::statsActorMovement_s& movement = stats->actorCommon.movement;
  if (kind == kPathClimbUp || kind == kPathClimbDown) {
    const uint32_t targets = static_cast<uint32_t>(movement.db.walk.pathSize);
    found = FindNearest(&groupField, actor, targets, kind == kPathClimbDown ? 32u : 16u);
    if (!TargetAvailable(found, targets)) {
      return 0;
    }
    if (ActorBodyFlags(actor)[kFlagOnPathAhead] != 0) {
      actor::actorPosSet(actor, &HandleTarget(found)->target.pos);
    }
    AddPathGoals(mind, &groupField, found, true, kind == kPathClimbUp ? 1u : 0u);
  } else if (kind == kPathFly) {
    const uint32_t targets = static_cast<uint32_t>(movement.db.climb.climbSize);
    found = FindNearest(&groupField, actor, targets, 8u);
    if (!TargetAvailable(found, targets)) {
      return 0;
    }
    AddPathGoals(mind, &groupField, found, true, 0u);
  } else {
    const int32_t first = movement.db.fly.canPerch;
    const uint32_t targets = static_cast<uint32_t>(movement.db.fly.pathSize);
    found = nullptr;
    if (first != 0) {
      found = FindNearest(&groupField, actor, targets, 128u);
    }
    if (found == nullptr) {
      groupField = group;
      found = FindNearest(&groupField, actor, targets, 1024u);
    }
    if (!TargetAvailable(found, targets)) {
      return 0;
    }
    AddPathGoals(mind, &groupField, found, false, 0u);
  }
  if (out != nullptr) {
    OtherEndPos(scene, found, group, actor, out);
  }
  return 1;
}
DETIP_NATIVE(sub_824B31E8, entityStrategyPinataAnimalVertexPathsGetOnNearest);

// entityStrategyPinataAnimalVertexPathsGetOnSpecific(strategy, handle, kind, outward, out): as GetOnNearest, on the
// path whose target handle is at handle: climbing paths wait inward when going down the way in (or up the way out),
// flying ones the same way, the others not at all. 1 when it got on.
int32_t entityStrategyPinataAnimalVertexPathsGetOnSpecific(entityStrategyPinataAnimalInst_s* strategy, ds::dsHandleUnit_s* const* handle, uint32_t kind, uint32_t outward, ml::mlVec* out) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const stats::statsActorAnimal_s* stats = ActorStats(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  app::appScene_s* scene = actor->scene;
  const stats::statsActorMovement_s& movement = stats->actorCommon.movement;
  uint32_t inward = outward == 0 ? 1u : 0u;
  if (kind == kPathClimbUp) {
    inward = outward == 0 ? 0u : 1u;
  }
  ds::dsHandleUnit_s* target = *handle;
  Ptr<ds::dsHandleUnit_s> handleField = nullptr;
  if (kind == kPathClimbUp || kind == kPathClimbDown) {
    if (!TargetAvailable(target, static_cast<uint32_t>(movement.db.walk.pathSize))) {
      return 0;
    }
    if (ActorBodyFlags(actor)[kFlagOnPathAhead] != 0) {
      actor::actorPosSet(actor, &HandleTarget(target)->target.pos);
    }
    AddPathGoals(mind, &handleField, *handle, true, inward);
  } else if (kind == kPathFly) {
    if (!TargetAvailable(target, static_cast<uint32_t>(movement.db.climb.climbSize))) {
      return 0;
    }
    AddPathGoals(mind, &handleField, target, true, inward);
  } else {
    if (!TargetAvailable(target, static_cast<uint32_t>(movement.db.fly.pathSize))) {
      return 0;
    }
    AddPathGoals(mind, &handleField, target, false, 0u);
  }
  if (out != nullptr) {
    OtherEndPos(scene, *handle, PathGroup(app::appSceneGetFirstBackground(scene)), actor, out);
  }
  return 1;
}
DETIP_NATIVE(sub_824B34E8, entityStrategyPinataAnimalVertexPathsGetOnSpecific);

}  // namespace detip::native::entity
