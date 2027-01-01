// entity_strategy_pinata_animal_id_escape, native: the Escape strategy: a trapped animal breaks free (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_escape.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id03.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id03.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/astar/astar_types.h"
#include "ml/ml_scalar.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id03;

namespace {

constexpr float kRetryBlockTime = 5.0f;  // 0x820E6E90

constexpr uint32_t kSubStateStart = 127;
constexpr uint32_t kSubStateBreakOut = 3;  // the walk to the obstruction to break
constexpr uint32_t kSubStateSmash = 8;
constexpr uint32_t kSubStateCheer = 24;
constexpr uint32_t kSubStateDisappointed = 40;
constexpr uint32_t kSubStateGiveUp = 62;
constexpr uint32_t kSubStateWalkOut = 164;

constexpr int32_t kSmashReleased = 4;
constexpr int32_t kStrategyIdEscape = 1092;
constexpr int32_t kStrategyIdAfterEscape = 1235;

// The interrupts handled while escaping (0x820E6EE8) and the obstruction search's flags (0x820E6EDC: the locations 4).
constexpr interruptMask_s kInterruptsEscaping = {{0x10000408u, 0x20000000u}};
constexpr scene::scenePinataSearchFlags_s kObstructionSearch = {0, 4, 0};

constexpr float kHitSeconds = 10.0f;    // 0x8210A9F4
constexpr float kHitScale = 2.0f;       // 0x820E6F80
constexpr float kGiveUpHealth = 0.25f;  // 0x8212F904
constexpr uint32_t kHappyEventEscapeFailed = 2;
constexpr uint32_t kHappyEventPriority = 32000;

// The health events of a give up: in an overcrowded trap 6, else 5.
constexpr uint32_t kHealthEventOvercrowded = 6;
constexpr uint32_t kHealthEventTrapped = 5;

// The retry delays by aggression level (the asset "escapewaittimestable", aid_misc_pinata_actor_animal_strategy_
// escapewaittimestable, its record escapeWaitTimesTable_s): pairs of {delay in the tightest trap, in the loosest}
// seconds.
constexpr const char* kRetryDelaysLabel = "escapewaittimestable";  // 0x8213F6DC


// The search for a breakable obstruction (scenePinataSearch_meIsObstructionBreakableByActor on the actor's slot).
int32_t IsObstructionBreakable(void* context, avatar::avatarInst_s* candidate) {
  return static_cast<int32_t>(scene::scenePinataSearch_meIsObstructionBreakableByActor(context, candidate));
}

// A tired animal's pending retry forgotten.
void ClearRetryUnlessRested(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body) {
  if (!IsRested(actor)) {
    BodyFlags(body)[kFlagRetryPending] = 0;
    strategy->_escape.retryTimer = 0.0f;
    strategy->_escape.hasWaitedBeforeTryingToEscape = 0;
  }
}

// The smash's state released, as leaving a smash does: the opponent is asked for and not used, the smash marked
// released and its bundles freed.
void ReleaseSmash(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  support::supportPinataMsg_Send_GetOpponent(actor);
  strategy->_smash.mode = kSmashReleased;
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->_smash.loadUnit.unit);
}

// meSetConditionsForRetry(strategy, body, mind, actor): in a trap that holds at all, the animal waits before trying
// again: the trap's tightness (0 to 1) mapped from its aggression level's loosest trap delay to its tightest trap
// delay; the retry is pending.
void meSetConditionsForRetry(entityStrategyPinataAnimalInst_s* strategy, actor::actorBodyInst_s* body, actor::actorMindInst_s* mind, avatar::avatarInst_s* actor) {
  const float tightness = entityMindPinataAnimalTrappedGetTightnessFraction(EntityAnimalMindOf(mind));
  if (!(tightness > 0.0f)) {
    return;
  }
  const int32_t level = pinataactor::pinataactorStatsGetAggressionLevel(actor);
  uint8_t aid[obj::kAidSize];
  game::gameAssetRefGetAid(kRetryDelaysLabel, aid);
  const auto* delays = static_cast<const escapeWaitTimesTable_s*>(asset::assetManOpen_821D1CD0(aid));
  const escapeWaitTimes_s entry = delays->levels[level];
  asset::assetManCloseUnitX(asset::meFindUnitByData(delays));
  const float atLoosest = static_cast<float>(entry.loosest);
  const float atTightest = static_cast<float>(entry.tightest);
  strategy->_escape.retryTimer = ml::mlMap(tightness, 0.0f, 1.0f, atLoosest, atTightest);
  BodyFlags(body)[kFlagRetryPending] = 1;
  BodyFlags(body)[kFlagEscaping] = 0;
  strategy->_escape.hasWaitedBeforeTryingToEscape = 1;
}
DETIP_NATIVE(sub_82453228, meSetConditionsForRetry);

// meDetectAlreadyFreed(strategy, body, actor): an animal no longer trapped (its body's +1094 flag clear), or not on a
// first visit, stops escaping: in sub states 3 and 8 (the walk out point forgotten) and 40 and 127 it goes on to 24.
void meDetectAlreadyFreed(entityStrategyPinataAnimalInst_s* strategy, actor::actorBodyInst_s* body, avatar::avatarInst_s* actor) {
  const bool freed = BodyFlags(body)[kFlagTrapped] == 0;
  if (ActorBodyFlags(actor)[kFlagFirstVisit] != 0 && !freed) {
    return;
  }
  switch (strategy->subState) {
    case 3:
    case 8:
      strategy->_escape.isExitWpValid = 0;
      entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateCheer);
      return;
    case 40:
    case 127:
      entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateCheer);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82453308, meDetectAlreadyFreed);

// The scout's state for looking around the escape destination, by the blockage criteria kind (0 or 2).
void SetUpScout(entityStrategyPinataAnimalInst_s* strategy, int32_t kind, int32_t attempts) {
  strategy->_scout.blockageCriteria = kind;
  strategy->_scout.urgency = 1.0f;
  strategy->_scout.mode = 0;
  strategy->_scout.attemptsRemaining = attempts;
  strategy->_scout.destinationWp = strategy->_escape.scoutDestinationWp;
}

// The walk to the obstruction (3): the search point is the animal's position the first time, then the trap node
// nearest the walk out point; the closest breakable obstruction from there is the smash target, approached crossing
// reluctant surfaces. Without one the animal gives up (62).
void StartBreakOut(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind) {
  ml::mlVec* from = &strategy->_escape.smashTargetSelectionWp;
  if (strategy->_escape.hasAlreadySmashed == 0) {
    avatar::avatarPosGet(actor, from);
  } else {
    app::appScene_s* scene = actor->scene;
    astar::aStarNodeList_s* sorted = nullptr;
    support::supportAStarNodeListAllocSortedRelativeToDistanceFromPoint(&sorted, AnimalMind(actor)->_trapped.trapNodes, &strategy->_escape.exitWp, 0.0f);
    astar::aStarData_s* data = app::appSceneGetAStarData(scene);
    const uint32_t index = static_cast<uint32_t>(*reinterpret_cast<const uint16_t*>(static_cast<uint8_t*>(sorted->nodeList.base))) >> 1;
    const auto* node = reinterpret_cast<const ml::mlVec*>(static_cast<uint8_t*>(data->nodes) + static_cast<int32_t>(index) * static_cast<int32_t>(data->nodeStride));
    *from = *node;
    ds::dsList2Destruct(&sorted->nodeList);
    gl::glMemFree(sorted);
  }
  avatar::avatarInst_s* searchData = actor;
  avatar::avatarInst_s* obstruction = scene::scenePinataSearchFindClosestPinataTagCustom(actor->scene, actor, from, 1, 0, nullptr, &kObstructionSearch, IsObstructionBreakable, 0.0f, &searchData);
  if (obstruction == nullptr) {
    entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateGiveUp);
    return;
  }
  strategy->_smash.target = obstruction;
  strategy->_escape.hasAlreadySmashed = 1;
  avatar::avatarPosGet(obstruction, &strategy->_escape.exitWp);
  strategy->_escape.isExitWpValid = 1;
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 1);
  ml::mlVec approach;
  entityStrategyPinataAnimalSmashFindApproachPosition(strategy, &approach, obstruction);
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy);
  move.urgency = 1.0f;
  move.makeDestinationSafe = 0;
  meMoveToPosition(&move, &approach);
}

}  // namespace

// entityStrategyPinataAnimalIdEscapeCanDo(strategy): 1 for a trapped animal off the AStar graph that is rested or has
// no retry pending, else 0. An animal no longer trapped loses its escape flag (and, when tired, its retry).
float entityStrategyPinataAnimalIdEscapeCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (support::supportPinataAStarIsActorOnAStar(actor) != 0) {
    return 0.0f;
  }
  if (BodyFlags(body)[kFlagTrapped] != 0) {
    if (IsRested(actor) || BodyFlags(body)[kFlagRetryPending] == 0) {
      return 1.0f;
    }
    return 0.0f;
  }
  BodyFlags(body)[kFlagEscaping] = 0;
  ClearRetryUnlessRested(strategy, actor, body);
  return 0.0f;
}
DETIP_NATIVE(sub_82452190, entityStrategyPinataAnimalIdEscapeCanDo);

// entityStrategyPinataAnimalIdEscapeIntendToDo(strategy): the trap worked out again. Untrapped: the flags cleared and
// 0. Trapped: a retry left pending from before the trap is forgotten for a tired animal, the animal is marked trapped,
// and it intends to escape (1) when a destination outside the trap is found; otherwise a tired animal gets the
// conditions to try again later, and the answer is 0.
float entityStrategyPinataAnimalIdEscapeIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const int32_t trapped = entityMindPinataAnimalTrappedForceCalculateIsTrapped(AnimalMind(actor));
  if (trapped == 0) {
    BodyFlags(body)[kFlagTrapped] = 0;
    BodyFlags(body)[kFlagEscaping] = 0;
    ClearRetryUnlessRested(strategy, actor, body);
    return 0.0f;
  }
  if (BodyFlags(body)[kFlagTrapped] == 0 && BodyFlags(body)[kFlagRetryPending] != 0) {
    ClearRetryUnlessRested(strategy, actor, body);
  }
  BodyFlags(body)[kFlagTrapped] = 1;
  if (support::supportPinataActorStrategyDestinationSelectOutsideTrap(strategy, &strategy->_escape.scoutDestinationWp) != 0) {
    return 1.0f;
  }
  if (!IsRested(actor)) {
    meSetConditionsForRetry(strategy, body, mind, actor);
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82452270, entityStrategyPinataAnimalIdEscapeIntendToDo);

// entityStrategyPinataAnimalIdEscapeInit(strategy): reluctant surfaces avoided, the escape's state and load unit
// reset. A tired animal that had retry conditions set gets a failed escape happy meter event and its retry is no
// longer pending. Then the escape starts (sub state 127).
void entityStrategyPinataAnimalIdEscapeInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (AnimalMind(actor)->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
  }
  strategy->_scout.mode = 0;
  strategy->_smash.mode = 0;
  strategy->_smash.target = nullptr;
  asset::assetDbPackageManagerInitLoadUnit(&strategy->_smash.loadUnit.unit);
  if (!IsRested(actor)) {
    if (strategy->_escape.hasWaitedBeforeTryingToEscape != 0) {
      entityBodyPinataAnimalInst_s* animalBody = AnimalBody(actor);
      entityBodyPinataAddHappyMeterEvent(reinterpret_cast<entityBodyPinataInst_s*>(body), &animalBody->pinataBody._happyMeter, kHappyEventEscapeFailed, kHappyEventPriority);
    }
    BodyFlags(body)[kFlagRetryPending] = 0;
  }
  strategy->_escape.hasWaitedBeforeTryingToEscape = 0;
  strategy->_escape.hasConsideredObstructions = 0;
  strategy->_escape.isExitWpValid = 0;
  strategy->_escape.hasAlreadySmashed = 0;
  strategy->subState = 0;
  entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_824523D8, entityStrategyPinataAnimalIdEscapeInit);

// entityStrategyPinataAnimalIdEscapeRelease(strategy): the escape's bundles freed (its smash released), reluctant
// surfaces avoided again, the sub state cleared. The opponent is asked for and not used, as in the original.
void entityStrategyPinataAnimalIdEscapeRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  ReleaseSmash(strategy, actor);
  if (AnimalMind(actor)->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
  }
  strategy->subState = 0;
}
DETIP_NATIVE(sub_82452498, entityStrategyPinataAnimalIdEscapeRelease);

// entityStrategyPinataAnimalIdEscape_meFail(strategy): a tired animal whose body's +1094 is set gets conditions to try
// again; Escape (1092) is blocked for 5 seconds and the animal picks something else.
void entityStrategyPinataAnimalIdEscape_meFail(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (BodyFlags(body)[kFlagTrapped] != 0 && !IsRested(actor)) {
    meSetConditionsForRetry(strategy, body, mind, actor);
  }
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdEscape, kRetryBlockTime);
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}
DETIP_NATIVE(sub_82453198, entityStrategyPinataAnimalIdEscape_meFail);

// entityStrategyPinataAnimalIdEscapeTick(strategy): a freed animal stops; the escape's interrupts are handled. The
// walk to the obstruction (3) goes on to the smash (8) as soon as the walk ends, back to the walk out (24) without a
// target. The smash (8): an interrupt makes the obstruction recoil (its hit state set) and starts the walk again (3);
// otherwise the smash ends in another walk while still trapped (3) or the cheer (24), or fails. The cheer (24) walks
// out (164) once the mind is done; the disappointment (40) has a tired animal wait to retry, else it breaks out (3)
// after a second scout or walks out to the scouted point (164); the scout (127) is disappointed (40) or fails; the walk
// out (164) frees the animal and offers 1235, failing without it; the give up (62) blocks Escape for 5 seconds.
void entityStrategyPinataAnimalIdEscapeTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* smashed = strategy->_smash.target;
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  meDetectAlreadyFreed(strategy, body, actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsEscaping);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateBreakOut:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0) {
        entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateSmash);
      }
      if (static_cast<avatar::avatarInst_s*>(strategy->_smash.target) == nullptr) {
        entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateCheer);
      }
      return;
    case kSubStateSmash:
      if (interrupted != 0) {
        if (smashed != nullptr) {
          pinatajuice::pinatajuiceInst_s* juice = JuiceOf(smashed);
          juice->projectileImpacts.successiveHits = 0;
          juice->projectileImpacts.timer = kHitSeconds;
          juice->impacts.successiveHits = 0;
          juice->impacts.timer = kHitScale;
        }
        entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateBreakOut);
        return;
      }
      if (entityStrategyPinataAnimalSmashTick(strategy, &result) == 0) {
        return;
      }
      if (result == 0) {
        entityStrategyPinataAnimalIdEscape_meFail(strategy);
        return;
      }
      entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, entityMindPinataAnimalTrappedForceCalculateIsTrapped(AnimalMind(actor)) != 0 ? kSubStateBreakOut : kSubStateCheer);
      return;
    case kSubStateCheer:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateWalkOut);
      }
      return;
    case kSubStateDisappointed:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (!IsRested(actor)) {
        meSetConditionsForRetry(strategy, body, mind, actor);
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
        return;
      }
      if (strategy->_escape.hasConsideredObstructions != 0) {
        entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateBreakOut);
        return;
      }
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 1);
      strategy->_escape.exitWp = strategy->_scout.destinationWp;
      strategy->_escape.isExitWpValid = 1;
      entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateWalkOut);
      return;
    case kSubStateStart:
      if (entityStrategyPinataAnimalScoutTick(strategy, &result) == 0) {
        return;
      }
      if (result == 0) {
        entityStrategyPinataAnimalIdEscape_meFail(strategy);
        return;
      }
      entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateDisappointed);
      return;
    case kSubStateWalkOut:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        return;
      }
      if (result == 0) {
        entityStrategyPinataAnimalIdEscape_meFail(strategy);
        return;
      }
      BodyFlags(body)[kFlagTrapped] = 0;
      if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdAfterEscape, &strategy->_selector) != 0) {
        return;
      }
      entityStrategyPinataAnimalIdEscape_meFail(strategy);
      return;
    case kSubStateGiveUp:
      entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdEscape, kRetryBlockTime);
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82452508, entityStrategyPinataAnimalIdEscapeTick);

// entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, subState): leaving the smash (8) releases its bundles
// (the opponent asked for and not used). The walk to the obstruction (3); the smash (8) fails when it cannot begin; the
// cheer (24) and disappointment (40); the give up (62) sets the animal's health to a quarter (event 6 in an overcrowded
// trap, else 5); the scout (127) around the escape destination (a second try marks the attempt), else the give up; the
// walk out (164) to its point (the destination the first time).
void entityStrategyPinataAnimalIdEscape_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->subState == static_cast<int32_t>(kSubStateSmash)) {
    ReleaseSmash(strategy, actor);
  }
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateBreakOut:
      StartBreakOut(strategy, actor, mind);
      return;
    case kSubStateSmash:
      if (entityStrategyPinataAnimalSmashBegin(strategy) == 0) {
        entityStrategyPinataAnimalIdEscape_meFail(strategy);
      }
      return;
    case kSubStateCheer:
      actor::actorMindGoalListClear(mind);
      AddTransitionThenStand(mind, kTransitionCheer);
      return;
    case kSubStateDisappointed:
      actor::actorMindGoalListClear(mind);
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    case kSubStateGiveUp:
      support::supportPinataMsg_Send_SetHealth(actor, kGiveUpHealth, AnimalMind(actor)->_trapped.isOvercrowded != 0 ? kHealthEventOvercrowded : kHealthEventTrapped, 0);
      return;
    case kSubStateStart: {
      const int32_t aggression = pinataactor::pinataactorStatsGetAggressionLevel(Actor(strategy));
      const auto attempts = static_cast<int32_t>(static_cast<const uint32_t*>(strategy->_table.aggressionScouts)[aggression]);
      SetUpScout(strategy, 0, attempts);
      if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
        return;
      }
      strategy->_escape.hasConsideredObstructions = 1;
      SetUpScout(strategy, 2, attempts);
      if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
        return;
      }
      entityStrategyPinataAnimalIdEscape_meSetSubState(strategy, kSubStateGiveUp);
      return;
    }
    case kSubStateWalkOut: {
      if (strategy->_escape.isExitWpValid == 0) {
        strategy->_escape.exitWp = strategy->_escape.scoutDestinationWp;
        strategy->_escape.isExitWpValid = 1;
      }
      entityStrategyPinataAnimalMoveContext_s move;
      DefaultMoveContext(&move, strategy);
      move.urgency = 1.0f;
      meMoveToPosition(&move, &strategy->_escape.exitWp);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82452A70, entityStrategyPinataAnimalIdEscape_meSetSubState);

}  // namespace detip::native::entity
