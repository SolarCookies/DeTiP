// entity_strategy_pinata_animal_id_trampleruffian, native: the strategy where an animal tramples a ruffian that came
// close.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_support_id11.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The trample's sub states.
constexpr uint32_t kStateCharge = 3;
constexpr uint32_t kStateCelebrate = 24;
constexpr uint32_t kStateFail = 40;
constexpr uint32_t kStateGone = 43;
constexpr uint32_t kStateRoar = 126;
constexpr uint32_t kStateStart = 134;
constexpr uint32_t kStateHit = 151;

constexpr uint32_t kStrategyRuffianStunned = 1124;  // the ruffian's strategy once it was hit
constexpr int32_t kStrategySpecialAbilityAuto = 1214;
constexpr uint32_t kMsgCanTrample = 559;            // {559, ruffian, answer}: asked of every controller in its scene

constexpr float kTurnSeconds = 3.0f;    // 0x8212B3DC
constexpr float kGiveUpTime = 10.0f;    // 0x8210A9F4
constexpr float kChargeRadius = 2.0f;   // 0x820E6F80

// objMsg_e 559: whether a ruffian may be trampled; a controller answers at +8.
struct entityMsgCanTrample_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> ruffian;  // +0x04
  uint32_t answer;                    // +0x08
};

// Whether the animal can path from `from` to `to`.
bool CanPath(avatar::avatarInst_s* actor, const ml::mlVec* from, const ml::mlVec* to) {
  ds::dsList_s* path = nullptr;
  return support::supportPinataAStarReachCanPathFromActorToPosition(&path, actor, from, to, 0) != 0;
}

// The animal gives up on the ruffian: its body remembers it (+2860), special abilities are blocked for 10 seconds and it
// does something else.
void GiveUp(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  AnimalBody(actor)->_specialAbility.potentialTarget = strategy->_trampleRuffian.target;
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategySpecialAbilityAuto, kGiveUpTime);
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}

// The goals of a stand, then a wait of 0.75 to 1.5 seconds.
void AddStandAndWait(actor::actorMindInst_s* mind) {
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddWaitGoal(mind, 0.75f, 1.5f);  // 0x8212BF74, 0x820F5AA8
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  entityStrategyPinataAnimalIdTrampleRuffian_meSetSubState(strategy, state);
}

}  // namespace

// entityStrategyPinataAnimalIdTrampleRuffianIntendToDo(strategy): the noticed ruffian taken as the target; 1 when
// there was one, else 0.
float entityStrategyPinataAnimalIdTrampleRuffianIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* ruffian = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  strategy->_trampleRuffian.target = ruffian;
  return ruffian != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8249C090, entityStrategyPinataAnimalIdTrampleRuffianIntendToDo);

// entityStrategyPinataAnimalIdTrampleRuffianInit(strategy): the eat's mode cleared, then the start state.
void entityStrategyPinataAnimalIdTrampleRuffianInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_eat.mode = 0;
  SetSubState(strategy, kStateStart);
}
DETIP_NATIVE(sub_8249C0C0, entityStrategyPinataAnimalIdTrampleRuffianInit);

// entityStrategyPinataAnimalIdTrampleRuffianRelease(strategy): reluctant surfaces avoided again.
void entityStrategyPinataAnimalIdTrampleRuffianRelease(entityStrategyPinataAnimalInst_s* strategy) {
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(strategy), 0);
}
DETIP_NATIVE(sub_8249C0D0, entityStrategyPinataAnimalIdTrampleRuffianRelease);

// entityStrategyPinataAnimalIdTrampleRuffianMessage(strategy, msg): a yoink of the target forgets it and stops.
void entityStrategyPinataAnimalIdTrampleRuffianMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id != kMsgYoinkA && id != kMsgYoinkB && id != kMsgYoinkC) {
    return;
  }
  if (reinterpret_cast<entityMsgAvatar_s*>(msg)->avatar != strategy->_trampleRuffian.target) {
    return;
  }
  strategy->_trampleRuffian.target = nullptr;
  SetSubState(strategy, kStateGone);
}
DETIP_NATIVE(sub_8249C4A8, entityStrategyPinataAnimalIdTrampleRuffianMessage);

// entityStrategyPinataAnimalIdTrampleRuffianTick(strategy): after the turn the animal roars, after the roar it
// charges (the ruffian ignored by its paths): reaching it is a hit, else a failure. A hit that stunned the ruffian
// (1124) is celebrated; otherwise, and after a celebration or failure, the animal does something else.
void entityStrategyPinataAnimalIdTrampleRuffianTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t reached = 0;
  actor::actorMindInst_s* mind = Mind(strategy);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateStart:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kStateRoar);
      }
      return;
    case kStateRoar:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kStateCharge);
      }
      return;
    case kStateCharge:
      entityMindPinataAnimalPathIgnoreAdd(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), strategy->_trampleRuffian.target);
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      SetSubState(strategy, reached != 0 ? kStateHit : kStateFail);
      return;
    case kStateHit: {
      avatar::avatarInst_s* ruffian = strategy->_trampleRuffian.target;
      if (ruffian != nullptr && ActorStrategy(ruffian)->_strategy.strategyId == kStrategyRuffianStunned) {
        SetSubState(strategy, kStateCelebrate);
        return;
      }
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    }
    case kStateCelebrate:
    case kStateFail:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    case kStateGone:
      DoSomething(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8249C0E0, entityStrategyPinataAnimalIdTrampleRuffianTick);

// entityStrategyPinataAnimalIdTrampleRuffian_meSetSubState(strategy, state): the start turns the animal to the ruffian
// when it can path there; the roar asks every controller in the ruffian's scene whether it may be trampled (559), and
// the ui, and roars; either gives up when it cannot. The charge runs at the ruffian across boundaries and reluctant
// surfaces, finishing within 2 of it; the hit pauses, the celebration cheers, the failure looks disappointed.
void entityStrategyPinataAnimalIdTrampleRuffian_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(state);
  ml::mlVec target;
  ml::mlVec own;
  switch (state) {
    case kStateStart:
      avatar::avatarPosGet(strategy->_trampleRuffian.target, &target);
      avatar::avatarPosGet(actor, &own);
      if (!CanPath(actor, &own, &target)) {
        GiveUp(strategy, actor);
        return;
      }
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_trampleRuffian.target, kTurnSeconds);
      return;
    case kStateRoar: {
      avatar::avatarPosGet(strategy->_trampleRuffian.target, &target);
      avatar::avatarPosGet(actor, &own);
      if (!CanPath(actor, &own, &target)) {
        GiveUp(strategy, actor);
        return;
      }
      avatar::avatarInst_s* ruffian = strategy->_trampleRuffian.target;
      entityMsgCanTrample_s msg;
      obj::objMsgInit(&msg.header, kMsgCanTrample);
      msg.ruffian = ruffian;
      msg.answer = 0;
      for (scene::sceneControlObjInst_s* control = scene::appSceneGetFirstController(AvatarScene(ruffian)); control != nullptr;) {
        scene::sceneControlObjInst_s* next = scene::sceneControlObjGetNextInScene(control);
        actor::SendMsg(reinterpret_cast<obj::objInst_s*>(control), &msg.header);
        control = next;
      }
      ui::uiSystemMessageHandler(&msg);
      if (msg.answer == 0) {
        GiveUp(strategy, actor);
        return;
      }
      AddTransitionGoal(mind, kTransitionRoar);
      return;
    }
    case kStateCharge: {
      avatar::avatarPosGet(strategy->_trampleRuffian.target, &target);
      entityMindPinataAnimalPathIgnoreAdd(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), strategy->_trampleRuffian.target);
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), 1);
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.decel = 0;
      context.allowClipping = 1;
      context.radiusThreshold = kChargeRadius;
      context.isWillingToCrossBoundaries = 1;
      context.finishWhenStationary = 0;
      context.makeDestinationSafe = 0;
      context.ignoreCloseEnoughCheck = 1;
      meMoveToPosition(&context, &target);
      return;
    }
    case kStateHit:
      AddStandAndWait(mind);
      return;
    case kStateCelebrate:
      actor::actorMindGoalListClear(mind);
      AddStandAndWait(mind);
      AddTransitionThenStand(mind, kTransitionCheer);
      return;
    case kStateFail:
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8249C528, entityStrategyPinataAnimalIdTrampleRuffian_meSetSubState);

}  // namespace detip::native::entity
