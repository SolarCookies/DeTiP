// entity_strategy_pinata_animal_id_dastardosinterupted, native: the DastardosInterupted strategy: Dastardos deals with
// what interrupted him.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateReact = 66;
constexpr uint32_t kSubStateDizzy = 119;
constexpr uint32_t kSubStateTurnOn = 140;
constexpr uint32_t kSubStateGlare = 151;

constexpr int32_t kTagGateKeeper = 394;             // the animal Dastardos opens the gate for
constexpr int32_t kStrategyIdTalkToDastardos = 1085;
constexpr int32_t kStrategyIdSpecialAbility = 1213;
constexpr float kGlareSeconds = 2.0f;                // 0x820E6F80
constexpr float kFaceWaitMin = 0.5f;                 // 0x820CC70C
constexpr float kFaceWaitMax = 0.7f;                 // 0x8204E438 (0x3F333333)

constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgInterruptTime = 612;

// objMsg_e 160: an avatar goes away.
struct entityMsgAvatarGone_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
};

// objMsg_e 612: an interruption's new time.
struct entityMsgInterruptTime_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> actor;  // +0x04
  uint32_t unknown_08;              // +0x08
  float time;             // +0x0C
};

// The first interruption of the Dastardos controller (its +472 list), null without one.
entityStrategyDastardosNode_s* Interruptions(avatar::avatarInst_s* actor) {
  scene::sceneControl_s* controller = DastardosController(Dastardos(actor));
  return controller != nullptr ? scenecontrol::entitySceneControlPinataDastardosGetFirstInterruption(controller) : nullptr;
}

// The body's IsStanding flag (bit 50 of the actor body's flags: byte 6, bit 2).
bool IsStanding(actor::actorBodyInst_s* body) {
  return (body->_flag.bitArray.base[6] & 0x4u) != 0;
}

// The dizzy reaction (119): dizzy for the interruption's time, then the dizzied transition.
void BeDizzy(avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, entityStrategyPinataAnimalInst_s* strategy) {
  support::supportPinataMsg_Send_SetDizzy(actor, strategy->_dastardosInterupted.interruptedDuration);
  AddTransitionGoal(mind, kTransitionDizzied);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosInteruptedCanDo(strategy): 1 for Dastardos with an interruption not yet
// handled, else 0.
float entityStrategyPinataAnimalIdDastardosInteruptedCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (Tag(actor) == kTagDastardos) {
    uint32_t unhandled = 0;
    for (const entityStrategyDastardosNode_s* node = Interruptions(actor); node != nullptr; node = node->next) {
      if (node->handled == 0) {
        ++unhandled;
      }
    }
    if (unhandled != 0) {
      return 1.0f;
    }
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82448958, entityStrategyPinataAnimalIdDastardosInteruptedCanDo);

// entityStrategyPinataAnimalIdDastardosInteruptedInit(strategy): the first unhandled interruption taken (its avatar,
// time and kind; none, 0 and 1 without one); Dastardos turns on the interrupter (140), or with none goes on (66).
void entityStrategyPinataAnimalIdDastardosInteruptedInit(entityStrategyPinataAnimalInst_s* strategy) {
  const entityStrategyDastardosNode_s* found = nullptr;
  for (const entityStrategyDastardosNode_s* node = Interruptions(Actor(strategy)); node != nullptr; node = node->next) {
    if (node->handled == 0) {
      found = node;
      break;
    }
  }
  entityStrategyPinataAnimalDastardosInterupted_s& state = strategy->_dastardosInterupted;
  int32_t kind;
  if (found != nullptr) {
    state.interuptingActor = found->avatar;
    state.interruptedDuration = found->time;
    kind = found->kind;
  } else {
    state.interuptingActor = nullptr;
    state.interruptedDuration = 0.0f;
    kind = 1;
  }
  state.tag = kind;
  avatar::avatarInst_s* interrupter = state.interuptingActor;
  strategy->subState = 0;
  entityStrategyPinataAnimalIdDastardosInterupted_meSetSubState(strategy, interrupter == nullptr ? kSubStateReact : kSubStateTurnOn);
}
DETIP_NATIVE(sub_824489C8, entityStrategyPinataAnimalIdDastardosInteruptedInit);

// entityStrategyPinataAnimalIdDastardosInteruptedMessage(strategy, msg): the interrupter going away (160) is
// forgotten and, while Dastardos faces it (140, 151), he recovers (43); a new time (612) is taken, and ends a wait
// (151, to 66).
void entityStrategyPinataAnimalIdDastardosInteruptedMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id == kMsgAvatarGone) {
    if (reinterpret_cast<entityMsgAvatarGone_s*>(msg)->avatar != strategy->_dastardosInterupted.interuptingActor) {
      return;
    }
    strategy->_dastardosInterupted.interuptingActor = nullptr;
    const int32_t subState = strategy->subState;
    if (subState == static_cast<int32_t>(kSubStateTurnOn) || subState == static_cast<int32_t>(kSubStateGlare)) {
      entityStrategyPinataAnimalIdDastardosInterupted_meSetSubState(strategy, kSubStateDone);
    }
  } else if (msg->id == kMsgInterruptTime) {
    const int32_t subState = strategy->subState;
    strategy->_dastardosInterupted.interruptedDuration = reinterpret_cast<entityMsgInterruptTime_s*>(msg)->time;
    if (subState == static_cast<int32_t>(kSubStateGlare)) {
      entityStrategyPinataAnimalIdDastardosInterupted_meSetSubState(strategy, kSubStateReact);
    }
  }
}
DETIP_NATIVE(sub_82448D70, entityStrategyPinataAnimalIdDastardosInteruptedMessage);

// entityStrategyPinataAnimalIdDastardosInteruptedTick(strategy): done (43) Dastardos does what he does next; facing
// whoever interrupted him (151) he turns to them and waits half a second to 0.7 seconds, and moves on unless they are
// running strategy 1085 or 1213; a reaction (140) leads to 66, which ends (once he stands, or at 119 without an
// interrupter) when the goals ran out.
void entityStrategyPinataAnimalIdDastardosInteruptedTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  const auto doneWhenStanding = [&] {
    if (IsStanding(ActorBody(actor))) {
      entityStrategyPinataAnimalIdDastardosInterupted_meSetSubState(strategy, kSubStateDone);
    }
  };
  switch (strategy->subState) {
    case static_cast<int32_t>(kSubStateDone):
      scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
      return;
    case static_cast<int32_t>(kSubStateReact):
      if (!GoalListEmpty(ActorMind(actor))) {
        return;
      }
      if (strategy->_dastardosInterupted.interuptingActor == nullptr) {
        entityStrategyPinataAnimalIdDastardosInterupted_meSetSubState(strategy, kSubStateDizzy);
        return;
      }
      doneWhenStanding();
      return;
    case static_cast<int32_t>(kSubStateDizzy):
      if (GoalListEmpty(ActorMind(actor))) {
        doneWhenStanding();
      }
      return;
    case static_cast<int32_t>(kSubStateTurnOn):
      if (GoalListEmpty(ActorMind(actor))) {
        entityStrategyPinataAnimalIdDastardosInterupted_meSetSubState(strategy, kSubStateReact);
      }
      return;
    case static_cast<int32_t>(kSubStateGlare): {
      actor::actorMindInst_s* mind = ActorMind(actor);
      avatar::avatarInst_s* interrupter = strategy->_dastardosInterupted.interuptingActor;
      // Retail quirk: the interrupter's strategy is read before the interrupter is tested (guest address 2408 without
      // one); here a missing interrupter has none.
      actor::actorStrategyInst_s* theirs = interrupter != nullptr ? static_cast<actor::actorStrategyInst_s*>(actor::ActorOf(interrupter)->strategy) : nullptr;
      if (GoalListEmpty(mind)) {
        support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, interrupter, kGlareSeconds);
        AddWaitGoal(mind, kFaceWaitMin, kFaceWaitMax);
      }
      if (theirs == nullptr) {
        return;
      }
      const int32_t running = static_cast<int32_t>(theirs->strategyId);
      if (running != kStrategyIdTalkToDastardos && running != kStrategyIdSpecialAbility) {
        entityStrategyPinataAnimalIdDastardosInterupted_meSetSubState(strategy, kSubStateDone);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82448A58, entityStrategyPinataAnimalIdDastardosInteruptedTick);

// entityStrategyPinataAnimalIdDastardosInterupted_meSetSubState(strategy, subState): done (43) has the ai pick what he
// does next. The reaction (66): with no interrupter he is hit; an animal interrupter talking to him (1085) is glared at
// (151) and any other makes him dizzy; a pest (tag class 2) makes him open the gate (the gate keeper) or point and
// laugh. The dizzy reaction (119), the turn on the interrupter (140) and the glare at it for 2 seconds (151).
void entityStrategyPinataAnimalIdDastardosInterupted_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateDone:
      scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
      return;
    case kSubStateReact: {
      avatar::avatarInst_s* interrupter = strategy->_dastardosInterupted.interuptingActor;
      if (interrupter == nullptr) {
        AddTransitionGoal(mind, kTransitionHit);
        AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
        return;
      }
      const int32_t tagClass = TagClass(interrupter);
      const int32_t tag = Tag(interrupter);
      if (tagClass != 0) {
        if (tagClass == 2) {
          AddTransitionGoal(mind, tag == kTagGateKeeper ? kTransitionOpenGate : kTransitionPointAndLaugh);
          AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
        }
        return;
      }
      const actor::actorStrategyInst_s* other = actor::ActorOf(interrupter)->strategy;
      if (other == nullptr || static_cast<int32_t>(other->strategyId) != kStrategyIdTalkToDastardos) {
        BeDizzy(actor, mind, strategy);
        return;
      }
      // As the original's loop sets 151 in turn.
      strategy->subState = static_cast<int32_t>(kSubStateGlare);
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(ActorMind(Actor(strategy)), strategy->_dastardosInterupted.interuptingActor, kGlareSeconds);
      return;
    }
    case kSubStateDizzy:
      BeDizzy(actor, mind, strategy);
      return;
    case kSubStateTurnOn: {
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      ml::mlVec pos;
      avatar::avatarPosGet(strategy->_dastardosInterupted.interuptingActor, &pos);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      return;
    }
    case kSubStateGlare:
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_dastardosInterupted.interuptingActor, kGlareSeconds);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82448DD8, entityStrategyPinataAnimalIdDastardosInterupted_meSetSubState);

}  // namespace detip::native::entity
