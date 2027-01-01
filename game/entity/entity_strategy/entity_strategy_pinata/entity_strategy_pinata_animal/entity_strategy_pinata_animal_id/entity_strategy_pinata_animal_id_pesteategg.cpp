// entity_strategy_pinata_animal_id_pesteategg, native: the pest strategy that eats the eggs lying in the garden, and
// the end of a bad behaviour the plant attacking pests share.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStrategyPestEatEgg = 1157;
constexpr int32_t kStrategyIdChaseAway = 1066;  // tried when no egg can be reached

constexpr int32_t kStateWalk = 3;
constexpr int32_t kStateDone = 24;
constexpr int32_t kStateFailed = 40;
constexpr int32_t kStateEat = 46;
constexpr int32_t kStateFindEgg = 134;

constexpr uint32_t kEatModeEgg = 8;

// entityStrategyPinataAnimalIdPestEatEgg_meIsEdibleCallback(search, avatar) (stage 1 meIsEdibleCallback): whether the
// egg meets the eat requirements: the searching actor's requirement 8 (its juice's requirements unit), tested in the
// egg's garden.
int32_t meIsEdibleCallback(void* search, avatar::avatarInst_s* avatar) {
  avatar::avatarInst_s* actor = *static_cast<avatar::avatarInst_s**>(search);
  requirements::requirementsManagerUnit_s* unit = PinataActorOf(actor)->juice.requirementsUnit;
  const requirements::reqAnimal_Structure_s* requirement = unit != nullptr ? static_cast<const requirements::reqAnimal_Structure_s*>(unit->requirements[8]) : nullptr;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  garden::gardenMain_s* garden = juice != nullptr ? static_cast<garden::gardenMain_s*>(juice->garden) : nullptr;
  return requirements::requirementsMet(garden, requirement, avatar, 0, actor, nullptr);
}
DETIP_NATIVE(sub_82478C38, meIsEdibleCallback);

}  // namespace

// meBadBehaviourDone(strategy) (name proposed, 82478C80 has none in IDA; the plant attacking pest ends with it): the
// item list dropped and a bad behaviour counted done.
void meBadBehaviourDone(entityStrategyPinataAnimalInst_s* strategy) {
  DropItemList(strategy);
  PestHarmDone(strategy, &strategy->_pestSelectBehaviour.numTimesBadBehaviourDone);
}
DETIP_NATIVE(sub_82478C80, meBadBehaviourDone);

// entityStrategyPinataAnimalIdPestEatEggIntendToDo(strategy): 1 when there are eggs to eat, else 0.
float entityStrategyPinataAnimalIdPestEatEggIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestEatEgg, 12, 0, meIsEdibleCallback, 1, 1, 0, 0, 0);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82478328, entityStrategyPinataAnimalIdPestEatEggIntendToDo);

// entityStrategyPinataAnimalIdPestEatEggInit(strategy): looking for an egg.
void entityStrategyPinataAnimalIdPestEatEggInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_eat.mode = 0;
  entityStrategyPinataAnimalIdPestEatEgg_meSetSubState(strategy, kStateFindEgg);
}
DETIP_NATIVE(sub_824783A0, entityStrategyPinataAnimalIdPestEatEggInit);

// entityStrategyPinataAnimalIdPestEatEggTick(strategy): 134 paths to the next egg (3); with none reachable it tries to
// chase away (blocking the harm strategies for the owner's delay) or fails (40). 3 walks to the egg and eats it (46),
// failing without one; 46 eats until done (24) or failed (40), or picks something else once the eat says so. After
// 24 or 40 the food source is let go and the bad behaviour counted.
void entityStrategyPinataAnimalIdPestEatEggTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  uint32_t done = 0;
  actor::actorMindInst_s* mind = Mind(strategy);
  switch (strategy->subState) {
    case kStateFindEgg:
      result = 0;
      if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 1, &result) != 0) {
        entityStrategyPinataAnimalIdPestEatEgg_meSetSubState(strategy, kStateWalk);
        return;
      }
      if (result == 0) {
        return;
      }
      if (TryToDo(strategy, kStrategyIdChaseAway) == 0) {
        entityStrategyPinataAnimalIdPestEatEgg_meSetSubState(strategy, kStateFailed);
        return;
      }
      entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
      BlockHarm(strategy);
      return;
    case kStateWalk:
      if (strategy->_pestTargetItem.selectedItem == nullptr) {
        entityStrategyPinataAnimalIdPestEatEgg_meSetSubState(strategy, kStateFailed);
        return;
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        return;
      }
      entityStrategyPinataAnimalIdPestEatEgg_meSetSubState(strategy, result != 0 ? kStateEat : kStateFailed);
      return;
    case kStateEat:
      if (entityStrategyPinataAnimalEatTick(strategy, &result, &done) == 0) {
        return;
      }
      if (done != 0) {
        DoSomething(strategy);
        return;
      }
      entityStrategyPinataAnimalIdPestEatEgg_meSetSubState(strategy, result != 0 ? kStateDone : kStateFailed);
      return;
    case kStateDone:
    case kStateFailed:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
        meBadBehaviourDone(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824783B0, entityStrategyPinataAnimalIdPestEatEggTick);

// entityStrategyPinataAnimalIdPestEatEgg_meSetSubState(strategy, subState): 134 starts from the first item and stands;
// 3 walks to the egg; 46 claims the egg's food source (one more use) and starts eating it (failing, 40, when the
// source is not edible where it is or the eat does not start); 24 cheers; 40 is disappointed.
void entityStrategyPinataAnimalIdPestEatEgg_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kStateFindEgg:
      strategy->_pestTargetItem.itemIndex = 0;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStateWalk: {
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      entityStrategyPinataAnimalMoveToAvatarX(&context, strategy->_pestTargetItem.selectedItem);
      return;
    }
    case kStateEat: {
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      if (target != nullptr) {
        scene::scenePinataFoodSource_s* source = support::supportPinataMsg_Send_GetFoodSource(target);
        if (source != nullptr && FoodSourceClaimable(source)) {
          FoodSourceAddUse(source);
          EatClaim(strategy, source);
          if (entityStrategyPinataAnimalEatBegin(strategy, kEatModeEgg) != 0) {
            return;
          }
        }
      }
      entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
      entityStrategyPinataAnimalIdPestEatEgg_meSetSubState(strategy, kStateFailed);
      return;
    }
    case kStateDone:
      AddCheerGoals(mind);
      return;
    case kStateFailed:
      AddDisappointGoals(mind);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82478798, entityStrategyPinataAnimalIdPestEatEgg_meSetSubState);

}  // namespace detip::native::entity
