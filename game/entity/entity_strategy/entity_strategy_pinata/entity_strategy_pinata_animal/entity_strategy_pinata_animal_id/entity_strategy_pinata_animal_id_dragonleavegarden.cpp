// entity_strategy_pinata_animal_id_dragonleavegarden, native: the DragonLeaveGarden strategy: the dragon flies off to
// its home's path, follows it out and hides, or comes back in along it.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"
#include "game/pinatabg/pinatabg.h"
#include "game/scene/scene_pinata_target_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

// The dragon's sub states.
constexpr uint32_t kSubStateWarp = 3;         // warped to the start of the path in, then follows it
constexpr uint32_t kSubStateDone = 47;
constexpr uint32_t kSubStateHide = 73;
constexpr uint32_t kSubStatePathOut = 95;
constexpr uint32_t kSubStateFlyOff = 135;

constexpr uint32_t kPathTargetMask = 1024;
constexpr uint32_t kMayaPathId = 105;
constexpr int32_t kStrategyFlyAround = 1099;
constexpr float kFlyHeight = 60.0f;          // 0x821611C0
constexpr float kNoTime = -1.0f;             // 0x820F5ABC

constexpr uint32_t kMsgIsHidden = 570;       // answered whether the dragon hides (73)
constexpr uint32_t kMsgAskWord = 624;        // answered with 0
constexpr uint32_t kMsgComeBack = 682;       // starts it over (3)

// objMsg_e 570 and 624: a word answered.
struct entityMsgAnswer_s {
  obj::objMsg_s header;
  uint32_t answer;  // +0x04
};

// The nearest target of the home's path group with the dragon's Maya path id (of kind `kind`); null for none.
ds::dsHandleUnit_s* FindPathTarget(avatar::avatarInst_s* actor, ds::dsHandleUnit_s* group, uint32_t kind) {
  Ptr<ds::dsHandleUnit_s> handle = group;
  Ptr<ds::dsHandleUnit_s> out = nullptr;
  return *support::supportPinataTargetFindNearestInGroupWithMayaPathId(&out, &handle, actor, 0, kPathTargetMask, kMayaPathId, 0, kind);
}

// The position of a target found. Retail quirk: without a target the original reads the point at guest address 8;
// here it is the origin.
ml::mlVec TargetPosition(ds::dsHandleUnit_s* target) {
  if (target == nullptr) {
    return ml::mlVec{};
  }
  return static_cast<const scene::scenePinataTarget_s*>(static_cast<void*>(target->object))->pos;
}

// The path walked: its target set, the wait for the path, the path transition, then a climb about at the end.
void FollowPath(actor::actorMindInst_s* mind, ds::dsHandleUnit_s* target, uint32_t waitMode, int32_t climb) {
  Ptr<ds::dsHandleUnit_s> handle = target;
  support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &handle);
  support::supportPinataActorMindGoalAdd_WaitForPathX(mind, waitMode, kNoTime);
  AddTransitionGoal(mind, kTransitionPath);
  auto* goal = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
  goal->extra.direction = climb;
  goal->extra.postEscapeDirection = climb;
  goal->extra.stopMinTime = 0.0f;  // 0x8215C724
  goal->extra.stopMaxTime = 0.0f;
}

}  // namespace

// entityStrategyPinataAnimalIdDragonLeaveGardenInit(strategy): the strategy starts in sub state 135.
void entityStrategyPinataAnimalIdDragonLeaveGardenInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdDragonLeaveGarden_meSetSubState(strategy, kSubStateFlyOff);
}
DETIP_NATIVE(sub_824511B0, entityStrategyPinataAnimalIdDragonLeaveGardenInit);

// entityStrategyPinataAnimalIdDragonLeaveGardenTick(strategy): each step's goals done, the next: 135 to 95, 95 to 73,
// 3 to 47.
void entityStrategyPinataAnimalIdDragonLeaveGardenTick(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t subState = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  uint32_t next;
  if (subState == static_cast<int32_t>(kSubStateWarp)) {
    next = kSubStateDone;
  } else if (subState == static_cast<int32_t>(kSubStatePathOut)) {
    next = kSubStateHide;
  } else if (subState == static_cast<int32_t>(kSubStateFlyOff)) {
    next = kSubStatePathOut;
  } else {
    return;
  }
  if (GoalListEmpty(mind)) {
    entityStrategyPinataAnimalIdDragonLeaveGarden_meSetSubState(strategy, next);
  }
}
DETIP_NATIVE(sub_824511B8, entityStrategyPinataAnimalIdDragonLeaveGardenTick);

// entityStrategyPinataAnimalIdDragonLeaveGardenMessage(strategy, msg): 570 is answered with whether the dragon is in
// sub state 73, 624 with 0; 682 starts it over (sub state 3).
void entityStrategyPinataAnimalIdDragonLeaveGardenMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgIsHidden) {
    reinterpret_cast<entityMsgAnswer_s*>(msg)->answer = strategy->subState == static_cast<int32_t>(kSubStateHide) ? 1u : 0u;
  } else if (id == kMsgAskWord) {
    reinterpret_cast<entityMsgAnswer_s*>(msg)->answer = 0;
  } else if (id == kMsgComeBack) {
    entityStrategyPinataAnimalIdDragonLeaveGarden_meSetSubState(strategy, kSubStateWarp);
  }
}
DETIP_NATIVE(sub_82451220, entityStrategyPinataAnimalIdDragonLeaveGardenMessage);

// entityStrategyPinataAnimalIdDragonLeaveGarden_meSetSubState(strategy, subState): the steps of the dragon leaving by
// its home's path (the nearest target with path id 105 of the scene's first background's home path group): flying off
// crosses boundaries, takes off and flies to the path; the path out is followed; hiding plays the hidden transition;
// the warp puts the dragon at the path's start and follows it in; done avoids boundaries again and flies around (else
// does something else).
void entityStrategyPinataAnimalIdDragonLeaveGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  ds::dsHandleUnit_s* group = nullptr;
  avatar::avatarInst_s* home = app::appSceneGetFirstBackground(actor->scene);
  if (home != nullptr) {
    group = pinatabg::PinataBgOf(home)->targetGroup;
  }
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateFlyOff: {
      AdjustSurfaceCosts(mind, 1);
      ds::dsHandleUnit_s* target = FindPathTarget(actor, group, 4);
      const ml::mlVec at = TargetPosition(target);
      actor::actorMindGoalListClear(mind);
      GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
      Ptr<ds::dsHandleUnit_s> handle = target;
      support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &handle);
      auto* destination = GoalAs<actor::actorMindGoal_SetDestinationToPoint_s>(AddGoal(mind, actor::actorMindGoalId_SetDestinationToPoint));
      destination->extra.targetPosition = at;
      destination->extra.disableSafePosCheck = 1;
      support::supportPinataActorMindGoalAdd_FlyToDestinationX(mind, kFlyHeight);
      return;
    }
    case kSubStatePathOut:
      FollowPath(mind, FindPathTarget(actor, group, 4), 1, 1);
      return;
    case kSubStateHide:
      AddTransitionGoal(ActorMind(actor), kTransitionHidden);
      return;
    case kSubStateWarp: {
      ds::dsHandleUnit_s* target = FindPathTarget(actor, group, 2);
      const ml::mlVec at = TargetPosition(target);
      support::supportPinataActorPosWarp(actor, &at);
      FollowPath(mind, target, 0, 0);
      return;
    }
    case kSubStateDone:
      AdjustSurfaceCosts(mind, 0);
      if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyFlyAround, &strategy->_selector) == 0) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82451260, entityStrategyPinataAnimalIdDragonLeaveGarden_meSetSubState);

}  // namespace detip::native::entity
