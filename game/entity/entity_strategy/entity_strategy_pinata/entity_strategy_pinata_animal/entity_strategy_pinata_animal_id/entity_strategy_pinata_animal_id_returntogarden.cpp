// entity_strategy_pinata_animal_id_returntogarden, native: the strategy where an animal outside the garden finds its
// way back into it (stage 1 game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_returntogarden.cpp).

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/scene/scene_region_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/tags/tags.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The pinata body's flag bytes this strategy reads (pinataactorBodyInst_s.flags, by their guest offset less 1040).
constexpr uint32_t kFlagResident = 13;      // +1053
constexpr uint32_t kFlagTired = 80;         // +1120
constexpr uint32_t kFlagAwake = 99;         // +1139
constexpr uint32_t kFlagPestLeaving = 109;  // +1149

constexpr float kReturnTime = 30.0f;  // 0x820E74F4
constexpr int32_t kStateWalk = 3;
constexpr int32_t kStateReturn = 140;
constexpr int32_t kStateNoWayBack = 151;
constexpr uint32_t kInterrupts = 0x10000080;

// The urgency of the walk back: a random share of 0.3 over the base (0x82BF7BF8, a tunable in .data, 0.85 in retail).
constexpr float kUrgencySpread = 0.29999995f;  // 0x82161A50 (0x3E999998)
float sReturnUrgencyBase = 0.85f;              // 0x82BF7BF8

constexpr float kNoWayBackWaitMin = 2.0f;  // 0x820E6F80
constexpr float kNoWayBackWaitMax = 4.0f;  // 0x8216118C

uint8_t* Flags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

// No way back: the goals cleared, a wait of 2 to 4 seconds.
void AddNoWayBackWait(actor::actorMindInst_s* mind) {
  actor::actorMindGoalListClear(mind);
  AddWaitGoal(mind, kNoWayBackWaitMin, kNoWayBackWaitMax);
}

}  // namespace

// entityStrategyPinataAnimalIdReturnToGardenCanDo(strategy): 1 for a resident, a leaving pest (a sour species,
// tags::IsSour, with the body's flag 109 set) or a visitor away for a while, as long as it is not
// awake; else 0.
float entityStrategyPinataAnimalIdReturnToGardenCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const int32_t tag = actor->_pinata.tag;
  const uint8_t resident = Flags(body)[kFlagResident];
  const bool leavingPest = support::supportPinataTagClassify(tag) == 0 && tags::IsSour(tag) && Flags(body)[kFlagPestLeaving] != 0;
  const bool awayLong = resident == 0 && !(strategy->_exit.cameFromTrapTimer <= 0.0f);
  if (resident == 0 && !leavingPest && !awayLong) {
    return 0.0f;
  }
  return Flags(ActorBody(actor))[kFlagAwake] == 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8248BE10, entityStrategyPinataAnimalIdReturnToGardenCanDo);

// entityStrategyPinataAnimalIdReturnToGardenInit(strategy): the animal crosses reluctant surfaces, its return timer
// starts at 30 seconds unless it runs, and it turns to face the way back (or, with none, waits in state 151).
void entityStrategyPinataAnimalIdReturnToGardenInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(strategy), 1);
  if (!(strategy->_returnToGarden.timeout > 0.0f)) {
    strategy->_returnToGarden.timeout = kReturnTime;
  }
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = kStateReturn;
  ml::mlVec point;
  if (entityStrategyPinataAnimalIdRoamSubGarden_meFindSafePointNear(strategy, &point) == 0) {
    entityStrategyPinataAnimalIdReturnToGarden_meSetSubState(strategy, kStateNoWayBack);
    return;
  }
  strategy->_returnToGarden.destinationWp = point;
  actor::actorMindGoalListClear(mind);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &point, 0);
}
DETIP_NATIVE(sub_8248BED0, entityStrategyPinataAnimalIdReturnToGardenInit);

// entityStrategyPinataAnimalIdReturnToGardenRelease(strategy): the surface costs put back (reluctant surfaces avoided
// again, tired animals and others as they were) and, for an awake animal, the return timer stopped.
void entityStrategyPinataAnimalIdReturnToGardenRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityMindPinataAnimalInst_s* animalMind = AnimalMind(actor);
  if (animalMind->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(animalMind, 0);
    const uint32_t crossBoundary = entityMindPinataAnimalInstGetWillCrossBoundarySurface(EntityAnimalMindOf(mind));
    entityMindPinataAnimal_meAdjustSurfaceCosts(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), animalMind->willCrossReluctantSurfaces, crossBoundary, 0);
    avatar::avatarInst_s* mindActor = mind->actor;
    const uint32_t tagClass = mindActor->_pinata.tagClass;
    uint8_t tired = 1;
    if ((tagClass == 0 || tagClass == 2) && ActorBody(mindActor) != nullptr) {
      tired = Flags(ActorBody(mindActor))[kFlagTired];
    }
    entityMindPinataAnimal_meAdjustSurfaceCosts(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), animalMind->willCrossReluctantSurfaces, 0, tired == 0 ? 1 : 0);
  }
  if (Flags(ActorBody(actor))[kFlagAwake] != 0) {
    strategy->_returnToGarden.timeout = 0.0f;
  }
}
DETIP_NATIVE(sub_8248BF98, entityStrategyPinataAnimalIdReturnToGardenRelease);

// entityStrategyPinataAnimalIdReturnToGardenTick(strategy): when the return timer runs out the animal is warped to its
// return point and picks something else. Turning (140) or waiting (151) ends in the walk; the walk ends when the animal
// arrives, or in the garden, and an interrupt or a walk that failed out of the garden waits again.
void entityStrategyPinataAnimalIdReturnToGardenTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterrupts);
  // The original tests the timer's bits as a word, so a -0.0 timer still runs.
  uint32_t timerBits = 0;
  std::memcpy(&timerBits, &strategy->_returnToGarden.timeout, sizeof(timerBits));
  if (timerBits != 0) {
    const float left = strategy->_returnToGarden.timeout - actor->_timer.secs;
    const float timer = std::max(left, 0.0f);
    strategy->_returnToGarden.timeout = timer;
    if (timer == 0.0f) {
      support::supportPinataActorPosWarp(actor, &strategy->_returnToGarden.destinationWp);
      DoSomething(strategy);
      return;
    }
  }
  const int32_t state = strategy->subState;
  if (state == kStateReturn || state == kStateNoWayBack) {
    if (GoalListEmpty(mind)) {
      entityStrategyPinataAnimalIdReturnToGarden_meSetSubState(strategy, kStateWalk);
    }
    return;
  }
  if (state != kStateWalk) {
    return;
  }
  if (interrupted == 0) {
    uint32_t reached = 0;
    const int32_t ended = entityStrategyPinataAnimalMoveTickX(strategy, &reached);
    if (ended != 0 && reached != 0) {
      DoSomething(strategy);
      return;
    }
    if (ended == 0 && reached != 0) {
      return;
    }
    if (Flags(ActorBody(actor))[kFlagAwake] != 0) {
      DoSomething(strategy);
      return;
    }
  }
  actor::actorMindInst_s* waitMind = Mind(strategy);
  strategy->subState = kStateNoWayBack;
  AddNoWayBackWait(waitMind);
}
DETIP_NATIVE(sub_8248C058, entityStrategyPinataAnimalIdReturnToGardenTick);

// entityStrategyPinataAnimalIdReturnToGarden_meSetSubState(strategy, state): waiting waits 2 to 4 seconds; turning
// finds the way back and turns to it (none: wait); the walk goes back to the return point when the area there is
// clear for the animal (else a new way back, none: wait), crossing boundaries into the garden at a random urgency.
void entityStrategyPinataAnimalIdReturnToGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(state);
  ml::mlVec point;
  if (static_cast<int32_t>(state) == kStateNoWayBack) {
    AddNoWayBackWait(mind);
    return;
  }
  if (static_cast<int32_t>(state) == kStateReturn) {
    if (entityStrategyPinataAnimalIdRoamSubGarden_meFindSafePointNear(strategy, &point) == 0) {
      entityStrategyPinataAnimalIdReturnToGarden_meSetSubState(strategy, kStateNoWayBack);
      return;
    }
    strategy->_returnToGarden.destinationWp = point;
    actor::actorMindGoalListClear(mind);
    support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &point, 0);
    return;
  }
  if (static_cast<int32_t>(state) != kStateWalk) {
    return;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  ml::mlVec* returnPoint = &strategy->_returnToGarden.destinationWp;
  const float radius = body->actor->scale.z * body->radius;
  if (scene::sceneAStarIsPositionRadiusAllClear(app::appSceneGetAStarWorkspace(actor->scene), returnPoint, radius, &actor->_pathObject.pathObject->aStarInstance->surfaces) == 0) {
    if (entityStrategyPinataAnimalIdRoamSubGarden_meFindSafePointNear(strategy, &point) == 0) {
      entityStrategyPinataAnimalIdReturnToGarden_meSetSubState(strategy, kStateNoWayBack);
      return;
    }
    *returnPoint = point;
  }
  const float roll = actor::RandomUnit();
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.urgency = sReturnUrgencyBase + roll * kUrgencySpread;
  context.radiusThreshold = -1.0f;  // 0x820F5ABC
  context.isWillingToCrossBoundaries = 1;
  context.forceGardenRegion = 3;
  meMoveToPosition(&context, returnPoint);
}
DETIP_NATIVE(sub_8248C1A8, entityStrategyPinataAnimalIdReturnToGarden_meSetSubState);

}  // namespace detip::native::entity
