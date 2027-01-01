// entity_strategy_pinata_animal_id_immobilised, native: the Immobilised strategy: the animal is held by something and
// rests until it is let go.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr int32_t kSubStateDone = 43;
constexpr int32_t kSubStateStart = 91;
constexpr int32_t kSubStateHeld = 134;
constexpr uint32_t kMsgStillHolding = 577;  // +4 the animal, +8 set to 0 by a holder that still holds it
constexpr float kHeldSeconds = 5.0f;        // 0x820E6E90
constexpr uint32_t kTagClassNone = 46;
constexpr uint32_t kClassTypeHolder = 1;     // the kind of the classes that hold animals (ClassTypes)

// objMsg_e 577: whether the holder still holds the animal.
struct MsgStillHolding {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> animal;  // +0x04
  int32_t answer;                    // +0x08 1, cleared by a holder that still holds it
};

}  // namespace

// entityStrategyPinataAnimalIdImmobilisedIntendToDo(strategy): always 1; the avatar offered becomes the holder when it
// is of a kind 1 class (its tag class not 46). The tag class is checked against the 46 classes of the guest table.
float entityStrategyPinataAnimalIdImmobilisedIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* offered = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  strategy->_immobilised.immobiliser = nullptr;
  if (offered != nullptr) {
    const uint32_t tagClass = offered->_pinata.tagClass;
    if (tagClass < kTagClassNone && scene::kScenePinataClassTypes[tagClass] == kClassTypeHolder) {
      strategy->_immobilised.immobiliser = offered;
    }
  }
  return 1.0f;
}
DETIP_NATIVE(sub_8246EA30, entityStrategyPinataAnimalIdImmobilisedIntendToDo);

// entityStrategyPinataAnimalIdImmobilisedInit(strategy): the animal unavailable and held; it starts (sub state 91).
void entityStrategyPinataAnimalIdImmobilisedInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
  pinataactor::pinataactorNetSyncSendFlag157(actor, 1);
  entityStrategyPinataAnimalIdImmobilised_meSetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_8246EA88, entityStrategyPinataAnimalIdImmobilisedInit);

// entityStrategyPinataAnimalIdImmobilisedRelease(strategy): the animal available and let go; the sub state cleared.
void entityStrategyPinataAnimalIdImmobilisedRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 0);
  pinataactor::pinataactorNetSyncSendFlag157(actor, 0);
  strategy->subState = 0;
}
DETIP_NATIVE(sub_8246EAE0, entityStrategyPinataAnimalIdImmobilisedRelease);

// entityStrategyPinataAnimalIdImmobilisedMessage(strategy, msg): the holder going away (160, 316, 317) is forgotten.
void entityStrategyPinataAnimalIdImmobilisedMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id != 160 && id != 316 && id != 317) {
    return;
  }
  if (MsgAvatar(msg) == strategy->_immobilised.immobiliser) {
    strategy->_immobilised.immobiliser = nullptr;
  }
}
DETIP_NATIVE(sub_8246EC00, entityStrategyPinataAnimalIdImmobilisedMessage);

// entityStrategyPinataAnimalIdImmobilisedTick(strategy): held, the animal asks its holder (message 577) whether it is
// still held once its goals ran out, and rests again when it is; let go (sub state 43) it does something else.
void entityStrategyPinataAnimalIdImmobilisedTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t subState = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (subState == kSubStateDone) {
    if (GoalListEmpty(mind)) {
      DoSomething(strategy);
    }
    return;
  }
  if (subState != kSubStateHeld || !GoalListEmpty(mind)) {
    return;
  }
  avatar::avatarInst_s* holder = strategy->_immobilised.immobiliser;
  if (holder != nullptr) {
    MsgStillHolding msg;
    obj::objMsgInit(&msg.header, kMsgStillHolding);
    msg.animal = actor;
    msg.answer = 1;
    actor::SendMsg(holder, &msg.header);
    if (msg.answer == 0) {
      entityStrategyPinataAnimalIdImmobilised_meSetSubState(strategy, kSubStateStart);
      return;
    }
  }
  strategy->subState = kSubStateDone;
}
DETIP_NATIVE(sub_8246EB38, entityStrategyPinataAnimalIdImmobilisedTick);

// entityStrategyPinataAnimalIdImmobilised_meSetSubState(strategy, subState): the start rests for 5 seconds (sub state
// 134). The animal's pause times are asked for and not used.
void entityStrategyPinataAnimalIdImmobilised_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (static_cast<int32_t>(subState) != kSubStateStart) {
    return;
  }
  stats::statsActorAnimal_s* stats = ActorStats(actor);
  float shortest;
  float longest;
  stats::statsActorMovementGetRandomPause(stats != nullptr ? &stats->actorCommon : nullptr, &shortest, &longest);
  AddTransitionGoal(mind, kTransitionRest);
  AddWaitSeconds(mind, kHeldSeconds);
  strategy->subState = kSubStateHeld;
}
DETIP_NATIVE(sub_8246EC58, entityStrategyPinataAnimalIdImmobilised_meSetSubState);

}  // namespace detip::native::entity
