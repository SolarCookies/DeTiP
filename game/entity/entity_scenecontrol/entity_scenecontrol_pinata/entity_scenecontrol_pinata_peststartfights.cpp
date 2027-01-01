// entity_scenecontrol_pinata_peststartfights, native: the pinata pest start fights scene controller. A pest picks the
// best victim around an animal (the fighter), walks up to the fighter, whispers to it and points at the victim, and
// the two fight; any interruption makes the pest give up, disappointed.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_peststartfights.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_decl_id07.h"
#include "game/entity/entity_strategy/entity_strategy_decl_interrupt.h"
#include "game/entity/entity_strategy/entity_strategy_decl_move.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags_dormant.h"
#include "lib/crt/crt.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataPestStartFightsInst_s;
using Params = entitySceneControlPinataPestStartFightsParams_s;
using Strategy = entityStrategyPinataAnimalInst_s;

constexpr int32_t kStrategyGoHome = 1141;    // the strategy the fighters wait in
constexpr int32_t kSelectorGiveUp = 1066;
constexpr int32_t kStrategyBlocked = 1168;

// The pinata body's flag bytes the controller reads (pinataactorBodyInst_s.flags, the guest's +1040 on).
constexpr uint32_t kFlagBusy = 8;          // +1048
constexpr uint32_t kFlagCanBePicked = 13;  // +1053

// The goals the controller adds (actorMindGoalId_e).
constexpr uint32_t kGoalTransition = actor::actorMindGoalId_GoToStateUsingButtons;  // 38
constexpr uint32_t kGoalWaitForFlag = actor::actorMindGoalId_WaitForFlag;           // 86
constexpr uint32_t kGoalListen = actor::actorMindGoalId_GetStanding;                // 35
constexpr uint32_t kGoalStand = actor::actorMindGoalId_GetStandingQuick;            // 36

constexpr float kOneSecond = 1.0f;    // 0x8215C734, the pest's turn
constexpr float kTwoSeconds = 2.0f;   // 0x820E6F80, the fighter's turn and the walk's urgency

// The four interrupt masks (0x820E7168, 8 bytes each): the pest takes the second then the first, a fighter the fourth
// then the third.
constexpr interruptMask_s kInterruptMasks[4] = {{{0x1439E59Fu, 0x20000000u}}, {{0x1BC60460u, 0x200007FFu}}, {{0x1411BB0Bu, 0x20000000u}}, {{0x1BEE6CF4u, 0x200007FFu}}};

// The messages the controller answers (objMsg_e).
constexpr uint32_t kMsgReplaced = 159;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgYoink = 316;
constexpr uint32_t kMsgYoinkToo = 317;
constexpr uint32_t kMsgTaken = 538;

struct PestMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

struct PestMsgReplaced_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;       // +4
  Ptr<avatar::avatarInst_s> replacement;  // +8
};

struct PestMsgTaken_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  uint32_t answered;                 // +8
};

// The classes meFindClose matches (meMatchPinataClass reads the first word), as the original builds them.
struct PestSearchClasses_s {
  int32_t tagClass;
  uint32_t unknown_04;
  uint32_t unknown_08;
  uint32_t unknown_0C;
  uint32_t unknown_10;
};

// The position victims are ranked by distance to (the guest's at 0x83A58980): the fighter's, written by the search.
ml::mlVec& PestHome() {
  static ml::mlVec home{};
  return home;
}

Strategy* StrategyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<Strategy*>(actor::ActorOf(avatar)->strategy.get());
}

actor::actorMindInst_s* MindOf(avatar::avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->mind;
}

uint8_t BodyFlag(avatar::avatarInst_s* avatar, uint32_t flag) {
  return reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(avatar)->body.get())->flags[flag];
}

// The mind and strategy of an avatar slot of the controller, null when it is empty.
actor::actorMindInst_s* SlotMind(avatar::avatarInst_s* avatar) {
  return avatar != nullptr ? MindOf(avatar) : nullptr;
}

Strategy* SlotStrategy(avatar::avatarInst_s* avatar) {
  return avatar != nullptr ? StrategyOf(avatar) : nullptr;
}

// A controller held by a strategy's controller word, which is typed as an avatar.
avatar::avatarInst_s* AsController(Inst* inst) {
  return reinterpret_cast<avatar::avatarInst_s*>(inst);
}

// An animal of the fight takes one interrupt mask, then another: nonzero when the second interrupts it.
int32_t Interrupted(avatar::avatarInst_s* avatar, uint32_t first, uint32_t second) {
  Strategy* const strategy = StrategyOf(avatar);
  entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptMasks[first]);
  return entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptMasks[second]);
}

// A fighter let go: its strategy loses the controller and goes back to its own business when it was going home.
void ReleaseFighter(Ptr<avatar::avatarInst_s>& slot) {
  avatar::avatarInst_s* const avatar = slot;
  if (avatar == nullptr) {
    return;
  }
  Strategy* const strategy = StrategyOf(avatar);
  entityStrategyPinataAnimalControllerSet(strategy, nullptr);
  if (static_cast<int32_t>(strategy->_strategy.strategyId) == kStrategyGoHome) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
  slot = nullptr;
}

void TurnToFace(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float seconds) {
  support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, avatar, seconds);
}

// The pest's act: a state transition, then a wait until it stands (g_actorBodyFlagIdNames + 200).
void PlayPestAnim(actor::actorMindInst_s* mind, const char* transition) {
  CopyName(reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAdd(mind, kGoalTransition))->extra.transitionDb, transition);
  auto* const wait = reinterpret_cast<actor::actorMindGoal_WaitForFlag_s*>(actor::actorMindGoalAdd(mind, kGoalWaitForFlag));
  CopyName(wait->extra.flag, "actorBodyFlagId_IsStanding");
  wait->extra.value = 1;
}

// The pest gives up: free of the controller, and when it goes back to its own business its strategy blocks this for
// its stats' time and it is no longer the controller's. Retail quirk: without stats the time is read from guest
// address 2108; natively it is 0 then.
void PestGivesUp(Inst* inst, Strategy* strategy) {
  entityStrategyPinataAnimalControllerSet(strategy, nullptr);
  if (entityStrategyPinataSelectorTryToDo(strategy, kSelectorGiveUp, &strategy->_selector) == 0) {
    return;
  }
  const stats::statsCommon_s* const stats = ActorStats(strategy->_strategy.actor);
  const float time = stats != nullptr ? stats::statsCommonGetPestStartFightsBlockTime(stats) : 0.0f;
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyBlocked, time);
  inst->pest = nullptr;
}

// The whisper's start: the pest turns to the fighter and whispers, the fighter listens and turns to the pest.
void StartWhisper(Inst* inst, actor::actorMindInst_s* pestMind, actor::actorMindInst_s* fighterMind) {
  TurnToFace(pestMind, inst->fighter, kOneSecond);
  PlayPestAnim(pestMind, "supportPinataActorStateTransition_Whisper");
  actor::actorMindGoalAdd(fighterMind, kGoalListen);
  TurnToFace(fighterMind, inst->pest, kTwoSeconds);
}

// The point's start: the pest turns to the victim and points, the fighter drops its goals and turns to the victim.
// False without a victim.
bool StartPoint(Inst* inst, actor::actorMindInst_s* pestMind, actor::actorMindInst_s* fighterMind) {
  if (inst->victim == nullptr) {
    return false;
  }
  TurnToFace(pestMind, inst->victim, kOneSecond);
  PlayPestAnim(pestMind, "supportPinataActorStateTransition_Point");
  actor::actorMindGoalListClear(fighterMind);
  TurnToFace(fighterMind, inst->victim, kTwoSeconds);
  return true;
}

// The fight's start: both fighters free of the controller, and the fighter tries to fight the victim (both are the
// controller's no more when it does).
void StartFight(Inst* inst) {
  Strategy* const fighterStrategy = StrategyOf(inst->fighter);
  entityStrategyPinataAnimalControllerSet(StrategyOf(inst->victim), nullptr);
  entityStrategyPinataAnimalControllerSet(fighterStrategy, nullptr);
  if (support::supportPinataAnimalTryToFight(inst->fighter, inst->victim, static_cast<uint32_t>(kStrategyGoHome)) != 0) {
    inst->fighter = nullptr;
    inst->victim = nullptr;
  }
}

// The pest's walk to the fighter: a move of urgency 2.
void WalkToFighter(Inst* inst, Strategy* pestStrategy) {
  entityStrategyPinataAnimalMoveContext_s move{};
  move.animalStrategy = pestStrategy;
  move.moveMask = 1;
  move.urgency = kTwoSeconds;
  move.decel = 1;
  move.isPlayerDirected = 0;
  move.allowClipping = 0;
  move.ignoreActorOccupancy = 0;
  move.radiusThreshold = -1.0f;
  move.isWillingToCrossBoundaries = 0;
  move.startMovingQuickly = 1;
  move.forceGardenRegion = 0;
  move.finishWhenStationary = 1;
  move.ignoreObstructions = 0;
  move.makeDestinationSafe = 1;
  move.useFrontPosition = 0;
  move.selectPointGrabFlags = 1;
  move.moveCloseWhenFail = 0;
  move.failIfCantMatchTargetMoveMode = 0;
  move.obeyNoFlyPeriod = 1;
  move.ignoreCloseEnoughCheck = 0;
  move.startFromRun = 1;
  entityStrategyPinataAnimalMoveToActorX(&move, inst->fighter);
}

// meGetSize(sizeInfo): an instance and its parameters (200 and 216 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, Params>(sizeInfo);
}
DETIP_NATIVE(sub_823F5630, meGetSize);

// meInstConstruct(inst, params, isSerialising): none while the script wants nothing to happen (0); else the pest and
// the fighter from the params. 1 on success.
int32_t meInstConstruct(Inst* inst, const Params* params, int32_t isSerialising) {
  if (isSerialising != 0) {
    return 1;
  }
  if (support::supportPinataScriptGetNothingHappens() != 0) {
    return 0;
  }
  inst->pest = params->pest;
  inst->fighter = params->fighter;
  return 1;
}
DETIP_NATIVE(sub_823F56D0, meInstConstruct);

// meInstDestruct(inst): the victims list destructed.
void meInstDestruct(Inst* inst) {
  ds::dsList2Destruct(&inst->avatarList);
}
DETIP_NATIVE(sub_823F5738, meInstDestruct);

// entitySceneControlPinataPestStartFights_meInterrupted(inst): the fighter, the pest and the victim take their
// interrupts; 1 when one of them was interrupted.
int32_t entitySceneControlPinataPestStartFights_meInterrupted(Inst* inst) {
  int32_t interrupted = 0;
  if (inst->fighter != nullptr && Interrupted(inst->fighter, 3, 2) != 0) {
    interrupted = 1;
  }
  if (inst->pest != nullptr && Interrupted(inst->pest, 1, 0) != 0) {
    interrupted = 1;
  }
  if (inst->victim != nullptr && Interrupted(inst->victim, 3, 2) != 0) {
    return 1;
  }
  return interrupted;
}
DETIP_NATIVE(sub_823F6198, entitySceneControlPinataPestStartFights_meInterrupted);

// entitySceneControlPinataPestStartFights_meCleanUp(inst): the fighter and the victim are let go; the pest is let go
// too (one more bad behaviour counted) and leaves the garden when it needs to, else goes on when it was going home;
// then the controller is removed.
void entitySceneControlPinataPestStartFights_meCleanUp(Inst* inst) {
  ReleaseFighter(inst->fighter);
  ReleaseFighter(inst->victim);
  avatar::avatarInst_s* const pest = inst->pest;
  if (pest != nullptr) {
    Strategy* const strategy = StrategyOf(pest);
    ++strategy->_pestSelectBehaviour.numTimesBadBehaviourDone;
    entityStrategyPinataAnimalControllerSet(strategy, nullptr);
    if (entityStrategyPinataAnimalIdPestExitGardenIfNeeded(strategy, 1) == 0 && static_cast<int32_t>(strategy->_strategy.strategyId) == kStrategyGoHome) {
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    }
    inst->pest = nullptr;
  }
  scene::sceneControlRemoveInst(&inst->base);
}
DETIP_NATIVE(sub_823F6260, entitySceneControlPinataPestStartFights_meCleanUp);

// entitySceneControlPinataPestStartFights_meCanFight(pest, victim): 1 for an animal other than the pest that can be
// picked on, in tag class 0 is no wildcard, is not busy, and is free for interaction. (The search's extra test.)
int32_t entitySceneControlPinataPestStartFights_meCanFight(void* pest, avatar::avatarInst_s* victim) {
  if (victim == nullptr) {
    return 0;
  }
  if (BodyFlag(victim, kFlagCanBePicked) == 0) {
    return 0;
  }
  if (victim->_pinata.tagClass == 0 && reinterpret_cast<const entity::entityBodyPinataAnimalInst_s*>(actor::ActorOf(victim)->body.get())->isWildcard != 0) {
    return 0;
  }
  if (BodyFlag(victim, kFlagBusy) != 0 || support::supportPinataMsg_Send_IsAvailableForInteraction(victim) == 0) {
    return 0;
  }
  return pest != victim ? 1 : 0;
}
DETIP_NATIVE(sub_823F64E0, entitySceneControlPinataPestStartFights_meCanFight);

// entitySceneControlPinataPestStartFights_meSortVictims(a, b): the victims' order, a qsort comparison of avatar slots:
// the better fighter first, then the one nearer the fighter.
int32_t entitySceneControlPinataPestStartFights_meSortVictims(const void* a, const void* b) {
  avatar::avatarInst_s* const first = *static_cast<const Ptr<avatar::avatarInst_s>*>(a);
  const float firstAbility = static_cast<float>(support::supportPinataFightGetFightAbility(first->scene, first));
  avatar::avatarInst_s* const second = *static_cast<const Ptr<avatar::avatarInst_s>*>(b);
  const float secondAbility = static_cast<float>(support::supportPinataFightGetFightAbility(second->scene, second));
  if (firstAbility > secondAbility) {
    return -1;
  }
  if (firstAbility < secondAbility) {
    return 1;
  }
  const float firstDistance = avatar::avatarPosGetDistanceToPointSqr(first, &PestHome());
  const float secondDistance = avatar::avatarPosGetDistanceToPointSqr(second, &PestHome());
  if (firstDistance < secondDistance) {
    return -1;
  }
  return firstDistance > secondDistance ? 1 : 0;
}
DETIP_NATIVE(sub_823F6570, entitySceneControlPinataPestStartFights_meSortVictims);

void entitySceneControlPinataPestStartFights_meSetMode(Inst* inst, uint32_t mode);

// meEntitySceneControlPinataPestStartFightsYoinkAvatar(inst, avatar): an avatar taken away leaves the victims to pick
// from (retail quirk: the next victim's index counts one more when it was at or after it); when it was the fighter or
// the pest the controller gives up (mode 2).
void meEntitySceneControlPinataPestStartFightsYoinkAvatar(Inst* inst, avatar::avatarInst_s* avatar) {
  ds::dsList2_s* const list = &inst->avatarList;
  if (list->listSize != 0) {
    auto* const top = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(list->top.get());
    uint32_t index = 0;
    for (auto* entry = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(list->base.get()); entry < top; ++entry, ++index) {
      if (entry->get() != avatar) {
        continue;
      }
      ds::dsList2RemoveBlock(list, list->base.get() + list->blockSize * index);
      if (index <= inst->listIndex) {
        ++inst->listIndex;
      }
      break;
    }
  }
  if (inst->fighter.get() == avatar || inst->pest.get() == avatar) {
    entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsGiveUp);
  }
}
DETIP_NATIVE(sub_823F6648, meEntitySceneControlPinataPestStartFightsYoinkAvatar);

// entitySceneControlPinataPestStartFights_meFindVictims(inst): the animals around the fighter that it can fight
// (meCanFight) gathered into the victims list (the fighter's position kept for the sort), then sorted, best fighter
// and nearest first, from index 0. 1 when there are any. The original hands the search flags of its frame without
// writing them; natively they are cleared.
int32_t entitySceneControlPinataPestStartFights_meFindVictims(Inst* inst) {
  PestSearchClasses_s classes{};
  classes.unknown_08 = 0;
  classes.unknown_0C = 4;
  classes.unknown_10 = 0;
  ds::dsList2_s* const list = &inst->avatarList;
  ds::dsList2Destruct(list);
  avatar::avatarPosGet(inst->fighter, &PestHome());
  classes.tagClass = 0;
  classes.unknown_04 = 1;
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  avatar::avatarInst_s* const fighter = inst->fighter;
  avatar::avatarInst_s* const pest = inst->pest;
  app::appScene_s* const scene = fighter->scene;
  // The class just stored is 0, never 46 (the original's other way is never taken): its class type (ClassTypes,
  // 0x820D36F0) is 1.
  const uint32_t sameKind = scene::scenePinataClassType(classes.tagClass) == 1 ? 1u : 0u;
  const scene::scenePinataSearchFlags_s flags{};
  scene::meFindClose(scene, fighter, nullptr, sameKind, scene::meMatchPinataClass, &classes, &flags, 0, 0.0f, nullptr, 1, entitySceneControlPinataPestStartFights_meCanFight, pest, list);
  if (list->top.get() == list->base.get()) {
    return 0;
  }
  inst->listIndex = 0;
  if (list->top.get() > list->base.get()) {
    crt::qsort(list->base, list->listSize, list->blockSize, entitySceneControlPinataPestStartFights_meSortVictims);
  }
  return 1;
}
DETIP_NATIVE(sub_823F6350, entitySceneControlPinataPestStartFights_meFindVictims);

// entitySceneControlPinataPestStartFights_meSetMode(inst, mode): the mode stored and started: finding victims (the
// pest gives up and the controller cleans up when there are none), the walk to the fighter, the give up (both drop
// their goals, the fighter stands and the pest is disappointed), the clean up, the whisper, the point (clean up
// without a victim) and the fight (then the clean up).
void entitySceneControlPinataPestStartFights_meSetMode(Inst* inst, uint32_t mode) {
  Strategy* const pestStrategy = SlotStrategy(inst->pest);
  actor::actorMindInst_s* const pestMind = SlotMind(inst->pest);
  actor::actorMindInst_s* const fighterMind = SlotMind(inst->fighter);
  inst->mode = mode;
  switch (mode) {
    case kPestStartFightsFindVictims:
      if (entitySceneControlPinataPestStartFights_meFindVictims(inst) != 0) {
        return;
      }
      PestGivesUp(inst, pestStrategy);
      entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsCleanUp);
      return;
    case kPestStartFightsWalkToFighter:
      WalkToFighter(inst, pestStrategy);
      return;
    case kPestStartFightsGiveUp: {
      // Retail quirk: the pest's mind is read through its slot even when it is empty; it is only used with a pest.
      actor::actorMindInst_s* const mind = SlotMind(inst->pest);
      if (inst->fighter != nullptr) {
        actor::actorMindInst_s* const fighter = MindOf(inst->fighter);
        actor::actorMindGoalListClear(fighter);
        actor::actorMindGoalAdd(fighter, kGoalStand);
      }
      if (inst->pest != nullptr) {
        actor::actorMindGoalListClear(mind);
        PlayPestAnim(mind, "supportPinataActorStateTransition_Disappoint");
      }
      entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsCleanUp);
      return;
    }
    case kPestStartFightsCleanUp:
      entitySceneControlPinataPestStartFights_meCleanUp(inst);
      return;
    case kPestStartFightsWhisper:
      StartWhisper(inst, pestMind, fighterMind);
      return;
    case kPestStartFightsPoint:
      if (!StartPoint(inst, pestMind, fighterMind)) {
        entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsCleanUp);
      }
      return;
    case kPestStartFightsFight:
      StartFight(inst);
      entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsCleanUp);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823F5DE0, entitySceneControlPinataPestStartFights_meSetMode);

// entitySceneControlPinataPestStartFights_meInstMessage(inst, msg): 163 the scene begins (finding victims), 160 an
// avatar gone (the controller cleans up when it was the pest or the fighter), 159 an avatar replaced, 538 the pest or
// the fighter taken (give up, the message answered), 316 and 317 an avatar taken away. Then the scene controller's own
// handler.
void entitySceneControlPinataPestStartFights_meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgSceneBegin) {
    entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsFindVictims);
  } else if (id == kMsgAvatarRemoved) {
    avatar::avatarInst_s* const avatar = AsMsg<PestMsgAvatar_s>(msg)->avatar;
    bool ended = false;
    if (inst->fighter.get() == avatar) {
      ended = true;
      inst->fighter = nullptr;
    }
    if (inst->pest.get() == avatar) {
      inst->pest = nullptr;
      ended = true;
    }
    if (ended) {
      inst->mode = kPestStartFightsCleanUp;
      entitySceneControlPinataPestStartFights_meCleanUp(inst);
    }
  } else if (id == kMsgReplaced) {
    auto* const replaced = AsMsg<PestMsgReplaced_s>(msg);
    avatar::avatarInst_s* const avatar = replaced->avatar;
    if (inst->fighter.get() == avatar) {
      inst->fighter = replaced->replacement;
    } else if (inst->pest.get() == avatar) {
      inst->pest = replaced->replacement;
    }
  } else if (id == kMsgTaken) {
    auto* const taken = AsMsg<PestMsgTaken_s>(msg);
    avatar::avatarInst_s* const avatar = taken->avatar;
    for (Ptr<avatar::avatarInst_s>* slot : {&inst->fighter, &inst->pest}) {
      if (slot->get() == avatar) {
        entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsGiveUp);
        *slot = nullptr;
        taken->answered = 1;
        break;
      }
    }
  } else if (id == kMsgYoink || id == kMsgYoinkToo) {
    meEntitySceneControlPinataPestStartFightsYoinkAvatar(inst, AsMsg<PestMsgAvatar_s>(msg)->avatar);
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823F5740, entitySceneControlPinataPestStartFights_meInstMessage);

// The victim candidate at the list's next index is checked: a safe spot in front of it for the fighter, the fighter
// not stuck pathing, the candidate free for interaction, reachable from the fighter and not busy: it becomes the
// victim, the controller's, waits going home (1141) and the pest walks to the fighter (mode 1).
enum class PickResult { kPicked, kStuck, kNext };

PickResult PickVictim(Inst* inst) {
  ml::mlVec pos{};
  Ptr<avatar::avatarInst_s>* entry = nullptr;
  Strategy* candidateStrategy = nullptr;
  int32_t safe = 0;
  ds::dsList2_s* const list = &inst->avatarList;
  if (list->listSize != 0) {
    entry = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(list->base.get() + list->blockSize * inst->listIndex);
    Strategy* const fighterStrategy = StrategyOf(inst->fighter);
    candidateStrategy = StrategyOf(*entry);
    avatar::avatarPosGet(*entry, &pos);
    const actor::actorBodyInst_s* const body = actor::ActorOf(fighterStrategy->_strategy.actor)->body;
    const float reach = body->actor->scale.z * body->radius * kTwoSeconds;
    // Stage 1's CallGuest put the last two words in r7 and r8, which the callee ignores; IDA shows exclusive 1 (r9) and
    // region 0 (r10).
    safe = support::supportPinataActorStrategyDestinationGetSafeFrontPosition(fighterStrategy, &pos, nullptr, *entry, 1, 0, 0.0f, reach);
  }
  if (support::supportPinataAStarHasPathingFailedLots(inst->fighter) != 0) {
    return PickResult::kStuck;
  }
  if (safe == 0 || entry == nullptr || support::supportPinataMsg_Send_IsAvailableForInteraction(*entry) == 0) {
    return PickResult::kNext;
  }
  avatar::avatarInst_s* const fighter = inst->fighter;
  ml::mlVec from;
  ds::dsList_s* reached = nullptr;
  avatar::avatarPosGet(fighter, &from);
  if (support::supportPinataAStarReachCanPathFromActorToPosition(&reached, fighter, &from, &pos, 0) == 0) {
    return PickResult::kNext;
  }
  avatar::avatarInst_s* const candidate = *entry;
  if (BodyFlag(candidate, kFlagBusy) != 0) {
    return PickResult::kNext;
  }
  inst->victim = candidate;
  entityStrategyPinataAnimalControllerSet(candidateStrategy, AsController(inst));
  if (candidateStrategy->_strategy.actor->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(&candidateStrategy->_strategy, static_cast<uint32_t>(kStrategyGoHome));
  } else {
    candidateStrategy->_strategy.initialStrategyId = static_cast<uint32_t>(kStrategyGoHome);
  }
  entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsWalkToFighter);
  return PickResult::kPicked;
}

// A mind with goals still to go (its goal list's first goal). Retail quirk: with no pest the original reads guest
// address 168; natively an empty slot has none.
bool HasGoals(const actor::actorMindInst_s* mind) {
  return mind != nullptr && mind->_goal.sentinel.nextPtr != nullptr;
}

// entitySceneControlPinataPestStartFights_meInstTick(inst): the clock steps on and the net sync ticks; an interrupted
// fight gives up (mode 2). Then by mode: finding victims tries the next one (once all are tried the pest gives up and
// the controller cleans up), the walk to the fighter goes on to the whisper when it arrives (or cleans up when it
// failed), the whisper and the point go on once the pest has no goal left (to the point, and to the fight), and a
// cleaned up controller still checks its interrupts.
void entitySceneControlPinataPestStartFights_meInstTick(Inst* inst) {
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
  Strategy* const pestStrategy = SlotStrategy(inst->pest);
  actor::actorMindInst_s* const pestGoals = SlotMind(inst->pest);
  if (tags::GardenDormant().Any() && (inst->pest == nullptr || inst->fighter == nullptr)) {  // native only: lost to a missing mod
    inst->mode = kPestStartFightsCleanUp;
    entitySceneControlPinataPestStartFights_meCleanUp(inst);
    return;
  }
  if (entitySceneControlPinataPestStartFights_meInterrupted(inst) != 0) {
    entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsGiveUp);
  }
  switch (inst->mode) {
    case kPestStartFightsFindVictims: {
      if (PickVictim(inst) != PickResult::kNext) {
        return;
      }
      ++inst->listIndex;
      if (inst->listIndex < inst->avatarList.listSize) {
        return;
      }
      PestGivesUp(inst, pestStrategy);
      inst->mode = kPestStartFightsCleanUp;
      entitySceneControlPinataPestStartFights_meCleanUp(inst);
      return;
    }
    case kPestStartFightsWalkToFighter: {
      uint32_t result = 0;
      if (entityStrategyPinataAnimalMoveTickX(pestStrategy, &result) == 0) {
        return;
      }
      if (result == 0) {
        inst->mode = kPestStartFightsCleanUp;
        entitySceneControlPinataPestStartFights_meCleanUp(inst);
        return;
      }
      actor::actorMindInst_s* const pestMind = SlotMind(inst->pest);
      actor::actorMindInst_s* const fighterMind = SlotMind(inst->fighter);
      inst->mode = kPestStartFightsWhisper;
      StartWhisper(inst, pestMind, fighterMind);
      return;
    }
    case kPestStartFightsCleanUp:
      if (entitySceneControlPinataPestStartFights_meInterrupted(inst) != 0) {
        entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsGiveUp);
      }
      return;
    case kPestStartFightsWhisper: {
      if (HasGoals(pestGoals)) {
        return;
      }
      actor::actorMindInst_s* const pestMind = SlotMind(inst->pest);
      actor::actorMindInst_s* const fighterMind = SlotMind(inst->fighter);
      inst->mode = kPestStartFightsPoint;
      if (!StartPoint(inst, pestMind, fighterMind)) {
        entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsCleanUp);
      }
      return;
    }
    case kPestStartFightsPoint:
      if (HasGoals(pestGoals)) {
        return;
      }
      inst->mode = kPestStartFightsFight;
      StartFight(inst);
      entitySceneControlPinataPestStartFights_meSetMode(inst, kPestStartFightsCleanUp);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823F58C8, entitySceneControlPinataPestStartFights_meInstTick);

// entitySceneControlPinataPestStartFightsInst_Serialise(stream, inst): the instance (200 bytes on the guest): the mode
// (its result dropped), the pest, the fighter, the victim, the victims to pick from and the next one's index. 1.
int32_t entitySceneControlPinataPestStartFightsInst_Serialise(serialise::serialiseStream_s* stream, Inst* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  RWIntLeaveSuccess(stream, &inst->mode, "mode");
  RWPointer(stream, &inst->pest, "pest");
  RWPointer(stream, &inst->fighter, "fighter");
  RWPointer(stream, &inst->victim, "victim");
  ds::dsList2_s* const list = &inst->avatarList;
  for (uint8_t* entry = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), "avatarList"); entry != nullptr; entry = ds::dsList2SerialiseLoopX(stream, list, entry)) {
    RWPointer(stream, reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry), "pNode");
  }
  RWInt(stream, &inst->listIndex, "listIndex");
  return 1;
}
DETIP_NATIVE(sub_823F66F8, entitySceneControlPinataPestStartFightsInst_Serialise);

}  // namespace

// entitySceneControlPinataPestStartFightsClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataPestStartFightsClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataPestStartFights_meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataPestStartFights_meInstTick>;
  });
}
DETIP_NATIVE(sub_823F5648, entitySceneControlPinataPestStartFightsClassFuncGet);

// The class's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataPestStartFightsInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataPestStartFights, entitySceneControlPinataPestStartFightsClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataPestStartFights), serialise::SerialiseFuncOf<entitySceneControlPinataPestStartFightsInst_s, entitySceneControlPinataPestStartFightsInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
