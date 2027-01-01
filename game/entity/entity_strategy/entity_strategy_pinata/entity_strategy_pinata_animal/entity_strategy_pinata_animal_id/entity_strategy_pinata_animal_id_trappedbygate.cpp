// entity_strategy_pinata_animal_id_trappedbygate, native: an animal shut in by a gate, with the shared empty slot and
// the coin turning slots the linker placed here.

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id11.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kTypeAnimal = 2;
constexpr int32_t kTagRuffianGateKeeper = 402;
constexpr int32_t kTagSeedos = 387;
constexpr uint32_t kStrategyTrappedByGate = 1225;
constexpr int32_t kStrategyBreakOut = 1223;
constexpr int32_t kStrategySeedosWarpToPerimeter = 1209;
constexpr int32_t kStrategyWander = 1235;
constexpr uint32_t kBodyCanBreakOut = 1094;  // u8
constexpr uint32_t kHappyEventTrapped = 2;
constexpr uint32_t kHappyEventPriority = 32000;

// The sub states: the idles, by the transition each plays before its shrug, the rest and the alert.
constexpr uint32_t kStateFidget = 54;
constexpr uint32_t kStateRest = 122;
constexpr uint32_t kStateScare = 126;
constexpr uint32_t kStateShrug = 130;
constexpr uint32_t kStateAlert = 135;
constexpr uint32_t kStateWave = 168;

constexpr uint32_t kStateCoins = 91;
constexpr uint32_t kStateCoinsDone = 43;
constexpr uint32_t kStateCoinsTurning = 151;
constexpr int32_t kStrategyRuffianNext = 1063;
constexpr uint16_t kActionTurnIntoCoins = 55;
constexpr uint32_t kMsgTurnIntoCoins = 594;

const entityStrategyPinataAnimalIdTrappedByGateParams_s* Params(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<const entityStrategyPinataAnimalIdTrappedByGateParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyTrappedByGate));
}

bool IsIdle(int32_t subState) {
  return subState == 54 || subState == 122 || subState == 126 || subState == 130 || subState == 168;
}

}  // namespace

// entityStrategyPinataAnimalIdTrappedByGateCanDo(strategy): 1 for an animal that is not a ruffian (tags 390 to 393,
// 402 and 403), else 0.
float entityStrategyPinataAnimalIdTrappedByGateCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t type = static_cast<int32_t>(actor->_pinata.tagClass);
  const int32_t tag = actor->_pinata.tag;
  if (type != kTypeAnimal || tag == kTagRuffianGateKeeper || IsRuffianTag(tag)) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_8249E610, entityStrategyPinataAnimalIdTrappedByGateCanDo);

// entityStrategyPinataAnimalIdTrappedByGateInit(strategy): fully visible (the actor's timer scalar, +128, 1), then the
// alert state.
void entityStrategyPinataAnimalIdTrappedByGateInit(entityStrategyPinataAnimalInst_s* strategy) {
  Actor(strategy)->_timer.scalar = 1.0f;
  entityStrategyPinataAnimalIdTrappedByGate_meSetSubState(strategy, kStateAlert);
}
DETIP_NATIVE(sub_8249E660, entityStrategyPinataAnimalIdTrappedByGateInit);

// emptyFunction(): the empty function the class tables and strategy descriptors share for what they do not do.
void emptyFunction() {}
DETIP_NATIVE(sub_8249E9D0, emptyFunction);

// entityStrategyPinataAnimalIdTurnAnimalIntoCoinsIntendToDo(strategy): the noticed avatar taken; 1 when it is of an
// unclassified tag (it becomes the target), else 0.
float entityStrategyPinataAnimalIdTurnAnimalIntoCoinsIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* noticed = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  if (noticed != nullptr && support::supportPinataTagClassify(noticed->_pinata.tag) == 0) {
    strategy->_turnAnimalIntoCoins.selectedAnimal = noticed;
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8249F060, entityStrategyPinataAnimalIdTurnAnimalIntoCoinsIntendToDo);

// entityStrategyPinataAnimalIdTurnAnimalIntoCoinsInit(strategy): the coin turning state.
void entityStrategyPinataAnimalIdTurnAnimalIntoCoinsInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdTurnAnimalIntoCoins_meSetSubState(strategy, kStateCoins);
}
DETIP_NATIVE(sub_8249F0C8, entityStrategyPinataAnimalIdTurnAnimalIntoCoinsInit);

// entityStrategyPinataAnimalIdTrappedByGateTick(strategy): a trapped animal breaks out (1223) when its body says it can.
// Idling (54, 122, 126, 130, 168), each time its alert timer runs out it alerts the player and loses happiness (event
// 2), the timer set again from the parameters, until it has done so as often as they allow; then Seedos (387) tries
// 1209, a ruffian does what the ruffians do and any other tries 1235 or picks something else (through the actor's own
// strategy). Its goals done, it picks another idle.
void entityStrategyPinataAnimalIdTrappedByGateTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const entityStrategyPinataAnimalIdTrappedByGateParams_s* params = Params(strategy);
  if (PinataBodyFlag(body, kBodyCanBreakOut) != 0 && TryToDo(strategy, kStrategyBreakOut) != 0) {
    return;
  }
  if (!IsIdle(strategy->subState)) {
    return;
  }
  entityStrategyPinataAnimalTrappedByGate_s* gate = &strategy->_trappedByGate;
  if (CountDownTo0(&gate->warningTimer, actor)) {
    if (!(gate->warningsGiven < params->alerts)) {
      entityStrategyPinataAnimalInst_s* own = ActorStrategy(Actor(strategy));
      const int32_t tag = Actor(strategy)->_pinata.tag;
      if (tag == kTagSeedos) {
        TryToDo(own, kStrategySeedosWarpToPerimeter);
        return;
      }
      if (IsRuffianTag(tag)) {
        scenecontrol::entitySceneControlPinataRuffiansDoSomething(own);
        return;
      }
      if (TryToDo(own, kStrategyWander) == 0) {
        DoSomething(own);
      }
      return;
    }
    support::supportPinataHelperSendIsTrappedByGateAlert(actor);
    entityBodyPinataAddHappyMeterEvent(reinterpret_cast<entityBodyPinataInst_s*>(body), &AnimalBody(actor)->pinataBody._happyMeter, kHappyEventTrapped, kHappyEventPriority);
    const int32_t count = gate->warningsGiven;
    gate->warningTimer = params->alertTime;
    gate->warningsGiven = count + 1;
  }
  if (GoalListEmpty(mind)) {
    entityStrategyPinataAnimalIdTrappedByGate_meSelectActorSpecificIdleAnimation(strategy, actor);
  }
}
DETIP_NATIVE(sub_8249E678, entityStrategyPinataAnimalIdTrappedByGateTick);

// entityStrategyPinataAnimalIdTrappedByGate_meSelectActorSpecificIdleAnimation(strategy, avatar): a random idle sub
// state: for Seedos (387) the fidget a third of the time, else the rest; for any other the shrug a quarter of the
// time, the wave a quarter, else the rest. (The original hands on what the sub state setter left in r3.)
void entityStrategyPinataAnimalIdTrappedByGate_meSelectActorSpecificIdleAnimation(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  constexpr float kSeedosShare = 0.33f;  // 0x82161CA8
  constexpr float kFirstShare = 0.25f;   // 0x8212F904
  constexpr float kSecondShare = 0.5f;   // 0x820CC70C
  const float roll = actor::RandomUnit();
  uint32_t subState;
  if (avatar->_pinata.tag == kTagSeedos) {
    subState = roll < kSeedosShare ? kStateFidget : kStateRest;
  } else if (roll < kFirstShare) {
    subState = kStateShrug;
  } else {
    subState = roll < kSecondShare ? kStateWave : kStateRest;
  }
  entityStrategyPinataAnimalIdTrappedByGate_meSetSubState(strategy, subState);
}
DETIP_NATIVE(sub_8249EF70, entityStrategyPinataAnimalIdTrappedByGate_meSelectActorSpecificIdleAnimation);

// entityStrategyPinataAnimalIdTurnAnimalIntoCoinsTick(strategy): done (sub state 43), a ruffian (tags 390 to 393 and
// 403) tries strategy 1063 and otherwise does what the ruffians do; any other animal picks something to do. Turning
// (151) ends when the target is gone or the goals ran out.
void entityStrategyPinataAnimalIdTurnAnimalIntoCoinsTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t subState = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (subState == static_cast<int32_t>(kStateCoinsDone)) {
    if (IsRuffianTag(actor->_pinata.tag)) {
      if (TryToDo(strategy, kStrategyRuffianNext) == 0) {
        scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
      }
    } else {
      DoSomething(strategy);
    }
  } else if (subState == static_cast<int32_t>(kStateCoinsTurning)) {
    if (strategy->_turnAnimalIntoCoins.selectedAnimal == nullptr || GoalListEmpty(mind)) {
      strategy->subState = static_cast<int32_t>(kStateCoinsDone);
    }
  }
}
DETIP_NATIVE(sub_8249F0D0, entityStrategyPinataAnimalIdTurnAnimalIntoCoinsTick);

// entityStrategyPinataAnimalIdTurnAnimalIntoCoinsMessage(strategy, msg): the target hit by an action of kind 55
// (message 11) is told to turn into coins (594); the target going away (160, 316, 317) is forgotten.
void entityStrategyPinataAnimalIdTurnAnimalIntoCoinsMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAction) {
    avatar::avatarInst_s* target = strategy->_turnAnimalIntoCoins.selectedAnimal;
    if (reinterpret_cast<entityMsgAction_s*>(msg)->action->kind != kActionTurnIntoCoins || target == nullptr) {
      return;
    }
    obj::objMsg_s coins;
    obj::objMsgInit(&coins, kMsgTurnIntoCoins);
    SendToAvatar(target, &coins);
    return;
  }
  if ((id == kMsgYoinkA || id == kMsgYoinkB || id == kMsgYoinkC) && strategy->_turnAnimalIntoCoins.selectedAnimal == reinterpret_cast<entityMsgAvatar_s*>(msg)->avatar) {
    strategy->_turnAnimalIntoCoins.selectedAnimal = nullptr;
  }
}
DETIP_NATIVE(sub_8249F1A8, entityStrategyPinataAnimalIdTurnAnimalIntoCoinsMessage);

// entityStrategyPinataAnimalIdTrappedByGate_meSetSubState(strategy, subState): the idles (54 fidgets, 126 scares, 130
// shrugs, 168 waves) turn to the camera, stand, play their transition and shrug, then wait until standing; 122 stands,
// rests and waits 5 to 10 seconds; 135 sends the trapped alert, starts the alert timer from the parameters and shrugs
// (130). (The original leaves its last call's result in r3 for meSelectActorSpecificIdleAnimation to hand on.)
void entityStrategyPinataAnimalIdTrappedByGate_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  constexpr float kRestLeast = 5.0f;   // 0x820E6E90
  constexpr float kRestMost = 10.0f;   // 0x8210A9F4
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const entityStrategyPinataAnimalIdTrappedByGateParams_s* params = Params(strategy);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kStateAlert) {
    support::supportPinataHelperSendIsTrappedByGateAlert(actor);
    strategy->_trappedByGate.warningTimer = params->alertTime;
    strategy->_trappedByGate.warningsGiven = 1;
    actor = Actor(strategy);
    mind = ActorMind(actor);
    strategy->subState = static_cast<int32_t>(kStateShrug);
    subState = kStateShrug;
  }
  if (subState == kStateRest) {
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    AddTransitionGoal(mind, kTransitionRest);
    AddWaitGoal(mind, kRestLeast, kRestMost);
    return;
  }
  if (subState != kStateFidget && subState != kStateScare && subState != kStateShrug && subState != kStateWave) {
    return;
  }
  ml::mlVec pos;
  cam::camMainGetPos(&pos);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateFidget:
      AddTransitionGoal(mind, kTransitionFidget);
      break;
    case kStateScare:
      AddTransitionGoal(mind, kTransitionScare);
      break;
    case kStateShrug:
      AddTransitionGoal(mind, kTransitionShrug);
      break;
    case kStateWave:
      AddTransitionGoal(mind, kTransitionWave);
      break;
    default:
      break;
  }
  AddTransitionThenStand(mind, kTransitionShrug);
}
DETIP_NATIVE(sub_8249E9D8, entityStrategyPinataAnimalIdTrappedByGate_meSetSubState);

}  // namespace detip::native::entity
