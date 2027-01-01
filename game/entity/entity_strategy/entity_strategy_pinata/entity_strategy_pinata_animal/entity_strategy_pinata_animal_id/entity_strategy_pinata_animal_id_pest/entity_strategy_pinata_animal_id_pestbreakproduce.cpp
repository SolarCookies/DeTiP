// entity_strategy_pinata_animal_id_pestbreakproduce, native: the PestBreakProduce strategy: a pest finds produce, walks
// to it and smashes it.

#include <bit>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStrategyPestBreakProduce = 1153;
constexpr int32_t kStrategyAfterProduce = 1066;  // tried once no produce is left, or the produce moved away
constexpr uint32_t kInterruptMask = 0x10000080;
constexpr uint32_t kBodyInGarden = 1139;  // body flag

// Sub states.
constexpr uint32_t kStateMove = 3;
constexpr uint32_t kStateSmash = 8;
constexpr uint32_t kStateCelebrate = 24;
constexpr uint32_t kStateGiveUp = 40;
constexpr uint32_t kStateFindProduce = 134;
constexpr uint32_t kStatePause = 151;

constexpr float kMovedAwaySqr = 1024.0f;  // 821617FC: 32 squared
constexpr float kPauseMin = 1.0f;
constexpr float kPauseMax = 2.0f;         // 820E6F80

// entityStrategyPinataAnimalIdPestBreakProduce_meSetSubState(strategy, state): leaving the smash frees its assets;
// each state sets up its goals. The walk remembers where the produce was.
void meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->subState == static_cast<int32_t>(kStateSmash)) {
    ReleaseSmash(strategy, actor);
  }
  strategy->subState = static_cast<int32_t>(state);
  switch (state) {
    case kStateFindProduce:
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
      ml::mlVec pos;
      entityStrategyPinataAnimalSmashFindApproachPosition(strategy, &pos, target);
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy)->moveCloseWhenFail = 1;
      meMoveToPosition(&context, &pos);
      avatar::avatarPosGet(strategy->_pestTargetItem.selectedItem, &strategy->_pestBreakProduce.targetItemOriginalWp);
      return;
    }
    case kStatePause:
      AddWaitGoal(mind, kPauseMin, kPauseMax);
      return;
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
DETIP_NATIVE(sub_824768C0, meSetSubState);

}  // namespace

// entityStrategyPinataAnimalIdPestBreakProduceIntendToDo(strategy): 1 when there is produce to break, else 0.
float entityStrategyPinataAnimalIdPestBreakProduceIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestBreakProduce, 25, 0, entityStrategyPinataAnimalIdPestBreakProduce_meIsValidCallback, 1, 0, 0, 0, 0);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824762D8, entityStrategyPinataAnimalIdPestBreakProduceIntendToDo);

// entityStrategyPinataAnimalIdPestBreakProduceInit(strategy): the smash state reset, the remembered produce position
// set far away, then looking for produce.
void entityStrategyPinataAnimalIdPestBreakProduceInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_smash.mode = 0;
  strategy->_smash.target = nullptr;
  asset::assetDbPackageManagerInitLoadUnit(&strategy->_smash.loadUnit.unit);
  const float far = std::bit_cast<float>(0x7F7FFFFFu);  // 82161304: FLT_MAX
  ml::mlVec& wp = strategy->_pestBreakProduce.targetItemOriginalWp;
  wp = {far, far, far};
  meSetSubState(strategy, kStateFindProduce);
}
DETIP_NATIVE(sub_82476350, entityStrategyPinataAnimalIdPestBreakProduceInit);

// entityStrategyPinataAnimalIdPestBreakProduceRelease(strategy) (name proposed, 824763B0 has none in IDA): the smash
// released and the item list dropped when this strategy built it.
void entityStrategyPinataAnimalIdPestBreakProduceRelease(entityStrategyPinataAnimalInst_s* strategy) {
  ReleaseSmash(strategy, Actor(strategy));
  DropOwnItemList(strategy);
}
DETIP_NATIVE(sub_824763B0, entityStrategyPinataAnimalIdPestBreakProduceRelease);

// entityStrategyPinataAnimalIdPestBreakProduceTick(strategy): find produce, walk to it (giving up when it moved more
// than 32 away), smash it, cheer or give up. An interrupt pauses the walk. A pest out of the garden is done.
void entityStrategyPinataAnimalIdPestBreakProduceTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t succeeded = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask);
  if (BodyFlag(ActorBody(actor), kBodyInGarden) == 0) {
    meSecondaryBehaviourDone(strategy);
    return;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateFindProduce:
      succeeded = 0;
      if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 0, &succeeded) != 0) {
        meSetSubState(strategy, kStateMove);
        return;
      }
      if (succeeded == 0) {
        return;
      }
      if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyAfterProduce, &strategy->_selector) == 0) {
        meSetSubState(strategy, kStateGiveUp);
        return;
      }
      BlockHarmStrategies(strategy);
      return;
    case kStateMove: {
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      if (target == nullptr) {
        meSetSubState(strategy, kStateGiveUp);
        return;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(target, &pos);
      const ml::mlVec& wp = strategy->_pestBreakProduce.targetItemOriginalWp;
      const float distanceSqr = DistanceSq(pos, wp);
      if (!(distanceSqr <= kMovedAwaySqr)) {  // a NaN distance counts as moved away
        if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyAfterProduce, &strategy->_selector) == 0) {
          meSetSubState(strategy, kStateGiveUp);
        }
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
      meSetSubState(strategy, succeeded != 0 ? kStateSmash : kStateGiveUp);
      return;
    }
    case kStatePause:
      if (GoalListEmpty(mind)) {
        meSetSubState(strategy, kStateMove);
      }
      return;
    case kStateSmash:
      if (entityStrategyPinataAnimalSmashTick(strategy, &succeeded) == 0) {
        return;
      }
      meSetSubState(strategy, succeeded != 0 ? kStateCelebrate : kStateGiveUp);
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
DETIP_NATIVE(sub_82476410, entityStrategyPinataAnimalIdPestBreakProduceTick);

}  // namespace detip::native::entity
