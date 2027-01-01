// entity_strategy_pinata_animal_id_dragonfightprofessor, native: the DragonFightProfessor strategy: the dragon chases
// Professor Pester and attacks him.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kSubStateChase = 3;
constexpr uint32_t kSubStateAttack = 8;
constexpr uint32_t kSubStateGiveUp = 40;
constexpr uint32_t kSubStateFaceHim = 91;
constexpr uint32_t kSubStateLand = 94;
constexpr uint32_t kSubStateChaseOnFoot = 162;
constexpr int32_t kStrategyDragonFight = 1141;
constexpr int32_t kBehaviourAttacked = 13;
constexpr int32_t kBehaviourFree = 4;
constexpr uint32_t kMsgGetFear = 489;        // asked of the professor: positive while he is scared
constexpr uint32_t kMsgAskWord = 624;        // answered with 0
constexpr float kFightSeconds = 45.0f;       // 0x820E74E4
constexpr float kTurnSeconds = 3.0f;         // 0x8212B3DC
constexpr float kUrgency = 2.0f;             // 0x820E6F80
constexpr float kLandSeconds = 20.0f;        // 0x8215C718
constexpr int32_t kLandFlyRegion = 3;

// objMsg_e 489: how scared the asked one is (+20).
struct entityMsgGetFear_s {
  obj::objMsg_s header;
  uint8_t unknown_04[16];  // +0x04
  float fear;              // +0x14
};

// objMsg_e 624: a word answered.
struct entityMsgAnswer_s {
  obj::objMsg_s header;
  uint32_t answer;  // +0x04
};

// The garden's ruffians (the juice's garden, +19368). Retail quirk: the null test is on the sum, so without a juice it
// is guest address 19368; here null.
entitySceneControlPinataRuffianLists_s* Ruffians(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  return juice != nullptr ? garden::gardenMainGetRuffians(juice->garden) : nullptr;
}

// The chase after the professor (the ruffians' pester), crossing reluctant surfaces, obeying the no fly period or not;
// without a way it gives up.
void Chase(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, uint32_t moveMask, uint32_t obeyNoFly) {
  avatar::avatarInst_s* pester = scenecontrol::entitySceneControlPinataRuffiansGetPester(Ruffians(actor));
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(actor), 1);
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy);
  move.moveMask = moveMask;
  move.urgency = kUrgency;
  move.decel = 0;
  move.isWillingToCrossBoundaries = 1;
  move.moveCloseWhenFail = 1;
  move.obeyNoFlyPeriod = obeyNoFly;
  if (entityStrategyPinataAnimalMoveToActorX(&move, pester) == 0) {
    entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState(strategy, kSubStateGiveUp);
  }
}

// meGetProfessor(strategy): 1 when the professor (the ruffians' pester) can be fought: the ruffians have him active,
// he is in the garden and not a rested animal, not scared (his answer to 489), not in ruffian behaviours 7 to 9, and
// free to interact; else 0.
int32_t meGetProfessor(entityStrategyPinataAnimalInst_s* strategy) {
  entitySceneControlPinataRuffianLists_s* ruffians = Ruffians(Actor(strategy));
  if (ruffians == nullptr || ruffians->runtime.professorIsActive == 0) {
    return 0;
  }
  avatar::avatarInst_s* pester = scenecontrol::entitySceneControlPinataRuffiansGetPester(ruffians);
  actor::actorBodyInst_s* body = ActorBody(pester);
  if (BodyFlag(body, kBodyFlagInGarden) == 0) {
    return 0;
  }
  const int32_t tagClass = TagClass(pester);
  if ((tagClass == 0 || tagClass == 2) && body != nullptr && BodyFlag(body, kBodyFlagTired) == 0) {
    return 0;
  }
  entityMsgGetFear_s msg{};
  obj::objMsgInit(&msg.header, kMsgGetFear);
  actor::SendMsg(pester, &msg.header);
  if (msg.fear > 0.0f) {
    return 0;
  }
  const int32_t behaviour = scenecontrol::entitySceneControlPinataRuffiansGetRuffianNode(ruffians, pester)->currentBehaviourState;
  if (behaviour >= 7 && behaviour <= 9) {
    return 0;
  }
  return support::supportPinataMsg_Send_IsAvailableForInteraction(pester) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82451098, meGetProfessor);

}  // namespace

// entityStrategyPinataAnimalIdDragonFightProfessorCanDo(strategy): 1 when there is a professor to fight, else 0.
float entityStrategyPinataAnimalIdDragonFightProfessorCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return meGetProfessor(strategy) != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824502F8, entityStrategyPinataAnimalIdDragonFightProfessorCanDo);

// entityStrategyPinataAnimalIdDragonFightProfessorInit(strategy): 45 seconds on the timer; the fight starts (91).
void entityStrategyPinataAnimalIdDragonFightProfessorInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->generalTimer = kFightSeconds;
  entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState(strategy, kSubStateFaceHim);
}
DETIP_NATIVE(sub_82450340, entityStrategyPinataAnimalIdDragonFightProfessorInit);

// entityStrategyPinataAnimalIdDragonFightProfessorMessage(strategy, msg) (EmergencyLanding's and TurnSelfIntoCoins's
// too): 624 is answered with 0.
void entityStrategyPinataAnimalIdDragonFightProfessorMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id != kMsgAskWord) {
    return;
  }
  reinterpret_cast<entityMsgAnswer_s*>(msg)->answer = 0;
}
DETIP_NATIVE(sub_82450740, entityStrategyPinataAnimalIdDragonFightProfessorMessage);

// entityStrategyPinataAnimalIdDragonFightProfessor_meCheckProfessor(strategy) (name proposed; IDA calls it
// _meSetSubState, which is 82450758): in the sub states that need him (3, 8, 91, 94, 162) the dragon is disappointed
// (40) once the professor is gone.
void entityStrategyPinataAnimalIdDragonFightProfessor_meCheckProfessor(entityStrategyPinataAnimalInst_s* strategy) {
  switch (strategy->subState) {
    case 3:
    case 8:
    case 91:
    case 94:
    case 162:
      if (meGetProfessor(strategy) == 0) {
        entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState(strategy, kSubStateGiveUp);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82450DA8, entityStrategyPinataAnimalIdDragonFightProfessor_meCheckProfessor);

// entityStrategyPinataAnimalIdDragonFightProfessorTick(strategy): the professor checked first; the chase lands the
// dragon once its timer runs out. The chases end in the attack or in disappointment; the attack gives up; once the
// disappointment is over it avoids reluctant surfaces again and picks something else; facing him leads to the chase,
// the landing to the chase on foot.
void entityStrategyPinataAnimalIdDragonFightProfessorTick(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  avatar::avatarInst_s* self = mind->actor;
  entityStrategyPinataAnimalIdDragonFightProfessor_meCheckProfessor(strategy);
  if (strategy->subState == static_cast<int32_t>(kSubStateChase) && TimerRunning(strategy->generalTimer)) {
    if (CountDown(strategy->generalTimer, self->_timer.secs)) {
      entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState(strategy, kSubStateLand);
    }
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateChase:
    case kSubStateChaseOnFoot: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0) {
        entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState(strategy, reached != 0 ? kSubStateAttack : kSubStateGiveUp);
      }
      return;
    }
    case kSubStateAttack:
      entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState(strategy, kSubStateGiveUp);
      return;
    case kSubStateGiveUp:
      if (GoalListEmpty(mind)) {
        entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(Actor(strategy)), 0);
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      }
      return;
    case kSubStateFaceHim:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState(strategy, kSubStateChase);
      }
      return;
    case kSubStateLand:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState(strategy, kSubStateChaseOnFoot);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82450358, entityStrategyPinataAnimalIdDragonFightProfessorTick);

// entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState(strategy, subState): the chase in the air (3) or on
// foot (162); the attack (the professor's ruffian behaviour 13, back to 4 when the attack cannot start); the
// disappointment; facing him for 3 seconds (a flying dragon chases at once); the landing.
void entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateChase:
      Chase(strategy, actor, 3, 0);
      return;
    case kSubStateChaseOnFoot:
      Chase(strategy, actor, 1, 1);
      return;
    case kSubStateAttack: {
      avatar::avatarInst_s* pester = scenecontrol::entitySceneControlPinataRuffiansGetPester(Ruffians(actor));
      entitySceneControlPinataRuffianLists_s* ruffians = Ruffians(actor);
      scenecontrol::entitySceneControlPinataRuffians_meSetCurrentBehaviourState(scenecontrol::entitySceneControlPinataRuffiansGetRuffianNode(ruffians, pester), kBehaviourAttacked);
      if (support::supportPinataActorTryToAttack(actor, pester, kStrategyDragonFight, 1) != 0) {
        return;
      }
      scenecontrol::entitySceneControlPinataRuffians_meSetCurrentBehaviourState(scenecontrol::entitySceneControlPinataRuffiansGetRuffianNode(ruffians, pester), kBehaviourFree);
      return;
    }
    case kSubStateGiveUp:
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddTransitionGoal(mind, kTransitionDisappoint);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    case kSubStateFaceHim: {
      avatar::avatarInst_s* pester = scenecontrol::entitySceneControlPinataRuffiansGetPester(Ruffians(actor));
      actor::actorMindGoalListClear(mind);
      if (BodyFlag(actor, kBodyFlagHovers) != 0) {
        entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState(strategy, kSubStateChase);
        return;
      }
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, pester, kTurnSeconds);
      return;
    }
    case kSubStateLand: {
      actor::actorMindGoalListClear(mind);
      auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
      land->extra.timeOutTimer = kLandSeconds;
      land->extra.runOnlyIfLastGoalFailed = 0;
      land->extra.canLandOnReluctantSurface = 1;
      land->extra._common.flyRegion = kLandFlyRegion;
      AddGoal(mind, actor::actorMindGoalId_LandImmediately);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82450758, entityStrategyPinataAnimalIdDragonFightProfessor_meSetSubState);

}  // namespace detip::native::entity
