// entity_strategy_pinata_animal_id_pesttrample, native: the PestTrample strategy: a pest roars at what it found and
// charges through it.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStrategyPestTrample = 1171;
constexpr int32_t kStrategyAfterTrample = 1096;
constexpr int32_t kGardenRegionGarden = 3;
constexpr uint32_t kBodyTrampling = 1114;      // body flag: the body breaks through what it walks into
constexpr uint32_t kBodyLeaving = 1133;        // body flag: the pest is on its way out
constexpr float kBreakThroughRadius = 500.0f;  // 82161768
constexpr float kRoarTurnTime = 3.0f;          // 0x8212B3DC

constexpr uint32_t kStateCharge = 3;
constexpr uint32_t kStateDone = 24;
constexpr uint32_t kStateFailed = 40;
constexpr uint32_t kStateFindTarget = 134;

// The first avatar of the item list.
avatar::avatarInst_s* FirstItem(entityStrategyPinataAnimalInst_s* strategy) {
  return *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(static_cast<uint8_t*>(strategy->_pestTargetItem.itemList.base));
}

// entityStrategyPinataAnimalIdPestTrample_meBeginApproachTarget(strategy, target): the charge at the target: the pest
// ignores what it can break through within 500, crosses reluctant surfaces, and walks there clipping through and
// ignoring obstructions, without slowing down or stopping close.
void meBeginApproachTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target) {
  avatar::avatarInst_s* actor = Actor(strategy);
  ml::mlVec pos{0.0f, 0.0f, 0.0f};
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  avatar::avatarPosGet(target, &pos);
  support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, kBreakThroughRadius, 1);
  BodyFlag(ActorBody(actor), kBodyTrampling) = 1;
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 1);
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.decel = 0;
  context.allowClipping = 1;
  context.isWillingToCrossBoundaries = 1;
  context.finishWhenStationary = 0;
  context.ignoreObstructions = 1;
  context.makeDestinationSafe = 0;
  context.ignoreCloseEnoughCheck = 1;
  meMoveToPosition(&context, &pos);
}
DETIP_NATIVE(sub_824814E8, meBeginApproachTarget);

// meIsTrampleTargetCallback(search, avatar) (name proposed, 824815D0 has none in IDA): what a pest tramples: not of tag
// class 10, and not tag 733, 2221 or 849 to 853.
int32_t meIsTrampleTargetCallback(void* search, avatar::avatarInst_s* avatar) {
  if (avatar->_pinata.tagClass == 10) {
    return 0;
  }
  const int32_t tag = avatar->_pinata.tag;
  if (tag > 853) {
    return tag != 2221 ? 1 : 0;
  }
  if (tag >= 849) {
    return 0;
  }
  return tag != 733 ? 1 : 0;
}
DETIP_NATIVE(sub_824815D0, meIsTrampleTargetCallback);

// entityStrategyPinataAnimalIdPestTrample_meDoSomething(strategy): the item list dropped, the harm strategies blocked,
// a bad behaviour counted and the pest marked to leave; it tries strategy 1096, else leaves or picks something else.
void meDoSomething(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  DropItemList(strategy);
  BlockHarmStrategies(strategy);
  strategy->_pestSelectBehaviour.numTimesBadBehaviourDone += 1;
  BodyFlag(ActorBody(actor), kBodyLeaving) = 1;
  if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyAfterTrample, &strategy->_selector) != 0) {
    return;
  }
  if (entityStrategyPinataAnimalIdPestExitGardenIfNeeded(strategy, 1) != 0) {
    return;
  }
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}
DETIP_NATIVE(sub_82481610, meDoSomething);

}  // namespace

// entityStrategyPinataAnimalIdPestTrampleCanDo(strategy) (name proposed, 82480C68 has none in IDA): 1 in the garden,
// else 0.
float entityStrategyPinataAnimalIdPestTrampleCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t region = support::supportPinataAvatarGetGardenRegionAtPosition(Actor(strategy));
  return region == kGardenRegionGarden ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82480C68, entityStrategyPinataAnimalIdPestTrampleCanDo);

// entityStrategyPinataAnimalIdPestTrampleIntendToDo(strategy): 1 when there is something to trample, else 0.
float entityStrategyPinataAnimalIdPestTrampleIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestTrample, 46, 0, meIsTrampleTargetCallback, 2, 0, 0, 0, 0);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82480CB8, entityStrategyPinataAnimalIdPestTrampleIntendToDo);

// entityStrategyPinataAnimalIdPestTrampleInit(strategy): looking for a target.
void entityStrategyPinataAnimalIdPestTrampleInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdPestTrample_meSetSubState(strategy, kStateFindTarget);
}
DETIP_NATIVE(sub_82480D30, entityStrategyPinataAnimalIdPestTrampleInit);

// entityStrategyPinataAnimalIdPestTrampleRelease(strategy): the target and the pest stop ignoring each other, the pest
// stops crossing reluctant surfaces and breaking through, and the item list is dropped.
void entityStrategyPinataAnimalIdPestTrampleRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  if (target != nullptr && avatar::meRemoveIgnoreAvatar(actor, target) != 0) {
    avatar::meRemoveIgnoreAvatar(target, actor);
  }
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 0);
  BodyFlag(ActorBody(actor), kBodyTrampling) = 0;
  DropItemList(strategy);
}
DETIP_NATIVE(sub_82480D38, entityStrategyPinataAnimalIdPestTrampleRelease);

// entityStrategyPinataAnimalIdPestTrampleTick(strategy): 134 charges (3) once the roar is over; 3 keeps breaking
// through what is in the way while the charge runs, then cheers (24) or is disappointed (40); after either the leave
// timer is cleared and the pest moves on.
void entityStrategyPinataAnimalIdPestTrampleTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t reached = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateFindTarget:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdPestTrample_meSetSubState(strategy, kStateCharge);
      }
      return;
    case kStateCharge:
      support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, kBreakThroughRadius, 1);
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      entityStrategyPinataAnimalIdPestTrample_meSetSubState(strategy, reached != 0 ? kStateDone : kStateFailed);
      return;
    case kStateDone:
    case kStateFailed:
      if (GoalListEmpty(mind)) {
        strategy->_pestSelectBehaviour.leaveTimer = 0.0f;  // 0x8215C724
        meDoSomething(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82480DB0, entityStrategyPinataAnimalIdPestTrampleTick);

// entityStrategyPinataAnimalIdPestTrample_meSetSubState(strategy, subState): 3 charges at the first item (fails, 40,
// with none); 134 starts from the first item again, stands, turns to it and roars; 24 cheers; 40 is disappointed.
void entityStrategyPinataAnimalIdPestTrample_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  const ds::dsList2_s& items = strategy->_pestTargetItem.itemList;
  switch (subState) {
    case kStateCharge:
      if (static_cast<uint8_t*>(items.top) != static_cast<uint8_t*>(items.base)) {
        meBeginApproachTarget(strategy, FirstItem(strategy));
        return;
      }
      strategy->subState = kStateFailed;
      AddDisappointGoals(ActorMind(Actor(strategy)));
      return;
    case kStateFindTarget:
      strategy->_pestTargetItem.itemIndex = 0;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, FirstItem(strategy), kRoarTurnTime);
      AddTransitionGoal(mind, kTransitionRoar);
      return;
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
DETIP_NATIVE(sub_824810D8, entityStrategyPinataAnimalIdPestTrample_meSetSubState);

}  // namespace detip::native::entity
