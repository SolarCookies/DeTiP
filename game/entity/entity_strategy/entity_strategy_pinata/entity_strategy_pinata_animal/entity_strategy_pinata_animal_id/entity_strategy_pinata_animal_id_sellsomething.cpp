// entity_strategy_pinata_animal_id_sellsomething, native: the strategy where a trader animal sells something to the
// player (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_sellsomething.cpp).

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kStateStart = 3;
constexpr uint32_t kStateNoSale = 40;
constexpr uint32_t kStateSold = 46;
constexpr uint32_t kStateStand = 105;
constexpr int32_t kTagNoCustomer = 733;
constexpr float kSoldWaitMax = 2.0f;  // 0x820E6F80

}  // namespace

// entityStrategyPinataAnimalIdSellSomethingInit(strategy): the start state.
void entityStrategyPinataAnimalIdSellSomethingInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalIdSellSomething_meSetSubState(strategy, actor, ActorBody(actor), kStateStart);
}
DETIP_NATIVE(sub_82495050, entityStrategyPinataAnimalIdSellSomethingInit);

// entityStrategyPinataAnimalIdSellSomething_meSetSubState(strategy, actor, body, state): the start (3) walks to the
// front of the customer (the target now), standing (105) when it cannot; no sale (40) looks disappointed; a sale (46)
// removes what was sold and waits one to two seconds; 105 stands.
void entityStrategyPinataAnimalIdSellSomething_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, [[maybe_unused]] actor::actorBodyInst_s* body, uint32_t state) {
  strategy->subState = static_cast<int32_t>(state);
  if (state - kStateStart > kStateStand - kStateStart) {
    return;
  }
  switch (state) {
    case kStateStart:
      if (support::supportPinataActorStrategyMoveToFrontOfTarget(strategy, strategy->_now.target, 1, 1, 1, nullptr) != 0) {
        return;
      }
      strategy->subState = static_cast<int32_t>(kStateStand);
      AddGoal(ActorMind(actor), actor::actorMindGoalId_GetStanding);
      return;
    case kStateNoSale:
      AddTransitionGoal(ActorMind(actor), kTransitionDisappoint);
      return;
    case kStateSold: {
      actor::actorMindInst_s* mind = ActorMind(actor);
      scene::sceneAvatarRemoveInstX(strategy->_now.target);
      strategy->_now.target = nullptr;
      AddWaitGoal(mind, 1.0f, kSoldWaitMax);
      return;
    }
    case kStateStand:
      AddGoal(ActorMind(actor), actor::actorMindGoalId_GetStanding);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82494D88, entityStrategyPinataAnimalIdSellSomething_meSetSubState);

// entityStrategyPinataAnimalIdSellSomethingTick(strategy): a customer of tag 733 makes the animal pick something else
// (and the tick goes on). The walk ends in the sale (46) or none (40), or picks something else when it failed; after
// no sale and standing the animal picks something else once its body's flag bit (byte 6, 4) is set; the sale stands
// once its wait is over.
void entityStrategyPinataAnimalIdSellSomethingTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* target = strategy->_now.target;
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (target != nullptr && target->_pinata.tag == kTagNoCustomer) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateStart: {
      uint32_t result = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0) {
        entityStrategyPinataAnimalIdSellSomething_meSetSubState(strategy, actor, body, strategy->_now.target != nullptr ? kStateSold : kStateNoSale);
      } else if (result == 0) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      }
      return;
    }
    case kStateNoSale:
    case kStateStand:
      if ((static_cast<uint8_t*>(body->_flag.bitArray.base)[6] & 4) != 0) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      }
      return;
    case kStateSold:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdSellSomething_meSetSubState(strategy, actor, body, kStateStand);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82495060, entityStrategyPinataAnimalIdSellSomethingTick);

}  // namespace detip::native::entity
