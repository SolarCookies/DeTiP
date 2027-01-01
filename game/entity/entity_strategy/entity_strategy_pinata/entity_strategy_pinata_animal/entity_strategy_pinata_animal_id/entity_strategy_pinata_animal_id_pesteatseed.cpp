// entity_strategy_pinata_animal_id_pesteatseed, native: the pest strategy that eats the seeds lying in the garden, and
// the egg eating pest's exit the linker placed here.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStrategyPestEatSeed = 1159;
constexpr int32_t kStrategyCoughUpSweet = 1066;

constexpr int32_t kStateWalk = 3;
constexpr int32_t kStateCelebrate = 24;
constexpr int32_t kStateFail = 40;
constexpr int32_t kStateEat = 46;
constexpr int32_t kStateFindFood = 134;
constexpr int32_t kStatePause = 151;

constexpr uint32_t kInterrupts = 0x10000080;
constexpr int32_t kMaxSeeds = 4;
constexpr uint32_t kEatModeSeed = 8;

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t state) {
  entityStrategyPinataAnimalIdPestEatSeed_meSetSubState(strategy, static_cast<uint32_t>(state));
}

}  // namespace

// entityStrategyPinataAnimalIdPestEatEggExitInterrupted(strategy): the eat strategy's exit, then a GetStandingQuick
// goal linked in by hand and sub state 48.
void entityStrategyPinataAnimalIdPestEatEggExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  entityStrategyPinataAnimalEatExitInterrupted(strategy);
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
  strategy->subState = 48;
}
DETIP_NATIVE(sub_8243F4D0, entityStrategyPinataAnimalIdPestEatEggExitInterrupted);

// entityStrategyPinataAnimalIdPestEatSeedIntendToDo(strategy): 1 when there are seeds to eat, else 0 (the search
// filter is the sick animal eating pest's, mePestEatSickAnimalCanTarget).
float entityStrategyPinataAnimalIdPestEatSeedIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestEatSeed, 28, 0, mePestEatSickAnimalCanTarget, 1, 0, 0, 0, 0);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82479340, entityStrategyPinataAnimalIdPestEatSeedIntendToDo);

// entityStrategyPinataAnimalIdPestEatSeedInit(strategy): looking for food, nothing eaten yet.
void entityStrategyPinataAnimalIdPestEatSeedInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_eat.mode = 0;
  SetSubState(strategy, kStateFindFood);
  strategy->_pestTargetItem.numItemsTargeted = 0;
}
DETIP_NATIVE(sub_824793B8, entityStrategyPinataAnimalIdPestEatSeedInit);

// entityStrategyPinataAnimalIdPestEatSeedTick(strategy): out of the garden the harm is over. Looking for food the
// pest paths to the next seed (none left: it coughs up a sweet instead, or fails); it walks there (an interrupt
// pauses it) and eats; after eating it celebrates and looks again, up to four seeds while seeds are left, then its harm
// is done. A failure also ends the harm.
void entityStrategyPinataAnimalIdPestEatSeedTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  uint32_t abandoned = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterrupts);
  if (BodyFlag(actor, kBodyInGarden) == 0) {
    entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
    meBadBehaviourDone(strategy);
    return;
  }
  switch (strategy->subState) {
    case kStateFindFood:
      result = 0;
      if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 0, &result) != 0) {
        SetSubState(strategy, kStateWalk);
        return;
      }
      if (result == 0) {
        return;
      }
      if (TryToDo(strategy, kStrategyCoughUpSweet) == 0) {
        SetSubState(strategy, kStateFail);
        return;
      }
      entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
      BlockHarm(strategy);
      return;
    case kStateWalk: {
      if (strategy->_pestTargetItem.selectedItem == nullptr) {
        SetSubState(strategy, kStateFail);
        return;
      }
      const int32_t ended = entityStrategyPinataAnimalMoveTickX(strategy, &result);
      if (interrupted != 0) {
        SetSubState(strategy, kStatePause);
        return;
      }
      if (ended != 0) {
        SetSubState(strategy, result == 0 ? kStateFail : kStateEat);
      }
      return;
    }
    case kStatePause:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kStateWalk);
      }
      return;
    case kStateEat:
      if (entityStrategyPinataAnimalEatTick(strategy, &result, &abandoned) == 0) {
        return;
      }
      if (abandoned != 0) {
        DoSomething(strategy);
        return;
      }
      SetSubState(strategy, result == 0 ? kStateFail : kStateCelebrate);
      return;
    case kStateFail:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
        meBadBehaviourDone(strategy);
      }
      return;
    case kStateCelebrate: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
      const int32_t eaten = strategy->_pestTargetItem.numItemsTargeted + 1;
      strategy->_pestTargetItem.numItemsTargeted = eaten;
      const ds::dsList2_s& list = strategy->_pestTargetItem.itemList;
      if (eaten >= kMaxSeeds || static_cast<uint8_t*>(list.top) == static_cast<uint8_t*>(list.base)) {
        meBadBehaviourDone(strategy);
        return;
      }
      SetSubState(strategy, kStateFindFood);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82479400, entityStrategyPinataAnimalIdPestEatSeedTick);

// entityStrategyPinataAnimalIdPestEatSeed_meSetSubState(strategy, state): looking for food stands the pest up; the
// walk goes to the front of the seed (none: fail); the pause waits 1 to 2 seconds; eating claims the seed's food
// source (counting a use) and begins the eat, cleaning up and failing when it cannot; celebrating cheers, failing
// looks disappointed.
void entityStrategyPinataAnimalIdPestEatSeed_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = static_cast<int32_t>(state);
  switch (static_cast<int32_t>(state)) {
    case kStateFindFood:
      strategy->_pestTargetItem.itemIndex = 0;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStateWalk: {
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      if (target == nullptr) {
        SetSubState(strategy, kStateFail);
        return;
      }
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy)->useFrontPosition = 1;
      entityStrategyPinataAnimalMoveToAvatarX(&context, target);
      return;
    }
    case kStatePause:
      AddWaitGoal(mind, 1.0f, 2.0f);
      return;
    case kStateEat: {
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      scene::scenePinataFoodSource_s* food = target != nullptr ? support::supportPinataMsg_Send_GetFoodSource(target) : nullptr;
      if (food != nullptr && FoodSourceClaimable(food)) {
        FoodSourceAddUse(food);
        EatClaim(strategy, food);
        if (entityStrategyPinataAnimalEatBegin(strategy, kEatModeSeed) != 0) {
          return;
        }
      }
      entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
      SetSubState(strategy, kStateFail);
      return;
    }
    case kStateCelebrate:
      AddCheerGoals(mind);
      return;
    case kStateFail:
      AddDisappointGoals(mind);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824798C0, entityStrategyPinataAnimalIdPestEatSeed_meSetSubState);

}  // namespace detip::native::entity
