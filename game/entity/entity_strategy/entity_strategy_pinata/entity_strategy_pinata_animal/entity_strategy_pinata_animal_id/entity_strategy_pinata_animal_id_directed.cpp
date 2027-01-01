// entity_strategy_pinata_animal_id_directed, native: the Directed strategy: the animal carries out the command the
// player gave it.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <limits>

#include "core/native.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"
#include "game/obj/obj.h"
#include "game/scene/scene_partition_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "ml/ml_constants.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kFeelingDirected = 13;
constexpr uint32_t kInterruptNudge = 0x10000040;
constexpr int32_t kStrategyIdReactToDirection = 1083;
constexpr int32_t kStrategyIdCarry = 1141;   // the strategy an end of path may hand over to
constexpr int32_t kStrategyIdEatSpecial = 1104;
constexpr int32_t kStrategyIdAfterDirected = 1235;
constexpr float kDirectedTime = 240.0f;      // 0x82161464

// The sub states.
constexpr uint32_t kSubStateGo = 3;
constexpr uint32_t kSubStateCheer = 24;
constexpr uint32_t kSubStateInvestigate = 32;
constexpr uint32_t kSubStateDisappointed = 40;
constexpr uint32_t kSubStateInterrupted = 48;
constexpr uint32_t kSubStateWalkTo = 66;
constexpr uint32_t kSubStateStandQuick = 105;
constexpr uint32_t kSubStateTurn = 140;

// The commands (the current command's reason) that end a path differently.
constexpr uint32_t kCommandGo = 0;
constexpr uint32_t kCommandCheer = 2;
constexpr uint32_t kCommandEatSpecial = 4;
constexpr uint32_t kCommandFindSpecial = 5;
constexpr uint32_t kCommandInteract = 6;

constexpr uint32_t kBodyFlagCanWade = 1053;
constexpr uint32_t kBodyFlagEating = 1081;
constexpr uint32_t kBodyFlagInteracting = 1061;
constexpr uint32_t kBodyFlagSleepy = 1078;
constexpr uint32_t kBodyFlagBusy = 1161;
constexpr uint32_t kBodyFlagStarted = 1124;   // cleared as a command starts
constexpr uint32_t kHappyMeterEventSleepyHelper = 67;
constexpr int32_t kHappyMeterUnhappy = 1;
constexpr uint32_t kMsgDirectedHere = 576;    // told to the target the animal walks up to
constexpr int32_t kDefIdActor = 5;
constexpr uint32_t kJuiceFlagCanFly = 0x2;    // the juice's runtime flags: the animal can fly
constexpr uint32_t kMaskSpecialSources = 128;
constexpr int32_t kTypeSpecial = 9;
constexpr uint32_t kRegionSearched = 3;

constexpr float kCheerReach = 1.1f;            // 0x8212E10C
constexpr float kSearchSeconds = 4.0f;         // 0x8216118C
constexpr float kFaceSeconds = 30.0f;          // 0x820E74F4
constexpr float kNearSpecial = 30.0f;          // 0x820E74F4
constexpr float kMessageSeconds = 10.0f;       // 0x8210A9F4
constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ull);      // 0x821612B0
constexpr float kFacingTolerance = std::bit_cast<float>(0x3EB2B8C2u);        // 0x82161A4C
constexpr float kNoRadius = std::numeric_limits<float>::max();               // 0x82161304: FLT_MAX

// objMsg_e 576: told to the target the animal walks up to, with how long it takes.
struct entityMsgDirectedHere_s {
  obj::objMsg_s header;
  float seconds;  // +0x04
};

void meEndOfPath(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, actor::actorBodyInst_s* body, uint32_t reached);

// The current command's target, null when it is not set.
avatar::avatarInst_s* CurrentTarget(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_directed.current.isSet != 0 ? static_cast<avatar::avatarInst_s*>(strategy->_directed.current.target) : nullptr;
}

// The current command's way point (entityStrategyPinataAnimalDirectedGetWp).
ml::mlVec GetWp(entityStrategyPinataAnimalInst_s* strategy) {
  ml::mlVec wp;
  entityStrategyPinataAnimalDirectedGetWp(strategy, &wp);
  return wp;
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, uint32_t subState) {
  entityStrategyPinataAnimalIdDirected_meSetSubState(strategy, actor, body, subState);
}

// meTidyUp(strategy): reluctant surfaces avoided again, and the directed feeling (13) cleared while the body has it.
void meTidyUp(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (mind->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 0);
  }
  if (reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[kFeelingFlagByte13] != 0) {
    entityBodyPinataAnimalFeelingsClear(reinterpret_cast<entityBodyPinataAnimalInst_s*>(body), &AnimalBody(actor)->_feelings, kFeelingDirected, 0);
  }
}
DETIP_NATIVE(sub_8244CC08, meTidyUp);

// The command is over: the strategy tidies up and the animal picks something else.
void Finish(entityStrategyPinataAnimalInst_s* strategy) {
  meTidyUp(strategy);
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}

// meGetUrgency(actor): how urgently a directed animal moves: 0.5 when heartbroken, else 1.5.
float meGetUrgency(avatar::avatarInst_s* actor) {
  return support::supportPinataMsg_Send_GetHeartbroken(actor) != 0 ? 0.5f : 1.5f;
}
DETIP_NATIVE(sub_8244DC98, meGetUrgency);

// The path callback entry i of the strategy's list.
const entityStrategyPinataAnimalDirectedPathCallback_s* PathCallback(const entityStrategyPinataAnimalInst_s* strategy, int32_t i) {
  const ds::dsList2_s& list = strategy->_directed.pathCallbacks;
  return reinterpret_cast<const entityStrategyPinataAnimalDirectedPathCallback_s*>(static_cast<const uint8_t*>(list.base) + static_cast<uint32_t>(list.blockSize) * static_cast<uint32_t>(i));
}

// meEndOfPathChangeStrategy(strategy): the first end of path callback that accepts the command's target hands over to
// its strategy (1141 at once when the actor is in a scene, else as the strategy to take once it is). 1 when one did,
// else 0.
int32_t meEndOfPathChangeStrategy(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* target = strategy->_now.target;
  const int32_t count = static_cast<int32_t>(static_cast<uint32_t>(strategy->_directed.pathCallbacks.listSize));
  avatar::avatarInst_s* actor = Actor(strategy);
  if (target == nullptr) {
    return 0;
  }
  for (int32_t i = 0; i < count; ++i) {
    const entityStrategyPinataAnimalPathCallbackFunc callback = PathCallback(strategy, i)->endOfPath;
    const int32_t id = PathCallback(strategy, i)->strategyId;
    if (callback != nullptr && callback(strategy, actor, target, id) != 0) {
      if (id == kStrategyIdCarry) {
        if (Actor(strategy)->scene != nullptr) {
          actor::actorStrategyInstSetStrategyId(&strategy->_strategy, static_cast<uint32_t>(kStrategyIdCarry));
        } else {
          strategy->_strategy.initialStrategyId = static_cast<uint32_t>(kStrategyIdCarry);
        }
      }
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8244DB00, meEndOfPathChangeStrategy);

// meStartOfPathChangeStrategy(strategy): the first start of path callback that accepts the command's target decides:
// 1 unless the running strategy is 1083. 0 when none does.
int32_t meStartOfPathChangeStrategy(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* target = strategy->_now.target;
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t count = static_cast<int32_t>(static_cast<uint32_t>(strategy->_directed.pathCallbacks.listSize));
  if (target == nullptr) {
    return 0;
  }
  for (int32_t i = 0; i < count; ++i) {
    const entityStrategyPinataAnimalPathCallbackFunc callback = PathCallback(strategy, i)->startOfPath;
    const int32_t id = PathCallback(strategy, i)->strategyId;
    if (callback != nullptr && callback(strategy, actor, target, id) != 0) {
      return static_cast<int32_t>(strategy->_strategy.strategyId) != kStrategyIdReactToDirection ? 1 : 0;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8244DBE0, meStartOfPathChangeStrategy);

// The move context of a directed walk: walk or run (3) with urgency 1 (the caller sets its own), clipping allowed.
entityStrategyPinataAnimalMoveContext_s* FillDirectedMove(entityStrategyPinataAnimalMoveContext_s* move, entityStrategyPinataAnimalInst_s* strategy) {
  WalkContext(move, strategy);
  move->moveMask = 3;
  return move;
}

// The cheer or disappointment at the end of a path: the animal faces the way point unless it is within its reach (the
// body's smallest turning radius by 1.1 plus 2, by its size, at least 2), then plays the transition.
void ReactAtWayPoint(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, actor::actorMindInst_s* mind, const char* transition) {
  const float smallestRadius = reinterpret_cast<entityBodyPinataInst_s*>(body)->_turningCircle.smallestRadius;
  const float scaled = (smallestRadius * kCheerReach + 2.0f) * body->actor->scale.z;
  const float reach = std::max(2.0f, scaled);
  const ml::mlVec wp = GetWp(strategy);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  const ml::mlVec delta = wp - pos;
  if (LengthSq(delta) > reach * reach) {
    support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &wp, 0);
  }
  AddTransitionGoal(mind, transition);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}

// The walk of sub state 3: to the target (an actor by entityStrategyPinataAnimalMoveToActorX, told the animal comes;
// any other avatar by entityStrategyPinataAnimalMoveToAvatarX), or without one to the way point adjusted for the
// actor. A walk to a target whose start of path callback takes over is left to it.
void StartGo(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body) {
  actor::actorBodyInst_s* actorBody = ActorBody(actor);
  avatar::avatarInst_s* target = strategy->_now.target;
  uint32_t kind;
  if (BodyFlag(actorBody, kBodyFlagInGarden) != 0) {
    kind = 3;
  } else {
    kind = (BodyFlag(actorBody, kBodyFlagAtGardenEdge) != 0 ? 1u : 0u) + 1;
  }
  const uint32_t notInGarden = kind != 3 ? 1u : 0u;
  entityStrategyPinataAnimalMoveContext_s move;
  ml::mlVec pos;
  if (target == nullptr) {
    pos = GetWp(strategy);
    support::supportPinataAStarNodeAdjustWpForActor(&pos, actor, 0);
    FillDirectedMove(&move, strategy);
    const float urgency = meGetUrgency(actor);
    move.urgency = urgency;
    move.isWillingToCrossBoundaries = notInGarden;
    move.isPlayerDirected = 1;
    move.obeyNoFlyPeriod = 0;
    const uint32_t started = strategy->_directed.isSecondAttempt;
    if (started != 0) {
      move.moveCloseWhenFail = 1;
    }
    meMoveToPosition(&move, &pos);
    return;
  }
  avatar::avatarPosGet(actor, &pos);
  avatar::avatarPosGet(target, &pos);
  if (meStartOfPathChangeStrategy(strategy) != 0) {
    return;
  }
  if (obj::objInstIsDerivedFrom(actor::AsObj(target), kDefIdActor) != 0) {
    FillDirectedMove(&move, strategy);
    const float urgency = meGetUrgency(actor);
    const uint8_t wades = BodyFlag(body, kBodyFlagCanWade);
    move.urgency = urgency;
    move.isWillingToCrossBoundaries = notInGarden;
    move.isPlayerDirected = 1;
    move.allowClipping = 0;
    move.obeyNoFlyPeriod = 0;
    if (wades != 0) {
      move.forceGardenRegion = 3;
    }
    if (strategy->_directed.isSecondAttempt != 0) {
      move.moveCloseWhenFail = 1;
    }
    entityMsgDirectedHere_s msg{};
    obj::objMsgInit(&msg.header, kMsgDirectedHere);
    msg.seconds = kMessageSeconds;
    actor::SendMsg(target, &msg.header);
    entityStrategyPinataAnimalMoveToActorX(&move, target);
    return;
  }
  FillDirectedMove(&move, strategy);
  const float urgency = meGetUrgency(actor);
  move.urgency = urgency;
  move.isPlayerDirected = 1;
  move.allowClipping = 0;
  move.obeyNoFlyPeriod = 0;
  move.isWillingToCrossBoundaries = notInGarden;
  if (support::supportPinataTagGetNumberOfLamps(Tag(target)) != 0) {
    move.useFrontPosition = 1;
  }
  if (strategy->_directed.isSecondAttempt != 0) {
    move.moveCloseWhenFail = 1;
  }
  entityStrategyPinataAnimalMoveToAvatarX(&move, target);
}

// The walk of sub state 66: with a target, to a safe spot in front of it (twice the animal's size off), leaving it to
// a start of path callback that takes over and going on to 3 when there is no spot or the spot is the exclusive one;
// without a target straight to the way point. Retail quirk: without a target only the urgency and a few fields of the
// move context are set, the rest being what the original's frame held; here the rest is the directed walk's.
void StartWalkTo(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body) {
  avatar::avatarInst_s* target = strategy->_now.target;
  ml::mlVec pos;
  entityStrategyPinataAnimalMoveContext_s move;
  FillDirectedMove(&move, strategy);
  if (target == nullptr) {
    pos = GetWp(strategy);
  } else {
    if (meStartOfPathChangeStrategy(strategy) != 0) {
      return;
    }
    const float reach = BodySize(ActorBody(Actor(strategy))) * 2.0f;
    uint32_t closer = 0;
    const int32_t found = support::supportPinataActorStrategyDestinationGetSafeFrontApproachPosition(strategy, &pos, target, 1, 0, &closer, reach);
    if (closer != 0 || found == 0) {
      SetSubState(strategy, actor, body, kSubStateGo);
      return;
    }
    move.makeDestinationSafe = 0;
  }
  const float urgency = meGetUrgency(actor);
  move.urgency = urgency;
  move.isPlayerDirected = 1;
  move.allowClipping = 0;
  move.obeyNoFlyPeriod = 0;
  move.ignoreCloseEnoughCheck = 1;
  meMoveToPosition(&move, &pos);
}

// meEndOfPath(strategy, actor, mind, body, reached): an unreached way point gives up the start (32, a pest alerting)
// after a first try, else retries once crossing reluctant surfaces. A reached one ends the command by its kind: a plain
// go finishes, a cheer cheers (24), a special food source within 30 of the way point is eaten (4, the nearest one tried
// with 1104), an interaction hands over to an end of path callback; anything else is a disappointment (40).
void meEndOfPath(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, actor::actorBodyInst_s* body, uint32_t reached) {
  auto* animalMind = reinterpret_cast<entityMindPinataAnimalInst_s*>(mind);
  if (reached == 0) {
    if (strategy->_directed.isSecondAttempt != 0) {
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(animalMind, 0);
      strategy->_directed.wasTargetReached = 0;
      SetSubState(strategy, actor, body, kSubStateInvestigate);
      if (TagClass(actor) == 2) {
        support::meSendAlert(actor, stats::statsActorMovementGetAnimAid2);
      }
      return;
    }
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(animalMind, 1);
    strategy->_directed.isSecondAttempt = 1;
    entityStrategyPinataAnimalIdDirected_meStart(strategy);
    return;
  }
  const uint32_t command = static_cast<uint32_t>(strategy->_directed.current.reason);
  if (command > kCommandInteract) {
    return;
  }
  switch (command) {
    case kCommandGo:
      Finish(strategy);
      return;
    case kCommandCheer:
      SetSubState(strategy, actor, body, kSubStateCheer);
      return;
    case kCommandFindSpecial: {
      const int32_t rejectAnswer = (BodyFlag(body, kBodyFlagCanWade) == 0 && BodyFlag(actor, kBodyFlagInGarden) == 0) ? 1 : 0;
      const ml::mlVec wp = GetWp(strategy);
      float distance = 0.0f;
      scene::scenePinataFoodSource_s* found = scene::scenePinataFoodSourceSearchFindClosestSimpleByType(actor->scene, &wp, &distance, static_cast<uint32_t>(kTypeSpecial), kRegionSearched, rejectAnswer == 0 ? 1 : 0, rejectAnswer);
      if (TagClass(actor) != 0 || found == nullptr) {
        break;
      }
      if (!(distance < kNearSpecial)) {
        break;
      }
      strategy->_directed.current.reason = static_cast<int32_t>(kCommandEatSpecial);
      meEndOfPath(strategy, actor, mind, body, reached);
      return;
    }
    case kCommandEatSpecial: {
      const int32_t rejectAnswer = (BodyFlag(body, kBodyFlagCanWade) == 0 && BodyFlag(actor, kBodyFlagInGarden) == 0) ? 1 : 0;
      const uint8_t wasEating = BodyFlag(body, kBodyFlagEating);
      const ml::mlVec wp = GetWp(strategy);
      // The partition search of meCheckTypeCallback inlined: a special source (type 9) in region 3, which the region
      // test answers as asked.
      scene::scenePinataFoodSourceSearch_s search{};
      search.rejectAnswer = rejectAnswer;
      search.region = kRegionSearched;
      search.exclusive = rejectAnswer == 0 ? 1 : 0;
      search.type = kTypeSpecial;
      scene::scenePartitionInst_s* entry = scene::scenePartitionFindClosest(app::appSceneGetPartitionCubeWorkspace(actor->scene), &wp, 0, kMaskSpecialSources, scene::meCheckTypeCallback, &search, kNoRadius);
      if (entry == nullptr || entry->object == nullptr) {
        return;
      }
      auto* source = static_cast<scene::scenePinataFoodSource_s*>(static_cast<void*>(entry->object));
      BodyFlag(body, kBodyFlagEating) = 1;
      strategy->_selectorTryToDoTargets.foodSource = source;
      entityStrategyPinataAnimalIgnoreBlockTimeNextTryToDo() = 1;
      const int32_t tried = entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdEatSpecial, &strategy->_selector);
      strategy->_selectorTryToDoTargets.foodSource = nullptr;
      BodyFlag(body, kBodyFlagEating) = wasEating != 0 ? 1 : 0;
      if (tried != 0) {
        return;
      }
      break;
    }
    case kCommandInteract: {
      avatar::avatarInst_s* target = strategy->_now.target;
      if (target == nullptr) {
        break;
      }
      if (TagClass(target) == 0) {
        BodyFlag(target, kBodyFlagInteracting) = 0;
      }
      if (support::supportPinataMsg_Send_IsAvailableForInteraction(strategy->_now.target) != 0 && meEndOfPathChangeStrategy(strategy) != 0) {
        return;
      }
      break;
    }
    default:
      break;
  }
  SetSubState(strategy, actor, body, kSubStateDisappointed);
}
DETIP_NATIVE(sub_8244D7D8, meEndOfPath);

// Goals put at the head of the mind's list with their names: the wait until standing, and a state transition.
void AddToHeadWaitForStanding(actor::actorMindInst_s* mind) {
  auto* wait = GoalAs<actor::actorMindGoal_WaitForFlag_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_WaitForFlag));
  CopyName(wait->extra.flag, kGoalFlagSize, kBodyFlagIsStanding);
  wait->extra.value = 1;
}

void AddToHeadTransition(actor::actorMindInst_s* mind, const char* transition) {
  auto* goal = GoalAs<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_GoToStateUsingButtons));
  CopyName(goal->extra.transitionDb, kGoalTransitionSize, transition);
}

}  // namespace

// entityStrategyPinataAnimalIdDirectedCanDo(strategy): 1 with a wanted command the actor is available for: always for
// commands 1 and 2, else when it is rested or in the garden. Else 0.
float entityStrategyPinataAnimalIdDirectedCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (strategy->_directed.wanted.isSet == 0 || support::supportPinataMsg_Send_IsAvailableForCursorInteraction(actor) == 0) {
    return 0.0f;
  }
  const int32_t id = strategy->_directed.current.reason;
  if (id > 0 && id <= 2) {
    return 1.0f;
  }
  if (IsRested(actor)) {
    return 1.0f;
  }
  return BodyFlag(actor, kBodyFlagInGarden) != 0 ? 1.0f : 0.0f;  // 0x8215C734, 0x8215C724
}
DETIP_NATIVE(sub_8244C410, entityStrategyPinataAnimalIdDirectedCanDo);

// entityStrategyPinataAnimalIdDirectedInit(strategy): the command is carried out: the actor's path search keeps no
// history, a nudge handled, a quick stand goal, the command accepted and its target noted; a hired helper that is
// sleepy is first disappointed and unhappy about it (67). 240 seconds on the timer, then the command starts.
void entityStrategyPinataAnimalIdDirectedInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->_directed.wasTargetReached = 1;
  strategy->_directed.isSecondAttempt = 0;
  scene::scenePathObject_s* pathObject = actor->_pathObject.pathObject;
  if (pathObject != nullptr) {
    scene::scenePathObjectGetAStarInstance(pathObject)->disableHistory = 1;
  }
  entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptNudge);
  actorMindGoalAdd(ActorMind(Actor(strategy)), actor::actorMindGoalId_GetStandingQuick);
  entityStrategyPinataAnimalDirectedAccept(strategy);
  strategy->_now.when = 1;
  strategy->_now.target = CurrentTarget(strategy);
  if (support::supportPinataTagIsHiredHelp(Tag(actor)) != 0) {
    actor::actorBodyInst_s* body = ActorBody(actor);
    actor::actorMindInst_s* mind = ActorMind(actor);
    if (BodyFlag(body, kBodyFlagSleepy) != 0) {
      BodyFlag(body, kBodyFlagBusy) = 1;
      AddToHeadWaitForStanding(mind);
      AddToHeadTransition(mind, kTransitionDisappoint);
      entityBodyPinataAddHappyMeterEvent(reinterpret_cast<entityBodyPinataInst_s*>(body), &AnimalBody(actor)->pinataBody._happyMeter, kHappyMeterEventSleepyHelper, 32000);
    }
  }
  strategy->idTimer = kDirectedTime;
  entityStrategyPinataAnimalIdDirected_meStart(strategy);
}
DETIP_NATIVE(sub_8244C4C8, entityStrategyPinataAnimalIdDirectedInit);

// entityStrategyPinataAnimalIdDirectedRelease(strategy): a command not carried out is kept to be given again; one
// carried out empties the current command. The strategy tidies up and the actor's path search keeps its history again.
void entityStrategyPinataAnimalIdDirectedRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t active = strategy->_directed.wasTargetReached;
  strategy->subState = 0;
  if (active == 0) {
    entityStrategyPinataAnimalDirectedCompletedTryReissueAsPending(strategy);
  } else if (strategy->_directed.current.isSet != 0) {
    // The command emptied in the original's store order.
    entityStrategyPinataAnimalDirectedCommand_s& command = strategy->_directed.current;
    command.isSet = 0;
    command.target = nullptr;
    command.reason = 0;
    command.wp = {};
    command.pendingCount = 0;
    command.expireTimer = 0.0f;
  }
  meTidyUp(strategy);
  scene::scenePathObject_s* pathObject = actor->_pathObject.pathObject;
  if (pathObject != nullptr) {
    scene::scenePathObjectGetAStarInstance(pathObject)->disableHistory = 0;
  }
}
DETIP_NATIVE(sub_8244C620, entityStrategyPinataAnimalIdDirectedRelease);

// entityStrategyPinataAnimalIdDirectedExitInterrupted(strategy): the animal stands quickly; the command is no longer
// carried out (sub state 48).
void entityStrategyPinataAnimalIdDirectedExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  support::supportPinataActorStrategyStandQuick(strategy);
  strategy->_directed.wasTargetReached = 0;
  strategy->subState = static_cast<int32_t>(kSubStateInterrupted);
}
DETIP_NATIVE(sub_8244CBC8, entityStrategyPinataAnimalIdDirectedExitInterrupted);

// entityStrategyPinataAnimalIdDirected_meStart(strategy): the body's +1124 flag cleared; the command starts in sub
// state 3, or 66 for an animal that cannot fly sent to a target that is not an actor (class 5).
void entityStrategyPinataAnimalIdDirected_meStart(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* target = CurrentTarget(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  BodyFlag(body, kBodyFlagStarted) = 0;
  uint32_t subState = kSubStateGo;
  if (target != nullptr && obj::objInstIsDerivedFrom(actor::AsObj(target), kDefIdActor) == 0 && (JuiceOf(actor)->runtime.hasFlagsTo & kJuiceFlagCanFly) == 0) {
    subState = kSubStateWalkTo;
  }
  entityStrategyPinataAnimalIdDirected_meSetSubState(strategy, actor, body, subState);
}
DETIP_NATIVE(sub_8244D738, entityStrategyPinataAnimalIdDirected_meStart);

// entityStrategyPinataAnimalIdDirectedTick(strategy): the command's timer (240 seconds) ends it when it runs out; the
// animal keeps looking at the target. On the way (3) it reaches the way point: facing it within the tolerance, or in
// the garden, the path ends (meEndOfPath), else it turns (140); a failed walk ends the path unreached. The walk to
// (66) goes on to 3, the turn (140) goes on once the mind is done; the cheer, disappointment and stand (24, 40, 48)
// and the investigation (32, which tries 1235 first) finish the command once the mind is done.
void entityStrategyPinataAnimalIdDirectedTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (TimerRunning(strategy->idTimer)) {
    if (CountDown(strategy->idTimer, actor->_timer.secs)) {
      strategy->_directed.wasTargetReached = 0;
      Finish(strategy);
      return;
    }
  }
  if (strategy->_now.target != nullptr) {
    auto* lookBody = reinterpret_cast<entityBodyPinataInst_s*>(ActorBody(Actor(strategy)));
    entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, strategy->_now.target);
    avatar::avatarInst_s* target = strategy->_now.target;
    *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsList2Insert(&lookBody->_deflect.anticipatedContacts)) = target;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateGo: {
      uint32_t result = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        if (result != 0) {
          return;
        }
        if (strategy->_directed.isSecondAttempt != 0) {
          strategy->_directed.wasTargetReached = 0;
        }
        meEndOfPath(strategy, actor, mind, body, 0);
        return;
      }
      const uint32_t reached = result;
      if (reached == 0) {
        if (strategy->_directed.isSecondAttempt != 0) {
          strategy->_directed.wasTargetReached = 0;
        }
        meEndOfPath(strategy, actor, mind, body, 0);
        return;
      }
      ml::mlVec wp;
      avatar::avatarInst_s* target = CurrentTarget(strategy);
      if (target != nullptr) {
        avatar::avatarPosGet(target, &wp);
      } else {
        wp = GetWp(strategy);
      }
      if (BodyFlag(ActorBody(actor), kBodyFlagInGarden) == 0) {
        ml::mlVec pos;
        avatar::avatarPosGet(actor, &pos);
        float yaw = 0.0f;
        ml::mlVecGetYawTo(&pos, &wp, &yaw);
        ml::mlRot_s pyr;
        avatar::avatarRotGetPYR(actor, &pyr);
        const float turns = (yaw - pyr.y) * ml::kInverseTwoPi;
        const float wholeTurns = static_cast<float>(static_cast<double>(static_cast<int64_t>(turns)));
        const float turn = static_cast<float>((static_cast<double>(turns) - static_cast<double>(wholeTurns)) * kTwoPi);
        if (!(turn < kFacingTolerance)) {
          SetSubState(strategy, actor, body, kSubStateTurn);
          return;
        }
      }
      meEndOfPath(strategy, actor, mind, body, reached);
      return;
    }
    case kSubStateWalkTo: {
      uint32_t result = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0) {
        SetSubState(strategy, actor, body, kSubStateGo);
        return;
      }
      if (result != 0) {
        return;
      }
      strategy->_directed.wasTargetReached = 0;
      Finish(strategy);
      return;
    }
    case kSubStateTurn:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, actor, body, kSubStateGo);
      }
      return;
    case kSubStateInvestigate:
      if (!GoalListEmpty(mind) || entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdAfterDirected, &strategy->_selector) != 0) {
        return;
      }
      Finish(strategy);
      return;
    case kSubStateCheer:
    case kSubStateDisappointed:
    case kSubStateInterrupted:
      if (GoalListEmpty(mind)) {
        Finish(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8244C6B8, entityStrategyPinataAnimalIdDirectedTick);

// entityStrategyPinataAnimalIdDirected_meSetSubState(strategy, actor, body, subState): an animal whose happy meter is
// at its lowest, or an animal (tag class 0) merely unhappy, is disappointed (40) instead. The way there (3) and the
// walk to (66); the cheer (24) and disappointment (40) at the way point; the investigation (32): the animal faces the
// way point, its directed feeling set, and searches three times before it is disappointed; the quick stand (105); the
// turn (140) to the command's target, or its way point.
void entityStrategyPinataAnimalIdDirected_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, uint32_t subState) {
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState != kSubStateDisappointed) {
    const int32_t mode = entityBodyPinataHappyMeterGetMode(reinterpret_cast<entityBodyPinataInst_s*>(body));
    if (mode == 0 || (TagClass(actor) == 0 && mode == kHappyMeterUnhappy)) {
      SetSubState(strategy, actor, body, kSubStateDisappointed);
      return;
    }
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateGo:
      StartGo(strategy, actor, body);
      return;
    case kSubStateWalkTo:
      StartWalkTo(strategy, actor, body);
      return;
    case kSubStateCheer:
      ReactAtWayPoint(strategy, actor, body, mind, kTransitionCheer);
      return;
    case kSubStateDisappointed:
      ReactAtWayPoint(strategy, actor, body, mind, kTransitionDisappoint);
      return;
    case kSubStateInvestigate: {
      const ml::mlVec wp = GetWp(strategy);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &wp, 0);
      entityBodyPinataAnimalFeelingsSet(reinterpret_cast<entityBodyPinataAnimalInst_s*>(body), &reinterpret_cast<entityBodyPinataAnimalInst_s*>(body)->_feelings, kFeelingDirected, 0.0f, 0);
      for (int i = 0; i < 3; ++i) {
        AddTransitionGoal(mind, kTransitionInvestigate);
        AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
        AddWaitGoal(mind, 1.0f, kSearchSeconds);
      }
      AddTransitionGoal(mind, kTransitionDisappoint);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    }
    case kSubStateStandQuick:
      support::supportPinataActorStrategyStandQuick(strategy);
      return;
    case kSubStateTurn: {
      avatar::avatarInst_s* target = CurrentTarget(strategy);
      if (target != nullptr) {
        support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, target, kFaceSeconds);
        return;
      }
      const ml::mlVec wp = GetWp(strategy);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &wp, 0);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8244CC80, entityStrategyPinataAnimalIdDirected_meSetSubState);

}  // namespace detip::native::entity
