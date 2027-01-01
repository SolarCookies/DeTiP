// entity_scenecontrol_pinata_attack, native: the pinata attack scene controller: one animal attacks another. The two
// walk up and taunt, a stage is built and they take their places on it once their bundles are in, then fight rounds
// until one wins (or the time runs out), and the winner cheers while the loser is scared off.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/asset/asset.h"
#include "game/astar/astar.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_attack.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_decl_interrupt.h"
#include "game/entity/entity_strategy/entity_strategy_decl_move.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags_dormant.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_fight_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol {

namespace {

using namespace hunt;
using Inst = entitySceneControlPinataAttackInst_s;
using Params = entitySceneControlPinataAttackParams_s;
using MoveContext = entityStrategyPinataAnimalMoveContext_s;

// The modes (meSetMode, meInstTick).
constexpr uint32_t kModeIdle = 0;
constexpr uint32_t kModeApproach = 1;
constexpr uint32_t kModeAlert = 2;
constexpr uint32_t kModeTaunt = 3;
constexpr uint32_t kModeBuildStage = 4;
constexpr uint32_t kModeMoveToStage = 5;
constexpr uint32_t kModeLoadBundles = 6;
constexpr uint32_t kModeFaceOff = 7;
constexpr uint32_t kModeFightStarted = 8;  // fighting below this mode, out of the fight from it on
constexpr uint32_t kModeReady = 9;
constexpr uint32_t kModeAttack = 10;
constexpr uint32_t kModeMoveBack = 11;
constexpr uint32_t kModeLoserImpact = 12;
constexpr uint32_t kModeLoserFight = 13;
constexpr uint32_t kModeResult = 14;
constexpr uint32_t kModeResultWait = 15;
constexpr uint32_t kModeAftermath = 16;
constexpr uint32_t kModeFinished = 17;

// The messages.
constexpr uint32_t kMsgYoinked = 160;
constexpr uint32_t kMsgStarted = 163;
constexpr uint32_t kMsgFightOver = 164;
constexpr uint32_t kMsgLoaded = 173;
constexpr uint32_t kMsgRemoved = 316;
constexpr uint32_t kMsgRemovedNow = 317;
constexpr uint32_t kMsgFightState = 470;
constexpr uint32_t kMsgAlertTarget = 502;
constexpr uint32_t kMsgIsFighting = 535;
constexpr uint32_t kMsgFightStarted = 583;
constexpr uint32_t kMsgCheer = 671;

constexpr int32_t kFightStateGaveUp = 3;
constexpr int32_t kFightStateDone = 8;
constexpr int32_t kFightStateWon = 11;
constexpr int32_t kFightStateBeaten = 12;
constexpr int32_t kFightStateScriptWin = 13;

constexpr uint32_t kStrategyKeepsFood = 1141;  // a next strategy that keeps the loser's food source and the winner's mood
constexpr int32_t kStrategyCelebrate = 1125;
constexpr uint32_t kUnitUnused = 0xFE;         // a load unit's netSyncPlayer while unused
constexpr uint32_t kStaleAlert = 0xEEEEEEEEu;  // the alert handle as a load leaves it
constexpr uint32_t kExclusionFight = 40;
constexpr uint32_t kExclusionStage = 37;

constexpr float kTimeLimit = 120.0f;  // 0x821613FC
constexpr float kChanceStep = std::bit_cast<float>(0x3DCCCCCDu);      // 0x8215C720: 0.1
constexpr float kChanceStepBack = std::bit_cast<float>(0xBDCCCCCDu);  // 0x821614C8: -0.1
constexpr float kFiveSeconds = 5.0f;  // 0x820E6E90
constexpr float kLoadWait = 15.0f;    // 0x82109684: the wait for the bundles
constexpr float kResultWait = 7.0f;   // 0x82161188
constexpr float kStatScale = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4: 0.01
constexpr float kApproachUrgency = 1.5f;      // 0x820F5AA8, the approach move's urgency
constexpr float kApproachThreshold = -1.0f;   // 0x820F5ABC, the approach move's radius threshold

// The interrupts a fighter takes during the fight (0x820E73F8) and between fights (0x820E6D40).
constexpr interruptMask_s kInterruptsFight = {{0x1BFFFBFBu, 0x200007FFu}};
constexpr interruptMask_s kInterruptsIdle = {{0x1FFFFFFFu, 0x2FFFFFFFu}};

constexpr const char* kTransitionCheer = "supportPinataActorStateTransition_Cheer";
constexpr const char* kTransitionFight = "supportPinataActorStateTransition_Fight";
constexpr const char* kTransitionImpact = "supportPinataActorStateTransition_Impact";
constexpr const char* kTransitionPopState = "supportPinataActorStateTransition_PopState";
constexpr const char* kTransitionStrafe = "supportPinataActorStateTransition_Strafe";
constexpr const char* kTransitionTaunt = "supportPinataActorStateTransition_Taunt";

// The messages the controller sends and answers, by their payloads.
struct AvatarMsg {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

struct ControllerMsg {
  obj::objMsg_s header;
  Ptr<scene::sceneControlObjInst_s> controller;  // +4
};

struct FightStateMsg {
  obj::objMsg_s header;
  int32_t state;  // +4 answered by the fighter
};

struct IsFightingMsg {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  uint32_t isFighting;               // +8 answered
};

struct FightStartedMsg {
  obj::objMsg_s header;
  uint32_t args[4];  // +4
};

void SetMode(Inst* inst, uint32_t mode);
int32_t meApproachAttackTarget(Inst* inst);
void meTauntAnimalOnce(avatar::avatarInst_s* avatar);
void meTurnToFaceActor(avatar::avatarInst_s* avatar, avatar::avatarInst_s* target);
int32_t meSetupStage(Inst* inst);
void meMoveToStage(Inst* inst);
int32_t meHasFightFinished(Inst* inst);
void meSetLoserToScared(Inst* inst);
void meSetWinnerToCelebrate(Inst* inst);
int32_t meBothAnimalsHaveNoGoals(Inst* inst);
int32_t meFightTick(Inst* inst);
void meStartAttack(Inst* inst);
int32_t meGetAttacker(Inst* inst);
int32_t meHandleInterrupts(Inst* inst, uint32_t fighting);
void meCleanUpFight(Inst* inst);
void meResetFight(Inst* inst, avatar::avatarInst_s* attacker, avatar::avatarInst_s* victim);
void meMoveBackToFightPosition(Inst* inst);
void meEntitySceneControlPinataAttackYoinkAvatar(Inst* inst, avatar::avatarInst_s* avatar);
void meLoadAttackBundles(Inst* inst, uint32_t now);

avatar::avatarInst_s* Fighter(Inst* inst, uint32_t index) {
  return inst->fighter[index].actor;
}

// The other fighter's index.
uint32_t Other(uint32_t index) {
  return index == 0 ? 1u : 0u;
}

// The wait counted down by the first fighter's step and held at 0. The new wait.
float CountDownTimer(Inst* inst) {
  return CountDown(inst->timer, Fighter(inst, 0)->_timer.secs);
}

// A fighter's fight state as message 470 answers it.
int32_t AskFightState(avatar::avatarInst_s* fighter) {
  FightStateMsg msg;
  obj::objMsgInit(&msg.header, kMsgFightState);
  msg.state = 0;
  SendMsg(actor::AsObj(fighter), &msg.header);
  return msg.state;
}

// A move context with the strategy and the settings every move here shares.
MoveContext MakeMoveContext(entityStrategyPinataAnimalInst_s* strategy) {
  MoveContext context{};
  context.animalStrategy = strategy;
  context.decel = 1;
  context.isPlayerDirected = 0;
  context.allowClipping = 0;
  context.ignoreActorOccupancy = 0;
  context.startMovingQuickly = 1;
  context.finishWhenStationary = 1;
  context.ignoreObstructions = 0;
  context.useFrontPosition = 0;
  context.selectPointGrabFlags = 1;
  context.moveCloseWhenFail = 0;
  context.failIfCantMatchTargetMoveMode = 0;
  context.obeyNoFlyPeriod = 1;
  context.startFromRun = 1;
  return context;
}

// Whether a fighter's bundles are in: its load unit used and loaded, and past its wait (counted down here by the
// frame's seconds) when it has one. The original tests the wait of the first fighter's unit as "not above 0" and the
// second's as "at most 0", which differ for a NaN.
bool FirstBundlesReady(asset::assetDbPackageManagerLoadUnit_s* unit) {
  if (unit->netSyncPlayer == kUnitUnused) {
    return unit->finishedLoading != 0;
  }
  const float left = unit->netSyncTimer - app::appGetDeltaTick();
  unit->netSyncTimer = left;
  if (unit->finishedLoading == 0) {
    return false;
  }
  return unit->netSyncAcks == 0 || !(left > 0.0f);
}

bool SecondBundlesReady(asset::assetDbPackageManagerLoadUnit_s* unit) {
  if (unit->netSyncPlayer == kUnitUnused) {
    return unit->finishedLoading != 0;
  }
  const float left = unit->netSyncTimer - app::appGetDeltaTick();
  unit->netSyncTimer = left;
  if (unit->finishedLoading == 0) {
    return false;
  }
  return unit->netSyncAcks == 0 || left <= 0.0f;
}

// meGetSize(sizeInfo): an instance's and its parameters' sizes (1320 and 352 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, Params>(sizeInfo);
}
DETIP_NATIVE(sub_823A63A8, meGetSize);

// meBothAnimalsHaveNoGoals(inst): 1 unless one of the two fighting animals has a goal in its mind.
int32_t meBothAnimalsHaveNoGoals(Inst* inst) {
  int32_t none = 1;
  avatar::avatarInst_s* const first = Fighter(inst, 0);
  if (first != nullptr && HasGoal(Mind(first))) {
    none = 0;
  }
  avatar::avatarInst_s* const second = Fighter(inst, 1);
  if (second != nullptr && HasGoal(Mind(second))) {
    none = 0;
  }
  return none;
}
DETIP_NATIVE(sub_823A7C60, meBothAnimalsHaveNoGoals);

// meInstConstruct(inst, params, isSerialising): the fight's name copied and both fighters' load units set up. A new
// fight is reset for the params' fighters, has two minutes, starts running (or waits when not scripted) and keeps the
// params' next strategy. Always 1.
int32_t meInstConstruct(Inst* inst, const Params* params, int32_t isSerialising) {
  CopyName(inst->name, params->name);
  for (asset::assetDbPackageManagerLoadUnit_s& unit : inst->bundles) {
    asset::assetDbPackageManagerInitLoadUnit(&unit);
  }
  if (isSerialising != 0) {
    return 1;
  }
  inst->scripted = params->scripted;
  meResetFight(inst, params->attacker, params->victim);
  const uint32_t scripted = inst->scripted;
  inst->drawTimer = kTimeLimit;
  inst->nextStrategy = params->nextStrategy;
  inst->foodSource = nullptr;
  inst->fighter[0].alertTarget = nullptr;
  inst->fighter[1].alertTarget = nullptr;
  inst->alertHandle = 0xFFFFFFFFu;
  inst->triggeredAlert = 0;
  inst->startedFightMusic = 0;
  inst->attackCountDown = scripted != 0 ? 1u : 3u;
  return 1;
}
DETIP_NATIVE(sub_823A6448, meInstConstruct);

// meLoadAttackBundles(inst, now): the bundles of each fighter on the stage (by its stats' fight bundle tag) start
// loading, at once when `now` is set.
void meLoadAttackBundles(Inst* inst, uint32_t now) {
  char name[128];
  uint8_t aid[obj::kAidSize];
  for (uint32_t i = 0; i < 2; ++i) {
    avatar::avatarInst_s* const actor = inst->stage->sides[i].actor;
    if (actor == nullptr) {
      continue;
    }
    stats::statsCommonGetStatsAidFromTag(stats::statsCommonGetFightBundleTag(ActorStats(actor)), name);
    asset::statsCommonGetStatsAidFromTag(name, aid);
    asset::assetDbPackageManagerLoadUnit_s* const unit = &inst->bundles[i];
    asset::assetDbPackageManagerInitLoadUnit(unit);
    asset::assetDbPackageManagerLoadBundlesX(aid, unit, now, now == 0 ? 1 : 0);
  }
}
DETIP_NATIVE(sub_823A6590, meLoadAttackBundles);

// Whether an attack that was saved with both fighters has lost one to a missing mod (game/tags/tags_dormant.h). Native
// only.
bool FighterIsMissing(const Inst* inst) {
  return tags::GardenDormant().Any() && inst->mode != kModeFinished && (inst->fighter[0].actor == nullptr || inst->fighter[1].actor == nullptr);
}

// meInstMessage(inst, msg): a fighter taken away (160) or removed (316, 317) ends the fight; the controller starting
// (163) loads the fighters' bundles in the background, and a load (173) loads them at once after building the stage's
// path again and clearing a stale alert; a fight's end (164) for this controller cleans it up; and a question whether
// an animal fights (535) is answered yes for the two fighters. Every message then goes to the scene controller.
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgFightOver:
      if (AsMsg<ControllerMsg>(msg)->controller.get() == &inst->base) {
        meCleanUpFight(inst);
      }
      break;
    case kMsgStarted:
      meLoadAttackBundles(inst, 0);
      break;
    case kMsgLoaded: {
      if (inst->alertHandle == kStaleAlert) {
        inst->alertHandle = 0xFFFFFFFFu;
      }
      support::supportPinataStage_s* const stage = inst->stage;
      if (stage != nullptr && stage->builtPath != 0 && !FighterIsMissing(inst)) {
        stage->path = support::supportPinataAStarBuildPathToActor(stage->aStar, stage->sides[0].actor, stage->sides[1].actor);
      }
      meLoadAttackBundles(inst, 1);
      break;
    }
    case kMsgYoinked:
    case kMsgRemoved:
    case kMsgRemovedNow:
      meEntitySceneControlPinataAttackYoinkAvatar(inst, AsMsg<AvatarMsg>(msg)->avatar);
      break;
    case kMsgIsFighting: {
      IsFightingMsg* const question = AsMsg<IsFightingMsg>(msg);
      if (inst->fighter[0].actor.get() == question->avatar.get() || inst->fighter[1].actor.get() == question->avatar.get()) {
        question->isFighting = 1;
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823A6660, meInstMessage);

// entitySceneControlPinataAttack_meInstTick(inst): the fighters take their interrupts (the fight's below mode 8) and
// look at each other; the time limit running out ends the fight. Then the mode moves on as its step completes: the
// approach and the alert (both ended by an interrupt), the taunts, the stage, the walk to it, the bundles (15 seconds
// at most), the face off, the rounds, the result and the aftermath, after which the controller removes itself.
void entitySceneControlPinataAttack_meInstTick(Inst* inst) {
  if (FighterIsMissing(inst)) {
    inst->triggeredAlert = 0;  // its alert would name both
    SetMode(inst, kModeFinished);
    return;
  }
  const uint32_t fighting = inst->mode < kModeFightStarted ? 1u : 0u;
  const int32_t interrupted = meHandleInterrupts(inst, fighting);
  if (inst->mode != 0) {
    for (uint32_t i = 0; i < 2; ++i) {
      avatar::avatarInst_s* const fighter = Fighter(inst, i);
      if (fighter == nullptr) {
        continue;
      }
      avatar::avatarInst_s* const other = Fighter(inst, Other(i));
      if (other != nullptr) {
        entityStrategyPinataAnimalLookAtClosestPointOnAvatar(AnimalStrategy(fighter), other);
      }
    }
  }
  if (scene::sceneTimerCountDown(app::appSceneGetTime(inst->base.scene), &inst->drawTimer) != 0) {
    SetMode(inst, kModeFinished);
    return;
  }
  const auto noGoals = [inst] { return meBothAnimalsHaveNoGoals(inst) != 0; };
  switch (inst->mode) {
    case kModeIdle:
      SetMode(inst, kModeApproach);
      return;
    case kModeApproach:
      if (interrupted != 0) {
        SetMode(inst, kModeFinished);
      } else if (noGoals()) {
        SetMode(inst, kModeAlert);
      }
      return;
    case kModeAlert:
      if (interrupted != 0) {
        SetMode(inst, kModeFinished);
        return;
      }
      if (static_cast<int32_t>(inst->alertHandle) != -1 && ui::uiGameAlertCheckOpened(inst->alertHandle) == 0) {
        return;
      }
      inst->alertHandle = 0xFFFFFFFFu;
      SetMode(inst, kModeTaunt);
      return;
    case kModeTaunt:
      if (noGoals()) {
        SetMode(inst, kModeMoveToStage);
      }
      return;
    case kModeBuildStage:
      SetMode(inst, support::supportPinataStageTickBuild(inst->stage) != 0 ? kModeMoveToStage : kModeFinished);
      return;
    case kModeMoveToStage: {
      support::supportPinataStageDoExclusionZone(inst->stage, 0, 1, kExclusionStage);
      bool moved = true;
      bool arrived = true;
      uint32_t reached = 0;
      for (uint32_t i = 0; i < 2; ++i) {
        avatar::avatarInst_s* const fighter = inst->fighter[i].actor;
        if (entityStrategyPinataAnimalMoveTickX(AnimalStrategy(fighter), &reached) == 0) {
          moved = false;
        } else if (reached == 0 && BodyFlag(fighter, kFlagAtStage) == 0) {
          arrived = false;
        }
      }
      if (moved) {
        SetMode(inst, arrived ? kModeLoadBundles : kModeFinished);
      }
      return;
    }
    case kModeLoadBundles: {
      if (interrupted != 0) {
        SetMode(inst, kModeFinished);
        return;
      }
      const bool firstReady = FirstBundlesReady(&inst->bundles[0]);
      const bool secondReady = SecondBundlesReady(&inst->bundles[1]);
      if (secondReady && firstReady && noGoals()) {
        SetMode(inst, kModeReady);
        return;
      }
      // The original tests the wait's bits against zero, so a negative zero counts down too.
      if (std::bit_cast<uint32_t>(inst->timer) != 0) {
        CountDownTimer(inst);
      }
      return;
    }
    case kModeFaceOff:
      if (noGoals()) {
        SetMode(inst, kModeFightStarted);
      }
      return;
    case kModeFightStarted:
      return;
    case kModeReady:
      if (noGoals()) {
        SetMode(inst, kModeAttack);
      }
      return;
    case kModeAttack:
      if (meFightTick(inst) != 0) {
        SetMode(inst, kModeAftermath);
      }
      return;
    case kModeMoveBack:
      if (meBothAnimalsHaveNoGoals(inst) != 0) {
        SetMode(inst, kModeFaceOff);
      }
      return;
    case kModeLoserImpact:
      if (noGoals()) {
        SetMode(inst, kModeLoserFight);
      }
      return;
    case kModeLoserFight:
      if (support::supportPinataMsg_Send_GetFightState(Fighter(inst, inst->losingFighter)) == kFightStateWon) {
        SetMode(inst, kModeResult);
      }
      return;
    case kModeResult:
      if (std::bit_cast<uint32_t>(inst->timer) != 0 && CountDownTimer(inst) == 0.0f) {
        SetMode(inst, kModeResultWait);
      }
      return;
    case kModeResultWait:
      if (support::supportPinataMsg_Send_GetFightState(Fighter(inst, inst->winningFighter)) == kFightStateDone) {
        SetMode(inst, kModeAftermath);
      }
      return;
    case kModeAftermath:
      if (noGoals()) {
        meCleanUpFight(inst);
        scene::sceneControlRemoveInst(&inst->base);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823A67B8, entitySceneControlPinataAttack_meInstTick);

// entitySceneControlPinataAttack_meSetMode(inst, mode): the mode set and its start: the approach (and the ambient
// tune's fight event), the alert with the fight event, the taunts, the walk to the stage, the face off with three
// taunts each and a 15 second wait for the bundles, the turn to face, the fight's start (remembered by both, its
// player stats raised), the fight stance, a round, the walk back, the loser's impact or fall, the result (7 seconds),
// the winner's fight state and the aftermath; mode 17 cleans up and removes the controller.
void entitySceneControlPinataAttack_meSetMode(Inst* inst, uint32_t mode) {
  inst->mode = mode;
  switch (mode) {
    case kModeApproach:
      if (meApproachAttackTarget(inst) == 0) {
        SetMode(inst, kModeFinished);
      }
      if (inst->startedFightMusic == 0) {
        entitySceneControlPinataAmbientTuneSetEvent(8);
        inst->startedFightMusic = 1;
      }
      return;
    case kModeAlert: {
      // Retail passes the controller itself as the event's object.
      game::gameEventSendCharacterFromTable(383, 70, Fighter(inst, 0), reinterpret_cast<avatar::avatarInst_s*>(inst), nullptr, 1);
      game::gameEventFightParams_s params{};
      params.dismissable = 1;
      params.timed = 1;
      params.answer = &inst->alertHandle;
      params.keepOpen = 1;
      const uint32_t stat = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(9044, player::playerInstGetCurrentPlayer());
      avatar::avatarInst_s* const first = Fighter(inst, 0);
      avatar::avatarInst_s* const second = Fighter(inst, 1);
      inst->fighter[0].alertTarget = first;
      inst->fighter[1].alertTarget = second;
      game::gameEventSendFight(first, second, 1, 0, &params);
      inst->triggeredAlert = 1;
      if (stat != 0) {
        inst->alertHandle = 0xFFFFFFFFu;
      }
      return;
    }
    case kModeTaunt:
      actor::actorMindGoalAdd(Mind(Fighter(inst, 0)), kGoalGetStanding);
      actor::actorMindGoalAdd(Mind(Fighter(inst, 1)), kGoalGetStanding);
      meTurnToFaceActor(Fighter(inst, 1), Fighter(inst, 0));
      meTurnToFaceActor(Fighter(inst, 0), Fighter(inst, 1));
      meTauntAnimalOnce(Fighter(inst, 0));
      BodyFlag(Fighter(inst, 1), kFlagTaunted) = 1;
      return;
    case kModeBuildStage:
      return;
    case kModeMoveToStage:
      meMoveToStage(inst);
      return;
    case kModeLoadBundles: {
      for (uint32_t i = 0; i < 2; ++i) {
        meTurnToFaceActor(Fighter(inst, i), Fighter(inst, Other(i)));
        for (uint32_t taunt = 0; taunt < 3; ++taunt) {
          meTauntAnimalOnce(Fighter(inst, i));
        }
        avatar::avatarInst_s* const other = Fighter(inst, Other(i));
        avatar::avatarInst_s* const fighter = Fighter(inst, i);
        AvatarMsg msg;
        obj::objMsgInit(&msg.header, kMsgAlertTarget);
        msg.avatar = other;
        SendMsg(actor::AsObj(fighter), &msg.header);
      }
      inst->timer = kLoadWait;
      return;
    }
    case kModeFaceOff:
      meTurnToFaceActor(Fighter(inst, 1), Fighter(inst, 0));
      meTurnToFaceActor(Fighter(inst, 0), Fighter(inst, 1));
      return;
    case kModeFightStarted: {
      requirements::requirementsMemoryRememberEvent(6, Fighter(inst, 0), Fighter(inst, 1), 1);
      requirements::requirementsMemoryRememberEvent(6, Fighter(inst, 1), Fighter(inst, 0), 1);
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9270);
      for (uint32_t i = 0; i < 2; ++i) {
        if (Fighter(inst, i) == nullptr) {
          continue;
        }
        const float scaled = PinataBody(Fighter(inst, i))->distanceTravelledSinceLastFight * kStatScale;
        support::supportPinataMsg_RaisePlayerStat(9314, static_cast<int32_t>(static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(scaled)))));
        PinataBody(Fighter(inst, i))->distanceTravelledSinceLastFight = 0.0f;
      }
      SetMode(inst, kModeReady);
      return;
    }
    case kModeReady:
      for (uint32_t i = 0; i < 2; ++i) {
        BodyFlag(Fighter(inst, i), kFlagInFight) = 1;
      }
      for (uint32_t i = 0; i < 2; ++i) {
        actor::actorMindInst_s* const mind = Mind(Fighter(inst, i));
        auto* goal = AsGoal<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::meAllocateAndInitialiseGoal(kGoalTransition));
        InsertGoal(mind, &goal->_goal);
        CopyName(goal->extra.transitionDb, kTransitionFight);
      }
      return;
    case kModeAttack:
      meStartAttack(inst);
      return;
    case kModeMoveBack:
      meMoveBackToFightPosition(inst);
      return;
    case kModeLoserImpact: {
      avatar::avatarInst_s* const loser = Fighter(inst, inst->losingFighter);
      actor::actorMindInst_s* const mind = Mind(loser);
      if (BodyFlag(loser, kFlagAirborne) == 0) {
        SetMode(inst, kModeResult);
        return;
      }
      AddTransition(mind, kTransitionImpact);
      return;
    }
    case kModeLoserFight: {
      avatar::avatarInst_s* const loser = Fighter(inst, inst->losingFighter);
      actor::actorMindInst_s* const mind = Mind(loser);
      BodyFlag(loser, kFlagFighting) = 1;
      AddTransition(mind, kTransitionFight);
      return;
    }
    case kModeResult: {
      const uint32_t loser = inst->losingFighter;
      const uint32_t winner = inst->winningFighter;
      inst->timer = kResultWait;
      if (loser != winner) {
        support::supportPinataMsg_Send_SetFightState(Fighter(inst, winner), 10);
      }
      if (inst->losingFighter != inst->winningFighter) {
        support::supportPinataMsg_Send_SetFightState(Fighter(inst, inst->losingFighter), 11);
      }
      return;
    }
    case kModeResultWait:
      support::supportPinataMsg_Send_SetFightState(Fighter(inst, inst->winningFighter), 1);
      return;
    case kModeAftermath:
      requirements::requirementsMemoryRememberEvent(7, Fighter(inst, inst->winningFighter), Fighter(inst, inst->losingFighter), 1);
      requirements::requirementsMemoryRememberEvent(8, Fighter(inst, inst->losingFighter), Fighter(inst, inst->winningFighter), 1);
      meSetLoserToScared(inst);
      meSetWinnerToCelebrate(inst);
      return;
    case kModeFinished:
      meCleanUpFight(inst);
      scene::sceneControlRemoveInst(&inst->base);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823A6D30, entitySceneControlPinataAttack_meSetMode);

void SetMode(Inst* inst, uint32_t mode) {
  entitySceneControlPinataAttack_meSetMode(inst, mode);
}

// meApproachAttackTarget(inst): the attacker heads for a safe spot in front of its victim (two of its own radii away,
// scaled by its size) and turns to face it. 1 when there is such a spot.
int32_t meApproachAttackTarget(Inst* inst) {
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(Fighter(inst, 0));
  actor::actorBodyInst_s* const body = Body(strategy->_strategy.actor);
  const float reach = body->actor->scale.z * body->radius * 2.0f;
  ml::mlVec pos;
  // Stage 1's CallGuest put the last two words in r7 and r8, which the callee ignores; IDA shows exclusive 1 (r9) and
  // region 0 (r10).
  if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &pos, nullptr, Fighter(inst, 1), 1, 0, 0.0f, reach) == 0) {
    return 0;
  }
  MoveContext context = MakeMoveContext(strategy);
  context.moveMask = 3;
  context.urgency = kApproachUrgency;
  context.radiusThreshold = kApproachThreshold;
  context.isWillingToCrossBoundaries = 0;
  context.forceGardenRegion = 0;
  context.makeDestinationSafe = 0;
  context.ignoreCloseEnoughCheck = 0;
  meMoveToPosition(&context, &pos);
  meTurnToFaceActor(Fighter(inst, 0), Fighter(inst, 1));
  return 1;
}
DETIP_NATIVE(sub_823A73D8, meApproachAttackTarget);

// meTauntAnimalOnce(avatar): the animal waits until it stands, then taunts.
void meTauntAnimalOnce(avatar::avatarInst_s* avatar) {
  actor::actorMindInst_s* const mind = Mind(avatar);
  AddWaitForStanding(mind);
  AddTransition(mind, kTransitionTaunt);
}
DETIP_NATIVE(sub_823A74F0, meTauntAnimalOnce);

// meTurnToFaceActor(avatar, target): the animal turns to face the target (a fresh goal of type 35 first).
void meTurnToFaceActor(avatar::avatarInst_s* avatar, avatar::avatarInst_s* target) {
  TurnToFaceGoals(avatar, target, kGoalGetStanding);
}
DETIP_NATIVE(sub_823A7580, meTurnToFaceActor);

// meSetupStage(inst): the stage for the two fighters (3 places) with each one's stand apart distance and its stats'
// audience distance; 1 once the stage is built.
int32_t meSetupStage(Inst* inst) {
  inst->stage = support::supportPinataStageAlloc(Fighter(inst, 0), Fighter(inst, 1), 0);  // r6 and r7 (0 and 3) are left over
  const float first = support::supportPinataFightGetStandApartDistance(Fighter(inst, 0));
  const float second = support::supportPinataFightGetStandApartDistance(Fighter(inst, 1));
  inst->stage->sides[0].standDistance = first;
  inst->stage->sides[1].standDistance = second;
  const float firstAudience = stats::statsCommonGetFightAudienceDistance(ActorStats(Fighter(inst, 0)));
  const float secondAudience = stats::statsCommonGetFightAudienceDistance(ActorStats(Fighter(inst, 1)));
  inst->stage->sides[0].audienceDistance = firstAudience;
  inst->stage->sides[1].audienceDistance = secondAudience;
  support::supportPinataStage_s* const stage = inst->stage;
  return stage != nullptr && support::supportPinataStageTickBuild(stage) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_823A7648, meSetupStage);

// meMoveToStage(inst): each fighter walks or runs (urgency 1) to its place on the stage, within 8 units.
void meMoveToStage(Inst* inst) {
  for (uint32_t i = 0; i < 2; ++i) {
    MoveContext context = MakeMoveContext(AnimalStrategy(Fighter(inst, i)));
    context.moveMask = 1;
    context.urgency = 1.0f;
    context.radiusThreshold = 8.0f;
    context.isWillingToCrossBoundaries = 1;
    context.forceGardenRegion = 3;
    context.makeDestinationSafe = 1;
    context.ignoreCloseEnoughCheck = 1;
    meMoveToPosition(&context, &inst->stage->sides[i].standingWp);
  }
}
DETIP_NATIVE(sub_823A7738, meMoveToStage);

// meHasFightFinished(inst): 1 once the fight is over: a stopped fight; a scripted one when the victim is in fight
// state 13; else when a fighter answers fight state 12 (it was beaten) or is in state 11 (it won).
int32_t meHasFightFinished(Inst* inst) {
  if (inst->attackCountDown == 0) {
    return 1;
  }
  if (inst->scripted != 0) {
    if (support::supportPinataMsg_Send_GetFightState(Fighter(inst, 1)) != kFightStateScriptWin) {
      return 0;
    }
    inst->losingFighter = 0;
    inst->winningFighter = 1;
    return 1;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    if (AskFightState(Fighter(inst, i)) == kFightStateBeaten) {
      inst->losingFighter = i;
      inst->winningFighter = i == 0 ? 1u : 0u;
      return 1;
    }
    if (support::supportPinataMsg_Send_GetFightState(Fighter(inst, i)) == kFightStateWon) {
      inst->winningFighter = i;
      inst->losingFighter = i == 0 ? 1u : 0u;
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_823A7808, meHasFightFinished);

// meSetLoserToScared(inst): unless the fight had no loser, the loser's strategy is let go. In a scripted fight the
// victim tries to scare a ruffian from where the attacker stands and its body takes the "flaming" anim postfix;
// otherwise the loser is scared by the winner for 5 seconds. The loser is released (its trample mask back, no longer
// fighting, out of the fighter slots), unless the fight's next strategy is 1141 its food source is remembered, a hired
// helper becomes unavailable and leaves its workplace, and its selector picks what it does next.
void meSetLoserToScared(Inst* inst) {
  if (inst->losingFighter == inst->winningFighter) {
    return;
  }
  avatar::avatarInst_s* const loser = Fighter(inst, inst->losingFighter);
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(loser);
  entityStrategyPinataAnimalControllerSet(strategy, nullptr);
  if (inst->scripted != 0) {
    avatar::avatarInst_s* const victim = inst->fighter[1].actor;
    actor::actorBodyInst_s* const body = Body(victim);
    ml::mlVec pos;
    avatar::avatarPosGet(inst->fighter[0].actor, &pos);
    support::supportPinataMsg_Send_TryScareRuffian(victim, &pos, 1);
    body->_anim.animPostfixSet = 1;
    CopyName(body->_anim.animPostfix, "flaming");
  } else {
    support::supportPinataAnimalScareDirectReaction(loser, Fighter(inst, inst->winningFighter), kFiveSeconds);
  }
  BodyFlag(Fighter(inst, inst->losingFighter), kFlagInFight) = 0;
  strategy->_trample.enabledMask = inst->fighter[inst->losingFighter].trampleMask;
  if (static_cast<int32_t>(inst->nextStrategy) != static_cast<int32_t>(kStrategyKeepsFood)) {
    inst->foodSource = support::supportPinataMsg_Send_GetFoodSource(loser);
  }
  BodyFlag(Fighter(inst, inst->losingFighter), kFlagFighting) = 0;
  inst->fighter[inst->losingFighter].actor = nullptr;
  if (support::supportPinataTagIsHiredHelp(loser->_pinata.tag) != 0) {
    BodyFlag(loser, kFlagHelperLeaving) = 1;
    support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(loser, 1);
    support::supportPinataHelperSetWorkplaceAbilities(loser, 0);
    BodyFlag(loser, kFlagHelperDone) = 1;
    BodyFlag(loser, kFlagUnavailable) = 1;
  }
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}
DETIP_NATIVE(sub_823A7910, meSetLoserToScared);

// meSetWinnerToCelebrate(inst): unless the fight had no winner, the fight's sound plays and the winner cheers three
// times, waiting to stand between the cheers. Unless the fight's next strategy is 1141 and while the loser is still
// there, the winner's selector tries mood 1125 first. The ui hears of the cheer (message 671) and the winner's happy
// meter gets event 18.
void meSetWinnerToCelebrate(Inst* inst) {
  avatar::avatarInst_s* const winner = Fighter(inst, inst->winningFighter);
  if (inst->losingFighter == inst->winningFighter) {
    return;
  }
  actor::actorMindInst_s* const mind = Mind(winner);
  entityBodyPinataInst_s* const body = EntityBody(winner);
  const uint32_t token = audio::audioCueIdGetToken(inst->name);
  scene::sceneSfxOneShotHash(inst->base.scene, &token, nullptr, nullptr, 1.0f);
  for (uint32_t cheer = 0; cheer < 3; ++cheer) {
    AddTransition(mind, kTransitionCheer);
    if (cheer == 2) {
      break;
    }
    AddWaitForStanding(mind);
  }
  if (static_cast<int32_t>(inst->nextStrategy) != static_cast<int32_t>(kStrategyKeepsFood) && Fighter(inst, inst->losingFighter) != nullptr) {
    AnimalStrategy(winner)->_selector.priorityNextStrategy = kStrategyCelebrate;
  }
  AvatarMsg msg;
  obj::objMsgInit(&msg.header, kMsgCheer);
  msg.avatar = Fighter(inst, inst->winningFighter);
  ui::uiSystemMessageHandler(&msg);
  entityBodyPinataAddHappyMeterEvent(body, &body->_happyMeter, 18, 32000);
}
DETIP_NATIVE(sub_823A7AB0, meSetWinnerToCelebrate);

// meFightTick(inst): a running fight whose fighters both answer fight state 8 has finished a round: one round fewer
// and the fighters walk back (mode 11), 0. Otherwise 1 once meHasFightFinished says so; and the first fighter
// answering fight state 3 (giving up) fixes the attack chance, once: the fight settings' share for the first fighter,
// the rest for the second, and the fight turns one sided.
int32_t meFightTick(Inst* inst) {
  int32_t finished = 0;
  if (inst->attackCountDown != 0) {
    bool roundOver = true;
    for (uint32_t i = 0; i < 2; ++i) {
      if (AskFightState(Fighter(inst, i)) != kFightStateDone) {
        roundOver = false;
      }
    }
    if (roundOver) {
      --inst->attackCountDown;
      SetMode(inst, kModeMoveBack);
      return finished;
    }
  }
  if (meHasFightFinished(inst) != 0) {
    finished = 1;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    if (AskFightState(Fighter(inst, i)) != kFightStateGaveUp) {
      continue;
    }
    if (inst->blockDetected != 0) {
      return finished;
    }
    const float share = scene::scenePinataGetFightGlobal(app::appSceneGetPinata(inst->base.scene))->giveUpShare;
    inst->resetFightProb = 1;
    inst->blockDetected = 1;
    inst->index1AttackProb = i == 0 ? share : 1.0f - share;
    return finished;
  }
  return finished;
}
DETIP_NATIVE(sub_823A7CB0, meFightTick);

// meStartAttack(inst): the attacker of this round moves the attack chance on (a tenth toward the first fighter when
// the second attacks, back when the first does; half and half in a one sided fight) and goes into fight state 1; a
// scripted fight tells the victim and the attacker it started (message 583).
void meStartAttack(Inst* inst) {
  const uint32_t attacker = static_cast<uint32_t>(meGetAttacker(inst));
  const float step = attacker == 0 ? kChanceStepBack : kChanceStep;
  inst->index1AttackProb += step;
  inst->blockDetected = 0;
  if (inst->resetFightProb != 0) {
    inst->index1AttackProb = 0.5f;
  }
  support::supportPinataMsg_Send_SetFightState(Fighter(inst, attacker), 1);
  if (inst->scripted == 0) {
    return;
  }
  avatar::avatarInst_s* const victim = Fighter(inst, 1);
  FightStartedMsg victimMsg;
  obj::objMsgInit(&victimMsg.header, kMsgFightStarted);
  victimMsg.args[0] = 0;
  victimMsg.args[1] = 1;
  victimMsg.args[2] = 0;
  victimMsg.args[3] = 1;
  SendMsg(actor::AsObj(victim), &victimMsg.header);
  avatar::avatarInst_s* const first = Fighter(inst, 0);
  FightStartedMsg attackerMsg;
  obj::objMsgInit(&attackerMsg.header, kMsgFightStarted);
  attackerMsg.args[0] = 0;
  attackerMsg.args[1] = 0;
  attackerMsg.args[2] = 0;
  attackerMsg.args[3] = 0;
  SendMsg(actor::AsObj(first), &attackerMsg.header);
}
DETIP_NATIVE(sub_823A7E30, meStartAttack);

// meGetAttacker(inst): which fighter attacks this round: the first in a scripted fight (0), a fighter whose body forces
// it (the first's flag gives 1, the second's 0), else the first when a random draw falls below the attack chance (0),
// the second otherwise (1).
int32_t meGetAttacker(Inst* inst) {
  if (inst->scripted != 0) {
    return 0;
  }
  if (BodyFlag(Fighter(inst, 0), kFlagForcedAttack) != 0) {
    return 1;
  }
  if (BodyFlag(Fighter(inst, 1), kFlagForcedAttack) != 0) {
    return 0;
  }
  const uint32_t seed = NextRandomSeed();
  return RandomUnit(seed) < inst->index1AttackProb ? 0 : 1;
}
DETIP_NATIVE(sub_823A7F30, meGetAttacker);

// meHandleInterrupts(inst, fighting): each fighter's strategy takes the fight's interrupts while fighting, the idle
// ones otherwise. 1 when a fighter was hit (interrupts 0x10000004 or 0x14000000) or got scared (0x10000400: it is
// scared on the spot for 8 seconds).
int32_t meHandleInterrupts(Inst* inst, uint32_t fighting) {
  int32_t interrupted = 0;
  for (uint32_t i = 0; i < 2; ++i) {
    avatar::avatarInst_s* const fighter = inst->fighter[i].actor;
    if (fighter == nullptr) {
      continue;
    }
    entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(fighter);
    if (fighting == 0) {
      entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsIdle);
      continue;
    }
    entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsFight);
    if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, 0x10000004u) != 0 || entityStrategyPinataAnimalInterruptHandleSingle(strategy, 0x14000000u) != 0) {
      interrupted = 1;
    }
    if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, 0x10000400u) == 0) {
      continue;
    }
    ml::mlVec pos;
    avatar::avatarPosGet(inst->fighter[i].actor, &pos);
    support::supportPinataMsg_Send_SetScared(inst->fighter[i].actor, &pos, nullptr, 1, 8.0f);
    interrupted = 1;
  }
  return interrupted;
}
DETIP_NATIVE(sub_823A8008, meHandleInterrupts);

// meCleanUpFight(inst): the fight's end. A fight event still pending goes out with the winner, the fighters are told
// the fight ended, and each fighter left has its goals cleared, is let go by the controller, goes back to the
// ruffians' doing (tags 390 to 393 and 403) or its selector's, gets its trample mask back and is no longer fighting.
// The stage's exclusion zones are lifted and the stage, its path finder and the ambient tune's fight event go.
void meCleanUpFight(Inst* inst) {
  if (inst->triggeredAlert != 0) {
    game::gameEventSendFight(inst->fighter[0].alertTarget, inst->fighter[1].alertTarget, 0, inst->winningFighter + 1, nullptr);
    inst->fighter[0].alertTarget = nullptr;
    inst->fighter[1].alertTarget = nullptr;
    inst->triggeredAlert = 0;
  }
  support::supportPinataMsg_Send_FightEnded(inst->fighter[0].actor, inst->fighter[1].actor);
  for (entitySceneControlPinataAttackFighter_s& slot : inst->fighter) {
    avatar::avatarInst_s* const avatar = slot.actor;
    if (avatar == nullptr) {
      continue;
    }
    entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(avatar);
    actor::actorMindGoalListClear(Mind(avatar));
    ReleaseControlledStrategy(&AnimalStrategy(avatar)->_strategy);
    const int32_t tag = avatar->_pinata.tag;
    if ((tag >= 390 && tag <= 393) || tag == 403) {
      entitySceneControlPinataRuffiansDoSomething(AnimalStrategy(avatar));
    } else {
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    }
    BodyFlag(slot.actor, kFlagInFight) = 0;
    strategy->_trample.enabledMask = slot.trampleMask;
    BodyFlag(avatar, kFlagTaunted) = 0;
    BodyFlag(slot.actor, kFlagFighting) = 0;
    slot.actor = nullptr;
  }
  support::supportPinataStage_s* stage = inst->stage;
  if (stage != nullptr) {
    if (stage->exclusionOn != 0) {
      stage->isSolid = 0;
      const float first = stage->sides[0].audienceDistance;
      const float second = stage->sides[1].audienceDistance;
      const float radius = std::max(second, first);
      // IDA (0x823A8240): solid 0 (r6), near 0 (r7) and the data 40 (r8); r5 is left over and unread.
      support::supportPinataAStarDoExclusionZoneCircle(stage->scene, &stage->centre, 0, 0, 0, kExclusionFight, radius);
      stage->exclusionOn = 0;
    }
    // The original reads the flag it has just cleared again, so this zone is never lifted here.
    stage = inst->stage;
    if (stage->exclusionOn != 0) {
      support::supportPinataStageDoExclusionZone(stage, stage->isSolid, 0, kExclusionFight);
    }
    if (stage->aStar != nullptr) {
      astar::aStarInstFree(stage->aStar);
      stage->aStar = nullptr;
    }
    gl::glMemFree(stage);
    inst->stage = nullptr;
  }
  if (inst->startedFightMusic != 0) {
    entitySceneControlPinataAmbientTuneSetEvent(9);
    inst->startedFightMusic = 0;
  }
}
DETIP_NATIVE(sub_823A8100, meCleanUpFight);

// meResetFight(inst, attacker, victim): the old stage freed and the new fighters set; without a stage the fight is over
// (mode 17). Else the first fighter starts with half the attacks, both fighters' trample masks are taken over from
// their strategies (cleared there) and the fight idles (mode 0).
void meResetFight(Inst* inst, avatar::avatarInst_s* attacker, avatar::avatarInst_s* victim) {
  support::supportPinataStage_s* const stage = inst->stage;
  if (stage != nullptr) {
    // The original leaves the victim in the third argument register; supportPinataStageFree takes two.
    support::supportPinataStageFree(stage, kExclusionFight);
    inst->stage = nullptr;
  }
  inst->fighter[0].actor = attacker;
  inst->fighter[1].actor = victim;
  if (meSetupStage(inst) == 0) {
    entitySceneControlPinataAttack_meSetMode(inst, kModeFinished);
    return;
  }
  inst->index1AttackProb = 0.5f;
  entityStrategyPinataAnimalInst_s* const attackerStrategy = AnimalStrategy(inst->fighter[0].actor);
  inst->fighter[0].trampleMask = attackerStrategy->_trample.enabledMask;
  attackerStrategy->_trample.enabledMask = 0;
  entityStrategyPinataAnimalInst_s* const victimStrategy = AnimalStrategy(inst->fighter[1].actor);
  inst->fighter[1].trampleMask = victimStrategy->_trample.enabledMask;
  victimStrategy->_trample.enabledMask = 0;
  entitySceneControlPinataAttack_meSetMode(inst, kModeIdle);
}
DETIP_NATIVE(sub_823A82D8, meResetFight);

// meMoveBackToFightPosition(inst): a fighter whose place on the stage is no longer safe has the stage built again
// (mode 17 when that fails). Each fighter more than 8 units from its place gets, newest first, a walk there through
// open gates at the approach urgency, a turn to its place, a strafe, the pop of its state and a 5 second move to it.
void meMoveBackToFightPosition(Inst* inst) {
  for (uint32_t i = 0; i < 2; ++i) {
    const ml::mlVec* const place = &inst->stage->sides[i].standingWp;
    avatar::avatarInst_s* const fighter = Fighter(inst, i);
    if (fighter == nullptr || support::supportPinataAStarIsWpSafeForActorX(fighter, place, 0) != 0) {
      continue;
    }
    support::supportPinataStageDoExclusionZone(inst->stage, 0, 0, kExclusionFight);
    support::supportPinataStageFree(inst->stage, kExclusionFight);
    inst->stage = nullptr;
    if (meSetupStage(inst) == 0) {
      SetMode(inst, kModeFinished);
      return;
    }
    support::supportPinataStageDoExclusionZone(inst->stage, 0, 1, kExclusionStage);
    break;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    avatar::avatarInst_s* const fighter = Fighter(inst, i);
    if (fighter == nullptr) {
      continue;
    }
    const ml::mlVec place = inst->stage->sides[i].standingWp;
    ml::mlVec pos;
    avatar::avatarPosGet(fighter, &pos);
    const float distance = Distance(place, pos);
    if (distance <= 8.0f) {
      continue;
    }
    actor::actorMindInst_s* const mind = Mind(Fighter(inst, i));
    auto* const moveTo = AllocGoal<actor::actorMindGoal_TurnToFacePoint_s>(kGoalTurnToFacePoint);
    InsertGoal(mind, &moveTo->_goal);
    auto* const pop = AsGoal<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::meAllocateAndInitialiseGoal(kGoalTransition));
    InsertGoal(mind, &pop->_goal);
    CopyName(pop->extra.transitionDb, kTransitionPopState);
    moveTo->extra.tolerance = kFiveSeconds;
    moveTo->extra.targetPosition = place;
    auto* const strafe = AllocGoal<actor::actorMindGoal_GoToStateUsingButtons_s>(kGoalTransition);
    InsertGoal(mind, &strafe->_goal);
    CopyName(strafe->extra.transitionDb, kTransitionStrafe);
    auto* const face = AllocGoal<actor::actorMindGoal_SetDestinationToPoint_s>(kGoalSetDestination);
    InsertGoal(mind, &face->_goal);
    face->extra.targetPosition = place;
    auto* const walk = AllocGoal<actor::actorMindGoal_WalkToDestinationSurfaceAware_s>(kGoalWalkTo);
    InsertGoal(mind, &walk->_goal);
    CopyName(walk->extra.reluctantSurfaceScript, "reactsurfacereluctant");
    CopyName(walk->extra.preferredSurfaceScript, "reactsurfacepreferred");
    CopyName(walk->extra.openGateScript, "openGate");
    walk->extra.isPlayerDirected = 0;
    support::meInitDefault_WalkToCommon(mind, &walk->extra.walkTo, kApproachUrgency);
    walk->extra.walkTo.distThreshold = 8.0f;
  }
}
DETIP_NATIVE(sub_823A8380, meMoveBackToFightPosition);

// meEntitySceneControlPinataAttackYoinkAvatar(inst, avatar): a fighter taken away is released (no longer fighting) and
// forgotten, and the fight is over (mode 17).
void meEntitySceneControlPinataAttackYoinkAvatar(Inst* inst, avatar::avatarInst_s* avatar) {
  bool found = false;
  for (entitySceneControlPinataAttackFighter_s& slot : inst->fighter) {
    if (slot.actor.get() != avatar) {
      continue;
    }
    ReleaseControlledStrategy(&AnimalStrategy(avatar)->_strategy);
    BodyFlag(slot.actor, kFlagFighting) = 0;
    slot.actor = nullptr;
    found = true;
  }
  if (found) {
    entitySceneControlPinataAttack_meSetMode(inst, kModeFinished);
  }
}
DETIP_NATIVE(sub_823A8748, meEntitySceneControlPinataAttackYoinkAvatar);

}  // namespace

// entitySceneControlPinataAttackClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataAttackClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<entitySceneControlPinataAttack_meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataAttack_meInstTick>;
  });
}
DETIP_NATIVE(sub_823A63C0, entitySceneControlPinataAttackClassFuncGet);

// entitySceneControlPinataAttackFighter_Serialise(stream, fighter): the fighter (12 bytes on the guest): actor,
// trampleMask, alertTarget.
int32_t entitySceneControlPinataAttackFighter_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataAttackFighter_s* fighter) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataAttackFighter_s));
  serialise::RWPointer(stream, &fighter->actor, "actor");
  serialise::RWInt(stream, &fighter->trampleMask, "trampleMask");
  serialise::RWPointer(stream, &fighter->alertTarget, "alertTarget");
  return 1;
}
DETIP_NATIVE(sub_823A8800, entitySceneControlPinataAttackFighter_Serialise);

// entitySceneControlPinataAttackInst_Serialise(stream, inst): the instance (1320 bytes on the guest): the two fighters
// as an array, the mode, the stage (a read stream allocates a new one when the stream has it, a write stream writes it
// when there is one), the timers, the attack chances, the round count, the winner and loser, the next strategy, the
// food source, the alert and the two flags. The mode and the next strategy keep their result out of the stream's
// success. Returns 1.
int32_t entitySceneControlPinataAttackInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataAttackInst_s* inst) {
  constexpr uint32_t kNodeFighter = static_cast<uint32_t>(-25533);  // entitySceneControlPinataAttackFighter_s
  constexpr uint32_t kNodeStage = static_cast<uint32_t>(-19449);    // supportPinataStage_s
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataAttackInst_s));
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (entitySceneControlPinataAttackFighter_s& fighter : inst->fighter) {
    serialise::RWStructure(stream, &fighter, "fighter", kNodeFighter, 1, entitySceneControlPinataAttackFighter_Serialise);
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  serialise::RWIntLeaveSuccess(stream, &inst->mode, "mode");
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* const node = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeStage, "stage", 1);
    if (node != nullptr) {
      auto* const stage = static_cast<support::supportPinataStage_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(support::supportPinataStage_s))));
      serialise::serialiseStreamReadBeginStructureX2(stream, node, stage, "stage", kNodeStage);
      inst->stage = stage;
      support::supportPinataStage_Serialise(stream, stage);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
  } else {
    support::supportPinataStage_s* const stage = inst->stage;
    if (stage != nullptr) {
      serialise::serialiseStreamWriteBeginStructureX(stream, stage, "stage", kNodeStage, 1);
      support::supportPinataStage_Serialise(stream, stage);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
  }
  serialise::RWFloat(stream, &inst->drawTimer, "drawTimer");
  serialise::RWFloat(stream, &inst->timer, "timer");
  serialise::RWFloat(stream, &inst->index1AttackProb, "index1AttackProb");
  serialise::RWBool(stream, &inst->resetFightProb, "resetFightProb");
  serialise::RWBool(stream, &inst->blockDetected, "blockDetected");
  serialise::RWInt(stream, &inst->attackCountDown, "attackCountDown");
  serialise::RWInt(stream, &inst->winningFighter, "winningFighter");
  serialise::RWInt(stream, &inst->losingFighter, "losingFighter");
  serialise::RWIntLeaveSuccess(stream, &inst->nextStrategy, "nextStrategy");
  serialise::RWPointer(stream, &inst->foodSource, "foodSource");
  serialise::serialiseStreamRW_XuiHandleX(stream, &inst->alertHandle, "alertHandle");
  serialise::RWBool(stream, &inst->triggeredAlert, "triggeredAlert");
  serialise::RWBool(stream, &inst->startedFightMusic, "startedFightMusic");
  return 1;
}
DETIP_NATIVE(sub_823A88E0, entitySceneControlPinataAttackInst_Serialise);

void entitySceneControlPinataAttackInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataAttack, entitySceneControlPinataAttackClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataAttack), serialise::SerialiseFuncOf<entitySceneControlPinataAttackInst_s, entitySceneControlPinataAttackInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
