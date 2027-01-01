// entity_strategy_pinata_animal_id_dastardostrickseedos, native: the DastardosTrickSeedos strategy: Dastardos knocks at
// Seedos' door, hides, and laughs at him.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_pinata_target_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kStateWalk = 3;
constexpr uint32_t kStateEnd = 43;
constexpr uint32_t kStateLaugh = 70;
constexpr uint32_t kStateWaitTimer = 71;
constexpr uint32_t kStateAfterTimer = 72;
constexpr uint32_t kStateLeave = 95;
constexpr uint32_t kStateTrick = 166;

constexpr uint32_t kTargetTypeHidingPlace = 32;  // the target type of the hiding places on path 1
constexpr uint32_t kHidingPath = 1;

// The scene timer the trick waits for (the guest's 0x82BF7DE0, 4 seconds to start with), counted down by
// sceneTimerCountDown.
float s_trickTimer = 4.0f;

// The handle of the hiding place nearest the actor (the target group's target of type 32 on path 1), with the group's
// handle taken first.
ds::dsHandleUnit_s* FindHidingPlace(avatar::avatarInst_s* actor, Ptr<ds::dsHandleUnit_s>& group, Ptr<ds::dsHandleUnit_s>& out) {
  group = support::supportPinataMsg_Send_GetTargetGroup(nullptr);
  return *support::supportPinataTargetFindNearestInGroupWithPathId(&out, &group, actor, 0, kTargetTypeHidingPlace, kHidingPath, 0);
}

// Dastardos follows the path to the hiding place: the path target set, the path transition and the climb around goal
// with its directions.
void FollowPathToHidingPlace(avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, int32_t direction) {
  Ptr<ds::dsHandleUnit_s> group = nullptr;
  Ptr<ds::dsHandleUnit_s> out = nullptr;
  group = FindHidingPlace(actor, group, out);
  support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &group);
  AddTransitionGoal(mind, kTransitionPath);
  auto* path = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
  path->extra.direction = direction;
  path->extra.postEscapeDirection = direction;
  path->extra.stopMinTime = 0.0f;  // 0x8215C724
  path->extra.stopMaxTime = 0.0f;
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosTrickSeedosInit(strategy): the strategy starts in sub state 3; Dastardos is no
// longer a resident meanwhile.
void entityStrategyPinataAnimalIdDastardosTrickSeedosInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalIdDastardosTrickSeedos_meSetSubState(strategy, kStateWalk);
  support::supportPinataMsg_Send_SetResident(actor, 0, 1);
}
DETIP_NATIVE(sub_8244ADB8, entityStrategyPinataAnimalIdDastardosTrickSeedosInit);

// entityStrategyPinataAnimalIdDastardosTrickSeedosRelease(strategy): the sub state cleared, Dastardos a resident again.
void entityStrategyPinataAnimalIdDastardosTrickSeedosRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = 0;
  support::supportPinataMsg_Send_SetResident(Actor(strategy), 1, 1);
}
DETIP_NATIVE(sub_8244ADF8, entityStrategyPinataAnimalIdDastardosTrickSeedosRelease);

// entityStrategyPinataAnimalIdDastardosTrickSeedosTick(strategy): the walk (3) ends with the trick (166) once his
// goals are done, or hands back to his scene control (Dastardos does something) when it failed, as the end (43) does;
// then 70 waits for the goals, 71 for the trick timer on the scene's clock, 72 and 95 for the goals again, each going
// on to the next.
void entityStrategyPinataAnimalIdDastardosTrickSeedosTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  const auto goalsDone = [actor] { return GoalListEmpty(ActorMind(actor)); };
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateWalk: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached == 0) {
        scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
      } else if (goalsDone()) {
        entityStrategyPinataAnimalIdDastardosTrickSeedos_meSetSubState(strategy, kStateTrick);
      }
      return;
    }
    case kStateEnd:
      scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
      return;
    case kStateLaugh:
      if (goalsDone()) {
        entityStrategyPinataAnimalIdDastardosTrickSeedos_meSetSubState(strategy, kStateWaitTimer);
      }
      return;
    case kStateWaitTimer:
      if (scene::sceneTimerCountDown(app::appSceneGetTime(scene), &s_trickTimer) != 0) {
        entityStrategyPinataAnimalIdDastardosTrickSeedos_meSetSubState(strategy, kStateAfterTimer);
      }
      return;
    case kStateAfterTimer:
      if (goalsDone()) {
        entityStrategyPinataAnimalIdDastardosTrickSeedos_meSetSubState(strategy, kStateLeave);
      }
      return;
    case kStateLeave:
      if (goalsDone()) {
        entityStrategyPinataAnimalIdDastardosTrickSeedos_meSetSubState(strategy, kStateEnd);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8244AE18, entityStrategyPinataAnimalIdDastardosTrickSeedosTick);

// entityStrategyPinataAnimalIdDastardosTrickSeedos_meSetSubState(strategy, subState): the walk (3) heads for a safe
// spot near the hiding place (43 without one); the trick (166) follows the path to the hiding place; the knock (70)
// knocks and hides; out of hiding (72) he faces where he was and points and laughs; leaving (95) follows the path back
// to the hiding place. Retail quirk: out of hiding faces a position of the original's frame it never fills in this sub
// state (what an earlier call left there); here the origin. Without a hiding place the original reads the point at
// guest address 8; here the origin too.
void entityStrategyPinataAnimalIdDastardosTrickSeedos_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* pathMind = ActorMind(body->actor);
  ml::mlVec pos{};
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateWalk: {
      Ptr<ds::dsHandleUnit_s> group = nullptr;
      Ptr<ds::dsHandleUnit_s> out = nullptr;
      ds::dsHandleUnit_s* handle = FindHidingPlace(actor, group, out);
      const auto* place = handle != nullptr ? static_cast<const scene::scenePinataTarget_s*>(static_cast<void*>(handle->object)) : nullptr;
      const ml::mlVec point = place != nullptr ? place->pos : ml::mlVec{};
      const float size = BodySize(body);
      if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &pos, &point, 1, 0, 1, 0, 0.0f, size) == 0) {
        entityStrategyPinataAnimalIdDastardosTrickSeedos_meSetSubState(strategy, kStateEnd);
        return;
      }
      entityStrategyPinataAnimalMoveContext_s move;
      WalkContext(&move, strategy);
      move.isWillingToCrossBoundaries = 1;
      meMoveToPosition(&move, &pos);
      return;
    }
    case kStateTrick:
      FollowPathToHidingPlace(actor, pathMind, 0);
      return;
    case kStateLaugh: {
      actor::actorMindInst_s* mind = ActorMind(actor);
      actor::actorMindGoalListClear(mind);
      AddTransitionGoal(mind, kTransitionKnockAndHide);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      AddTransitionGoal(mind, kTransitionHiding);
      return;
    }
    case kStateAfterTimer: {
      actor::actorMindInst_s* mind = ActorMind(actor);
      AddTransitionGoal(mind, kTransitionHidingOutOf);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      AddTransitionGoal(mind, kTransitionPointAndLaugh);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    }
    case kStateLeave:
      FollowPathToHidingPlace(actor, pathMind, 1);
      AddWaitForBodyFlag(ActorMind(actor), kBodyFlagIsStanding, 1);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8244B0C8, entityStrategyPinataAnimalIdDastardosTrickSeedos_meSetSubState);

}  // namespace detip::native::entity
