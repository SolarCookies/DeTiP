// entity_scenecontrol_pinata_fight2, native: the pinata fight scene controller: two animals walk to a stage, taunt,
// fight a few rounds while an audience gathers, and the loser and winner react. The class table, the construct and
// destruct, the interrupts, a fighter's leaving, the serialiser, the messages, the tick and the modes; the rounds are
// in fight2/entity_scenecontrol_pinata_fight2_logic.cpp, the net sync in
// fight2/entity_scenecontrol_pinata_fight2_netsync.cpp.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_attack_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fightaudience_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/light/light_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinataactor/pinataactor.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags_dormant.h"
#include "game/support/support_pinata_fight_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kStageExclusion = 39;
constexpr uint32_t kAbilityFight = 9;
constexpr float kTimeLimit = 150.0f;  // 0x82161730
constexpr const char* kInterruptCue = "XACT_CUE_MUSMANDRILLFIGHTINTERRUPT_FIGHTINTERRUPT";  // 0x820E7280

// The serialise tree's node types of the fighter (-25518) and the stage (-19449), as the original passes them.
constexpr uint32_t kNodeFightInstFighter = 0xFFFF9C52u;
constexpr uint32_t kNodeStage = 0xFFFFB407u;

// The interrupt masks the fight handles (0x820E7300 outside the fight, 0x820E7308 always) and the single interrupts.
constexpr entity::interruptMask_s kMaskOutside = {{0x14000404u, 0x20000000u}};
constexpr entity::interruptMask_s kMaskAlways = {{0x1BFFFBFBu, 0x200007FFu}};
constexpr uint32_t kInterruptHit = 0x10000004;
constexpr uint32_t kInterruptKnocked = 0x14000000;
constexpr uint32_t kInterruptStance = 0x10000400;

// The messages the fight sends and answers.
constexpr uint32_t kMsgFightStarted = 331;
constexpr int32_t kMsgNet = 124;
constexpr int32_t kMsgYoink = 160;
constexpr int32_t kMsgUnloaded = 163;
constexpr int32_t kMsgRemoved = 164;
constexpr int32_t kMsgDestroy = 167;
constexpr int32_t kMsgLoaded = 173;
constexpr int32_t kMsgYoinkFromScene = 316;
constexpr int32_t kMsgYoinkFromGarden = 317;
constexpr int32_t kMsgIsFighter = 535;
constexpr uint32_t kMsgDistracted = 238;
constexpr uint32_t kUnsetHandle = 0xEEEEEEEEu;

// A live message from another box (124): the message, where its data starts, and its kind.
struct fightMsgLive_s {
  obj::objMsg_s header;
  Ptr<live::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t liveId;
  uint8_t unknown_12[2];
};

// A message carrying a controller (164, a controller removed).
struct fightMsgController_s {
  obj::objMsg_s header;
  Ptr<scene::sceneControlObjInst_s> controller;
};

// Message 535: whether an avatar is one of the fighters.
struct fightMsgIsFighter_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t isFighter;
};

bool IsClientOfSession() {
  return live::liveSessionInstIsClient(0) != 0;
}

// The fighters' slots: on the host each strategy's trample mask is kept in the slot and cleared while it fights.
void TakeTrampleMasks(entitySceneControlPinataFight2Inst_s* inst) {
  for (entitySceneControlPinataFightInstFighter_s& slot : inst->fighter) {
    entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(slot.actor);
    slot.trampleMask = static_cast<uint32_t>(strategy->_trample.enabledMask);
    strategy->_trample.enabledMask = 0;
  }
}

// meGetSize(sizeInfo): an instance and its parameters (1624 and 352 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataFight2Inst_s, entitySceneControlPinataFight2Params_s>(sizeInfo);
}
DETIP_NATIVE(sub_823CB4B8, meGetSize);

// meInstDestruct(inst): the bundles of both fighters freed.
void meInstDestruct(entitySceneControlPinataFight2Inst_s* inst) {
  for (asset::assetDbPackageManagerLoadUnit_s& unit : inst->projectileLoadUnit) {
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&unit);
  }
}
DETIP_NATIVE(sub_823CB7D0, meInstDestruct);

// entitySceneControlPinataFight2_meInstConstruct(inst, params, isSerialising): the fight's sound cue and its interrupt
// cue. A fresh fight (not when loaded) clears its results, sets its 150 second limit and, unless the script says nothing
// happens (then failedConstructor and 0), on the host takes its two fighters, starts in mode 0, takes their fight
// ability and tells the scene (message 331); its random seed is drawn. Then both load units are reset. 1.
int32_t meInstConstruct(entitySceneControlPinataFight2Inst_s* inst, const entitySceneControlPinataFight2Params_s* params, int32_t isSerialising) {
  CopyName(inst->soundCue, params->soundCue);
  CopyName(inst->interruptCue, kInterruptCue);
  if (isSerialising == 0) {
    inst->winningFighter = 0;
    inst->losingFighter = 0;
    inst->eventualWinner = 0;
    inst->mode = 0;
    inst->startedFightTune = 0;
    inst->startedMandrillTune = 0;
    inst->drawTimer = kTimeLimit;
    inst->timer = 0.0f;
    if (support::supportPinataScriptGetNothingHappens() != 0) {
      inst->failedConstructor = 1;
      return 0;
    }
    if (!IsClient()) {
      avatar::avatarInst_s* const second = params->second;
      avatar::avatarInst_s* const first = params->first;
      if (!IsClient() && inst->stage != nullptr) {
        support::supportPinataStageFree(inst->stage, kStageExclusion);
        inst->stage = nullptr;
      }
      inst->fighter[0].actor = first;
      inst->fighter[1].actor = second;
      if (!IsClient()) {
        TakeTrampleMasks(inst);
      }
      entitySceneControlPinataFight2SetMode(inst, kFightModeStart);
      support::supportPinataMsg_Send_AbilityModify(inst->fighter[0].actor, kAbilityFight, 0);
      support::supportPinataMsg_Send_AbilityModify(inst->fighter[1].actor, kAbilityFight, 0);
      inst->nextStrategy = params->nextStrategy;
      fightMsgPair_s msg;
      obj::objMsgInit(&msg.header, kMsgFightStarted);
      msg.first = params->first;
      msg.second = params->second;
      scene::sceneObjMsgSendToAllInScene(params->first->scene, &msg.header);
    }
    inst->foodSource = nullptr;
    inst->alertHandle = 0xFFFFFFFFu;
    inst->triggeredAlert = 0;
    inst->fighter[0].alertTarget = nullptr;
    inst->fighter[1].alertTarget = nullptr;
    const uint32_t seed = ml::NextRandomSeed();
    inst->numRandomNumbers = 0;
    inst->randomSeed = seed % 0xFFFFFFFFu;
  }
  inst->lights[0] = -1;
  inst->lights[1] = -1;
  for (asset::assetDbPackageManagerLoadUnit_s& unit : inst->projectileLoadUnit) {
    asset::assetDbPackageManagerInitLoadUnit(&unit);
  }
  return 1;
}
DETIP_NATIVE(sub_823CB598, meInstConstruct);

// entitySceneControlPinataFight2_meHandleInterrupts(inst, fighting): on the host each fighter's interrupts handled. A
// decoy ends it (1). Outside the fight only its masks; in it a hit interrupts, and a fighter knocked out of its stance
// interrupts too and, by its stats' knock reaction, cheers (1) or may be scared off for 8 seconds by its aggression's
// odds (2). Whether one was interrupted. Retail quirk: a fighter without stats reads its reaction from guest address
// 1380; natively the stats accessor is handed the null record.
int32_t meHandleInterrupts(entitySceneControlPinataFight2Inst_s* inst, uint32_t fighting) {
  constexpr float kScaredSeconds = 8.0f;  // 0x82152408
  if (IsClient()) {
    return 0;
  }
  int32_t interrupted = 0;
  for (entitySceneControlPinataFightInstFighter_s& slot : inst->fighter) {
    avatar::avatarInst_s* const avatar = slot.actor;
    if (avatar == nullptr) {
      continue;
    }
    entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(avatar);
    if (support::supportPinataObjIsDecoy(avatar) != 0) {
      return 1;
    }
    entity::entityStrategyPinataAnimalInterruptHandleMask(strategy, &kMaskAlways);
    if (fighting == 0) {
      entity::entityStrategyPinataAnimalInterruptHandleMask(strategy, &kMaskOutside);
      continue;
    }
    const pinataactor::pinataactorBodyInst_s* const body = PinataBodyOf(slot.actor);
    if (entity::entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptHit) != 0 || entity::entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptKnocked) != 0) {
      interrupted = 1;
    }
    if (entity::entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptStance) == 0 || body->flags[kFlagOutOfStance] == 0) {
      continue;
    }
    avatar::avatarInst_s* const fighter = slot.actor;
    interrupted = 1;
    const int32_t reaction = stats::statsCommonGetFightKnockReaction(ActorStats(fighter));
    if (reaction == 1) {
      auto* goal = AsGoal<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::actorMindGoalAddToHead(MindOf(fighter), actor::actorMindGoalId_GoToStateUsingButtons));
      CopyName(goal->extra.transitionDb, kTransitionCheer);
    } else if (reaction == 2) {
      const int32_t level = pinataactor::pinataactorStatsGetAggressionLevel(fighter);
      const float* const odds = scene::scenePinataGetFightWateredTable(app::appSceneGetPinata(inst->base.scene));
      const uint32_t seed = ml::NextRandomSeed();
      if (ml::RandomUnit(seed) > odds[level - 1]) {
        continue;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(slot.actor, &pos);
      support::supportPinataMsg_Send_SetScared(slot.actor, &pos, nullptr, 1, kScaredSeconds);
    }
  }
  return interrupted;
}
DETIP_NATIVE(sub_823CCE90, meHandleInterrupts);

// meEntitySceneControlPinataFight2YoinkAvatar(inst, avatar): an avatar taken out of the fight (a fighter or a fighter's
// alert target) leaves it: a fighter leaves its fight flag, and on the host its controller and stage place, the fight
// ending for both (once). The fight forgets it as its last fighter and its sound source (the mandrill tune's event 7
// and sound released); a fighter's leaving yoinks the fight (mode 19).
void meYoinkAvatar(entitySceneControlPinataFight2Inst_s* inst, avatar::avatarInst_s* avatar) {
  bool yoinked = false;
  for (uint32_t i = 0; i < 2; ++i) {
    entitySceneControlPinataFightInstFighter_s& slot = inst->fighter[i];
    if (slot.actor.get() == avatar) {
      BodyFlag(avatar, kFlagInFight) = 0;
      if (!IsClient()) {
        entity::entityStrategyPinataAnimalControllerSet(AnimalStrategyOf(slot.actor), nullptr);
        support::supportPinataStage_s* const stage = inst->stage;
        if (stage != nullptr) {
          stage->sides[i].actor = nullptr;
        }
        if (!yoinked) {
          support::supportPinataMsg_Send_FightEnded(inst->fighter[0].actor, inst->fighter[1].actor);
        }
      }
    } else if (slot.alertTarget.get() != avatar) {
      continue;
    }
    slot.alertTarget = nullptr;
    yoinked = true;
    slot.actor = nullptr;
  }
  if (inst->loser.get() == avatar) {
    inst->loser = nullptr;
  }
  if (inst->distractionActor.get() == avatar) {
    const uint32_t sounding = inst->startedMandrillTune;
    inst->distractionActor = nullptr;
    if (sounding != 0) {
      inst->startedMandrillTune = 0;
      entitySceneControlPinataAmbientTuneSetEvent(7);
      if (audio::audioCueGetPlayingStatus(inst->mandrillSfx.sfxRef) != 0) {
        scene::sceneSfxUnitRelease(app::appSceneGetSfx(inst->base.scene), &inst->mandrillSfx);
      }
    }
  }
  if (yoinked) {
    entitySceneControlPinataFight2SetMode(inst, kFightModeAbort);
  }
}
DETIP_NATIVE(sub_823CD0D0, meYoinkAvatar);

// A fight message from another box (124): mode 254 sets the fight's mode from the message's pack, 255 is a fighter's
// result. Anything else goes to the scene controller.
void HandleFightNetMessage(entitySceneControlPinataFight2Inst_s* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kNetFightMode = 254;
  constexpr uint32_t kNetFightResult = 255;
  const fightMsgLive_s* const live = AsMsg<fightMsgLive_s>(msg);
  const uint32_t kind = live->liveId;
  if (kind == kNetFightMode) {
    entitySceneControlPinataFight2SetMode(inst, entitySceneControlPinataFight2UnpackModeMsg(live->msg, live->offset));
    return;
  }
  if (kind == kNetFightResult) {
    entitySceneControlPinataFight2Support_meHandleFightReplyMsg(live->msg, live->offset, inst);
    return;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}

// Whether a fight that was saved with both fighters has lost one to a missing mod (game/tags/tags_dormant.h). Native only.
bool FighterIsMissing(const entitySceneControlPinataFight2Inst_s* inst) {
  return tags::GardenDormant().Any() && inst->mode != kFightModeAbort && (inst->fighter[0].actor == nullptr || inst->fighter[1].actor == nullptr);
}

// entitySceneControlPinataFight2_meInstMessage(inst, msg): the fight's messages: 124 from another box (see
// HandleFightNetMessage, which skips the scene controller for its two kinds), 160, 316 and 317 take an avatar out of
// the fight, 163 loads the projectile bundles, 164 cleans up a fight removed and forgets its audience, 167 cleans up and
// removes the fight's two lights, 173 (after a load) clears an unset alert handle, rebuilds the stage's path when it has
// one, loads the projectile bundles and creates the lights, 535 answers whether the avatar is one of the fighters. Then
// the scene controller's handling.
void meInstMessage(entitySceneControlPinataFight2Inst_s* inst, obj::objMsg_s* msg) {
  switch (static_cast<int32_t>(msg->id)) {
    case kMsgNet:
      HandleFightNetMessage(inst, msg);
      return;
    case kMsgYoink:
    case kMsgYoinkFromScene:
    case kMsgYoinkFromGarden:
      meYoinkAvatar(inst, AsMsg<fightMsgAvatar_s>(msg)->avatar);
      break;
    case kMsgUnloaded:
      entityScenecontrolPinataFight2SupportLoadProjectileBundles(inst, 0);
      break;
    case kMsgRemoved: {
      const scene::sceneControlObjInst_s* const removed = AsMsg<fightMsgController_s>(msg)->controller;
      if (removed == &inst->base) {
        entityScenecontrolPinataFight2LogicCleanUpFight(inst);
      }
      if (static_cast<const void*>(AsMsg<fightMsgController_s>(msg)->controller.get()) == static_cast<const void*>(inst->audienceController.get())) {
        inst->audienceController = nullptr;
      }
      break;
    }
    case kMsgDestroy: {
      entityScenecontrolPinataFight2LogicCleanUpFight(inst);
      app::appScene_s* const scene = inst->base.scene;
      if (scene == nullptr) {
        break;
      }
      for (int32_t& light : inst->lights) {
        if (light != -1) {
          scene::sceneLightRemovePointLight(app::appSceneGetLight(scene), light);
          light = -1;
        }
      }
      break;
    }
    case kMsgLoaded: {
      if (inst->alertHandle == kUnsetHandle) {
        inst->alertHandle = 0xFFFFFFFFu;
      }
      support::supportPinataStage_s* const stage = inst->stage;
      if (stage != nullptr && stage->builtPath != 0 && !FighterIsMissing(inst)) {
        avatar::avatarInst_s* const second = stage->sides[1].actor;
        avatar::avatarInst_s* const first = stage->sides[0].actor;
        stage->path = support::supportPinataAStarBuildPathToActor(stage->aStar, first, second);
      }
      entityScenecontrolPinataFight2SupportLoadProjectileBundles(inst, 1);
      entityScenecontrolPinataFight2SupportCreateLights(inst);
      break;
    }
    case kMsgIsFighter: {
      fightMsgIsFighter_s* const question = AsMsg<fightMsgIsFighter_s>(msg);
      avatar::avatarInst_s* const avatar = question->avatar;
      if (inst->fighter[0].actor.get() == avatar || inst->fighter[1].actor.get() == avatar) {
        question->isFighter = 1;
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823CB818, meInstMessage);

// ---------------------------------------------------------------------------------------------------------------------
// The tick
// ---------------------------------------------------------------------------------------------------------------------

void SetMode(entitySceneControlPinataFight2Inst_s* inst, uint32_t mode) {
  entitySceneControlPinataFight2SetMode(inst, mode);
}

// The new mode set and sent to the other boxes.
void SetAndSendMode(entitySceneControlPinataFight2Inst_s* inst, uint32_t mode) {
  SetMode(inst, mode);
  entitySceneControlPinataFight2NetSyncSendMode(inst, inst->mode);
}

bool BothHaveNoGoals(entitySceneControlPinataFight2Inst_s* inst) {
  return entityScenecontrolPinataFight2LogicBothAnimalsHaveNoGoals(inst) != 0;
}

int32_t FightStateOf(entitySceneControlPinataFight2Inst_s* inst, uint32_t index) {
  return support::supportPinataMsg_Send_GetFightState(FighterNamedBy(inst, index));
}

// The taunt timer lowered by the first fighter's tick time, never below 0 (a NaN stays). Whether the timer's word was
// nonzero, which the original tests before it touches the float.
bool LowerTauntTimer(entitySceneControlPinataFight2Inst_s* inst) {
  if (std::bit_cast<uint32_t>(inst->timer) == 0) {
    return false;
  }
  const float left = inst->timer - Fighter(inst, 0)->_timer.secs;
  inst->timer = std::max(left, 0.0f);
  return true;
}

// Mode 5: on the host both fighters walk to the stage; once both moves are done the fight goes on to mode 6, unless one
// arrived somewhere else or is not standing on the stage, when it is called off. A client goes on at once.
void TickWalkToStage(entitySceneControlPinataFight2Inst_s* inst) {
  support::supportPinataStageDoExclusionZone(inst->stage, 1, 1, 36);
  if (live::liveSessionInstIsClient(0) != 0) {
    SetMode(inst, kFightModeLoadAndTaunt);
    return;
  }
  uint32_t reached = 0;
  bool done = true;
  bool onStage = true;
  for (uint32_t i = 0; i < 2; ++i) {
    if (entity::entityStrategyPinataAnimalMoveTickX(AnimalStrategyOf(Fighter(inst, i)), &reached) == 0) {
      done = false;
    } else if (reached == 0 || BodyFlag(Fighter(inst, i), kFlagOnStage) == 0) {
      onStage = false;
    }
  }
  if (!done) {
    return;
  }
  SetMode(inst, onStage ? kFightModeLoadAndTaunt : kFightModeAbort);
}

// Mode 6: once both load units are ready (an unused one counts as ready only when it finished loading; a used one's
// net sync timer runs down and it waits while boxes still owe acks and the timer has time left) the taunt timer runs
// down; when both fighters have no goals the fight starts its first or next round, or, while the timer has time left,
// each fighter is taunted twice.
void TickLoadAndTaunt(entitySceneControlPinataFight2Inst_s* inst) {
  bool ready = true;
  for (asset::assetDbPackageManagerLoadUnit_s& unit : inst->projectileLoadUnit) {
    const bool unused = unit.netSyncPlayer == asset::kNoNetSyncPlayer;
    const int32_t loaded = unit.finishedLoading;
    if (unused) {
      if (loaded == 0) {
        ready = false;
      }
      continue;
    }
    const float left = unit.netSyncTimer - app::appGetDeltaTick();
    unit.netSyncTimer = left;
    if (loaded == 0) {
      ready = false;
    } else if (unit.netSyncAcks != 0 && left > 0.0f) {
      ready = false;
    }
  }
  if (!ready) {
    return;
  }
  LowerTauntTimer(inst);
  if (!BothHaveNoGoals(inst)) {
    return;
  }
  if (inst->timer == 0.0f) {
    SetMode(inst, inst->currentRound == 0 ? kFightModeRoundOne : kFightModeNextRound);
    return;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    for (uint32_t times = 0; times < 2; ++times) {
      entityScenecontrolPinataFight2LogicTauntAnimalOnce(Fighter(inst, i));
    }
  }
}

// Mode 10: once both fighters have no goals the fight begins (11) unless one of them answers fight state 19.
void TickReady(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr int32_t kStateAborted = 19;
  if (!BothHaveNoGoals(inst)) {
    return;
  }
  bool ready = true;
  for (uint32_t i = 0; i < 2; ++i) {
    avatar::avatarInst_s* const avatar = Fighter(inst, i);
    if (avatar == nullptr) {
      continue;
    }
    if (AskFightState(avatar) == kStateAborted) {
      ready = false;
    }
  }
  if (ready) {
    SetMode(inst, kFightModeFight);
  }
}

// Mode 17: on the host the loser, once down (fight states 5 to 7), shouts its callout 86 once; the fight cleans up when
// the winner's state is 8 or 12.
void TickResults(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr int32_t kCalloutBeaten = 86;
  if (inst->doneFinalBlow == 0 && live::liveSessionInstIsClient(0) == 0) {
    if (FightStateOf(inst, inst->losingFighter) == 5 || FightStateOf(inst, inst->losingFighter) == 6 || FightStateOf(inst, inst->losingFighter) == 7) {
      avatar::avatarInst_s* const loser = FighterNamedBy(inst, inst->losingFighter);
      avatar::avatarCalloutExec(&loser->_callout, kCalloutBeaten, nullptr, nullptr, loser, loser);
      inst->doneFinalBlow = 1;
      support::supportPinataAvatarNetSyncCalloutExec(FighterNamedBy(inst, inst->losingFighter), kCalloutBeaten);
    }
  }
  if (FightStateOf(inst, inst->winningFighter) == 8 || FightStateOf(inst, inst->winningFighter) == 12) {
    SetMode(inst, kFightModeCleanUp);
  }
}

// entitySceneControlPinataFight2_meInstTick(inst): the fighters' lights follow them; outside a running session of
// another box the fight ticks: interrupts are handled (a fighter interrupted before the fight is over aborts it), on the
// host the fighters look at each other (or at the distraction in mode 20), the draw timer runs down by the scene's step
// (the fight is called off when it runs out), and the mode steps on.
void meInstTick(entitySceneControlPinataFight2Inst_s* inst) {
  if (FighterIsMissing(inst)) {
    entitySceneControlPinataFight2SetMode(inst, kFightModeAbort);
    return;
  }
  scene::sceneLightWorkspace_s* const lights = app::appSceneGetLight(inst->base.scene);
  for (uint32_t i = 0; i < 2; ++i) {
    avatar::avatarInst_s* const avatar = inst->fighter[i].actor;
    if (inst->lights[i] == -1 || avatar == nullptr) {
      continue;
    }
    ml::mlVec pos;
    avatar::avatarPosGet(avatar, &pos);
    scene::sceneLightSetPointLightPosition(lights, inst->lights[i], &pos);
  }
  if (live::liveSessionIsOthersRunning()) {
    return;
  }
  const uint32_t fighting = inst->mode < kFightModeRoundOne ? 1u : 0u;
  const bool interrupted = meHandleInterrupts(inst, fighting) != 0;
  if (inst->mode != 0 && live::liveSessionInstIsClient(101) == 0) {
    for (uint32_t i = 0; i < 2; ++i) {
      avatar::avatarInst_s* const avatar = Fighter(inst, i);
      if (avatar == nullptr) {
        continue;
      }
      entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(avatar);
      avatar::avatarInst_s* target = nullptr;
      if (inst->mode == kFightModeDistracted) {
        target = inst->distractionActor;
      }
      if (target == nullptr) {
        target = Fighter(inst, i == 0 ? 1u : 0u);
        if (target == nullptr) {
          continue;
        }
      }
      entity::entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, target);
    }
  }
  const float step = SceneStep(inst->base.scene);
  const float drawLeft = inst->drawTimer;
  if (drawLeft > 0.0f) {
    const float left = drawLeft - step;
    inst->drawTimer = left;
    if (!(left > 0.0f)) {
      inst->drawTimer = 0.0f;
      SetMode(inst, kFightModeAbort);
      return;
    }
  }
  // The modes before the fight is over abort it when a fighter was interrupted.
  const auto abortIfInterrupted = [&] {
    if (interrupted) {
      inst->aborted = 1;
      SetMode(inst, kFightModeAbort);
    }
    return interrupted;
  };
  switch (inst->mode) {
    case kFightModeStart:
      SetAndSendMode(inst, kFightModeApproach);
      return;
    case kFightModeApproach:
      if (!abortIfInterrupted() && BothHaveNoGoals(inst)) {
        SetAndSendMode(inst, kFightModeFaceOff);
      }
      return;
    case kFightModeFaceOff:
      if (!abortIfInterrupted()) {
        SetAndSendMode(inst, kFightModeMoveToStage);
        entityScenecontrolPinataFight2SupportCreateLights(inst);
      }
      return;
    case kFightModeMoveToStage:
      if (!abortIfInterrupted() && BothHaveNoGoals(inst)) {
        SetMode(inst, kFightModeSetUpStage);
      }
      return;
    case kFightModeWalkToStage:
      if (!abortIfInterrupted()) {
        TickWalkToStage(inst);
      }
      return;
    case kFightModeLoadAndTaunt:
      if (!abortIfInterrupted()) {
        TickLoadAndTaunt(inst);
      }
      return;
    case kFightModeTaunted:
      if (!abortIfInterrupted() && BothHaveNoGoals(inst)) {
        SetMode(inst, kFightModeRoundOne);
      }
      return;
    case kFightModeReady:
      if (!abortIfInterrupted()) {
        TickReady(inst);
      }
      return;
    case kFightModeFight:
      if (entityScenecontrolPinataFight2LogicFightTick(inst) != 0) {
        SetMode(inst, inst->currentRound < inst->numRounds ? kFightModeRoundOver : kFightModeFightOver);
      }
      return;
    case kFightModeRoundOver: {
      bool idle = true;
      for (uint32_t i = 0; i < 2; ++i) {
        avatar::avatarInst_s* const avatar = Fighter(inst, i);
        if (avatar != nullptr && HasGoals(avatar)) {
          idle = false;
        }
      }
      if (idle) {
        SetMode(inst, kFightModeLoadAndTaunt);
      }
      return;
    }
    case kFightModeFightOver:
      if (BothHaveNoGoals(inst)) {
        SetMode(inst, kFightModeLoserFalls);
      }
      return;
    case kFightModeLoserFalls:
      if (FightStateOf(inst, inst->losingFighter) == 11) {
        SetMode(inst, kFightModeLoserDown);
      }
      return;
    case kFightModeLoserDown:
      if (entityScenecontrolPinataFight2NetSyncCheckInterrupts(inst) == 0) {
        if (LowerTauntTimer(inst) && inst->timer == 0.0f) {
          SetMode(inst, kFightModeWinnerCheers);
        }
      }
      return;
    case kFightModeWinnerCheers:
      if (FightStateOf(inst, inst->winningFighter) == 1) {
        SetMode(inst, kFightModeResults);
      }
      return;
    case kFightModeResults:
      TickResults(inst);
      return;
    case kFightModeCleanUp:
      if (BothHaveNoGoals(inst)) {
        entityScenecontrolPinataFight2LogicCleanUpFight(inst);
        scene::sceneControlRemoveInst(&inst->base);
      }
      return;
    case kFightModeDistracted:
      if (inst->distractionActor == nullptr) {
        SetMode(inst, kFightModeAbort);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823CBB78, meInstTick);

// ---------------------------------------------------------------------------------------------------------------------
// The modes
// ---------------------------------------------------------------------------------------------------------------------

constexpr float kTurnSeconds = 10.0f;  // 0x8210A9F4

// The two fighters turn to face each other (the second fighter first), each for 10 seconds.
void FaceEachOther(entitySceneControlPinataFight2Inst_s* inst) {
  support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(MindOf(Fighter(inst, 1)), Fighter(inst, 0), kTurnSeconds);
  support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(MindOf(Fighter(inst, 0)), Fighter(inst, 1), kTurnSeconds);
}

// Mode 2: the fight is announced: the first fighter's character line 70 (character 383, the fight as its alls object),
// player stat 9044 asked for the current player, the fight event sent with its alert handle, the fight tune started
// once (ambient event 8) and a draw limit of 150 seconds.
void StartFaceOff(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr uint32_t kCharacterFight = 383;
  constexpr uint32_t kLineFight = 70;
  constexpr uint32_t kStatFights = 9044;
  constexpr uint32_t kTuneFight = 8;
  game::gameEventSendCharacterFromTable(kCharacterFight, kLineFight, inst->fighter[0].actor, ControllerAsAvatar(&inst->base), nullptr, 1);
  game::gameEventFightParams_s event{};
  event.answer = &inst->alertHandle;
  event.dismissable = 1;
  event.timed = 1;
  event.keepOpen = 1;
  support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFights, player::playerInstGetCurrentPlayer());
  avatar::avatarInst_s* const first = inst->fighter[0].actor;
  avatar::avatarInst_s* const second = inst->fighter[1].actor;
  inst->fighter[0].alertTarget = first;
  inst->fighter[1].alertTarget = second;
  game::gameEventSendFight(first, second, 1, 0, &event);
  const uint32_t tuneStarted = inst->startedFightTune;
  inst->triggeredAlert = 1;
  if (tuneStarted == 0) {
    inst->startedFightTune = 1;
    entitySceneControlPinataAmbientTuneSetEvent(kTuneFight);
  }
  inst->drawTimer = kTimeLimit;
}

// Mode 4: the stage is set up (none called the fight off) and the garden's factory, when there is one, makes the
// fight's audience controller from its kind 2 params; then the fighters walk to the stage (5).
void SetUpStage(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr uint32_t kFactoryAudience = 2;
  if (entityScenecontrolPinataFight2LogicSetupStage(inst) == 0) {
    SetMode(inst, kFightModeAbort);
    return;
  }
  entitySceneControlPinataFactoryInst_s* const factory = scene::scenePinataGetFactory(app::appSceneGetPinata(Fighter(inst, 0)->scene));
  if (factory != nullptr) {
    obj::objParams_s* const params = entitySceneControlPinataFactoryGetParams(factory, kFactoryAudience);
    reinterpret_cast<entitySceneControlPinataFightAudienceParams_s*>(params)->fight = inst;
    inst->audienceController = reinterpret_cast<entitySceneControlPinataFightAudienceInst_s*>(entitySceneControlPinataFactoryAddNewObject(factory, params, kFactoryAudience));
    gl::glMemFree(params);
  }
  SetMode(inst, kFightModeWalkToStage);
}

// Mode 8: both fighters remember the fight with each other, player stat 9270 is set, and each fighter's distance since
// its last fight (taken toward zero) is added to player stat 9314 and cleared. Then the next round (9).
void StartFirstRound(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr uint32_t kEventFought = 6;
  constexpr uint32_t kStatFought = 9270;
  constexpr uint32_t kStatFightDistance = 9314;
  avatar::avatarInst_s* const first = inst->fighter[0].actor;
  requirements::requirementsMemoryRememberEvent(kEventFought, first, inst->fighter[1].actor, 1);
  avatar::avatarInst_s* const second = inst->fighter[1].actor;
  requirements::requirementsMemoryRememberEvent(kEventFought, second, inst->fighter[0].actor, 1);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatFought);
  for (uint32_t i = 0; i < 2; ++i) {
    avatar::avatarInst_s* const avatar = Fighter(inst, i);
    if (avatar == nullptr) {
      continue;
    }
    const int32_t distance = ml::fpu::ConvertToInt32TowardZero(PinataBodyOf(avatar)->distanceTravelledSinceLastFight);
    support::supportPinataMsg_RaisePlayerStat(kStatFightDistance, distance);
    PinataBodyOf(Fighter(inst, i))->distanceTravelledSinceLastFight = 0.0f;
  }
  SetMode(inst, kFightModeNextRound);
}

// Mode 10: both fighters are marked as in the fight's stance and each gets a fight transition goal put in right after
// its current goal, which it becomes.
void EnterFightStance(entitySceneControlPinataFight2Inst_s* inst) {
  for (uint32_t i = 0; i < 2; ++i) {
    BodyFlag(Fighter(inst, i), kFlagFighting) = 1;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    actor::actorMindInst_s* const mind = MindOf(Fighter(inst, i));
    actor::actorMindGoal_s* const goal = actor::meAllocateAndInitialiseGoal(actor::actorMindGoalId_GoToStateUsingButtons);
    ds::dsLinkedListNode_s* const node = &goal->link;
    ds::dsLinkedListNode_s* const head = mind->_goal.current;
    ds::dsLinkedListNode_s* const next = head->nextPtr;
    head->nextPtr = node;
    node->prevPtr = head;
    node->nextPtr = next;
    if (next != nullptr) {
      next->prevPtr = node;
    }
    mind->_goal.current = node;
    CopyName(AsGoal<actor::actorMindGoal_GoToStateUsingButtons_s>(goal)->extra.transitionDb, kTransitionFight);
  }
}

// Mode 15: the timer is set to 3 seconds; when the fight has a winner it is told it won (fight state 10) and the result
// is sent, and the loser is told it lost (11).
void DeclareResult(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr float kResultSeconds = 3.0f;  // 0x8212B3DC
  const uint32_t loser = inst->losingFighter;
  const uint32_t winner = inst->winningFighter;
  inst->timer = kResultSeconds;
  if (loser != winner) {
    support::supportPinataMsg_Send_SetFightState(FighterNamedBy(inst, inst->winningFighter), 10);
    meSendFightResult(inst, FighterNamedBy(inst, inst->winningFighter), 1);
  }
  if (inst->losingFighter != inst->winningFighter) {
    support::supportPinataMsg_Send_SetFightState(FighterNamedBy(inst, inst->losingFighter), 11);
  }
}

// Mode 18: the fight remembered by both (events 7 and 8), both fighters' fight skills amended (the winner up), the loser
// disappointed (its stats say so) or made sick, and the winner celebrates. Retail quirk: a loser without stats reads
// the flag at guest address 1328; natively the stats accessor is handed the null record.
void FinishFight(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr uint32_t kEventBeat = 7;
  constexpr uint32_t kEventBeatenBy = 8;
  avatar::avatarInst_s* const loser = FighterNamedBy(inst, inst->losingFighter);
  const stats::statsCommon_s* const stats = ActorStats(loser);
  requirements::requirementsMemoryRememberEvent(kEventBeat, FighterNamedBy(inst, inst->winningFighter), loser, 1);
  avatar::avatarInst_s* const winnerNow = FighterNamedBy(inst, inst->winningFighter);
  requirements::requirementsMemoryRememberEvent(kEventBeatenBy, FighterNamedBy(inst, inst->losingFighter), winnerNow, 1);
  avatar::avatarInst_s* const winner = FighterNamedBy(inst, inst->winningFighter);
  avatar::avatarInst_s* const beaten = FighterNamedBy(inst, inst->losingFighter);
  const auto amendSkill = [](avatar::avatarInst_s* avatar, uint32_t won) {
    support::meAmmendFightSkill(avatar, won, scene::scenePinataGetFightGlobal(app::appSceneGetPinata(avatar->scene)));
  };
  if (winner != nullptr) {
    amendSkill(winner, 1);
  }
  if (beaten != nullptr) {
    amendSkill(beaten, 0);
  }
  if (stats::statsCommonGetFightLossDisappoints(stats) != 0) {
    entityScenecontrolPinataFight2LogicSetLoserToDisappoint(inst);
  } else {
    entityScenecontrolPinataFight2LogicSetLoserToSick(inst);
  }
  entityScenecontrolPinataFight2LogicSetWinnerToCelebrate(inst);
}

// Mode 20: a distraction draws the fight's attention: each fighter drops its goals and turns to face it, and the nearer
// fighter (within 99999) is reported with the distraction to the camera of the garden's first cursor (or the cursor's
// partner, when it controls one) as message 238. Without a distraction the fighters taunt again (7). Retail quirk:
// with no scene the cursor is read from guest address 0; natively nothing is reported then.
void FaceDistraction(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr float kFarthest = 99999.0f;  // 0x821616C4
  avatar::avatarInst_s* const distraction = inst->distractionActor;
  if (distraction == nullptr) {
    SetMode(inst, kFightModeTaunted);
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(distraction, &pos);
  const ml::mlVec place = pos;
  float nearest = kFarthest;
  avatar::avatarInst_s* nearer = nullptr;
  for (uint32_t i = 0; i < 2; ++i) {
    if (Fighter(inst, i) == nullptr) {
      continue;
    }
    actor::actorMindGoalListClear(MindOf(Fighter(inst, i)));
    support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(MindOf(Fighter(inst, i)), inst->distractionActor, kTurnSeconds);
    avatar::avatarPosGet(Fighter(inst, i), &pos);
    const float distance = Distance(pos, place);
    if (distance < nearest) {
      nearer = Fighter(inst, i);
      nearest = distance;
    }
  }
  if (nearer == nullptr) {
    return;
  }
  app::appScene_s* const scene = inst->base.scene;
  if (scene == nullptr) {
    return;
  }
  cursor::cursorInst_s* cursor = scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0);
  if (cursor::cursorInstHasPartner(cursor) != 0) {
    cursor = cursor::cursorInstGetPartnerCursor(cursor);
  }
  avatar::avatarInst_s* const camera = cursor::cursorInstGetCameraAvatar(cursor);
  avatar::avatarInst_s* const shown = inst->distractionActor;
  fightMsgPair_s msg;
  obj::objMsgInit(&msg.header, kMsgDistracted);
  msg.first = nearer;
  msg.second = shown;
  SendMsg(actor::AsObj(camera), &msg.header);
}

}  // namespace

// entitySceneControlPinataAttack_meInstDestruct(inst): the bundles of both attack fighters freed (the attack's
// destructor, which stage 1 keeps in this file).
void entitySceneControlPinataAttack_meInstDestruct(scene::sceneControlObjInst_s* inst) {
  auto* const attack = reinterpret_cast<entitySceneControlPinataAttackInst_s*>(inst);
  for (asset::assetDbPackageManagerLoadUnit_s& unit : attack->bundles) {
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&unit);
  }
}
DETIP_NATIVE(sub_823A6548, entitySceneControlPinataAttack_meInstDestruct);

// entitySceneControlPinataFight2ClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataFight2ClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.tick = TickSlot<meInstTick>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    obj::objNetSyncFunctionSet_s& create = funcs.__objFunc.netsync[obj::kSetCreate];
    create.netSyncPackGeneric = entitySceneControlPinataFight2NetSyncPackCreate;
    create.netSyncUnpackGeneric = entitySceneControlPinataFight2NetSyncUnpackCreate;
    create.netSyncGetGenericSize = entitySceneControlPinataFight2NetSyncGetCreateSize;
    create.netSyncGetGenericParamsSize = entitySceneControlPinataFight2NetSyncGetCreateParamsSize;
    create.netSyncGenericExecute = entitySceneControlPinataFight2NetSyncCreateExecute;
  });
}
DETIP_NATIVE(sub_823CB4D0, entitySceneControlPinataFight2ClassFuncGet);

// entitySceneControlPinataFightInstFighter_Serialise(stream, fighter): the fighter (20 bytes on the guest): actor,
// trampleMask, alertTarget, hitBodgeMode, hitBodgeFightState.
int32_t entitySceneControlPinataFightInstFighter_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataFightInstFighter_s* fighter) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataFightInstFighter_s));
  RWPointer(stream, &fighter->actor, "actor");
  RWInt(stream, &fighter->trampleMask, "trampleMask");
  RWPointer(stream, &fighter->alertTarget, "alertTarget");
  RWInt(stream, &fighter->hitBodgeMode, "hitBodgeMode");
  RWInt(stream, &fighter->hitBodgeFightState, "hitBodgeFightState");
  return 1;
}
DETIP_NATIVE(sub_823CD1F0, entitySceneControlPinataFightInstFighter_Serialise);

// entitySceneControlPinataFight2Inst_Serialise(stream, inst): the fight (1624 bytes on the guest): its two fighters (a
// loop of member structures), mode, the stage it points to (made again on a read), timer, drawTimer, currentRound,
// numRounds, the three roundWinners (a loop), the round's state and results, loser, nextStrategy, foodSource,
// audienceController, alertHandle, the random numbers, distractionActor, failedConstructor, then the two lights a read
// sets to -1, the tunes started and the fight's end flags. mode and nextStrategy leave the stream's success alone.
int32_t entitySceneControlPinataFight2Inst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataFight2Inst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataFight2Inst_s));
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (entitySceneControlPinataFightInstFighter_s& fighter : inst->fighter) {
    RWStructure(stream, &fighter, "fighter", kNodeFightInstFighter, 1, entitySceneControlPinataFightInstFighter_Serialise);
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  RWIntLeaveSuccess(stream, &inst->mode, "mode");
  if (stream->streamType == kStreamRead || stream->streamType == kStreamReadStub) {
    serialiseTreeNode_s* const node = serialiseStreamReadFindStructureNodeX(stream, kNodeStage, "stage", 1);
    if (node != nullptr) {
      auto* const stage = static_cast<support::supportPinataStage_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(support::supportPinataStage_s))));
      serialiseStreamReadBeginStructureX2(stream, node, stage, "stage", kNodeStage);
      inst->stage = stage;
      support::supportPinataStage_Serialise(stream, stage);
      serialiseStreamRW_EndStructureX2(stream);
    }
  } else if (inst->stage != nullptr) {
    support::supportPinataStage_s* const stage = inst->stage;
    serialiseStreamWriteBeginStructureX(stream, stage, "stage", kNodeStage, 1);
    support::supportPinataStage_Serialise(stream, stage);
    serialiseStreamRW_EndStructureX2(stream);
  }
  RWFloat(stream, &inst->timer, "timer");
  RWFloat(stream, &inst->drawTimer, "drawTimer");
  RWInt(stream, &inst->currentRound, "currentRound");
  RWInt(stream, &inst->numRounds, "numRounds");
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (uint32_t& winner : inst->roundWinners) {
    RWInt(stream, &winner, "roundWinners");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  RWInt(stream, &inst->numAttacksPerCurrentRound, "numAttacksPerCurrentRound");
  RWInt(stream, &inst->eventualWinner, "eventualWinner");
  RWBool(stream, &inst->doneLastAttackForRound, "doneLastAttackForRound");
  RWBool(stream, &inst->roundIsWon, "roundIsWon");
  RWBool(stream, &inst->forceAnimalsToMove, "forceAnimalsToMove");
  RWInt(stream, &inst->winningFighter, "winningFighter");
  RWInt(stream, &inst->losingFighter, "losingFighter");
  RWPointer(stream, &inst->loser, "loser");
  RWIntLeaveSuccess(stream, &inst->nextStrategy, "nextStrategy");
  RWPointer(stream, &inst->foodSource, "foodSource");
  RWPointer(stream, &inst->audienceController, "audienceController");
  serialiseStreamRW_XuiHandleX(stream, &inst->alertHandle, "alertHandle");
  RWBool(stream, &inst->triggeredAlert, "triggeredAlert");
  RWInt(stream, &inst->randomSeed, "randomSeed");
  RWInt(stream, &inst->numRandomNumbers, "numRandomNumbers");
  RWBool(stream, &inst->thrownFirstProjectile, "thrownFirstProjectile");
  RWPointer(stream, &inst->distractionActor, "distractionActor");
  RWBool(stream, &inst->failedConstructor, "failedConstructor");
  for (int32_t& light : inst->lights) {
    light = stream->streamType == kStreamRead ? -1 : light;
  }
  RWBool(stream, &inst->startedFightTune, "startedFightTune");
  RWBool(stream, &inst->startedMandrillTune, "startedMandrillTune");
  RWBool(stream, &inst->aborted, "aborted");
  RWBool(stream, &inst->doneFinalBlow, "doneFinalBlow");
  RWBool(stream, &inst->lastAttackScoredHit, "lastAttackScoredHit");
  return 1;
}
DETIP_NATIVE(sub_823CD368, entitySceneControlPinataFight2Inst_Serialise);

// entitySceneControlPinataFight2SetMode(inst, mode): the fight's mode set and entered: 0 sets up the rounds, 1
// approaches (called off when it cannot), 2 announces the fight; the rest only run on the host: 3 and 7 the fighters
// face each other (3 also taunts and marks the second fighter taunted), 4 sets up the stage, 5 moves to it, 6 sets up
// both taunts when both stand on the stage (else called off), 8 records the round and goes to 9, 9 to 10, 10 enters
// the fight stance, 11 starts an attack, 12 moves both back to their places (8 units), 13 the loser takes the impact
// (or goes straight to 15 when it is not in the air), 14 the loser falls, 15 the result, 16 the winner cheers (fight
// state 1), 18 finishes the fight, 19 cleans up and removes it, 20 faces a distraction.
void entitySceneControlPinataFight2SetMode(entitySceneControlPinataFight2Inst_s* inst, uint32_t mode) {
  constexpr float kBackDistance = 8.0f;  // 0x82152408
  inst->mode = mode;
  switch (mode) {
    case kFightModeStart:
      entityScenecontrolPinataFight2LogicSetupRounds(inst);
      return;
    case kFightModeApproach:
      if (entityScenecontrolPinataFight2LogicApproachAttackTarget(inst) == 0) {
        SetMode(inst, kFightModeAbort);
      }
      return;
    case kFightModeFaceOff:
      StartFaceOff(inst);
      return;
    default:
      break;
  }
  if (mode > kFightModeDistracted || mode == kFightModeResults || IsClientOfSession()) {
    return;
  }
  switch (mode) {
    case kFightModeMoveToStage:
      FaceEachOther(inst);
      entityScenecontrolPinataFight2LogicTauntAnimalOnce(inst->fighter[0].actor);
      BodyFlag(Fighter(inst, 1), kFlagFightTaunted) = 1;
      return;
    case kFightModeSetUpStage:
      SetUpStage(inst);
      return;
    case kFightModeWalkToStage:
      entityScenecontrolPinataFight2LogicMoveToStage(inst);
      return;
    case kFightModeLoadAndTaunt:
      for (uint32_t i = 0; i < 2; ++i) {
        if (BodyFlag(Fighter(inst, i), kFlagOnStage) == 0) {
          SetMode(inst, kFightModeAbort);
          return;
        }
      }
      entityScenecontrolPinataFight2LogicSetupBothTaunt(inst, 1);
      return;
    case kFightModeTaunted:
      FaceEachOther(inst);
      return;
    case kFightModeRoundOne:
      StartFirstRound(inst);
      return;
    case kFightModeNextRound:
      SetMode(inst, kFightModeReady);
      return;
    case kFightModeReady:
      EnterFightStance(inst);
      return;
    case kFightModeFight:
      entityScenecontrolPinataFight2LogicStartAttack(inst);
      return;
    case kFightModeRoundOver:
      // Retail quirk: the host test is made twice.
      if (IsClientOfSession()) {
        return;
      }
      for (uint32_t i = 0; i < 2; ++i) {
        entityScenecontrolPinataFight2LogicMoveBackToFightPosition(inst, i, kBackDistance);
      }
      return;
    case kFightModeFightOver: {
      avatar::avatarInst_s* const loser = FighterNamedBy(inst, inst->losingFighter);
      actor::actorMindInst_s* const mind = MindOf(loser);
      if (BodyFlag(loser, kFlagAirborne) != 0) {
        AddTransitionGoal(mind, kTransitionImpact);
      } else {
        SetMode(inst, kFightModeLoserDown);
      }
      return;
    }
    case kFightModeLoserFalls: {
      avatar::avatarInst_s* const loser = FighterNamedBy(inst, inst->losingFighter);
      actor::actorMindInst_s* const mind = MindOf(loser);
      BodyFlag(loser, kFlagInFight) = 1;
      AddTransitionGoal(mind, kTransitionFight);
      return;
    }
    case kFightModeLoserDown:
      DeclareResult(inst);
      return;
    case kFightModeWinnerCheers:
      support::supportPinataMsg_Send_SetFightState(FighterNamedBy(inst, inst->winningFighter), 1);
      return;
    case kFightModeCleanUp:
      FinishFight(inst);
      return;
    case kFightModeAbort:
      entityScenecontrolPinataFight2LogicCleanUpFight(inst);
      scene::sceneControlRemoveInst(&inst->base);
      return;
    case kFightModeDistracted:
      FaceDistraction(inst);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823CC420, entitySceneControlPinataFight2SetMode);

// The fight's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataFight2Install() {
  obj::objDefSetClassFuncGet(kDefIdPinataFight2, entitySceneControlPinataFight2ClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataFight2), serialise::SerialiseFuncOf<entitySceneControlPinataFight2Inst_s, entitySceneControlPinataFight2Inst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
