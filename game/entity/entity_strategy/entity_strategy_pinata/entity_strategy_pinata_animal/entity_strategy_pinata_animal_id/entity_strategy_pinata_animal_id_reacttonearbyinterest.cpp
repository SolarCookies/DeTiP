// entity_strategy_pinata_animal_id_reacttonearbyinterest, native: the strategy where an animal reacts to something
// interesting nearby (stage 1 game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_reacttonearbyinterest.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinataactor/pinataactor_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The pinata body's flag bytes this strategy reads (pinataactorBodyInst_s.flags, by their guest offset less 1040).
constexpr uint32_t kFlagBusy = 22;              // +1062
constexpr uint32_t kFlagTired = 80;             // +1120
constexpr uint32_t kFlagAwake = 99;             // +1139
constexpr uint32_t kFlagInterestHandled = 140;  // +1180

// The sub states (entityStrategyPinataAnimalIdReactToNearbyInterest_meSetSubState).
constexpr int32_t kStateApproach = 3;
constexpr int32_t kStateInvestigate = 89;
constexpr int32_t kStateReact = 90;
constexpr int32_t kStateConsider = 119;  // after investigating: eat it if it is food

constexpr uint32_t kMsgYoinkA = 160;  // an avatar taken
constexpr uint32_t kMsgYoinkB = 316;
constexpr uint32_t kMsgYoinkC = 317;

constexpr int32_t kGardenRegionGarden = 3;
constexpr int32_t kStrategyGetFood = 1105;

constexpr float kApproachUrgency = 1.5f;  // 0x820F5AA8

uint8_t* Flags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

// The inlined "is rested" test: a normal or hungry animal whose body's flag 80 is clear.
bool IsRested(avatar::avatarInst_s* actor) {
  const uint32_t tagClass = actor->_pinata.tagClass;
  return (tagClass == 0 || tagClass == 2) && ActorBody(actor) != nullptr && Flags(ActorBody(actor))[kFlagTired] == 0;
}

}  // namespace

// entityStrategyPinataAnimalIdReactToNearbyInterestCanDo(strategy): 1 for an awake animal that is not busy, else 0.
float entityStrategyPinataAnimalIdReactToNearbyInterestCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  uint8_t* flags = Flags(Body(strategy));
  return (flags[kFlagAwake] != 0 && flags[kFlagBusy] == 0) ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82487A18, entityStrategyPinataAnimalIdReactToNearbyInterestCanDo);

// entityStrategyPinataAnimalIdReactToNearbyInterestIntendToDo(strategy): 1 when something was noticed (it becomes the
// interest and the body's handled flag is cleared), else 0.
float entityStrategyPinataAnimalIdReactToNearbyInterestIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* candidate = strategy->_reactToNearbyInterest.nearbyCandidate;
  actor::actorBodyInst_s* body = Body(strategy);
  if (candidate == nullptr) {
    return 0.0f;
  }
  strategy->_reactToNearbyInterest.target = candidate;
  strategy->_reactToNearbyInterest.nearbyCandidate = nullptr;
  Flags(body)[kFlagInterestHandled] = 0;
  return 1.0f;
}
DETIP_NATIVE(sub_82487A50, entityStrategyPinataAnimalIdReactToNearbyInterestIntendToDo);

// entityStrategyPinataAnimalIdReactToNearbyInterestInit(strategy): reacting.
void entityStrategyPinataAnimalIdReactToNearbyInterestInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = kStateReact;
}
DETIP_NATIVE(sub_82487A90, entityStrategyPinataAnimalIdReactToNearbyInterestInit);

// entityStrategyPinataAnimalIdReactToNearbyInterestMessage(strategy, msg): a yoink of the interest forgets it (yoink
// 160 only when there is one).
void entityStrategyPinataAnimalIdReactToNearbyInterestMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* taken = reinterpret_cast<pinataactor::pinataactorMsgAvatar_s*>(msg)->avatar;
  if (msg->id == kMsgYoinkA) {
    avatar::avatarInst_s* interest = strategy->_reactToNearbyInterest.target;
    if (interest == nullptr || taken != interest) {
      return;
    }
  } else if (msg->id == kMsgYoinkB || msg->id == kMsgYoinkC) {
    if (strategy->_reactToNearbyInterest.target != taken) {
      return;
    }
  } else {
    return;
  }
  strategy->_reactToNearbyInterest.target = nullptr;
}
DETIP_NATIVE(sub_82487DF0, entityStrategyPinataAnimalIdReactToNearbyInterestMessage);

// entityStrategyPinataAnimalIdReactToNearbyInterestTick(strategy): without an interest the animal does something
// else; it keeps looking at the interest. Reacting starts the approach; the approach (inside the garden only) ends in
// the investigation; after it a rested animal tries to eat the interest when it is available food (1105).
void entityStrategyPinataAnimalIdReactToNearbyInterestTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* interest = strategy->_reactToNearbyInterest.target;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (interest == nullptr) {
    DoSomething(strategy);
    return;
  }
  if (strategy->subState != kStateReact) {
    entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, interest);
  }
  switch (strategy->subState) {
    case kStateApproach: {
      if (support::supportPinataAvatarGetGardenRegionAtPosition(strategy->_reactToNearbyInterest.target) != kGardenRegionGarden) {
        actor::actorMindGoalListClear(mind);
        DoSomething(strategy);
        return;
      }
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached == 0) {
        DoSomething(strategy);
        return;
      }
      entityStrategyPinataAnimalIdReactToNearbyInterest_meSetSubState(strategy, kStateInvestigate);
      return;
    }
    case kStateInvestigate:
      if (GoalListEmpty(mind)) {
        strategy->subState = kStateConsider;
      }
      return;
    case kStateReact:
      entityStrategyPinataAnimalIdReactToNearbyInterest_meSetSubState(strategy, kStateApproach);
      return;
    case kStateConsider: {
      if (IsRested(actor)) {
        if (support::supportPinataMsg_Send_IsAvailableForInteraction(strategy->_reactToNearbyInterest.target) == 0) {
          return;
        }
        scene::scenePinataFoodSource_s* food = support::supportPinataMsg_Send_GetFoodSource(strategy->_reactToNearbyInterest.target);
        if (food == nullptr) {
          return;
        }
        strategy->_selectorTryToDoTargets.foodSource = food;
        strategy->_next.when = 1;  // the eat the interest leads to is directed
        const int32_t eating = entityStrategyPinataSelectorTryToDo(strategy, kStrategyGetFood, &strategy->_selector);
        strategy->_selectorTryToDoTargets.foodSource = nullptr;
        if (eating != 0) {
          return;
        }
      }
      DoSomething(strategy);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82487AA0, entityStrategyPinataAnimalIdReactToNearbyInterestTick);

// entityStrategyPinataAnimalIdReactToNearbyInterest_meSetSubState(strategy, state): the investigation turns to the
// interest and plays the investigate transition until the animal stands; the approach stands it up and walks it to
// the front of the interest (urgency 1.5, moving close when it cannot reach it).
void entityStrategyPinataAnimalIdReactToNearbyInterest_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = static_cast<int32_t>(state);
  if (state == kStateApproach) {
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    entityStrategyPinataAnimalMoveContext_s context;
    DefaultMoveContext(&context, strategy);
    context.urgency = kApproachUrgency;
    context.useFrontPosition = 1;
    context.moveCloseWhenFail = 1;
    entityStrategyPinataAnimalMoveToAvatarX(&context, strategy->_reactToNearbyInterest.target);
    return;
  }
  if (state == kStateInvestigate) {
    ml::mlVec pos;
    avatar::avatarPosGet(strategy->_reactToNearbyInterest.target, &pos);
    support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
    AddTransitionThenStand(mind, kTransitionInvestigate);
  }
}
DETIP_NATIVE(sub_82487E40, entityStrategyPinataAnimalIdReactToNearbyInterest_meSetSubState);

}  // namespace detip::native::entity
