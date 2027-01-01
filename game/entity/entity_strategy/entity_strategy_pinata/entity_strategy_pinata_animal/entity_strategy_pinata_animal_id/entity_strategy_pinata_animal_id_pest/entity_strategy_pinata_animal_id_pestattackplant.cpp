// entity_strategy_pinata_animal_id_pestattackplant, native: the PestAttackPlant strategy: a pest finds a plant, walks
// to it and smashes it.

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStrategyPestAttackPlant = 1150;
constexpr int32_t kStrategyAfterPlant = 1066;  // tried once no plant is left
constexpr int32_t kStrategyAfterSmash = 1159;  // tried after a smash by an animal of tag 160
constexpr int32_t kTagAfterSmash = 160;

// Sub states.
constexpr uint32_t kStateMove = 3;
constexpr uint32_t kStateSmash = 8;
constexpr uint32_t kStateCelebrate = 24;
constexpr uint32_t kStateGiveUp = 40;
constexpr uint32_t kStateFindPlant = 134;

constexpr float kSmashTime = 10.0f;  // 8210A9F4

// entityStrategyPinataAnimalIdPestAttackPlant_meSetSubState(strategy, state): leaving the smash frees its assets; each
// state sets up its goals.
void meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->subState == static_cast<int32_t>(kStateSmash)) {
    ReleaseSmash(strategy, actor);
  }
  strategy->subState = static_cast<int32_t>(state);
  switch (state) {
    case kStateFindPlant:
      strategy->_pestTargetItem.itemIndex = 0;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStateMove: {
      ml::mlVec pos;
      entityStrategyPinataAnimalSmashFindApproachPosition(strategy, &pos, strategy->_pestTargetItem.selectedItem);
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      meMoveToPosition(&context, &pos);
      return;
    }
    case kStateSmash: {
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      if (target != nullptr) {
        strategy->_smash.target = target;
        if (entityStrategyPinataAnimalSmashBegin(strategy) != 0) {
          return;
        }
      }
      meSetSubState(strategy, kStateGiveUp);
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
DETIP_NATIVE(sub_82475B60, meSetSubState);

}  // namespace

// entityStrategyPinataAnimalIdPestAttackPlantIntendToDo(strategy): 1 when there are plants to attack (the item list is
// built), else 0.
float entityStrategyPinataAnimalIdPestAttackPlantIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestAttackPlant, 5, 0, entityStrategyPinataAnimalIdPestAttackPlant_meIsValidCallback, 1, 0, 0, 0, 0);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824755E8, entityStrategyPinataAnimalIdPestAttackPlantIntendToDo);

// entityStrategyPinataAnimalIdPestAttackPlantInit(strategy): the eat and smash state reset, then looking for a plant,
// the smash timer at 10 seconds.
void entityStrategyPinataAnimalIdPestAttackPlantInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_eat.mode = 0;
  strategy->_smash.mode = 0;
  strategy->_smash.target = nullptr;
  asset::assetDbPackageManagerInitLoadUnit(&strategy->_smash.loadUnit.unit);
  meSetSubState(strategy, kStateFindPlant);
  strategy->generalTimer = kSmashTime;
}
DETIP_NATIVE(sub_82475660, entityStrategyPinataAnimalIdPestAttackPlantInit);

// entityStrategyPinataAnimalIdPestAttackPlantRelease(strategy): the smash assets freed, an eat still to remember logged,
// the food source cleaned up and the item list dropped when this strategy built it.
void entityStrategyPinataAnimalIdPestAttackPlantRelease(entityStrategyPinataAnimalInst_s* strategy) {
  ReleaseSmash(strategy, Actor(strategy));
  if (strategy->_eat.rememberEating != 0) {
    avatar::avatarInst_s* actor = Actor(strategy);
    entityStrategyPinataAnimalEat_meLogEat(strategy, actor, ActorBody(actor), strategy->_eat.foodSource);
    strategy->_eat.rememberEating = 0;
  }
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  DropOwnItemList(strategy);
}
DETIP_NATIVE(sub_824756C0, entityStrategyPinataAnimalIdPestAttackPlantRelease);

// entityStrategyPinataAnimalIdPestAttackPlantTick(strategy): find a plant, walk to it, smash it (its timer running
// down), cheer or give up.
void entityStrategyPinataAnimalIdPestAttackPlantTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t succeeded = 0;
  const uint32_t state = static_cast<uint32_t>(strategy->subState);
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (state) {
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
      if (strategy->_pestTargetItem.selectedItem != nullptr) {
        if (entityStrategyPinataAnimalMoveTickX(strategy, &succeeded) == 0) {
          return;
        }
        if (succeeded != 0) {
          meSetSubState(strategy, kStateSmash);
          return;
        }
      }
      meSetSubState(strategy, kStateGiveUp);
      return;
    case kStateSmash:
      // The smash timer (generalTimer) counts down while its bits are not all zero.
      if (std::bit_cast<uint32_t>(strategy->generalTimer) != 0) {
        const float left = strategy->generalTimer - actor->_timer.secs;
        strategy->generalTimer = std::max(left, 0.0f);
      }
      if (entityStrategyPinataAnimalSmashTick(strategy, &succeeded) == 0) {
        return;
      }
      meSetSubState(strategy, succeeded != 0 ? kStateCelebrate : kStateGiveUp);
      return;
    case kStateGiveUp:
      if (GoalListEmpty(mind)) {
        meBadBehaviourDone(strategy);
      }
      return;
    case kStateCelebrate: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      const int32_t tag = actor->_pinata.tag;
      DropItemList(strategy);
      if (tag == kTagAfterSmash && entityStrategyPinataSelectorTryToDo(strategy, kStrategyAfterSmash, &strategy->_selector) != 0) {
        return;
      }
      meBadBehaviourDone(strategy);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82475750, entityStrategyPinataAnimalIdPestAttackPlantTick);

// entityStrategyPinataAnimalIdPestFillInPondExitInterrupted(strategy): a quick stand linked in by hand (the inlined
// actorMindGoalAdd) and sub state 48. The linker placed this FillInPond slot here.
void entityStrategyPinataAnimalIdPestFillInPondExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
  strategy->subState = 48;
}
DETIP_NATIVE(sub_8247E1B8, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted);

}  // namespace detip::native::entity
