// entity_strategy_pinata_animal_id_mine, native: the Mine strategy: a miner digs in its mine (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_mine.cpp). The mine is the strategy's current
// target, the one IntendToDo found its next.

#include <cstdint>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

// The sub states, in the order a dig goes.
constexpr int32_t kSubStateGoToMine = 3;       // to the front of the mine
constexpr int32_t kSubStateOpen = 4;           // the mine opens
constexpr int32_t kSubStateCheer = 24;         // out again with the find
constexpr int32_t kSubStateGiveUp = 40;
constexpr int32_t kSubStateComeOut = 43;       // back to the front
constexpr int32_t kSubStateGoIn = 47;          // into the mine
constexpr int32_t kSubStateCloseAndLeave = 66;
constexpr int32_t kSubStateDig = 96;           // the mine closed behind it
constexpr int32_t kSubStateDone = 105;
constexpr int32_t kSubStateInside = 134;
constexpr int32_t kSubStateWaitForDig = 169;

// The mine search: pinata class 19 among the classes at 0x820DA098, with the house block filter.
constexpr int32_t kClassMine = 19;
constexpr scene::scenePinataSearchFlags_s kMineSearchFlags = {0x800, 4, 0};

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, int32_t subState) {
  entityStrategyPinataAnimalIdMine_meSetSubState(strategy, actor, body, static_cast<uint32_t>(subState));
}

// The mine the miner works in.
avatar::avatarInst_s* Mine(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_now.target;
}

}  // namespace

// entityStrategyPinataAnimalIdMineInit(strategy): the digging starts (sub state 3).
void entityStrategyPinataAnimalIdMineInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalIdMine_meSetSubState(strategy, actor, ActorBody(actor), kSubStateGoToMine);
}
DETIP_NATIVE(sub_82471D10, entityStrategyPinataAnimalIdMineInit);

// entityStrategyPinataAnimalIdMineIntendToDo(strategy): 1 when a mine (class 19) the miner may use is found close by,
// kept as the next target; else 0.
float entityStrategyPinataAnimalIdMineIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t mineClass = kClassMine;
  float distance = 0.0f;
  // The original leaves 1 in r10 (the search's unused argument).
  avatar::avatarInst_s* mine = scene::meFindClose(actor->scene, actor, nullptr, 0, scene::meMatchPinataClass, &mineClass, &kMineSearchFlags, 1, 0.0f, &distance, 1, meIsHouseBlockAcceptable, nullptr, nullptr);
  if (mine == nullptr) {
    return 0.0f;
  }
  strategy->_next.target = mine;
  return 1.0f;
}
DETIP_NATIVE(sub_82471C58, entityStrategyPinataAnimalIdMineIntendToDo);

// entityStrategyPinataAnimalIdMineTick(strategy): the miner walks to the mine, waits for it to open, goes in, waits for
// it to be ready, digs until the mine says the dig is over, comes back out to the front, turns the mine off and cheers;
// without a mine it gives up, and once given up or done it picks something else.
void entityStrategyPinataAnimalIdMineTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  uint32_t out = 0;
  switch (strategy->subState) {
    case kSubStateGoToMine:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &out) != 0) {
        SetSubState(strategy, actor, body, Mine(strategy) != nullptr ? kSubStateOpen : kSubStateGiveUp);
      }
      return;
    case kSubStateOpen:
      if (support::supportPinataMsg_Send_GetIsOpen(Mine(strategy), &out) != 0 || out != 0) {
        SetSubState(strategy, actor, body, kSubStateGoIn);
      }
      return;
    case kSubStateCheer:
      if (GoalListEmpty(ActorMind(actor))) {
        support::supportPinataMsg_Send_TurnOff(Mine(strategy));
        SetSubState(strategy, actor, body, kSubStateDone);
      }
      return;
    case kSubStateGiveUp:
    case kSubStateDone:
      DoSomething(strategy);
      return;
    case kSubStateComeOut:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &out) != 0) {
        SetSubState(strategy, actor, body, kSubStateCheer);
      }
      return;
    case kSubStateGoIn:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &out) != 0) {
        SetSubState(strategy, actor, body, Mine(strategy) != nullptr ? kSubStateInside : kSubStateGiveUp);
      }
      return;
    case kSubStateDig:  // the mine opens again once the dig is over
      if (support::supportPinataMsg_Send_GetIsOpen(Mine(strategy), nullptr) != 0) {
        SetSubState(strategy, actor, body, kSubStateComeOut);
      }
      return;
    case kSubStateInside:
      if (support::supportPinataMsg_Send_GetIsOpen(Mine(strategy), &out) != 0 && out == 0) {
        return;
      }
      SetSubState(strategy, actor, body, kSubStateWaitForDig);
      return;
    case kSubStateWaitForDig:
      // The mine's pinata word at +144 is set once the dig can start.
      if (Mine(strategy)->_pinata.isMature != 0) {
        SetSubState(strategy, actor, body, kSubStateDig);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82471D20, entityStrategyPinataAnimalIdMineTick);

// entityStrategyPinataAnimalIdMine_meSetSubState(strategy, actor, body, subState): the goals and the mine messages of
// each step (see the Tick); a walk to the front that cannot start ends the dig.
void entityStrategyPinataAnimalIdMine_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, uint32_t subState) {
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kSubStateGoToMine:
      if (support::supportPinataActorStrategyMoveToFrontOfTarget(strategy, Mine(strategy), 1, 1, 1, nullptr) == 0) {
        SetSubState(strategy, actor, body, kSubStateDone);
      }
      return;
    case kSubStateOpen:
      support::supportPinataMsg_Send_Open(Mine(strategy), 1);
      return;
    case kSubStateCheer: {
      mlVec camera;
      cam::camMainGetPos(&camera);
      support::supportPinataMsg_Send_Close(Mine(strategy));
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &camera, 0);
      AddTransitionGoal(ActorMind(actor), kTransitionCheer);
      return;
    }
    case kSubStateGiveUp:
      AddTransitionGoal(ActorMind(actor), kTransitionDisappoint);
      return;
    case kSubStateComeOut:
      actor::actorMindGoalListClear(mind);
      if (support::supportPinataActorStrategyMoveToFrontOfTarget(strategy, Mine(strategy), 0, 0, 1, nullptr) == 0) {
        support::supportPinataMsg_Send_TurnOff(Mine(strategy));
        SetSubState(strategy, actor, body, kSubStateDone);
      }
      return;
    case kSubStateGoIn: {
      actor::actorMindGoalListClear(mind);
      mlVec pos;
      avatar::avatarPosGet(Mine(strategy), &pos);
      // The walk in: urgency 1, no deceleration, willing to cross boundaries, the rest as the default context.
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.urgency = 1.0f;
      context.decel = 0;
      context.isWillingToCrossBoundaries = 1;
      meMoveToPosition(&context, &pos);
      return;
    }
    case kSubStateCloseAndLeave:
      support::supportPinataMsg_Send_Close(Mine(strategy));
      DoSomething(strategy);
      return;
    case kSubStateDig:
      support::supportPinataMsg_Send_Open(Mine(strategy), 0);
      return;
    case kSubStateDone:
      support::supportPinataActorStrategyStandQuick(strategy);
      return;
    case kSubStateInside:
      support::supportPinataMsg_Send_Close(Mine(strategy));
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824721F0, entityStrategyPinataAnimalIdMine_meSetSubState);

}  // namespace detip::native::entity
