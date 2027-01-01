// entity_strategy_pinata_animal_id_parentismating, native: the ParentIsMating strategy: a baby waits while its parent
// mates. The strategies' parameter lookup (82473850) sits here, before it in link order.

#include <cmath>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/astar/astar.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_body_space.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

// The sub states.
constexpr int32_t kSubStateDone = 56;
constexpr int32_t kSubStateGotoParent = 59;
constexpr int32_t kSubStateInvestigate = 89;
constexpr int32_t kSubStateLoiter = 99;
constexpr int32_t kSubStateWait = 151;
constexpr int32_t kSubStateGotoParentSlowly = 162;

constexpr uint32_t kInterruptsToParent = 0x10002000;  // the interrupts that send the baby back to its parent
constexpr uint32_t kInterruptsIgnored = 0x10080000;   // handled and dropped

constexpr float kTurnSeconds = 5.0f;            // 0x820E6E90
constexpr float kGotoParentUrgency = 2.0f;      // 0x820E6F80
constexpr float kGotoParentSlowUrgency = 1.0f;  // 0x8215C734
constexpr float kFarUrgency = 1.0f;             // 0x8215C734

constexpr uint32_t kRegionGarden = 3;   // gardenRegionId_Garden
constexpr uint32_t kGrabFlags = 16;
constexpr uint32_t kMoveFlyOrWalk = 3;

int32_t SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t subState) {
  return entityStrategyPinataAnimalIdParentIsMating_meSetSubState(strategy, subState);
}

// The goals of a baby waiting near something: stand, look disappointed, stand.
void AddDisappointedGoals(actor::actorMindInst_s* mind) {
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  AddTransitionGoal(mind, kTransitionDisappoint);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}

// The move context the baby's moves are made from: walk or run at the urgency, no radius threshold, finishing when
// stationary, to a safe destination, obeying the no fly period and starting from a run; decelerating and starting
// quickly as asked.
entityStrategyPinataAnimalMoveContext_s MoveContext(entityStrategyPinataAnimalInst_s* strategy, float urgency, uint32_t decel, uint32_t startMovingQuickly) {
  entityStrategyPinataAnimalMoveContext_s context{};
  context.animalStrategy = strategy;
  context.moveMask = kMoveFlyOrWalk;
  context.urgency = urgency;
  context.decel = decel;
  context.radiusThreshold = -1.0f;  // 0x820F5ABC
  context.startMovingQuickly = startMovingQuickly;
  context.finishWhenStationary = 1;
  context.makeDestinationSafe = 1;
  context.selectPointGrabFlags = 1;
  context.obeyNoFlyPeriod = 1;
  context.startFromRun = 1;
  return context;
}

// meSetupInvestigate(strategy): the baby turns to its parent for 5 seconds, pops its state, plays the investigate
// transition and stands; without a parent it is done.
void meSetupInvestigate(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* parent = strategy->_parent.currentParent;
  if (parent == nullptr) {
    SetSubState(strategy, kSubStateDone);
    return;
  }
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  ml::mlVec pos;
  avatar::avatarPosGet(parent, &pos);
  auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint));
  AddTransitionGoal(mind, kTransitionPopState);
  turn->extra.tolerance = kTurnSeconds;
  turn->extra.targetPosition = pos;
  AddTransitionGoal(mind, kTransitionInvestigate);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}
DETIP_NATIVE(sub_824741D0, meSetupInvestigate);

// meSetupMoveToPositionFarFromAvatar(strategy, avatar): the animal heads for a random free astar node of the garden
// region, out of the third of them farthest from `avatar` (the nodes sorted by distance from it), at urgency 1 without
// decelerating. 1 when a move started, 0 when no free node was found.
int32_t meSetupMoveToPositionFarFromAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  actor::actorBodyInst_s* body = ActorBody(actor);
  app::appScene_s* gardenScene = garden::gardenMainGetScene(JuiceOf(actor)->garden);
  astar::aStarInst_s* pathSearch = scene::scenePathObjectGetAStarInstance(actor->_pathObject.pathObject);
  garden::gardenMain_s* garden = scene::scenePinataGetGarden(scene);
  const scene::sceneRegion_s* gardenRegion = nullptr;
  const ds::dsList2_s* regions = scene::appSceneGetRegionList(gardenScene);
  for (const uint8_t* region = regions->base; region < static_cast<const uint8_t*>(regions->top); region += regions->blockSize) {
    if (scene::sceneRegionGetRegionId(reinterpret_cast<const scene::sceneRegion_s*>(region)) == kRegionGarden) {
      gardenRegion = reinterpret_cast<const scene::sceneRegion_s*>(region);
      break;
    }
  }

  const float standSpace = pinataactor::StandSpace(body);

  ml::mlVec avatarPos;
  ml::mlVec actorPos;
  avatar::avatarPosGet(avatar, &avatarPos);
  avatar::avatarPosGet(actor, &actorPos);
  const float halfWidth = static_cast<float>(garden::gardenMainGetHalfWidth(garden));
  const astar::aStarSurfaceTable_s* surfaceTable = &pathSearch->surfaces;
  astar::aStarNodeList_s* nodes = scene::sceneAStarListGrabUnoccupiedNodes(app::appSceneGetAStar(scene), nullptr, &avatarPos, &actorPos, 0.0f, halfWidth, gardenRegion, nullptr, kGrabFlags, 0, standSpace, surfaceTable);
  if (nodes == nullptr || nodes->nodeList.listSize == 0) {
    return 0;
  }

  const astar::aStarData_s* data = pathSearch->data;
  astar::aStarNodeListSortedRelativeTo(nodes, &avatarPos, 0);
  const int32_t third = (static_cast<int32_t>(nodes->nodeList.listSize) - 1) / 3;
  const float random = actor::RandomUnit();
  const float range = static_cast<float>(third);
  const int32_t pick = static_cast<int32_t>(random * range);
  const uint16_t node = *reinterpret_cast<const uint16_t*>(static_cast<const uint8_t*>(nodes->nodeList.base) + static_cast<uint32_t>(pick) * nodes->nodeList.blockSize);
  const ml::mlVec destination = *reinterpret_cast<const ml::mlVec*>(static_cast<const uint8_t*>(data->nodes) + (node >> astar::kNodeListUnitNodeShift) * data->nodeStride);
  entityStrategyPinataAnimalMoveContext_s context = MoveContext(strategy, kFarUrgency, 0, 1);
  meMoveToPosition(&context, &destination);
  ds::dsList2Destruct(&nodes->nodeList);
  gl::glMemFree(nodes);
  return 1;
}
DETIP_NATIVE(sub_82474558, meSetupMoveToPositionFarFromAvatar);

// meSetupWait(strategy): the baby moves away from its parent and waits there disappointed; done when it cannot.
void meSetupWait(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* parent = strategy->_parent.currentParent;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (parent == nullptr || meSetupMoveToPositionFarFromAvatar(strategy, parent) == 0) {
    SetSubState(strategy, kSubStateDone);
    return;
  }
  AddDisappointedGoals(ActorMind(actor));
}
DETIP_NATIVE(sub_824742C8, meSetupWait);

// meSetupLoiter(strategy): the baby moves away from its parent's home (kept as the current target) and waits there
// disappointed; done when it cannot.
void meSetupLoiter(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* parent = strategy->_parent.currentParent;
  if (parent == nullptr) {
    SetSubState(strategy, kSubStateDone);
    return;
  }
  avatar::avatarInst_s* home = support::supportPinataMsg_Send_GetTargetHome(parent);
  strategy->_now.target = home;
  if (meSetupMoveToPositionFarFromAvatar(strategy, home) == 0) {
    SetSubState(strategy, kSubStateDone);
    return;
  }
  AddDisappointedGoals(ActorMind(Actor(strategy)));
}
DETIP_NATIVE(sub_82474398, meSetupLoiter);

// meSetupGotoParent(strategy, urgency): the baby stands quickly and walks to its parent at the urgency; done without
// a parent.
void meSetupGotoParent(entityStrategyPinataAnimalInst_s* strategy, float urgency) {
  if (strategy->_parent.currentParent == nullptr) {
    SetSubState(strategy, kSubStateDone);
    return;
  }
  AddGoal(ActorMind(Actor(strategy)), actor::actorMindGoalId_GetStandingQuick);
  entityStrategyPinataAnimalMoveContext_s context = MoveContext(strategy, urgency, 1, 0);
  entityStrategyPinataAnimalMoveToActorX(&context, strategy->_parent.currentParent);
}
DETIP_NATIVE(sub_82474480, meSetupGotoParent);

}  // namespace

// entityStrategyPinataAnimalIdParamsGet(strategy, id): the parameters of the strategy id's entry in the main selector's
// table. Without one the original reads guest address 0; natively there is nothing there, so it is null.
const entityStrategyPinataAnimalIdParams_s* entityStrategyPinataAnimalIdParamsGet(entityStrategyPinataAnimalInst_s* strategy, uint32_t id) {
  const uint32_t count = strategy->_selector.count;
  entityStrategyPinataSelectorEntry_s* entries = strategy->_selector.table;
  for (uint32_t index = 0; index < count; ++index) {
    if (entries[index].id == static_cast<int32_t>(id)) {
      return entries[index].params;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82473850, entityStrategyPinataAnimalIdParamsGet);

// entityStrategyPinataAnimalIdParentIsMatingCanDo(strategy): 1 while the parent mates in a home the baby can reach (its
// parent's home), else 0.
float entityStrategyPinataAnimalIdParentIsMatingCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  if (entityStrategyPinataAnimalParentIsMating(strategy) != 0 && support::supportPinataMsg_Send_GetTargetHome(strategy->_parent.currentParent) != nullptr) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_824738A0, entityStrategyPinataAnimalIdParentIsMatingCanDo);

// entityStrategyPinataAnimalIdParentIsMatingRelease(strategy): the parent no longer kept out of range.
void entityStrategyPinataAnimalIdParentIsMatingRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_parent.disableVoidTick = 0;
}
DETIP_NATIVE(sub_82473980, entityStrategyPinataAnimalIdParentIsMatingRelease);

// entityStrategyPinataAnimalIdParentIsMatingInit(strategy): the baby stands quickly, the parent is kept even out of
// range and the baby goes to it (sub state 59).
void entityStrategyPinataAnimalIdParentIsMatingInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
  strategy->_parent.disableVoidTick = 1;
  entityStrategyPinataAnimalIdParentIsMating_meSetSubState(strategy, kSubStateGotoParent);
}
DETIP_NATIVE(sub_82473908, entityStrategyPinataAnimalIdParentIsMatingInit);

// entityStrategyPinataAnimalIdParentIsMatingTick(strategy): unless an interrupt was handled, the baby gives up once its
// parent neither mates nor is at home or has no home; otherwise it follows its sub state: going to the parent,
// investigating, loitering about the home and waiting, each ending in the next, and back to the parent once the parent
// is with it again.
void entityStrategyPinataAnimalIdParentIsMatingTick(entityStrategyPinataAnimalInst_s* strategy) {
  if (entityStrategyPinataAnimalIdParentIsMating_meHandleInterrupt(strategy) != 0) {
    return;
  }
  const bool parentBusy = entityStrategyPinataAnimalParentIsMating(strategy) != 0 || entityStrategyPinataAnimalParentIsAtHome(strategy) != 0;
  if (!parentBusy || support::supportPinataMsg_Send_GetTargetHome(strategy->_parent.currentParent) == nullptr) {
    SetSubState(strategy, kSubStateDone);
    return;
  }
  // Retail quirk: the move's result is read even when the move tick never wrote it (the original's frame word; here
  // it starts at 0).
  uint32_t failed = 0;
  const auto moveEnded = [&] { return entityStrategyPinataAnimalMoveTickX(strategy, &failed) != 0; };
  const auto giveUpIfFailed = [&] {
    if (failed == 0) {
      SetSubState(strategy, kSubStateDone);
    }
  };
  switch (strategy->subState) {
    case kSubStateGotoParent:
      if (!moveEnded()) {
        giveUpIfFailed();
      } else {
        SetSubState(strategy, entityStrategyPinataAnimalParentIsWithBaby(strategy) != 0 ? kSubStateGotoParent : kSubStateWait);
      }
      break;
    case kSubStateInvestigate:
      if (GoalListEmpty(ActorMind(Actor(strategy)))) {
        SetSubState(strategy, kSubStateWait);
      }
      break;
    case kSubStateLoiter: {
      actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
      if (moveEnded() && GoalListEmpty(mind)) {
        SetSubState(strategy, kSubStateLoiter);
      } else {
        giveUpIfFailed();
      }
      break;
    }
    case kSubStateWait: {
      actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
      if (moveEnded() && GoalListEmpty(mind)) {
        SetSubState(strategy, kSubStateWait);
      } else {
        giveUpIfFailed();
      }
      if (entityStrategyPinataAnimalParentIsWithBaby(strategy) != 0) {
        SetSubState(strategy, kSubStateGotoParent);
      }
      break;
    }
    case kSubStateGotoParentSlowly:
      if (moveEnded()) {
        SetSubState(strategy, kSubStateInvestigate);
      } else {
        giveUpIfFailed();
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82473990, entityStrategyPinataAnimalIdParentIsMatingTick);

// entityStrategyPinataAnimalIdParentIsMating_meHandleInterrupt(strategy): 1 when an interrupt moved the baby on.
// Investigating, waiting or going slowly, an interrupt of 0x10002000 sends it back to its parent; going to the parent
// or after that, a parent at home with a home sends it loitering. Those interrupts and 0x10080000 are then handled.
int32_t entityStrategyPinataAnimalIdParentIsMating_meHandleInterrupt(entityStrategyPinataAnimalInst_s* strategy) {
  int32_t handled = 0;
  const int32_t subState = strategy->subState;
  const bool interruptible = subState == kSubStateInvestigate || subState == kSubStateWait || subState == kSubStateGotoParentSlowly;
  if (interruptible || subState == kSubStateGotoParent) {
    if (interruptible && entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptsToParent) != 0) {
      handled = SetSubState(strategy, kSubStateGotoParent) == 0 ? 1 : 0;
    }
    if (entityStrategyPinataAnimalParentIsAtHome(strategy) != 0 && support::supportPinataMsg_Send_GetTargetHome(strategy->_parent.currentParent) != nullptr) {
      handled = SetSubState(strategy, kSubStateLoiter) == 0 ? 1 : 0;
    }
  }
  entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptsToParent);
  entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptsIgnored);
  return handled;
}
DETIP_NATIVE(sub_82473CE0, entityStrategyPinataAnimalIdParentIsMating_meHandleInterrupt);

// entityStrategyPinataAnimalIdParentIsMating_meSetSubState(strategy, subState): the sub state set up. Done picks
// something else to do (0); every other state 1.
int32_t entityStrategyPinataAnimalIdParentIsMating_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t subState) {
  strategy->subState = subState;
  switch (subState) {
    case kSubStateDone:
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      return 0;
    case kSubStateGotoParent:
      meSetupGotoParent(strategy, kGotoParentUrgency);
      break;
    case kSubStateInvestigate:
      meSetupInvestigate(strategy);
      break;
    case kSubStateLoiter:
      meSetupLoiter(strategy);
      break;
    case kSubStateWait:
      meSetupWait(strategy);
      break;
    case kSubStateGotoParentSlowly:
      meSetupGotoParent(strategy, kGotoParentSlowUrgency);
      break;
    default:
      break;
  }
  return 1;
}
DETIP_NATIVE(sub_82473F60, entityStrategyPinataAnimalIdParentIsMating_meSetSubState);

}  // namespace detip::native::entity
