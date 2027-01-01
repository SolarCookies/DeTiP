// entity_strategy_pinata_animal_id_pestpoisonanimal, native: the pest strategy that feeds an animal something
// poisonous.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStrategyPestPoisonAnimal = 1163;
constexpr int32_t kStrategyIdChaseAway = 1066;  // tried when no animal can be reached

constexpr int32_t kStateWalk = 3;
constexpr int32_t kStateDone = 24;
constexpr int32_t kStateFailed = 40;
constexpr int32_t kStatePoisoning = 46;
constexpr int32_t kStateClaim = 115;  // claiming the target as food
constexpr int32_t kStateFindPrey = 134;

constexpr float kAttackTime = 5.0f;          // 820E6E90
constexpr float kInterruptedHealth = 0.25f;  // 8212F904
constexpr uint32_t kEatModePrey = 8;

// The target and the actor stop ignoring each other.
void UnignoreTarget(avatar::avatarInst_s* actor, avatar::avatarInst_s* target) {
  if (target != nullptr && avatar::meRemoveIgnoreAvatar(actor, target) != 0) {
    avatar::meRemoveIgnoreAvatar(target, actor);
  }
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t subState) {
  entityStrategyPinataAnimalIdPestPoisonAnimal_meSetSubState(strategy, static_cast<uint32_t>(subState));
}

// A failed claim or bite: the food source let go, and the pest is disappointed (40).
void Fail(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  SetSubState(strategy, kStateFailed);
}

// entityStrategyPinataAnimalIdPestPoisonAnimal_meIsEdibleCallback(search, avatar) (stage 1 meIsEdibleCallback): an
// animal that can be poisoned: hungry (body +1060), not sick (+1048), not a wildcard animal, and, with a searcher,
// meeting the searcher's requirement 8 (as the egg eating pest's filter).
int32_t meIsEdibleCallback(void* search, avatar::avatarInst_s* avatar) {
  if (BodyFlag(avatar, kBodyHungry) == 0 || BodyFlag(avatar, kBodySick) != 0) {
    return 0;
  }
  if (IsWildcardAnimal(avatar)) {
    return 0;
  }
  if (search == nullptr) {
    return 1;
  }
  avatar::avatarInst_s* actor = *static_cast<avatar::avatarInst_s**>(search);
  requirements::requirementsManagerUnit_s* unit = PinataActorOf(actor)->juice.requirementsUnit;
  const requirements::reqAnimal_Structure_s* requirement = unit != nullptr ? static_cast<const requirements::reqAnimal_Structure_s*>(unit->requirements[8]) : nullptr;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  garden::gardenMain_s* garden = juice != nullptr ? static_cast<garden::gardenMain_s*>(juice->garden) : nullptr;
  return requirements::requirementsMet(garden, requirement, avatar, 0, actor, nullptr) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8247CED0, meIsEdibleCallback);

}  // namespace

// entityStrategyPinataAnimalIdPestPoisonAnimalIntendToDo(strategy): 1 when there is an animal to poison, else 0.
float entityStrategyPinataAnimalIdPestPoisonAnimalIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestPoisonAnimal, 46, 1, meIsEdibleCallback, 1, 0, 0, 0, 0);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8247C298, entityStrategyPinataAnimalIdPestPoisonAnimalIntendToDo);

// entityStrategyPinataAnimalIdPestPoisonAnimalInit(strategy): looking for prey, the attack timer at 5 seconds.
void entityStrategyPinataAnimalIdPestPoisonAnimalInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_eat.mode = 0;
  SetSubState(strategy, kStateFindPrey);
  strategy->generalTimer = kAttackTime;
}
DETIP_NATIVE(sub_8247C310, entityStrategyPinataAnimalIdPestPoisonAnimalInit);

// entityStrategyPinataAnimalIdPestPoisonAnimalRelease(strategy): the target and the pest stop ignoring each other, a
// pending eat is logged, the food source cleaned up and the item list dropped.
void entityStrategyPinataAnimalIdPestPoisonAnimalRelease(entityStrategyPinataAnimalInst_s* strategy) {
  UnignoreTarget(Actor(strategy), strategy->_pestTargetItem.selectedItem);
  if (strategy->_eat.rememberEating != 0) {
    avatar::avatarInst_s* actor = Actor(strategy);
    entityStrategyPinataAnimalEat_meLogEat(strategy, actor, ActorBody(actor), strategy->_eat.foodSource);
    strategy->_eat.rememberEating = 0;
  }
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  DropItemList(strategy);
}
DETIP_NATIVE(sub_8247C358, entityStrategyPinataAnimalIdPestPoisonAnimalRelease);

// entityStrategyPinataAnimalIdPestPoisonAnimalExitInterrupted(strategy): an interrupted poisoning still leaves the
// target at a quarter of its health; the target and the pest stop ignoring each other (asked twice, as the original
// does), the eat strategy exits, and a GetStandingQuick goal is linked in by hand with sub state 48.
void entityStrategyPinataAnimalIdPestPoisonAnimalExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  UnignoreTarget(actor, strategy->_pestTargetItem.selectedItem);
  if (strategy->subState == kStatePoisoning) {
    avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
    if (target != nullptr) {
      support::supportPinataMsg_Send_SetHealth(target, kInterruptedHealth, 2, 0);
    }
  }
  UnignoreTarget(actor, strategy->_pestTargetItem.selectedItem);
  entityStrategyPinataAnimalEatExitInterrupted(strategy);
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
  strategy->subState = 48;
}
DETIP_NATIVE(sub_8247C8E8, entityStrategyPinataAnimalIdPestPoisonAnimalExitInterrupted);

// entityStrategyPinataAnimalIdPestPoisonAnimalTick(strategy): 134 paths to the next animal, ignoring it as it walks
// (3); with none reachable it tries to chase away (blocking the harm strategies for the owner's delay) or fails (40).
// 3 walks up to it (115); 115 waits for the claim; 46 plays the vampire effect and the eat until the attack time is
// up, then leaves the animal at a quarter of its health and cheers (24). After 24 or 40 the food source is let go and
// the bad behaviour counted.
void entityStrategyPinataAnimalIdPestPoisonAnimalTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (strategy->subState) {
    case kStateFindPrey:
      result = 0;
      if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 1, &result) != 0) {
        avatar::avatarDeflectAddIgnoreAvatar(actor, strategy->_pestTargetItem.selectedItem);
        SetSubState(strategy, kStateWalk);
        return;
      }
      if (result == 0) {
        return;
      }
      if (TryToDo(strategy, kStrategyIdChaseAway) == 0) {
        SetSubState(strategy, kStateFailed);
        return;
      }
      entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
      BlockHarm(strategy);
      return;
    case kStateWalk:
      if (strategy->_pestTargetItem.selectedItem == nullptr) {
        SetSubState(strategy, kStateFailed);
        return;
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        return;
      }
      SetSubState(strategy, result != 0 ? kStateClaim : kStateFailed);
      return;
    case kStateClaim:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kStatePoisoning);
      }
      return;
    case kStatePoisoning: {
      if (strategy->_pestPoisonAnimal == nullptr) {
        const auto* params = reinterpret_cast<const PestPoisonAnimalParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyPestPoisonAnimal));
        auto* memory = static_cast<fx::effectPinataVampire*>(Allocate(sizeof(fx::effectPinataVampire)));
        fx::effectPinataVampire* effect = nullptr;
        if (memory != nullptr) {
          effect = fx::effectPinataVampire__effectPinataVampire(memory, actor->scene, actor, strategy->_pestTargetItem.selectedItem, params->dropModel);
        }
        strategy->_pestPoisonAnimal = effect;
      }
      if (WordSet(strategy->generalTimer)) {
        CountDown(&strategy->generalTimer, actor);
      }
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (strategy->_pestTargetItem.selectedItem == nullptr) {
        entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
        SetSubState(strategy, kStateFailed);
        return;
      }
      if (strategy->generalTimer > 0.0f) {
        AddTransitionThenStand(mind, kTransitionEat);
        return;
      }
      entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      if (target != nullptr) {
        support::supportPinataMsg_Send_SetHealth(target, kInterruptedHealth, 1, 0);
      }
      SetSubState(strategy, kStateDone);
      fx::effectPinataVampire* effect = strategy->_pestPoisonAnimal;
      if (effect != nullptr) {
        effect->victim = nullptr;
      }
      return;
    }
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
DETIP_NATIVE(sub_8247C3E0, entityStrategyPinataAnimalIdPestPoisonAnimalTick);

// entityStrategyPinataAnimalIdPestPoisonAnimal_meSetSubState(strategy, subState): 134 starts from the first item and
// stands; 3 walks up to the animal; 115 claims its food source (one more use) when it is edible where it is and still
// a prey, and starts the eat; 46 turns to the animal (still a prey) and plays the eat transition; 24 cheers; 40 is
// disappointed. A failed claim or bite ends in 40.
void entityStrategyPinataAnimalIdPestPoisonAnimal_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kStateFindPrey:
      strategy->_pestTargetItem.itemIndex = 0;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStateWalk: {
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy)->moveMask = 3;
      entityStrategyPinataAnimalMoveToActorX(&context, strategy->_pestTargetItem.selectedItem);
      return;
    }
    case kStateClaim: {
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      scene::scenePinataFoodSource_s* source = target != nullptr ? support::supportPinataMsg_Send_GetFoodSource(target) : nullptr;
      if (source == nullptr || !FoodSourceClaimable(source)) {
        Fail(strategy);
        return;
      }
      avatar::avatarInst_s* searcher = actor;
      FoodSourceAddUse(source);
      EatClaim(strategy, source);
      if (meIsEdibleCallback(&searcher, strategy->_pestTargetItem.selectedItem) == 0 || entityStrategyPinataAnimalEatBegin(strategy, kEatModePrey) == 0) {
        Fail(strategy);
      }
      return;
    }
    case kStatePoisoning: {
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      avatar::avatarInst_s* searcher = actor;
      if (target == nullptr || meIsEdibleCallback(&searcher, target) == 0) {
        Fail(strategy);
        return;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(strategy->_pestTargetItem.selectedItem, &pos);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      AddTransitionThenStand(mind, kTransitionEat);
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
DETIP_NATIVE(sub_8247C9C8, entityStrategyPinataAnimalIdPestPoisonAnimal_meSetSubState);

}  // namespace detip::native::entity
