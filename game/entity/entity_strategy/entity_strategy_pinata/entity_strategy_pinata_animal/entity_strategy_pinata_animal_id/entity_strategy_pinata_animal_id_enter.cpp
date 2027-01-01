// entity_strategy_pinata_animal_id_enter, native: the Enter strategy: a visiting animal comes into the garden. The
// retail only EmergencyLanding strategy sits here, before it in link order (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_enter.cpp).

#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/ds/ds_pagelist.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id03.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id03.h"
#include "game/generator2/generator2.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/tags/ruffian_tags.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id03;

namespace {

// The sub states.
constexpr uint32_t kStateLand = 3;
constexpr uint32_t kStateClear = 91;
constexpr uint32_t kStateMoveIn = 47;
constexpr uint32_t kStateArrive = 134;
constexpr uint32_t kStateWait = 151;

constexpr int32_t kStrategyLandingDone = 1099;
constexpr int32_t kStrategyEnterHub = 1105;

// The character line a first visit of a species plays outside just for fun mode.
constexpr uint32_t kCharacterTable = 383;
constexpr uint32_t kCharacterLine = 120;

// A food source in the scene's partition (scenePinataFoodSource_s.flags).
constexpr uint32_t kFoodSourceInPartition = 0x00040000;

// The Enter's interrupts (two masks at 0x820E6EF0).
constexpr interruptMask_s kEnterInterrupts = {{0x1C0007E6u, 0x20000004u}};

constexpr float kWaitLeast = 4.0f;  // 0x8216118C
constexpr float kWaitMost = 6.0f;   // 0x821319B0

// The visit of a new species remembered by the generator (with the first visit's game event outside just for fun
// mode, and the host telling the other boxes), unless this is a sub garden.
void RememberVisit(avatar::avatarInst_s* actor, int32_t tag) {
  app::appScene_s* scene = actor->scene;
  if (support::supportSceneIsThisASubGardenScene(scene) != 0) {
    return;
  }
  generator2::generator2Generator_s* generator = app::appSceneGetGenerator(scene);
  if (generator2::generator2GeneratorGetSpeciesHasVisited(generator, tag) != 0) {
    return;
  }
  if (player::playerWorkspaceGetJustForFun() == 0) {
    game::gameEventSendCharacterFromTable(kCharacterTable, kCharacterLine, actor, nullptr, actor, 1);
  }
  generator2::generator2GeneratorSetAnimalHasVisited(generator, actor);
  if (live::liveSessionInstIsHosting(0) != 0) {
    game_event::gameEventNetSyncSendCharacterEvent(0xFFFFFFFFu, kCharacterTable, kCharacterLine, actor, nullptr, actor);
  }
}

// The wait at the end of the Enter: the goals cleared, the animal stands and waits 4 to 6 seconds (sub state 151 set).
void WaitInGarden(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = kStateWait;
  actor::actorMindGoalListClear(mind);
  AddGoal(ActorMind(actor), actor::actorMindGoalId_GetStanding);
  AddWaitGoal(mind, kWaitLeast, kWaitMost);
}

}  // namespace

// entityStrategyPinataAnimalIdEmergencyLandingInit(strategy): the animal crosses reluctant surfaces, 15 seconds on the
// timer, its goals cleared (sub state 91).
void entityStrategyPinataAnimalIdEmergencyLandingInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(Actor(strategy)), 1);
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->idTimer = 15.0f;  // 0x82109684
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(kStateClear);
  actor::actorMindGoalListClear(mind);
}
DETIP_NATIVE(sub_824517F0, entityStrategyPinataAnimalIdEmergencyLandingInit);

// entityStrategyPinataAnimalIdEmergencyLandingTick(strategy) (retail only): with the goals cleared the animal lands.
// Landing, the timer runs down: when it runs out strategy 1099 is tried (else something else is done), and before
// that the animal picks something else once it is down.
void entityStrategyPinataAnimalIdEmergencyLandingTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t state = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (state == static_cast<int32_t>(kStateLand)) {
    if (std::bit_cast<uint32_t>(strategy->idTimer) != 0) {
      const float left = strategy->idTimer - actor->_timer.secs;
      const float timer = -left >= 0.0f ? 0.0f : left;
      strategy->idTimer = timer;
      if (timer == 0.0f) {
        if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyLandingDone, &strategy->_selector) == 0) {
          entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
        }
        return;
      }
    }
    if (GoalListEmpty(mind)) {
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    }
  } else if (state == static_cast<int32_t>(kStateClear)) {
    if (GoalListEmpty(mind)) {
      entityStrategyPinataAnimalIdEmergencyLanding_meSetSubState(strategy, kStateLand);
    }
  }
}
DETIP_NATIVE(sub_82451848, entityStrategyPinataAnimalIdEmergencyLandingTick);

// entityStrategyPinataAnimalIdEmergencyLanding_meSetSubState(strategy, subState) (retail only, name proposed): the
// landing: the animal gets flying, lands at once and waits until it stands; sub state 91 clears the goals.
void entityStrategyPinataAnimalIdEmergencyLanding_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kStateLand) {
    GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
    AddGoal(mind, actor::actorMindGoalId_LandImmediately);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  } else if (subState == kStateClear) {
    actor::actorMindGoalListClear(mind);
  }
}
DETIP_NATIVE(sub_82451920, entityStrategyPinataAnimalIdEmergencyLanding_meSetSubState);

// entityStrategyPinataAnimalIdEnter_meDoSomething(strategy, body): the body's entering flag (+1046) cleared, the
// surface costs set back (reluctant ones avoided for a rested animal), and the animal does something else.
void entityStrategyPinataAnimalIdEnter_meDoSomething(entityStrategyPinataAnimalInst_s* strategy, actor::actorBodyInst_s* body) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  BodyFlags(body)[kFlagEntering] = 0;
  AdjustSurfaceCosts(mind, 0);
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}
DETIP_NATIVE(sub_82452108, entityStrategyPinataAnimalIdEnter_meDoSomething);

// entityStrategyPinataAnimalIdEnterInit(strategy): sub state 134, the body flagged entering (+1046); reluctant surfaces
// avoided and boundaries crossed (reluctant surfaces only by an animal that is not rested).
void entityStrategyPinataAnimalIdEnterInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  strategy->_enter.success = 0;
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
  strategy->subState = static_cast<int32_t>(kStateArrive);
  ActorBodyFlags(Actor(strategy))[kFlagEntering] = 1;
  AdjustSurfaceCosts(mind, 1);
}
DETIP_NATIVE(sub_824519D0, entityStrategyPinataAnimalIdEnterInit);

// entityStrategyPinataAnimalIdEnterRelease(strategy): boundaries no longer crossed, the sub state and the body's
// entering flag cleared; a first visit or a revisit in the active scene is announced, and the visit is tested for the
// ui. The animal stops crossing reluctant surfaces.
void entityStrategyPinataAnimalIdEnterRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  AdjustSurfaceCosts(mind, 0);
  strategy->subState = 0;
  BodyFlags(body)[kFlagEntering] = 0;
  if (ActorBodyFlags(actor)[kFlagFirstVisit] != 0 || static_cast<int32_t>(strategy->_enter.success) == 1) {
    if (static_cast<app::appScene_s*>(actor->scene) == pinataactor::ActiveScene()) {
      ui::uiGameAvatarNewVisit(actor);
    }
  }
  ui::uiGameAvatarNewVisitTest(actor);
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
}
DETIP_NATIVE(sub_82451A80, entityStrategyPinataAnimalIdEnterRelease);

// entityStrategyPinataAnimalIdEnterTick(strategy): the animal walks into the garden. A first visitor is given its wild
// abilities in a sub garden, remembered as visited (ruffians leave it to their control) and, unless the way points bring
// it in or an interrupt was handled, walks to its entry: when it gets there it is marked visited and enters by its way
// point hub (strategy 1105, offered the scene's food source on the hub's avatar), else it picks something to do. An
// animal that has been here before walks in and waits. Arrived, and when the wait is over, the move starts again.
void entityStrategyPinataAnimalIdEnterTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  garden::gardenMain_s* garden = pinataactor::PinataActorOf(actor)->juice.garden;
  const uint32_t bringing = *garden::gardenMainGetWayPointsBusy(garden);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t handled = entityStrategyPinataAnimalInterruptHandleMask(strategy, &kEnterInterrupts);
  ml::mlVec position;
  avatar::avatarPosGet(actor, &position);
  uint32_t result = std::bit_cast<uint32_t>(position.x);  // the move tick's result shares the position's slot
  const uint32_t state = static_cast<uint32_t>(strategy->subState);
  if (state == kStateWait) {
    if (handled == 0 && bringing == 0 && !GoalListEmpty(mind)) {
      return;
    }
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), AnimalMind(actor)->willCrossReluctantSurfaces == 0 ? 1u : 0u);
    entityStrategyPinataAnimalIdEnter_meSetSubState(strategy, kStateMoveIn);
    return;
  }
  if (state == kStateArrive) {
    entityStrategyPinataAnimalIdEnter_meSetSubState(strategy, kStateMoveIn);
    return;
  }
  if (state != kStateMoveIn) {
    return;
  }
  if (ActorBodyFlags(actor)[kFlagFirstVisit] == 0) {
    if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
      return;
    }
    if (handled == 0 && bringing == 0 && result == 0) {
      entityStrategyPinataAnimalIdEnter_meSetSubState(strategy, kStateMoveIn);
      return;
    }
    if (tags::IsRuffianTag(actor->_pinata.tag)) {
      scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
      return;
    }
    WaitInGarden(strategy);
    return;
  }
  strategy->_enter.success = 1;
  if (support::supportSceneIsThisASubGardenScene(actor->scene) != 0) {
    support::supportPinataAnimalSetWildAbilities(actor);
  }
  const int32_t tag = actor->_pinata.tag;
  if (tags::IsRuffianTag(tag)) {
    scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
    return;
  }
  RememberVisit(actor, tag);
  if (handled != 0 || bringing != 0) {
    garden::gardenWayPointsFinishedWithHub(pinataactor::PinataActorOf(actor)->juice.garden, actor->objectInstance._id.complete.id);
    support::supportPinataMsg_Send_SetVisited(actor);
    entityStrategyPinataAnimalIdEnter_meDoSomething(strategy, body);
    return;
  }
  if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
    return;
  }
  support::supportPinataMsg_Send_SetVisited(actor);
  const uint32_t hub = strategy->_visit.eatSweetUniqueId;
  if (hub == 0) {
    entityStrategyPinataAnimalIdEnter_meDoSomething(strategy, body);
    return;
  }
  app::appScene_s* scene = actor->scene;
  if (scene != nullptr) {
    ds::dsPageList_s* list = &app::appSceneGetPinataFoodSources(scene)->list;
    ds::dsPageListIter_s iterator{};
    iterator.unit = &list->memoryContainer.firstUnit;
    uint8_t* const current = list->memoryContainer.firstUnit.base;
    if (current != nullptr && current < static_cast<uint8_t*>(list->memoryContainer.firstUnit.top)) {
      iterator.data = current - list->blockSize;
      for (uint8_t* block = ds::dsPageListGetFirst(list, &iterator); block != nullptr; block = ds::dsPageListGetFirst(list, &iterator)) {
        auto* source = reinterpret_cast<scene::scenePinataFoodSource_s*>(block);
        avatar::avatarInst_s* onAvatar = source->avatar;
        if ((source->flags & kFoodSourceInPartition) != 0 && onAvatar->objectInstance._id.complete.id == hub) {
          BodyFlags(body)[kFlagEntering] = 0;
          strategy->_selectorTryToDoTargets.foodSource = source;
          const int32_t entered = entityStrategyPinataSelectorTryToDo(strategy, kStrategyEnterHub, &strategy->_selector);
          strategy->_selectorTryToDoTargets.foodSource = nullptr;
          if (entered == 0) {
            entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
          }
          break;
        }
      }
    }
  }
  strategy->_visit.eatSweetUniqueId = 0;
}
DETIP_NATIVE(sub_82451B70, entityStrategyPinataAnimalIdEnterTick);

// entityStrategyPinataAnimalIdEnter_meSetSubState(strategy, subState): moving in, boundaries are crossed (reluctant
// surfaces by an animal that is not rested) and the animal heads into the garden: a hungry one (tag class 2) to the
// closest safe point inside it, else to a random point as far out as it is now. When no move starts it waits, unless it
// crosses reluctant surfaces and is a ruffian, whose control then decides. The wait clears the goals, stands and waits
// 4 to 6 seconds.
void entityStrategyPinataAnimalIdEnter_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kStateMoveIn) {
    AdjustSurfaceCosts(mind, 1);
    const bool crossesReluctant = AnimalMind(actor)->willCrossReluctantSurfaces != 0;
    ml::mlVec pos;
    if (actor->_pinata.tagClass == 2 && entityStrategyPinataAnimalGardenGetClosestSafePointInsideGardenX(strategy, &pos) != 0 && entityStrategyPinataAnimalGardenMoveIntoGarden(strategy, &pos, 0) != 0) {
      return;
    }
    const uint32_t mayRoam = (JuiceOf(actor)->runtime.hasFlagsTo >> 1) & 1u;
    avatar::avatarPosGet(Actor(strategy), &pos);
    const float distance = Length(pos);
    if (entityStrategyPinataAnimalGardenMoveToRandomPoint(strategy, 0.0f, distance, 1, mayRoam) != 0) {
      return;
    }
    if (crossesReluctant && tags::IsRuffianTag(actor->_pinata.tag)) {
      scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
      return;
    }
    WaitInGarden(strategy);
    return;
  }
  if (subState == kStateWait) {
    actor::actorMindGoalListClear(mind);
    AddGoal(ActorMind(actor), actor::actorMindGoalId_GetStanding);
    AddWaitGoal(mind, kWaitLeast, kWaitMost);
  }
}
DETIP_NATIVE(sub_82451EE8, entityStrategyPinataAnimalIdEnter_meSetSubState);

}  // namespace detip::native::entity
