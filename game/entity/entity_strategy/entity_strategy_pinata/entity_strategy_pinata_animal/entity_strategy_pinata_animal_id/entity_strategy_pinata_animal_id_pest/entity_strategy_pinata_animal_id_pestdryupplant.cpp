// entity_strategy_pinata_animal_id_pestdryupplant, native: the PestDryUpPlant strategy: a pest finds a plant with
// water to spare, walks to it and dries it up. meSecondaryBehaviourDone, which ends the secondary pest behaviours,
// sits here too.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStrategyPestDryUpPlant = 1156;
constexpr int32_t kStrategyAfterPlant = 1066;
constexpr uint32_t kInterruptMask = 0x10000080;
constexpr uint32_t kBodyInGarden = 1139;  // body flag

// Sub states.
constexpr uint32_t kStateMove = 3;
constexpr uint32_t kStateCelebrate = 24;
constexpr uint32_t kStateGiveUp = 40;
constexpr uint32_t kStateDryUp = 45;
constexpr uint32_t kStateFindPlant = 134;
constexpr uint32_t kStatePause = 151;

constexpr uint32_t kPlantStatsNotDryable = 0x8;  // the plant's stats' flags (+944)

// A plant a pest can dry up: maturity 2 or less, its stats not flagged (bit 3 of their flags) and with more water than
// its watermeter's third level (a NaN counts as more). Retail reads the flags of guest address 0 for a plant without
// stats; natively such a plant's flags are 0.
bool IsDryablePlant(const avatar::avatarInst_s* plant) {
  if (entityAvatarPinataBifPlantGetMaturity(plant) > 2) {
    return false;
  }
  if ((entityAvatarPinataBifPlantGetStatsFlags(plant) & kPlantStatsNotDryable) != 0) {
    return false;
  }
  return !(entityAvatarPinataBifPlantGetWaterLevel(plant) <= entityAvatarPinataBifPlantGetDryLevel(plant));
}

// entityStrategyPinataAnimalIdPestDryUpPlant_meSetSubState(strategy, state): each state's goals. The walk goes to the
// plant's front and remembers where it was; the dry up faces the plant and plays its transition.
void meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  strategy->subState = static_cast<int32_t>(state);
  switch (state) {
    case kStateFindPlant:
      strategy->_pestTargetItem.itemIndex = 0;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStateMove: {
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      if (target == nullptr) {
        meSetSubState(strategy, kStateGiveUp);
        return;
      }
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.useFrontPosition = 1;
      context.moveCloseWhenFail = 1;
      entityStrategyPinataAnimalMoveToAvatarX(&context, target);
      avatar::avatarPosGet(strategy->_pestTargetItem.selectedItem, &strategy->_pestBreakProduce.targetItemOriginalWp);
      return;
    }
    case kStatePause:
      AddWaitGoal(mind, 1.0f, 2.0f);  // 820E6F80
      return;
    case kStateDryUp: {
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      if (target == nullptr) {
        meSetSubState(strategy, kStateGiveUp);
        return;
      }
      reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->targetAvatar = target;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_pestTargetItem.selectedItem, 1.0f);
      AddTransitionThenStand(mind, kTransitionDryUpTarget);
      return;
    }
    case kStateCelebrate:
      AddCheerGoals(mind);
      return;
    case kStateGiveUp:
      AddDisappointGoals(mind);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82477D00, meSetSubState);

// entityStrategyPinataAnimalIdPestDryUpPlant_meIsDryablePlantCallback(search, plant): the item search's filter.
int32_t meIsDryablePlantCallback(void* search, avatar::avatarInst_s* plant) {
  return IsDryablePlant(plant) ? 1 : 0;
}
DETIP_NATIVE(sub_82478240, meIsDryablePlantCallback);

}  // namespace

// meSecondaryBehaviourDone(strategy) (name proposed, 82478298 has none in IDA; the produce and plant drying pests end
// with it): the item list dropped and a secondary behaviour counted done.
void meSecondaryBehaviourDone(entityStrategyPinataAnimalInst_s* strategy) {
  DropItemList(strategy);
  PestHarmDone(strategy, &strategy->_pestSelectBehaviour.numTimesSecondaryBehavioursDone);
}
DETIP_NATIVE(sub_82478298, meSecondaryBehaviourDone);

// entityStrategyPinataAnimalIdPestDryUpPlantIntendToDo(strategy): 1 when there are plants to dry up, else 0.
float entityStrategyPinataAnimalIdPestDryUpPlantIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestDryUpPlant, 5, 0, meIsDryablePlantCallback, 1, 0, 0, 0, 0);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824777D0, entityStrategyPinataAnimalIdPestDryUpPlantIntendToDo);

// entityStrategyPinataAnimalIdPestDryUpPlantInit(strategy): looking for a plant.
void entityStrategyPinataAnimalIdPestDryUpPlantInit(entityStrategyPinataAnimalInst_s* strategy) {
  meSetSubState(strategy, kStateFindPlant);
}
DETIP_NATIVE(sub_82477848, entityStrategyPinataAnimalIdPestDryUpPlantInit);

// entityStrategyPinataAnimalIdPestDryUpPlantRelease(strategy) (name proposed, 82477850 has none in IDA): the item list
// dropped when this strategy built it.
void entityStrategyPinataAnimalIdPestDryUpPlantRelease(entityStrategyPinataAnimalInst_s* strategy) {
  DropOwnItemList(strategy);
}
DETIP_NATIVE(sub_82477850, entityStrategyPinataAnimalIdPestDryUpPlantRelease);

// entityStrategyPinataAnimalIdPestDryUpPlantTick(strategy): find a plant, walk to it, dry it up if it still can be,
// cheer or give up. An interrupt pauses the walk. A pest out of the garden is done.
void entityStrategyPinataAnimalIdPestDryUpPlantTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t succeeded = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask);
  if (BodyFlag(ActorBody(actor), kBodyInGarden) == 0) {
    meSecondaryBehaviourDone(strategy);
    return;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateFindPlant:
      succeeded = 0;
      if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 0, &succeeded) != 0) {
        meSetSubState(strategy, kStateMove);
        return;
      }
      if (succeeded == 0) {
        return;
      }
      if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyAfterPlant, &strategy->_selector) == 0) {
        meSetSubState(strategy, kStateGiveUp);
        return;
      }
      BlockHarmStrategies(strategy);
      return;
    case kStateMove:
      if (strategy->_pestTargetItem.selectedItem == nullptr) {
        meSetSubState(strategy, kStateGiveUp);
        return;
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &succeeded) == 0) {
        if (interrupted != 0) {
          meSetSubState(strategy, kStatePause);
        }
        return;
      }
      if (interrupted != 0) {
        meSetSubState(strategy, kStatePause);
        return;
      }
      if (succeeded != 0 && IsDryablePlant(strategy->_pestTargetItem.selectedItem)) {
        meSetSubState(strategy, kStateDryUp);
        return;
      }
      meSetSubState(strategy, kStateGiveUp);
      return;
    case kStatePause:
      if (GoalListEmpty(mind)) {
        meSetSubState(strategy, kStateMove);
      }
      return;
    case kStateDryUp:
      if (GoalListEmpty(mind)) {
        meSetSubState(strategy, kStateCelebrate);
      }
      return;
    case kStateCelebrate:
    case kStateGiveUp:
      if (GoalListEmpty(mind)) {
        meSecondaryBehaviourDone(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82477878, entityStrategyPinataAnimalIdPestDryUpPlantTick);

}  // namespace detip::native::entity
