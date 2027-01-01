// entity_scenecontrol_pinata_fight2_logic, native: the fight's rounds: who fights how many rounds, the stage and the
// walk to it, the taunts, each attack, the round's end, the fighters' way back to their places, and the loser's and
// winner's reactions once the fight is over, with the clean up after it.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fightaudience.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr float kStageGap = 32.0f;    // 0x8210A9EC: the gap kept between the fighters
constexpr float kTurnSeconds = 10.0f; // 0x8210A9F4: their turn time

constexpr uint32_t kMsgFaceOpponent = 502;
constexpr uint32_t kMsgFightWon = 671;
constexpr uint32_t kMsgAttack = 583;
constexpr uint32_t kMsgCloseFightScene = 667;
constexpr int32_t kStrategyPadControl = 1141;  // the fight's strategy when the player steers a fighter
constexpr uint32_t kHappyFightLost = 17;       // the happy meter events of a fight
constexpr uint32_t kHappyFightWon = 18;
constexpr uint32_t kHappyFightAmount = 32000;
constexpr uint32_t kStageExclusion = 39;
constexpr uint32_t kAbilityFight = 9;

// Message 583: an attack starts (to the attacker with nothing, to the defender with whether it misses, whether it
// lands and whether it is the last round).
struct fightMsgAttack_s {
  obj::objMsg_s header;
  uint32_t misses;
  uint32_t lands;
  uint32_t lastRound;
  uint32_t unknown_10;
};

// Message 667: the fight event's ui scene closes.
struct fightMsgHandle_s {
  obj::objMsg_s header;
  uint32_t handle;
};

// A fighter's leaving of the fight: its body out of the fight's stance and its strategy's trample mask given back from
// its slot.
void ReleaseFighter(entitySceneControlPinataFight2Inst_s* inst, entity::entityStrategyPinataAnimalInst_s* strategy, uint32_t index) {
  BodyFlag(inst->fighter[index].actor, kFlagFighting) = 0;
  strategy->_trample.enabledMask = static_cast<int32_t>(inst->fighter[index].trampleMask);
}

// The slot cleared: its fighter out of the fight, and kept as the fight's last fighter.
void ClearFighterSlot(entitySceneControlPinataFight2Inst_s* inst, uint32_t index) {
  BodyFlag(inst->fighter[index].actor, kFlagInFight) = 0;
  entitySceneControlPinataFightInstFighter_s& slot = inst->fighter[index];
  inst->loser = slot.actor;
  slot.actor = nullptr;
}

// The happy meter event of a fight for the avatar's body.
void AddFightHappyEvent(avatar::avatarInst_s* avatar, uint32_t event) {
  entity::entityBodyPinataInst_s* const body = EntityBodyOf(avatar);
  entity::entityBodyPinataAddHappyMeterEvent(body, &body->_happyMeter, event, kHappyFightAmount);
}

// The move a strategy makes to a position by default (the animal strategy's inlined defaults): a walk or run at
// urgency 2, slowing at the end, a safe destination, starting quickly and from a run.
void DefaultMoveContext(entity::entityStrategyPinataAnimalMoveContext_s* context, entity::entityStrategyPinataAnimalInst_s* strategy) {
  context->animalStrategy = strategy;
  context->moveMask = 1;
  context->urgency = 2.0f;
  context->decel = 1;
  context->isPlayerDirected = 0;
  context->allowClipping = 0;
  context->ignoreActorOccupancy = 0;
  context->radiusThreshold = -1.0f;
  context->isWillingToCrossBoundaries = 0;
  context->startMovingQuickly = 1;
  context->forceGardenRegion = 0;
  context->finishWhenStationary = 1;
  context->ignoreObstructions = 0;
  context->makeDestinationSafe = 1;
  context->useFrontPosition = 0;
  context->selectPointGrabFlags = 1;
  context->moveCloseWhenFail = 0;
  context->failIfCantMatchTargetMoveMode = 0;
  context->obeyNoFlyPeriod = 1;
  context->ignoreCloseEnoughCheck = 0;
  context->startFromRun = 1;
}

}  // namespace

// entityScenecontrolPinataFight2LogicSetLoserToSick(inst): on the host the loser leaves the fight: an animal of type 156
// beaten by a type 13, 54 or 62 that may become a resident does (and picks the resident's selector 1151); else it loses
// health to a quarter (or, of a tag class other than 0, is scared off by the winner for 5 seconds). The loser's food
// source is taken for the winner unless the player steers the fight. Then the fight's happy meter event (17) and a new
// thing to do.
void entityScenecontrolPinataFight2LogicSetLoserToSick(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr float kQuarterHealth = 0.25f;  // 0x8212F904
  if (IsClient()) {
    return;
  }
  const uint32_t loserIndex = inst->losingFighter;
  const uint32_t winnerIndex = inst->winningFighter;
  if (loserIndex == winnerIndex) {
    return;
  }
  avatar::avatarInst_s* const loser = inst->fighter[loserIndex].actor;
  const int32_t winnerType = inst->fighter[winnerIndex].actor->_pinata.tag;
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(loser);
  entity::entityStrategyPinataAnimalControllerSet(strategy, nullptr);
  const int32_t type = loser->_pinata.tag;
  const uint32_t scared = loser->_pinata.tagClass;
  bool resident = false;
  if (type == 156) {
    const int32_t beatenBy = winnerType;
    if ((beatenBy == 13 || beatenBy == 54 || beatenBy == 62) && entity::entityStrategyPinataAnimalResidentCanBecomeResident(strategy, 1) != 0) {
      resident = true;
    }
  }
  if (!resident) {
    if (scared == 0) {
      support::supportPinataMsg_Send_SetHealth(loser, kQuarterHealth, 1, 0);
    } else {
      support::supportPinataAnimalScareDirectReaction(loser, inst->fighter[inst->winningFighter].actor, 5.0f);
    }
  }
  ReleaseFighter(inst, strategy, inst->losingFighter);
  if (inst->nextStrategy != kStrategyPadControl) {
    inst->foodSource = support::supportPinataMsg_Send_GetFoodSource(loser);
  }
  ClearFighterSlot(inst, inst->losingFighter);
  if (resident) {
    uint8_t& residency = BodyFlag(loser, kFlagFightResidency);
    if (residency != 0) {
      residency = 0;
    }
    support::supportPinataMsg_Send_SetResident(loser, 1, 1);
    if (entity::entityStrategyPinataSelectorTryToDo(strategy, 1151, &strategy->_selector) != 0) {
      return;
    }
  }
  AddFightHappyEvent(loser, kHappyFightLost);
  entity::entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}
DETIP_NATIVE(sub_823C9540, entityScenecontrolPinataFight2LogicSetLoserToSick);

// entityScenecontrolPinataFight2LogicSetLoserToDisappoint(inst): on the host the loser is disappointed (a transition,
// then it waits to stand), loses its controller and leaves the fight, picks the disappointed selector (1066) or else
// something to do, and gets the fight's happy meter event (17).
void entityScenecontrolPinataFight2LogicSetLoserToDisappoint(entitySceneControlPinataFight2Inst_s* inst) {
  if (IsClient()) {
    return;
  }
  const uint32_t loserIndex = inst->losingFighter;
  if (loserIndex == inst->winningFighter) {
    return;
  }
  avatar::avatarInst_s* const loser = inst->fighter[loserIndex].actor;
  actor::actorMindInst_s* const mind = MindOf(loser);
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(loser);
  AddTransitionGoal(mind, kTransitionDisappoint);
  AddWaitForStandingGoal(mind);
  entity::entityStrategyPinataAnimalControllerSet(AnimalStrategyOf(loser), nullptr);
  ReleaseFighter(inst, strategy, inst->losingFighter);
  ClearFighterSlot(inst, inst->losingFighter);
  if (entity::entityStrategyPinataSelectorTryToDo(strategy, 1066, &strategy->_selector) == 0) {
    entity::entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
  AddFightHappyEvent(loser, kHappyFightLost);
}
DETIP_NATIVE(sub_823C9740, entityScenecontrolPinataFight2LogicSetLoserToDisappoint);

// entityScenecontrolPinataFight2LogicSetWinnerToCelebrate(inst): the fight's sound plays and the winner cheers three
// times (waiting to stand between); unless the player steers the fight, a winner whose beaten loser is still in its slot
// and is not disappointed by losing gets selector 1125 next. The ui hears of the winner (message 671), the other boxes
// too, and it gets the fight's happy meter event (18).
void entityScenecontrolPinataFight2LogicSetWinnerToCelebrate(entitySceneControlPinataFight2Inst_s* inst) {
  const uint32_t winnerIndex = inst->winningFighter;
  avatar::avatarInst_s* const winner = inst->fighter[winnerIndex].actor;
  if (inst->losingFighter == winnerIndex) {
    return;
  }
  actor::actorMindInst_s* const mind = MindOf(winner);
  app::appScene_s* const scene = inst->base.scene;
  const uint32_t token = audio::audioCueIdGetToken(inst->soundCue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
  AddTransitionGoal(mind, kTransitionCheer);
  AddWaitForStandingGoal(mind);
  AddTransitionGoal(mind, kTransitionCheer);
  AddWaitForStandingGoal(mind);
  AddTransitionGoal(mind, kTransitionCheer);
  if (inst->nextStrategy != kStrategyPadControl) {
    avatar::avatarInst_s* const loser = inst->fighter[inst->losingFighter].actor;
    if (loser != nullptr && stats::statsCommonGetFightLossDisappoints(ActorStats(loser)) == 0) {
      AnimalStrategyOf(winner)->_selector.priorityNextStrategy = 1125;
    }
  }
  fightMsgAvatar_s msg;
  avatar::avatarInst_s* const celebrating = inst->fighter[inst->winningFighter].actor;
  obj::objMsgInit(&msg.header, kMsgFightWon);
  msg.avatar = celebrating;
  ui::uiSystemMessageHandler(&msg);
  meSendFightResult(inst, inst->fighter[inst->winningFighter].actor, 0);
  AddFightHappyEvent(winner, kHappyFightWon);
}
DETIP_NATIVE(sub_823C98B8, entityScenecontrolPinataFight2LogicSetWinnerToCelebrate);

// entityScenecontrolPinataFight2LogicTauntAnimalOnce(avatar): the animal waits until it stands, then taunts.
void entityScenecontrolPinataFight2LogicTauntAnimalOnce(avatar::avatarInst_s* avatar) {
  actor::actorMindInst_s* const mind = MindOf(avatar);
  AddWaitForStandingGoal(mind);
  AddTransitionGoal(mind, kTransitionTaunt);
}
DETIP_NATIVE(sub_823C9020, entityScenecontrolPinataFight2LogicTauntAnimalOnce);

// entityScenecontrolPinataFight2LogicSetupStage(inst): the stage for the two fighters (3 places): each one's stand apart
// distance, and its audience distance that far plus its size and the 32 unit gap; once built it is readjusted (1), else
// 0.
int32_t entityScenecontrolPinataFight2LogicSetupStage(entitySceneControlPinataFight2Inst_s* inst) {
  inst->stage = support::supportPinataStageAlloc(Fighter(inst, 0), Fighter(inst, 1), 0);  // r6 and r7 (0 and 3) are left over
  const float first = support::supportPinataFightGetStandApartDistance(Fighter(inst, 0));
  const float second = support::supportPinataFightGetStandApartDistance(Fighter(inst, 1));
  support::supportPinataStage_s* const stage = inst->stage;
  stage->sides[0].standDistance = first;
  stage->sides[1].standDistance = second;
  const actor::actorBodyInst_s* const firstBody = BodyOf(Fighter(inst, 0));
  const actor::actorBodyInst_s* const secondBody = BodyOf(Fighter(inst, 1));
  const float secondPlace = second + secondBody->actor->scale.z * secondBody->radius;
  const float firstPlace = first + firstBody->actor->scale.z * firstBody->radius;
  stage->sides[1].audienceDistance = secondPlace + kStageGap;
  stage->sides[0].audienceDistance = firstPlace + kStageGap;
  support::supportPinataStage_s* const built = inst->stage;
  if (built == nullptr || support::supportPinataStageTickBuild(built) == 0) {
    return 0;
  }
  support::supportPinataStageReadjustStage(inst->stage);
  return 1;
}
DETIP_NATIVE(sub_823C90B0, entityScenecontrolPinataFight2LogicSetupStage);

// entityScenecontrolPinataFight2LogicMoveToStage(inst): on the host each fighter walks or runs (urgency 1) to its place
// on the stage, within 8 units.
void entityScenecontrolPinataFight2LogicMoveToStage(entitySceneControlPinataFight2Inst_s* inst) {
  if (IsClient()) {
    return;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    entity::entityStrategyPinataAnimalMoveContext_s context;
    context.animalStrategy = AnimalStrategyOf(Fighter(inst, i));
    context.moveMask = 1;
    context.urgency = 1.0f;
    context.decel = 1;
    context.isPlayerDirected = 0;
    context.allowClipping = 0;
    context.ignoreActorOccupancy = 0;
    context.radiusThreshold = 8.0f;
    context.isWillingToCrossBoundaries = 1;
    context.startMovingQuickly = 1;
    context.forceGardenRegion = 3;
    context.finishWhenStationary = 1;
    context.ignoreObstructions = 0;
    context.makeDestinationSafe = 1;
    context.useFrontPosition = 0;
    context.selectPointGrabFlags = 1;
    context.moveCloseWhenFail = 0;
    context.failIfCantMatchTargetMoveMode = 0;
    context.obeyNoFlyPeriod = 1;
    context.ignoreCloseEnoughCheck = 1;
    context.startFromRun = 1;
    entity::meMoveToPosition(&context, &inst->stage->sides[i].standingWp);
  }
}
DETIP_NATIVE(sub_823C9198, entityScenecontrolPinataFight2LogicMoveToStage);

// entityScenecontrolPinataFight2LogicSetupBothTaunt(inst, face): both fighters taunt twice; when `face` is set each
// first turns to its opponent (10 seconds) and is told who it is (message 502), and the taunt lasts 5 seconds before the
// first round (none after).
void entityScenecontrolPinataFight2LogicSetupBothTaunt(entitySceneControlPinataFight2Inst_s* inst, uint32_t face) {
  for (uint32_t i = 0; i < 2; ++i) {
    entitySceneControlPinataFightInstFighter_s& slot = inst->fighter[i];
    const uint32_t opponent = i == 0 ? 1u : 0u;
    if (face != 0) {
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(MindOf(slot.actor), Fighter(inst, opponent), kTurnSeconds);
    }
    for (int taunt = 0; taunt < 2; ++taunt) {
      entityScenecontrolPinataFight2LogicTauntAnimalOnce(slot.actor);
    }
    if (face != 0) {
      avatar::avatarInst_s* const fighter = slot.actor;
      avatar::avatarInst_s* const other = Fighter(inst, opponent);
      fightMsgAvatar_s msg;
      obj::objMsgInit(&msg.header, kMsgFaceOpponent);
      msg.avatar = other;
      SendMsg(actor::AsObj(fighter), &msg.header);
    }
  }
  if (face == 0) {
    return;
  }
  inst->timer = inst->currentRound == 0 ? 5.0f : 0.0f;
}
DETIP_NATIVE(sub_823C9278, entityScenecontrolPinataFight2LogicSetupBothTaunt);

// entityScenecontrolPinataFight2LogicHasFightFinished(inst): 1 once a fighter answers fight state 12 (it won) or 11 (it
// lost), the winner and loser set; else 0.
int32_t entityScenecontrolPinataFight2LogicHasFightFinished(entitySceneControlPinataFight2Inst_s* inst) {
  for (uint32_t i = 0; i < 2; ++i) {
    const entitySceneControlPinataFightInstFighter_s& slot = inst->fighter[i];
    if (AskFightState(slot.actor) == 12) {
      inst->winningFighter = i;
      inst->losingFighter = i == 0 ? 1u : 0u;
      return 1;
    }
    if (AskFightState(slot.actor) == 11) {
      inst->losingFighter = i;
      inst->winningFighter = i == 0 ? 1u : 0u;
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_823C9390, entityScenecontrolPinataFight2LogicHasFightFinished);

// meLastAttackScoredHit(inst): 1 when the last attack hit: flagged, or a fighter answers fight state 5 or 6, or is in
// fight state 7.
int32_t meLastAttackScoredHit(entitySceneControlPinataFight2Inst_s* inst) {
  if (inst->lastAttackScoredHit != 0) {
    return 1;
  }
  for (const entitySceneControlPinataFightInstFighter_s& slot : inst->fighter) {
    if (AskFightState(slot.actor) == 5 || AskFightState(slot.actor) == 6) {
      return 1;
    }
    if (support::supportPinataMsg_Send_GetFightState(slot.actor) == 7) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_823C9470, meLastAttackScoredHit);

// entityScenecontrolPinataFight2LogicBothAnimalsHaveNoGoals(inst): 1 unless one of the two fighters has a goal in its
// mind.
int32_t entityScenecontrolPinataFight2LogicBothAnimalsHaveNoGoals(entitySceneControlPinataFight2Inst_s* inst) {
  int32_t none = 1;
  avatar::avatarInst_s* const first = inst->fighter[0].actor;
  if (first != nullptr && HasGoals(first)) {
    none = 0;
  }
  avatar::avatarInst_s* const second = inst->fighter[1].actor;
  if (second != nullptr && HasGoals(second)) {
    none = 0;
  }
  return none;
}
DETIP_NATIVE(sub_823C9AB8, entityScenecontrolPinataFight2LogicBothAnimalsHaveNoGoals);

// entityScenecontrolPinataFight2LogicApproachAttackTarget(inst): on the host the first fighter walks or runs (urgency 2)
// to a safe place in front of the second, twice its own size away, and turns to face it (10 seconds). 0 on a client or
// when there is no such place, else 1.
int32_t entityScenecontrolPinataFight2LogicApproachAttackTarget(entitySceneControlPinataFight2Inst_s* inst) {
  if (IsClient()) {
    return 0;
  }
  avatar::avatarInst_s* const attacker = Fighter(inst, 0);
  avatar::avatarInst_s* const target = Fighter(inst, 1);
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(attacker);
  avatar::avatarInst_s* const actor = strategy->_strategy.actor;
  const actor::actorBodyInst_s* const body = BodyOf(actor);
  ml::mlVec pos;
  const float distance = body->actor->scale.z * body->radius * 2.0f;
  // The original sets exclusive 0 (r9) and region 3 (r10); r7 and r8 hold the actor and its body params, unread.
  if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &pos, nullptr, target, 0, 3, 0.0f, distance) == 0) {
    return 0;
  }
  entity::entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.moveMask = 3;
  context.makeDestinationSafe = 0;
  entity::meMoveToPosition(&context, &pos);
  support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(MindOf(attacker), Fighter(inst, 1), kTurnSeconds);
  return 1;
}
DETIP_NATIVE(sub_823C8EF0, entityScenecontrolPinataFight2LogicApproachAttackTarget);

// entityScenecontrolPinataFight2LogicFightTick(inst): one step of a round. An interrupted fight (the net sync's check)
// flags a hit and goes on (0). A hit of the last attack is noted. Once both fighters are back in fight state 8: a round
// with a hit ends (the round count steps on, 1), after 6 attacks the fight is over (1), else the next attack starts
// (mode 9, 0). Before that a finished fight ends the round (1).
int32_t entityScenecontrolPinataFight2LogicFightTick(entitySceneControlPinataFight2Inst_s* inst) {
  if (entityScenecontrolPinataFight2NetSyncCheckInterrupts(inst) != 0) {
    inst->lastAttackScoredHit = 1;
    return 0;
  }
  if (inst->doneLastAttackForRound != 0 && meLastAttackScoredHit(inst) != 0) {
    inst->roundIsWon = 1;
  }
  inst->lastAttackScoredHit = 0;
  bool ready = true;
  for (uint32_t i = 0; i < 2; ++i) {
    if (AskFightState(Fighter(inst, i)) != 8) {
      ready = false;
    }
  }
  if (!ready) {
    if (entityScenecontrolPinataFight2LogicHasFightFinished(inst) == 0) {
      return 0;
    }
    const uint32_t round = inst->currentRound;
    inst->roundIsWon = 0;
    inst->currentRound = round + 1;
    return 1;
  }
  if (inst->roundIsWon != 0) {
    const uint32_t round = inst->currentRound;
    inst->numAttacksPerCurrentRound = 0;
    inst->roundIsWon = 0;
    inst->doneLastAttackForRound = 0;
    inst->currentRound = round + 1;
    return 1;
  }
  if (inst->numAttacksPerCurrentRound >= 6) {
    inst->forceAnimalsToMove = 1;
    return 1;
  }
  entitySceneControlPinataFight2SetMode(inst, kFightModeNextRound);
  return 0;
}
DETIP_NATIVE(sub_823C9B08, entityScenecontrolPinataFight2LogicFightTick);

// entityScenecontrolPinataFight2LogicStartAttack(inst): the attacker (GetAttacker) goes into fight state 1 and the
// round's attack starts. When it is the round's own attacker its attack may land: always from attack 4, else at a 70%
// chance; a landing attack marks the round's last attack and says whether it is the last round. Both fighters are told
// (message 583: the attacker with nothing, the defender with whether it misses, whether it lands and whether it is the
// last round), and the attack is counted.
void entityScenecontrolPinataFight2LogicStartAttack(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr uint32_t kFightStateAttack = 1;
  constexpr float kLandChance = 0.7f;  // 0x8204E438
  const uint32_t attacker = static_cast<uint32_t>(entityScenecontrolPinataFight2LogicGetAttacker(inst));
  support::supportPinataMsg_Send_SetFightState(inst->fighter[attacker].actor, kFightStateAttack);
  inst->thrownFirstProjectile = 1;
  uint32_t misses = 1;
  uint32_t lands = 0;
  uint32_t lastRound = 0;
  if (attacker == inst->roundWinners[inst->currentRound]) {
    if (inst->numAttacksPerCurrentRound >= 4) {
      lands = 1;
    } else {
      lands = ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), kLandChance);
    }
    misses = lands == 0 ? 1u : 0u;
    if (lands != 0) {
      inst->doneLastAttackForRound = 1;
      lastRound = inst->currentRound + 1 >= inst->numRounds ? 1u : 0u;
    }
  }
  avatar::avatarInst_s* const fighter = inst->fighter[attacker].actor;
  fightMsgAttack_s attackerMsg;
  obj::objMsgInit(&attackerMsg.header, kMsgAttack);
  attackerMsg.misses = 0;
  attackerMsg.lands = 0;
  attackerMsg.lastRound = 0;
  attackerMsg.unknown_10 = 0;
  SendMsg(actor::AsObj(fighter), &attackerMsg.header);
  avatar::avatarInst_s* const defender = inst->fighter[1 - attacker].actor;
  fightMsgAttack_s defenderMsg;
  obj::objMsgInit(&defenderMsg.header, kMsgAttack);
  defenderMsg.misses = misses;
  defenderMsg.lands = lands;
  defenderMsg.lastRound = lastRound;
  defenderMsg.unknown_10 = 0;
  SendMsg(actor::AsObj(defender), &defenderMsg.header);
  ++inst->numAttacksPerCurrentRound;
}
DETIP_NATIVE(sub_823C9C50, entityScenecontrolPinataFight2LogicStartAttack);

// entityScenecontrolPinataFight2LogicCleanUpFight(inst): the fight is over. Its fight event goes out (once) or else its
// ui scene closes (message 667); the fighters hear it ended; its tune events end (9, and 7 with its sound released).
// Unless the constructor failed each fighter loses its goals (a pinata that can fight gets ability 9 back) and on the
// host its controller: a ruffian is handed back to the ruffians, the winner tries the fight's reward selector (with the
// loser's food source), the rest pick something to do; all leave the fight. Outside a running session of another box
// the stage's exclusion zone is lifted and the stage freed, and the audience controller removed unless the fight was
// aborted.
void entityScenecontrolPinataFight2LogicCleanUpFight(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr uint32_t kTuneEventFight = 9;
  constexpr uint32_t kTuneEventFightSound = 7;
  avatar::avatarInst_s* const first = inst->fighter[0].alertTarget;
  avatar::avatarInst_s* const second = inst->fighter[1].alertTarget;
  if (inst->triggeredAlert != 0 && first != nullptr && second != nullptr) {
    game::gameEventSendFight(first, second, 0, inst->winningFighter + 1, nullptr);
    inst->fighter[0].alertTarget = nullptr;
    inst->fighter[1].alertTarget = nullptr;
    inst->triggeredAlert = 0;
  } else {
    const uint32_t handle = inst->alertHandle;
    if (static_cast<int32_t>(handle) != -1) {
      fightMsgHandle_s msg;
      obj::objMsgInit(&msg.header, kMsgCloseFightScene);
      msg.handle = handle;
      ui::uiSystemMessageHandler(&msg);
      inst->alertHandle = 0xFFFFFFFFu;
    }
  }
  support::supportPinataMsg_Send_FightEnded(Fighter(inst, 0), Fighter(inst, 1));
  if (inst->startedFightTune != 0) {
    entitySceneControlPinataAmbientTuneSetEvent(kTuneEventFight);
    inst->startedFightTune = 0;
  }
  if (inst->startedMandrillTune != 0) {
    inst->startedMandrillTune = 0;
    entitySceneControlPinataAmbientTuneSetEvent(kTuneEventFightSound);
    if (audio::audioCueGetPlayingStatus(inst->mandrillSfx.sfxRef) != 0) {
      scene::sceneSfxUnitRelease(app::appSceneGetSfx(inst->base.scene), &inst->mandrillSfx);
    }
  }
  if (inst->failedConstructor == 0) {
    for (uint32_t i = 0; i < 2; ++i) {
      entitySceneControlPinataFightInstFighter_s& slot = inst->fighter[i];
      avatar::avatarInst_s* const avatar = slot.actor;
      if (avatar == nullptr) {
        continue;
      }
      actor::actorMindInst_s* const mind = MindOf(avatar);
      if (support::supportPinataTagClassify(avatar->_pinata.tag) == 0 && BodyFlag(avatar, kFlagCannotFight) == 0) {
        support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityFight, 1);
      }
      actor::actorMindGoalListClear(mind);
      if (!IsClient()) {
        entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(avatar);
        entity::entityStrategyPinataAnimalControllerSet(strategy, nullptr);
        const int32_t type = avatar->_pinata.tag;
        if ((type >= 390 && type <= 393) || type == 403) {
          meRuffianAfterFight(inst, avatar, i);
        } else {
          const int32_t selector = inst->nextStrategy;
          if (selector != kStrategyPadControl && inst->winningFighter == i && inst->winningFighter != inst->losingFighter) {
            strategy->_selectorTryToDoTargets.foodSource = inst->foodSource;
            const int32_t done = entity::entityStrategyPinataSelectorTryToDo(strategy, selector, &strategy->_selector);
            strategy->_selectorTryToDoTargets.foodSource = nullptr;
            if (done == 0) {
              entity::entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
            }
            inst->foodSource = nullptr;
          } else {
            entity::entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
          }
        }
        BodyFlag(slot.actor, kFlagFighting) = 0;
        strategy->_trample.enabledMask = static_cast<int32_t>(slot.trampleMask);
      }
      BodyFlag(avatar, kFlagFightTaunted) = 0;
      BodyFlag(avatar, kFlagInFight) = 0;
      slot.actor = nullptr;
    }
  }
  if (live::liveSessionIsOthersRunning()) {
    return;
  }
  if (inst->stage != nullptr) {
    support::supportPinataStageDoExclusionZone(inst->stage, 1, 0, kStageExclusion);
    support::supportPinataStageFree(inst->stage, kStageExclusion);
    inst->stage = nullptr;
  }
  entitySceneControlPinataFightAudienceInst_s* const audience = inst->audienceController;
  if (audience == nullptr) {
    return;
  }
  if (inst->aborted == 0) {
    audience->mode = kAudienceModeDispersing;
    entitySceneControlPinataFightAudience_meCleanUp(audience);
    scene::sceneControlRemoveInst(&audience->base);
  }
  inst->audienceController = nullptr;
}
DETIP_NATIVE(sub_823C9EB8, entityScenecontrolPinataFight2LogicCleanUpFight);

// entityScenecontrolPinataFight2LogicSetupRounds(inst): the fight's rounds from the fighters' fight abilities. Who is
// favoured is drawn by the first's ability percentage; an ability gap of 10 or more makes one round when the draw goes
// with the odds (else three), under 5 three rounds, else two or three at random. The round order starts with the
// favoured fighter; in three rounds the first two are drawn and the third goes to the favoured one.
void entityScenecontrolPinataFight2LogicSetupRounds(entitySceneControlPinataFight2Inst_s* inst) {
  app::appScene_s* const scene = Fighter(inst, 0)->scene;
  const float firstAbility = static_cast<float>(support::supportPinataFightGetFightAbility(scene, Fighter(inst, 0)));
  const float secondAbility = static_cast<float>(support::supportPinataFightGetFightAbility(scene, Fighter(inst, 1)));
  const int32_t gap = ml::fpu::ConvertToInt32TowardZero(firstAbility - secondAbility);
  const float percentage = support::supportPinataFightAbilityPercentage(Fighter(inst, 0), Fighter(inst, 1));
  const float odds = 1.0f - percentage;
  const float chance = 1.0f - odds;
  const uint32_t favoured = ml::RandomUnit(ml::NextRandomSeed()) <= chance ? 1u : 0u;
  inst->eventualWinner = favoured;
  const int32_t size = gap < 0 ? static_cast<int32_t>(0u - static_cast<uint32_t>(gap)) : gap;
  if (size >= 10) {
    const bool withOdds = (!(odds <= 0.5f) && favoured == 0) || (odds < 0.5f && favoured == 1);
    inst->numRounds = withOdds ? 1u : 3u;
  } else if (size < 5) {
    inst->numRounds = 3;
  } else {
    const float draw = ml::RandomUnit(ml::NextRandomSeed());
    inst->numRounds = static_cast<uint32_t>(static_cast<int32_t>(draw * 2.0f + 2.0f));
  }
  switch (inst->numRounds) {
    case 1:
      inst->roundWinners[0] = inst->eventualWinner;
      break;
    case 2:
      inst->roundWinners[1] = inst->eventualWinner;
      inst->roundWinners[0] = inst->eventualWinner;
      break;
    case 3: {
      const uint32_t seed = ml::NextRandomSeed();
      inst->roundWinners[2] = inst->eventualWinner;
      const uint32_t firstRound = static_cast<uint32_t>(static_cast<int32_t>(ml::RandomUnit(seed) * 2.0f));
      inst->roundWinners[1] = 1 - firstRound;
      inst->roundWinners[0] = firstRound;
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_823CA588, entityScenecontrolPinataFight2LogicSetupRounds);

// entityScenecontrolPinataFight2LogicGetAttacker(inst): the fighter that attacks next: one already attacking goes on
// (the original answers the other's slot); from attack 4 the one the round order holds; before that one of the two at
// random.
int32_t entityScenecontrolPinataFight2LogicGetAttacker(entitySceneControlPinataFight2Inst_s* inst) {
  if (BodyFlag(Fighter(inst, 0), kFlagAttacking) != 0) {
    return 1;
  }
  if (BodyFlag(Fighter(inst, 1), kFlagAttacking) != 0) {
    return 0;
  }
  if (inst->numAttacksPerCurrentRound >= 4) {
    return static_cast<int32_t>(inst->roundWinners[inst->currentRound]);
  }
  const uint32_t seed = ml::NextRandomSeed();
  return static_cast<int32_t>(ml::RandomUnit(seed) * 2.0f);
}
DETIP_NATIVE(sub_823C9DB8, entityScenecontrolPinataFight2LogicGetAttacker);

// entityScenecontrolPinataFight2LogicResetFight(inst, first, second, keepControllers): the fight starts over with two
// fighters. On the host the old fighters get back their strategies' trample masks (unless keepControllers) and leave
// the fight's stance, and the stage is freed; the new ones' trample masks are kept in their slots and cleared. Then
// mode 0. Always 1.
int32_t entityScenecontrolPinataFight2LogicResetFight(entitySceneControlPinataFight2Inst_s* inst, avatar::avatarInst_s* first, avatar::avatarInst_s* second, uint32_t keepControllers) {
  if (!IsClient()) {
    if (keepControllers == 0) {
      for (entitySceneControlPinataFightInstFighter_s& slot : inst->fighter) {
        avatar::avatarInst_s* const fighter = slot.actor;
        entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(fighter);
        BodyFlag(fighter, kFlagFighting) = 0;
        strategy->_trample.enabledMask = static_cast<int32_t>(slot.trampleMask);
      }
    }
    support::supportPinataStage_s* const stage = inst->stage;
    if (stage != nullptr) {
      support::supportPinataStageFree(stage, kStageExclusion);
      inst->stage = nullptr;
    }
  }
  inst->fighter[0].actor = first;
  inst->fighter[1].actor = second;
  if (!IsClient()) {
    for (entitySceneControlPinataFightInstFighter_s& slot : inst->fighter) {
      entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(slot.actor);
      slot.trampleMask = static_cast<uint32_t>(strategy->_trample.enabledMask);
      strategy->_trample.enabledMask = 0;
    }
  }
  entitySceneControlPinataFight2SetMode(inst, kFightModeStart);
  return 1;
}
DETIP_NATIVE(sub_823CA190, entityScenecontrolPinataFight2LogicResetFight);

// meRuffianAfterFight(inst, avatar, index) (name proposed): a ruffian (types 390 to 393 and 403) whose kind the garden's
// ruffians controller has active, the fight's winner (`index`), tries the fight's follow up (selector 1226 with the
// fight's last fighter as its target); otherwise, or when that fails, the ruffians' controller picks what it does.
// Retail reads the ruffians from a garden whatever it is; natively a missing garden has none.
void meRuffianAfterFight(entitySceneControlPinataFight2Inst_s* inst, avatar::avatarInst_s* avatar, uint32_t index) {
  constexpr int32_t kSelectorAfterFight = 1226;
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(avatar);
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  scene::sceneControlObjInst_s* ruffians = nullptr;
  if (garden != nullptr) {
    ruffians = garden::gardenMainGetRuffians(garden);
  }
  uint32_t active = 0;
  if (ruffians != nullptr) {
    const uint32_t* const kinds = entitySceneControlPinataRuffiansGetActiveKinds(ruffians);
    switch (avatar->_pinata.tag) {
      case 390:
        active = kinds[2];
        break;
      case 391:
        active = kinds[0];
        break;
      case 392:
        active = kinds[1];
        break;
      case 393:
        active = kinds[3];
        break;
      case 403:
        active = kinds[4];
        break;
      default:
        break;
    }
  }
  avatar::avatarInst_s* const target = inst->loser;
  if (active != 0 && inst->winningFighter == index && target != nullptr) {
    strategy->_selectorTryToDoTargets.avatar = target;
    const int32_t done = entity::entityStrategyPinataSelectorTryToDo(strategy, kSelectorAfterFight, &strategy->_selector);
    strategy->_selectorTryToDoTargets.avatar = nullptr;
    if (done != 0) {
      return;
    }
    entitySceneControlPinataRuffiansDoSomething(AnimalStrategyOf(avatar));
    return;
  }
  entitySceneControlPinataRuffiansDoSomething(strategy);
}
DETIP_NATIVE(sub_823CA7F0, meRuffianAfterFight);

// entityScenecontrolPinataFight2LogicMoveBackToFightPosition(inst, fighter, distance): a fighter further than `distance`
// from its place on the stage (or from a free spot near it, when the place is not safe to stand on) strafes back to it:
// it turns to face the spot, a strafe transition, a move to the spot, then a surface aware walk whose distance threshold
// is `distance`. A fighter already there only stands up quickly. Either way it then turns to face the other fighter. A
// fighter whose fight is not over and whose juice flags it as busy (bit 2 of its runtime flags) stays put.
void entityScenecontrolPinataFight2LogicMoveBackToFightPosition(entitySceneControlPinataFight2Inst_s* inst, uint32_t fighter, float distance) {
  constexpr float kCylinderScale = 1.5f;  // 0x820F5AA8
  constexpr float kWalkSpeed = 2.0f;      // 0x820E6F80
  constexpr uint32_t kRegionAStar = 3;
  entitySceneControlPinataFightInstFighter_s& slot = inst->fighter[fighter];
  avatar::avatarInst_s* const avatar = slot.actor;
  if (avatar == nullptr) {
    return;
  }
  const actor::actorBodyInst_s* const body = BodyOf(avatar);
  support::supportPinataStage_s* const stage = inst->stage;
  const uint32_t fightOver = inst->forceAnimalsToMove;
  app::appScene_s* const scene = avatar->scene;
  const avatar::avatarInst_s* const bodyActor = body->actor;
  const float bodyRadius = body->radius;
  const float cylinder = bodyActor->scale.z * bodyRadius * kCylinderScale;
  const float radius = bodyActor->scale.z * bodyRadius;
  const float maxRadius = std::min(kStageGap, cylinder);
  const ml::mlVec* const place = &stage->sides[fighter].standingWp;
  ml::mlVec spot;
  ml::mlVec pos;
  bool move = false;
  const auto* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  if (fightOver == 0 && (juice->runtime.hasFlagsTo & 2) != 0) {
    move = false;
  } else if (support::supportPinataAStarIsWpSafeForActorX(avatar, place, 0) != 0) {
    avatar::avatarInst_s* const current = slot.actor;
    spot = *place;
    avatar::avatarPosGet(current, &pos);
    const float limit = distance * distance;
    move = DistanceSq(spot, pos) > limit;
  } else {
    // The first region of the A* kind (3) of the scene of the fighter's garden, or none.
    const scene::sceneRegion_s* const region = FightSceneRegionOfId(garden::gardenMainGetScene(juice->garden), kRegionAStar);
    const astar::aStarSurfaceTable_s* const surfaces = FightAvatarPathSurfaces(avatar);
    const float space = support::supportPinataActorGetStandSpaceForFreeSpace(avatar);
    const float searchRadius = std::max(maxRadius, radius);
    auto* const aStar = reinterpret_cast<scene::sceneAStarWorkspace_s*>(app::appSceneGetAStar(scene));
    if (scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(aStar, nullptr, place, 0.0f, searchRadius, radius, region, nullptr, &spot, 0, 0, space, surfaces, 0, 0) != 0) {
      avatar::avatarPosGet(slot.actor, &pos);
      const float limit = distance * distance;
      move = DistanceSq(spot, pos) > limit;
    }
  }
  actor::actorMindInst_s* const mind = MindOf(slot.actor);
  actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
  if (move) {
    support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &spot, 0);
    AddTransitionGoal(mind, kTransitionStrafe);
    auto* const moveTo = AsGoal<actor::actorMindGoal_SetDestinationToPoint_s>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_SetDestinationToPoint));
    moveTo->extra.targetPosition = spot;
    support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
    auto* const walk = AsGoal<actor::actorMindGoal_WalkToDestinationSurfaceAware_s>(support::supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX(mind, 0, 0, kWalkSpeed));
    walk->extra.walkTo.distThreshold = distance;
  }
  const uint32_t other = fighter == 0 ? 1u : 0u;
  avatar::avatarInst_s* const self = slot.actor;
  support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(MindOf(self), Fighter(inst, other), kTurnSeconds);
}
DETIP_NATIVE(sub_823CA268, entityScenecontrolPinataFight2LogicMoveBackToFightPosition);

}  // namespace detip::native::entity::scenecontrol
