// entity_strategy_pinata_animal_id_pestrotfruitveg, native: the PestRotFruitVeg strategy: a pest walks up to fruit or
// vegetables and rots them.

#include <bit>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"
#include "game/obj/obj.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStrategyPestRotFruitVeg = 1166;
constexpr int32_t kStrategyIdLeaveGarden = 1066;

// The sub states.
constexpr uint32_t kStateApproach = 3;
constexpr uint32_t kStateCheer = 24;
constexpr uint32_t kStateDisappointed = 40;
constexpr uint32_t kStateRot = 124;
constexpr uint32_t kStateFindProduce = 134;
constexpr uint32_t kStateWait = 151;

constexpr uint32_t kInterruptStop = 0x10000080u;  // the interrupt that stops the walk
constexpr uint32_t kMsgCanRot = 367;              // answered at +4: nonzero while the produce can still be rotted
constexpr uint32_t kBodyInGarden = 1139;          // body flag
constexpr float kMovedTooFar = 1024.0f;           // 0x821617FC: the squared distance the produce may move
constexpr float kReachScale = 4.0f;               // 0x8216118C: the walk stops this many body radii away
constexpr float kStopWaitMin = 1.0f;              // 0x8215C734
constexpr float kStopWaitMax = 2.0f;              // 0x820E6F80
constexpr float kTurnSeconds = 1.0f;              // 0x8215C734

// Message 367, answered by the produce.
struct MsgCanRot_s {
  obj::objMsg_s header;
  int32_t canRot;  // +4
};

void SetState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  entityStrategyPinataAnimalIdPestRotFruitVeg_meSetSubState(strategy, state);
}

}  // namespace

// entityStrategyPinataAnimalIdPestRotFruitVegIntendToDo(strategy): 1 when there is fruit or veg to rot, else 0.
float entityStrategyPinataAnimalIdPestRotFruitVegIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestRotFruitVeg, 46, 0, entityStrategyPinataAnimalIdPestRotFruitVeg_meIsValidCallback, 1, 0, 0, 0, 0);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8247DC48, entityStrategyPinataAnimalIdPestRotFruitVegIntendToDo);

// entityStrategyPinataAnimalIdPestRotFruitVegInit(strategy): the remembered produce position set far away, then
// looking for produce.
void entityStrategyPinataAnimalIdPestRotFruitVegInit(entityStrategyPinataAnimalInst_s* strategy) {
  const float far = std::bit_cast<float>(0x7F7FFFFFu);  // 82161304: FLT_MAX
  ml::mlVec& wp = strategy->_pestBreakProduce.targetItemOriginalWp;
  wp = {far, far, far};
  entityStrategyPinataAnimalIdPestRotFruitVeg_meSetSubState(strategy, kStateFindProduce);
}
DETIP_NATIVE(sub_8247DCC0, entityStrategyPinataAnimalIdPestRotFruitVegInit);

// entityStrategyPinataAnimalIdPestRotFruitVegTick(strategy): a pest outside the garden is done. 134 paths to the next
// produce in the list (3), or leaves the garden when the list ran out (the harm strategies blocked), else gives up
// (40); 3 walks to the produce while it can still be rotted and has not moved more than 32 away (else leaves the
// garden or gives up), waiting (151) when stopped and rotting it (124) on arrival; 124 cheers (24); 151 walks again;
// 24 and 40 finish. Each waits for its goals first.
void entityStrategyPinataAnimalIdPestRotFruitVegTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t reached = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t stopped = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptStop);
  if (BodyFlag(ActorBody(actor), kBodyInGarden) == 0) {
    meSecondaryBehaviourDone(strategy);
    return;
  }
  const auto goalsDone = [mind] { return GoalListEmpty(mind); };
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateFindProduce:
      reached = 0;
      if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 0, &reached) != 0) {
        SetState(strategy, kStateApproach);
        return;
      }
      if (reached == 0) {
        return;
      }
      if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdLeaveGarden, &strategy->_selector) == 0) {
        SetState(strategy, kStateDisappointed);
        return;
      }
      // Retail reads the delay through a null stats record when the actor has none (guest address 2108).
      BlockHarmStrategies(strategy);
      return;
    case kStateApproach: {
      avatar::avatarInst_s* produce = strategy->_pestTargetItem.selectedItem;
      if (produce == nullptr) {
        SetState(strategy, kStateDisappointed);
        return;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(produce, &pos);
      const ml::mlVec& wp = strategy->_pestBreakProduce.targetItemOriginalWp;
      const float movedSqr = DistanceSq(pos, wp);
      if (movedSqr > kMovedTooFar) {
        if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdLeaveGarden, &strategy->_selector) == 0) {
          SetState(strategy, kStateDisappointed);
        }
        return;
      }
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      MsgCanRot_s msg{};
      obj::objMsgInit(&msg.header, kMsgCanRot);
      msg.canRot = 0;
      obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(target), &msg.header);
      if (msg.canRot == 0) {
        SetState(strategy, kStateDisappointed);
        return;
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        if (stopped != 0) {
          SetState(strategy, kStateWait);
        }
        return;
      }
      if (stopped != 0) {
        SetState(strategy, kStateWait);
        return;
      }
      SetState(strategy, reached != 0 ? kStateRot : kStateDisappointed);
      return;
    }
    case kStateCheer:
    case kStateDisappointed:
      if (goalsDone()) {
        meSecondaryBehaviourDone(strategy);
      }
      return;
    case kStateRot:
      if (goalsDone()) {
        SetState(strategy, kStateCheer);
      }
      return;
    case kStateWait:
      if (goalsDone()) {
        SetState(strategy, kStateApproach);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8247DCE0, entityStrategyPinataAnimalIdPestRotFruitVegTick);

// entityStrategyPinataAnimalIdPestRotFruitVeg_meSetSubState(strategy, state): 134 starts the item list over and
// stands; 3 walks to the front of the produce (stopping four body radii away) and remembers where it was (40 without
// produce); 151 waits a second or two; 124 sets the body's rot target, stands, turns to the produce and rots it (40
// without produce); 24 cheers; 40 looks disappointed.
void entityStrategyPinataAnimalIdPestRotFruitVeg_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateFindProduce:
      strategy->_pestTargetItem.itemIndex = 0;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStateApproach: {
      avatar::avatarInst_s* produce = strategy->_pestTargetItem.selectedItem;
      if (produce == nullptr) {
        SetState(strategy, kStateDisappointed);
        return;
      }
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.useFrontPosition = 1;
      actor::actorBodyInst_s* moverBody = ActorBody(actor);
      const float size = moverBody->actor->scale.z * moverBody->radius;
      context.radiusThreshold = size * kReachScale;
      entityStrategyPinataAnimalMoveToAvatarX(&context, produce);
      avatar::avatarPosGet(strategy->_pestTargetItem.selectedItem, &strategy->_pestBreakProduce.targetItemOriginalWp);
      return;
    }
    case kStateWait:
      AddWaitGoal(mind, kStopWaitMin, kStopWaitMax);
      return;
    case kStateRot: {
      avatar::avatarInst_s* produce = strategy->_pestTargetItem.selectedItem;
      if (produce == nullptr) {
        SetState(strategy, kStateDisappointed);
        return;
      }
      reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->targetAvatar = produce;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_pestTargetItem.selectedItem, kTurnSeconds);
      AddTransitionThenStand(mind, kTransitionRotTarget);
      return;
    }
    case kStateCheer:
      AddCheerGoals(mind);
      return;
    case kStateDisappointed:
      AddDisappointGoals(mind);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8247E228, entityStrategyPinataAnimalIdPestRotFruitVeg_meSetSubState);

}  // namespace detip::native::entity
