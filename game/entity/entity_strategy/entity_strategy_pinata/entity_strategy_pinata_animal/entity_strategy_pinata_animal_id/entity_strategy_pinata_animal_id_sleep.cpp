// entity_strategy_pinata_animal_id_sleep, native: the strategy where an animal goes to sleep (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_sleep.cpp).

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/avatar/avatar_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id10;

namespace {

constexpr int32_t kStateStart = 132;
constexpr int32_t kStateDone = 43;
constexpr int32_t kStateExitInterrupted = 48;
constexpr int32_t kStateBlocked = 56;       // blocks Sleep a while and picks something else
constexpr int32_t kStateSleepOnLand = 100;  // moved off the water: the wake up walk
constexpr int32_t kStateWake = 131;
constexpr int32_t kStateWoken = 134;
constexpr int32_t kStateStand = 160;

constexpr int32_t kStrategySleep = 1212;
constexpr int32_t kStrategyGoHome = 1108;
constexpr int32_t kStrategyInsideGarden = 1096;
constexpr int32_t kStrategyRequested = 1083;     // what the selector is asked to run next after one interrupt
constexpr uint32_t kGoingToBedA = 1185;          // strategies that already take the animal to bed
constexpr uint32_t kGoingToBedB = 1186;

// Body flag bytes.
constexpr uint32_t kBodyPerched = 1045;
constexpr uint32_t kBodyFlying = 1062;
constexpr uint32_t kBodyFrozen = 1064;
constexpr uint32_t kBodySleepy = 1078;
constexpr uint32_t kBodyAsleep = 1089;
constexpr uint32_t kBodyHelper = 1094;
constexpr uint32_t kBodyOnPath = 1096;
constexpr uint32_t kBodyDozing = 1124;
constexpr uint32_t kBodyDreaming = 1125;
constexpr uint32_t kBodyAwake = 1139;
constexpr uint32_t kBodySleepyB = 1159;
constexpr uint32_t kBodySleepyC = 1167;
constexpr uint32_t kBodyHasHome = 1190;

constexpr uint32_t kBodyStatePerching = 101;
constexpr uint32_t kHappyEventWokenUp = 21;
constexpr int32_t kHappyAmount = 32000;

constexpr uint32_t kKindPlain = 0;    // the tag classes the strategy tells apart
constexpr uint32_t kKindAnimal = 2;
constexpr int32_t kClassPest = 2;     // supportPinataTagClassify's class that goes home to sleep

// The tag a pest keeps sleeping as one (stage 1 names it Seedos, whose tag is 387 elsewhere) and the kind that may not
// sleep while the tutorial runs.
constexpr int32_t kTagSleepsOnPath = 401;
constexpr int32_t kTagNoSleepInTutorial = 383;

// The interrupts that wake the animal; the third also asks for strategy 1083.
constexpr uint32_t kInterruptA = 0x10001000u;
constexpr uint32_t kInterruptB = 0x10004000u;
constexpr uint32_t kInterruptRequestsStrategy = 0x10000040u;
constexpr uint32_t kInterruptD = 0x10000400u;

constexpr int32_t kLandModeFlyer = 4;  // the land target types: a flyer's, any other's
constexpr int32_t kLandModeOther = 7;
constexpr int32_t kFlyRegionAny = 3;

constexpr float kWaterHeight = std::bit_cast<float>(0xC03CCCCDu);  // 0x821611F0: -2.95
constexpr float kLandMin = 20.0f;       // 0x8215C718
constexpr float kLandMax = 30.0f;       // 0x820E74F4
constexpr float kLandTime = 60.0f;      // 0x821611C0
constexpr float kBlockTime = 5.0f;      // 0x820E6E90

constexpr int32_t kDefIdDiggableBackground = 23;  // the pinatabg class whose background carries the diggable ground
constexpr int32_t kSurfaceCorner = 128;           // the vertex coordinates of the surface's far corner

// A sleepy animal other than an animal of kind 2 is unhappy about being woken.
void WokenUpUnhappy(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (BodyFlag(body, kBodySleepy) != 0 && actor->_pinata.tagClass != kKindAnimal) {
    entityBodyPinataInst_s* pinataBody = EntityPinataBodyOf(body);
    entityBodyPinataAddHappyMeterEvent(pinataBody, &pinataBody->_happyMeter, kHappyEventWokenUp, kHappyAmount);
  }
}

}  // namespace

// entityStrategyPinataAnimalIdSleepCanDo(strategy): 1 for a sleepy animal (+1078, +1159 or +1167) that is awake, else
// 0. A kind 0 avatar also needs to be a sweet pest (when rested), to have no home to go to unless its body has one,
// and the body's +1125; an animal of kind 2 not already going to bed (1185, 1186), not on a path unless it is tag 401,
// and not of tag 383 during the tutorial.
float entityStrategyPinataAnimalIdSleepCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (BodyFlag(body, kBodySleepy) == 0 && BodyFlag(body, kBodySleepyB) == 0 && BodyFlag(body, kBodySleepyC) == 0) {
    return 0.0f;
  }
  bool can = BodyFlag(body, kBodyAwake) != 0;
  if (can && actor->_pinata.tagClass == kKindPlain) {
    if (body != nullptr && BodyFlag(body, 1120) == 0) {
      can = support::supportPinataTagIsPest(actor->_pinata.tag) != 0 && support::supportPinataMsg_Send_IsPestSour(actor) == 0;
    }
    if (can && BodyFlag(body, kBodyHasHome) == 0) {
      can = entityStrategyPinataAnimalHomeFindAnyHomeMeetingRequirements(actor) == 0;
    }
    can = can && BodyFlag(body, kBodyDreaming) != 0;
  }
  if (can && actor->_pinata.tagClass == kKindAnimal) {
    const uint32_t active = strategy->_strategy.strategyId;
    const int32_t tag = actor->_pinata.tag;
    if (active == kGoingToBedA || active == kGoingToBedB) {
      can = false;
    } else if (BodyFlag(body, kBodyHelper) != 0 && tag != kTagSleepsOnPath) {
      can = false;
    } else if (actor->_pinata.tag == kTagNoSleepInTutorial && player::playerInstGetTutorialFlag() != 0) {
      can = false;
    }
  }
  return can ? 1.0f : 0.0f;  // 0x8215C734, 0x8215C724
}
DETIP_NATIVE(sub_82496B38, entityStrategyPinataAnimalIdSleepCanDo);

// entityStrategyPinataAnimalIdSleepInit(strategy): the start state, the body not dozing or dreaming, no bed.
void entityStrategyPinataAnimalIdSleepInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorBodyInst_s* body = Body(strategy);
  entityStrategyPinataAnimalIdSleep_meSetSubState(strategy, kStateStart);
  BodyFlag(body, kBodyDozing) = 0;
  BodyFlag(body, kBodyDreaming) = 0;
  strategy->_sleepingGround.ignoreAvatar = nullptr;
}
DETIP_NATIVE(sub_82496C60, entityStrategyPinataAnimalIdSleepInit);

// entityStrategyPinataAnimalIdSleepRelease(strategy): done, and the body no longer asleep.
void entityStrategyPinataAnimalIdSleepRelease(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorBodyInst_s* body = Body(strategy);
  strategy->subState = kStateDone;
  BodyFlag(body, kBodyAsleep) = 0;
}
DETIP_NATIVE(sub_82496CB0, entityStrategyPinataAnimalIdSleepRelease);

// entityStrategyPinataAnimalIdSleepExitInterrupted(strategy): the animal stands up at once (sub state 48); a sleepy
// one other than an animal of kind 2 is unhappy about being woken.
void entityStrategyPinataAnimalIdSleepExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  support::supportPinataActorStrategyStandQuick(strategy);
  strategy->subState = kStateExitInterrupted;
  WokenUpUnhappy(strategy);
}
DETIP_NATIVE(sub_82497200, entityStrategyPinataAnimalIdSleepExitInterrupted);

// entityStrategyPinataAnimalIdSleepTick(strategy): a kind 0 avatar that is not awake picks something else. Four
// interrupts wake the animal (one also asks for strategy 1083). 132 sleeps: woken, or perching off its perch, it gets
// up (a perched one takes off and, unless the interrupt asked otherwise, lands again; 160) unhappy about it; asleep
// off the water when it must sleep on it, it walks (100); otherwise it stands once its sleepiness is gone. 100 walks
// for the parameters' time, then goes home or picks something else. 56 blocks Sleep for 5 seconds; 131 stands; 134
// and 160 pick something else.
void entityStrategyPinataAnimalIdSleepTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const int32_t a = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptA);
  const int32_t b = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptB);
  const int32_t requests = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptRequestsStrategy);
  const int32_t d = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptD);
  if (actor->_pinata.tagClass == kKindPlain && BodyFlag(ActorBody(actor), kBodyAwake) == 0) {
    DoSomething(strategy);
    return;
  }
  const bool interrupted = (d | requests | b | a) != 0;
  if (requests != 0) {
    strategy->_selector.priorityNextStrategy = kStrategyRequested;
  }
  switch (strategy->subState) {
    case kStateStart: {
      bool wake = interrupted;
      if (!wake && body->_state.id == kBodyStatePerching && entityStatePinataPerchCheckPerch(EntityPinataBodyOf(body)) == 0) {
        wake = true;
      }
      if (wake) {
        actor::actorMindGoalListClear(mind);
        if (BodyFlag(body, kBodyPerched) != 0) {
          AddTransitionGoal(mind, kTransitionPerchQuick);
          GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 1;
          if (requests == 0) {
            AddLandAnywhere(mind, kFlyRegionAny, kLandTime);
          }
        } else {
          AddTransitionGoal(mind, kTransitionStandQuick);
        }
        strategy->subState = kStateStand;
        WokenUpUnhappy(strategy);
        return;
      }
      if (strategy->_sleep.floating != 0 && meIsOnWater(actor, pinataactor::PinataActorOf(actor)->juice.garden) == 0) {
        entityStrategyPinataAnimalIdSleep_meSetSubState(strategy, kStateSleepOnLand);
        WokenUpUnhappy(strategy);
        return;
      }
      if (BodyFlag(body, kBodyFrozen) == 0 && (BodyFlag(body, kBodySleepy) != 0 || BodyFlag(body, kBodySleepyC) != 0)) {
        return;
      }
      entityStrategyPinataAnimalIdSleep_meSetSubState(strategy, kStateStand);
      return;
    }
    case kStateSleepOnLand: {
      // The original tests the timer's word, so a negative zero counts as running.
      if (std::bit_cast<uint32_t>(strategy->_sleep.disturbedTimer) != 0) {
        const float left = strategy->_sleep.disturbedTimer - actor->_timer.secs;
        strategy->_sleep.disturbedTimer = std::max(left, 0.0f);  // 0x8215C724
      }
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (strategy->_sleep.disturbedTimer > 0.0f) {
        AddTransitionGoal(mind, kTransitionInvestigate);
        AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
        return;
      }
      if (TryToDo(strategy, kStrategyGoHome) == 0) {
        DoSomething(strategy);
      }
      return;
    }
    case kStateBlocked:
      entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategySleep, kBlockTime);
      DoSomething(strategy);
      return;
    case kStateWake:
      entityStrategyPinataAnimalIdSleep_meSetSubState(strategy, kStateStand);
      return;
    case kStateWoken:
    case kStateStand:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82496CD0, entityStrategyPinataAnimalIdSleepTick);

// entityStrategyPinataAnimalIdSleep_meSetSubState(strategy, subState): 100 walks off the water for the parameters'
// time, investigating, then waits until it stands. 132 puts the body to sleep: a pest of class 2 (other than tag 401)
// first tries to go home or to its inside garden strategy (56 when neither runs); any other notes whether it is under
// water, lands (on a target of type 4 for a flyer, else 7) when flying and not perched, and plays the sleep
// transition (a perched one plays it twice, as the original adds it in both places). 160 gets up: onto its path (a
// climb goal), or a plain stand.
void entityStrategyPinataAnimalIdSleep_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorBodyInst_s* body = Body(strategy);
  avatar::avatarInst_s* actor = body->actor;
  actor::actorMindInst_s* mind = ActorMind(actor);
  const auto* params = reinterpret_cast<const SleepParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategySleep));
  strategy->subState = static_cast<int32_t>(state);
  const int32_t subState = static_cast<int32_t>(state);
  if (subState == kStateSleepOnLand) {
    strategy->_sleep.disturbedTimer = params->wakeTime;
    AddTransitionGoal(mind, kTransitionInvestigate);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
    return;
  }
  if (subState == kStateStart) {
    BodyFlag(body, kBodyAsleep) = 1;
    const int32_t tag = actor->_pinata.tag;
    if (support::supportPinataTagClassify(tag) == kClassPest && tag != kTagSleepsOnPath) {
      int32_t started;
      if (entityStrategyPinataAnimalHomeFindAnyHomeMeetingRequirements(actor) != 0) {
        strategy->_selectorTryToDoTargets.avatar = strategy->_goHome.anyHome;
        started = TryToDo(strategy, kStrategyGoHome);
        strategy->_selectorTryToDoTargets.avatar = nullptr;
      } else {
        started = TryToDo(strategy, kStrategyInsideGarden);
      }
      if (started == 0) {
        strategy->subState = kStateBlocked;
      }
      return;
    }
    strategy->_sleep.floating = body->_hit.water.isUnderWater;
    if (BodyFlag(body, kBodyFlying) != 0) {
      if (BodyFlag(body, kBodyPerched) != 0) {
        AddTransitionGoal(mind, kTransitionSleep);
      } else {
        const Ptr<ds::dsHandleUnit_s> noTarget = nullptr;
        const int32_t mode = stats::statsActorCommonGetCanFly(ActorStats(actor)) != 0 ? kLandModeFlyer : kLandModeOther;
        support::supportPinataActorMindGoalAdd_LandAtTargetX(mind, mode, &noTarget, 0, kFlyRegionAny, kLandMin, kLandMax, 0.0f);  // 0x8215C724
      }
    }
    AddTransitionGoal(mind, kTransitionSleep);
    return;
  }
  if (subState == kStateStand) {
    if (BodyFlag(body, kBodyOnPath) != 0) {
      AddTransitionGoal(mind, kTransitionPath);
      AddClimbAround(mind, 1, 1);
      return;
    }
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
  }
}
DETIP_NATIVE(sub_82497268, entityStrategyPinataAnimalIdSleep_meSetSubState);

// meIsOnWater(actor, garden): 1 when the actor stands inside the diggable ground of the garden's scene (the first
// background, of class 23) where the ground is below the water's height, else 0. Retail quirk: without such a
// background the original reads the surface at guest address 0; natively that answers 0.
int32_t meIsOnWater(avatar::avatarInst_s* actor, garden::gardenMain_s* garden) {
  const ml::mlVec pos = AvatarPos(actor);
  diggablesurface::diggablesurfaceInst_s* surface = nullptr;
  avatar::avatarInst_s* background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(garden));
  if (background != nullptr && static_cast<int32_t>(actor::AsObj(background)->defId) == kDefIdDiggableBackground) {
    surface = avatar::avatarInstGetDiggableSurface(background);
  }
  if (surface == nullptr) {
    return 0;
  }
  ml::mlVec low;
  ml::mlVec high;
  diggablesurface::diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, 0, 0, &low);
  diggablesurface::diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, kSurfaceCorner, kSurfaceCorner, &high);
  if (pos.x < low.x || !(pos.x < high.x) || pos.z < low.z || !(pos.z < high.z)) {
    return 0;
  }
  const float height = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, &pos);
  return height < kWaterHeight ? 1 : 0;
}
DETIP_NATIVE(sub_824974F8, meIsOnWater);

}  // namespace detip::native::entity
