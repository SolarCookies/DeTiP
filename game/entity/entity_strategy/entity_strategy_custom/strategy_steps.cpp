// custom strategies, native only: the steps of the programs (strategy_steps.h).

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_steps.h"

#include <algorithm>
#include <limits>

#include "game/actor/actor_mind.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_beside.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_conditions.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_flight.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_meal.h"
#include "game/entity/entity_strategy/entity_strategy_decl_move.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/support/support_pinata_actor.h"

namespace detip::native::entity::custom {

using namespace strategy;

namespace {

constexpr float kFaceSeconds = 2.0f;

// The body states of an animal that stands, on land and in water (support_pinata_actor_state.cpp), and the seconds an
// action has to go on for the animal to have played it.
constexpr uint32_t kStateStand = 106;
constexpr uint32_t kStateSwimStand = 48;
constexpr float kShortestAction = 0.2f;

// The exit status the mind keeps of a goal that failed.
constexpr uint32_t kGoalFailed = 5;

// Following: the ways to move (entityStrategyPinataAnimalMoveType_e), and when the animal goes on after the target: when that
// is so much further away than the closest it has stood to it, and it has stood that long.
constexpr uint32_t kWalkOrFly = 3;
constexpr float kFollowOnFrom = 1.5f;
constexpr float kLeastClosest = 1.0f;
constexpr float kShortestStand = 0.5f;

constexpr int32_t kMostFoods = 4;  // how many foods an animal that eats any goes for in one step

float RandomBetween(float least, float most) {
  return least + (most - least) * actor::RandomUnit();
}

Result PassedIf(bool passed) {
  return passed ? Result::kPassed : Result::kFailed;
}

Result StartWalk(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* const target = strategy->_now.target;
  if (target == nullptr) {
    return Result::kFailed;
  }
  // As the Eat strategy asks: a resident stays inside the garden on its way.
  const uint32_t stayInside = pinataactor::PinataBodyOf(Body(strategy))->flags[pinataactor::kFlagWantResident] != 0 ? 1 : 0;
  uint32_t started = 0;
  if (support::supportPinataActorStrategyMoveToFrontOfTarget(strategy, target, 1, 0, stayInside, &started) == 0) {
    return Result::kFailed;
  }
  return started != 0 ? Result::kWaiting : Result::kPassed;
}

// The animal stops what the program had it do.
void StopMoving(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalMoveAbort(strategy);
  actor::actorMindGoalListClear(Mind(strategy));
}

// The animal goes after the target, which may move on, until it is close to it.
Result StartPursuit(entityStrategyPinataAnimalInst_s* strategy, Run& run) {
  run.pursuing = true;
  if (strategy->_now.target == nullptr) {
    return Result::kFailed;
  }
  // As the game's own Follow asks: on foot or flying, and without a start at a run.
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.moveMask = kWalkOrFly;
  context.startMovingQuickly = 0;
  return entityStrategyPinataAnimalMoveToActorX(&context, strategy->_now.target) != 0 ? Result::kWaiting : Result::kFailed;
}

// Close to the target the animal stands until that has gone on some way, and so to the end of the step's time.
Result PollFollow(entityStrategyPinataAnimalInst_s* strategy, Run& run) {
  if (run.stepSeconds >= run.stepLength) {
    StopMoving(strategy);
    return Result::kPassed;
  }
  const float distance = avatar::avatarPosGetDistanceToAvatar(Actor(strategy), strategy->_now.target);
  if (!run.pursuing) {
    const bool goesOn = distance > run.closest * kFollowOnFrom && run.stepSeconds - run.arrivedAt >= kShortestStand;
    return goesOn ? StartPursuit(strategy, run) : Result::kWaiting;
  }
  uint32_t reached = 0;
  if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
    return Result::kWaiting;
  }
  run.pursuing = false;
  run.arrivedAt = run.stepSeconds;
  run.closest = run.closest > 0.0f ? std::min(run.closest, distance) : distance;
  run.closest = std::max(run.closest, kLeastClosest);
  return reached != 0 ? Result::kWaiting : Result::kFailed;
}

void EndMeal(entityStrategyPinataAnimalInst_s* strategy, Run& run) {
  if (run.eating) {
    run.eating = false;
    LeaveMeal(strategy);
  }
}

// Sets out for the target, or for the closest food. A food the animal could not have is remembered by the game for a while and
// passed over by its search, so with any food to choose from the next one is tried.
Result StartEating(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Step& step) {
  if (!step.anyFood && strategy->_now.target == nullptr) {
    return Result::kFailed;
  }
  const int32_t most = step.anyFood ? kMostFoods : 1;
  while (!run.eating && run.foodsTried < most) {
    ++run.foodsTried;
    run.eating = StartMeal(strategy, step.anyFood ? nullptr : strategy->_now.target.get());
  }
  return run.eating ? Result::kWaiting : Result::kFailed;
}

Result PollMeal(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Step& step) {
  const Meal meal = TickMeal(strategy);
  if (meal == Meal::kGoesOn) {
    return Result::kWaiting;
  }
  StopStep(strategy, run);
  return meal == Meal::kEaten ? Result::kPassed : StartEating(strategy, run, step);
}

// An action is reached first, then goes on until it ends by itself or its time is over; then the animal stands up. One
// the species has no animation for is reached too, but the body goes back to standing at once.
Result PollPlay(entityStrategyPinataAnimalInst_s* strategy, Run& run) {
  actor::actorMindInst_s* const mind = Mind(strategy);
  if (!GoalListEmpty(mind)) {
    return Result::kWaiting;
  }
  if (run.standingUp) {
    return Result::kPassed;
  }
  const uint32_t state = Body(strategy)->_state.id;
  if (run.actionState == 0) {
    if (mind->_goal.lastExitStatus == kGoalFailed || state == kStateStand || state == kStateSwimStand) {
      return Result::kFailed;
    }
    run.actionState = state;
    run.stepSeconds = 0.0f;
    return Result::kWaiting;
  }
  if (state != run.actionState) {
    return PassedIf(run.stepSeconds >= kShortestAction);
  }
  if (run.stepLength > 0.0f && run.stepSeconds >= run.stepLength) {
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    run.standingUp = true;
  }
  return Result::kWaiting;
}

}  // namespace

// The game's own search, so the first of two at the same distance is the same one in every run; between tags the first
// named wins.
avatar::avatarInst_s* FindTarget(const entityStrategyPinataAnimalInst_s* strategy, const Step& step) {
  constexpr scene::scenePinataSearchFlags_s kFlags = {0, scene::kSearchLocationGarden, scene::kSearchIgnoreShop};
  avatar::avatarInst_s* const actor = Actor(strategy);
  if (step.tagClass >= 0) {
    return scene::scenePinataSearchFindClosestInClassCustom(actor->scene, actor, nullptr, step.tagClass, 0, nullptr, &kFlags, nullptr, step.radius, nullptr);
  }
  avatar::avatarInst_s* closest = nullptr;
  float least = std::numeric_limits<float>::infinity();
  for (const int32_t tag : step.tags) {
    avatar::avatarInst_s* const found = scene::scenePinataSearchFindClosestPinataTagCustom(actor->scene, actor, nullptr, tag, 0, nullptr, &kFlags, nullptr, step.radius, nullptr);
    if (found == nullptr) {
      continue;
    }
    if (const float distance = avatar::avatarPosGetDistanceToAvatar(actor, found); distance < least) {
      closest = found;
      least = distance;
    }
  }
  return closest;
}

Result StartStep(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program) {
  const Step& step = program.steps[run.step];
  actor::actorMindInst_s* const mind = Mind(strategy);
  run.stepSeconds = 0.0f;
  run.stepLength = 0.0f;
  run.actionState = 0;
  run.standingUp = false;
  run.fellShort = false;
  mind->_goal.lastExitStatus = 0;
  switch (step.kind) {
    case StepKind::kFind:
      strategy->_now.target = FindTarget(strategy, step);
      return PassedIf(strategy->_now.target != nullptr);
    case StepKind::kBranch:
      return PassedIf(Passes(strategy, run.variables, step.condition));
    case StepKind::kWalk:
      return StartWalk(strategy);
    case StepKind::kFace:
      if (strategy->_now.target == nullptr) {
        return Result::kFailed;
      }
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_now.target, kFaceSeconds);
      return Result::kWaiting;
    case StepKind::kPlay:
      run.stepLength = step.timeMax > 0.0f ? RandomBetween(step.timeMin, step.timeMax) : 0.0f;
      AddTransitionGoal(mind, ActionName(step.action).c_str());
      return Result::kWaiting;
    case StepKind::kWait:
      run.stepLength = RandomBetween(step.timeMin, step.timeMax);
      return Result::kWaiting;
    case StepKind::kStand:
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return Result::kWaiting;
    case StepKind::kSet:
      run.variables[step.variable] = step.amount;
      return Result::kPassed;
    case StepKind::kAdd:
      run.variables[step.variable] += step.amount;
      return Result::kPassed;
    case StepKind::kEat:
      run.foodsTried = 0;
      return StartEating(strategy, run, step);
    case StepKind::kFollow:
      run.stepLength = RandomBetween(step.timeMin, step.timeMax);
      run.closest = 0.0f;
      return StartPursuit(strategy, run);
    case StepKind::kFly:
      return StartFlightTo(strategy, run, strategy->_now.target);
    case StepKind::kFlyAbout:
      run.stepLength = RandomBetween(step.timeMin, step.timeMax);
      return StartFlightAbout(strategy, run, run.stepLength);
    case StepKind::kLand:
      return StartLanding(strategy, run);
    case StepKind::kEffect:
    case StepKind::kSound:
    case StepKind::kSay:
      StartBeside(strategy, run, program, run.step);
      return Result::kPassed;
  }
  return Result::kFailed;
}

Result PollStep(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program) {
  const Step& step = program.steps[run.step];
  // The game takes a target away as its avatar goes (meAvatarRemoved).
  const bool onTarget = step.kind == StepKind::kWalk || step.kind == StepKind::kFace || step.kind == StepKind::kFollow;
  if (onTarget && strategy->_now.target == nullptr) {
    StopMoving(strategy);
    return Result::kFailed;
  }
  switch (step.kind) {
    case StepKind::kWalk: {
      uint32_t reached = 0;
      const int32_t ended = entityStrategyPinataAnimalMoveTickX(strategy, &reached);
      return ended == 0 ? Result::kWaiting : PassedIf(reached != 0);
    }
    case StepKind::kPlay:
      return PollPlay(strategy, run);
    case StepKind::kWait:
      return run.stepSeconds < run.stepLength ? Result::kWaiting : Result::kPassed;
    case StepKind::kFace:
      return GoalListEmpty(Mind(strategy)) ? Result::kPassed : Result::kWaiting;
    case StepKind::kStand:
      return GoalListEmpty(Mind(strategy)) ? PassedIf(Mind(strategy)->_goal.lastExitStatus != kGoalFailed) : Result::kWaiting;
    case StepKind::kEat:
      return PollMeal(strategy, run, step);
    case StepKind::kFollow:
      return PollFollow(strategy, run);
    case StepKind::kFly:
    case StepKind::kFlyAbout:
    case StepKind::kLand:
      return PollFlight(strategy, run);
    case StepKind::kFind:
    case StepKind::kEffect:
    case StepKind::kSound:
    case StepKind::kSay:
    case StepKind::kBranch:
    case StepKind::kSet:
    case StepKind::kAdd:
      break;
  }
  return Result::kFailed;
}

void StopStep(entityStrategyPinataAnimalInst_s* strategy, Run& run) {
  EndMeal(strategy, run);
  EndFlight(strategy, run);
  StopMoving(strategy);
}

void LetGo(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program) {
  EndMeal(strategy, run);
  EndFlight(strategy, run);
  StopBeside(strategy, run, program);
}

}  // namespace detip::native::entity::custom
