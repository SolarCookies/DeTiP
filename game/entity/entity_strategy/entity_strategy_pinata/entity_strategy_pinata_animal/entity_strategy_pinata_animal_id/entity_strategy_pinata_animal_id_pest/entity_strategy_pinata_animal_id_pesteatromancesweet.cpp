// entity_strategy_pinata_animal_id_pesteatromancesweet, native: the PestEatRomanceSweet strategy: a pest finds a
// romance sweet, walks to it and eats it (the seed eating pest's sub states). The item list removal the pests share
// sits here too.

#include <cstring>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStrategyPestEatRomanceSweet = 1158;
constexpr int32_t kStrategyOnFoundBlocked = 1066;  // tried when the path search found an item it cannot reach
constexpr uint32_t kInterruptPest = 0x10000080;
constexpr uint32_t kBodyInGarden = 1139;  // body flag

constexpr uint32_t kStateWalk = 3;  // to the sweet
constexpr uint32_t kStateAte = 24;
constexpr uint32_t kStateGiveUp = 40;
constexpr uint32_t kStateEat = 46;
constexpr uint32_t kStateFindFood = 134;
constexpr uint32_t kStateInterrupted = 151;

void SetState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  entityStrategyPinataAnimalIdPestEatSeed_meSetSubState(strategy, state);
}

// The food source cleaned up and the harm done (blocked, counted, maybe leaving).
void FinishHarm(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  meBadBehaviourDone(strategy);
}

}  // namespace

// entityStrategyPinataAnimalIdPestCommonRemoveItem(strategy, item) (name proposed, 82478D10 has none in IDA): the item
// taken out of the item list (found by its pointer, the blocks after it moved down), the next index kept on the same
// candidate, and the selected item cleared when it was the item.
void entityStrategyPinataAnimalIdPestCommonRemoveItem(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* item) {
  entityStrategyPinataAnimalPestTargetItem_s& items = strategy->_pestTargetItem;
  ds::dsList2_s& list = items.itemList;
  uint8_t* end = list.top;
  uint32_t index = 0;
  uint8_t* block = list.base;
  while (block < end && static_cast<avatar::avatarInst_s*>(*reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block)) != item) {
    block += sizeof(Ptr<avatar::avatarInst_s>);
    ++index;
  }
  if (block < end) {
    const uint32_t size = list.blockSize;
    uint8_t* removed = static_cast<uint8_t*>(list.base) + size * index;
    uint8_t* last = static_cast<uint8_t*>(list.top) - size;
    if (removed < last) {
      std::memmove(removed, removed + size, static_cast<size_t>(last - removed));
    }
    list.listSize = static_cast<uint16_t>(list.listSize - 1);
    list.top = static_cast<uint8_t*>(list.top) - list.blockSize;
    if (index < static_cast<uint32_t>(items.itemIndex)) {
      --items.itemIndex;
    }
  }
  if (item == items.selectedItem) {
    items.selectedItem = nullptr;
  }
}
DETIP_NATIVE(sub_82478D10, entityStrategyPinataAnimalIdPestCommonRemoveItem);

// entityStrategyPinataAnimalIdPestEatRomanceSweetIntendToDo(strategy): 1 when there are romance sweets to eat, else 0.
float entityStrategyPinataAnimalIdPestEatRomanceSweetIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestEatRomanceSweet, 35, 0, mePestEatSickAnimalCanTarget, 1, 0, 0, 0, 0);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82478DD8, entityStrategyPinataAnimalIdPestEatRomanceSweetIntendToDo);

// entityStrategyPinataAnimalIdPestEatRomanceSweetInit(strategy): eats like the seed eating pest, from looking for
// food.
void entityStrategyPinataAnimalIdPestEatRomanceSweetInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_eat.mode = 0;
  entityStrategyPinataAnimalIdPestEatSeed_meSetSubState(strategy, kStateFindFood);
}
DETIP_NATIVE(sub_82478E50, entityStrategyPinataAnimalIdPestEatRomanceSweetInit);

// entityStrategyPinataAnimalIdPestEatRomanceSweetRelease(strategy): an eat still to remember logged, the food source
// cleaned up and the item list dropped.
void entityStrategyPinataAnimalIdPestEatRomanceSweetRelease(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_eat.rememberEating != 0) {
    avatar::avatarInst_s* actor = Actor(strategy);
    entityStrategyPinataAnimalEat_meLogEat(strategy, actor, ActorBody(actor), strategy->_eat.foodSource);
    strategy->_eat.rememberEating = 0;
  }
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  DropItemList(strategy);
}
DETIP_NATIVE(sub_82478E60, entityStrategyPinataAnimalIdPestEatRomanceSweetRelease);

// entityStrategyPinataAnimalIdPestEatRomanceSweetTick(strategy): out of the garden the pest is done. It looks for a
// sweet it can reach (an unreachable one offers strategy 1066, after which the harm strategies stay blocked), walks to
// it, eats it and cheers or looks disappointed; an interruption on the way makes it wait for its goals and walk again.
void entityStrategyPinataAnimalIdPestEatRomanceSweetTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  uint32_t finished = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptPest);
  if (BodyFlag(ActorBody(actor), kBodyInGarden) == 0) {
    FinishHarm(strategy);
    return;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateWalk: {
      if (strategy->_pestTargetItem.selectedItem == nullptr) {
        SetState(strategy, kStateGiveUp);
        return;
      }
      const int32_t arrived = entityStrategyPinataAnimalMoveTickX(strategy, &result);
      if (interrupted != 0) {
        SetState(strategy, kStateInterrupted);
        return;
      }
      if (arrived == 0) {
        return;
      }
      SetState(strategy, result != 0 ? kStateEat : kStateGiveUp);
      return;
    }
    case kStateAte:
    case kStateGiveUp:
      if (GoalListEmpty(mind)) {
        FinishHarm(strategy);
      }
      return;
    case kStateEat:
      if (entityStrategyPinataAnimalEatTick(strategy, &result, &finished) == 0) {
        return;
      }
      if (finished != 0) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
        return;
      }
      SetState(strategy, result != 0 ? kStateAte : kStateGiveUp);
      return;
    case kStateFindFood:
      result = 0;
      if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 0, &result) != 0) {
        SetState(strategy, kStateWalk);
        return;
      }
      if (result == 0) {
        return;
      }
      if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyOnFoundBlocked, &strategy->_selector) == 0) {
        SetState(strategy, kStateGiveUp);
        return;
      }
      entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
      // Retail reads the delay from guest address 2108 for an actor without stats; natively AnimalStats gives null to
      // the accessor.
      BlockHarmStrategies(strategy);
      return;
    case kStateInterrupted:
      if (GoalListEmpty(mind)) {
        SetState(strategy, kStateWalk);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82478EC8, entityStrategyPinataAnimalIdPestEatRomanceSweetTick);

}  // namespace detip::native::entity
