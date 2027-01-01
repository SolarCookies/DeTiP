// custom strategies, native only: the fly, fly_about and land steps (strategy_flight.h).

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_flight.h"

#include "game/actor/actor_mind.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"
#include "game/entity/entity_strategy/entity_strategy_support_move.h"
#include "game/support/support_pinata_actor.h"

namespace detip::native::entity::custom {

using namespace strategy;
using strategy::move::BodyFlags;
using strategy::move::BodySize;
using strategy::move::CanFly;
using strategy::move::kFlagHovers;
using strategy::move::kFlagInGarden;
using strategy::move::kFlagRunning;

namespace {

// The regions of the garden (garden_region.cpp) a flight can keep to: its edge, and the land inside.
constexpr int32_t kRegionEdge = 2;
constexpr int32_t kRegionInside = 3;

// As FlyAround has them: how far from where it is an animal looks for a place to land, and the seconds it gets to reach it.
constexpr float kLandWithin = 150.0f;
constexpr float kLeastLandSeconds = 20.0f;
constexpr float kMostLandSeconds = 40.0f;
constexpr float kLandAnywhereSeconds = 60.0f;

constexpr float kInFront = 2.0f;  // how far before its target an animal stops, in sizes of its body
constexpr uint32_t kGoalAborted = 4;

bool IsFlying(const entityStrategyPinataAnimalInst_s* strategy) {
  return BodyFlags(Body(strategy))[kFlagHovers] != 0;
}

// Where the animal belongs: a resident and one that is inside stay there, any other keeps to the edge.
int32_t RegionOf(const entityStrategyPinataAnimalInst_s* strategy) {
  const uint8_t* const flags = BodyFlags(Body(strategy));
  return flags[pinataactor::kFlagResident] != 0 || flags[kFlagInGarden] != 0 ? kRegionInside : kRegionEdge;
}

void AddTakeOff(entityStrategyPinataAnimalInst_s* strategy) {
  AddGoal(Mind(strategy), actor::actorMindGoalId_GetFlying);
}

void AddLandingAt(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec& place) {
  support::supportPinataActorMindGoalAdd_LandAtPointX(Mind(strategy), &place, 0, kLeastLandSeconds, kMostLandSeconds);
}

bool FindPlaceNearby(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* place) {
  ml::mlVec here;
  avatar::avatarPosGet(Actor(strategy), &here);
  return support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, place, &here, 0, RegionOf(strategy), 0, 1, 0.0f, kLandWithin) != 0;
}

// The surfaces the animal avoids are allowed when there is no other place.
void AddLandingNearby(entityStrategyPinataAnimalInst_s* strategy) {
  ml::mlVec place;
  bool found = FindPlaceNearby(strategy, &place);
  if (!found) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(strategy), 1);
    found = FindPlaceNearby(strategy, &place);
  }
  if (found) {
    AddLandingAt(strategy, place);
  }
  AddLandAnywhere(Mind(strategy), RegionOf(strategy), kLandAnywhereSeconds, found ? 1u : 0u, 1);
}

}  // namespace

Result StartFlightTo(entityStrategyPinataAnimalInst_s* strategy, Run& run, avatar::avatarInst_s* target) {
  if (target == nullptr || !CanFly(Actor(strategy))) {
    return Result::kFailed;
  }
  ml::mlVec place;
  avatar::avatarPosGet(target, &place);
  if (!IsFlying(strategy) && support::supportPinataActorIsCloseEnough(Actor(strategy), &place) != 0) {
    return Result::kPassed;
  }
  const uint32_t stayInside = RegionOf(strategy) == kRegionInside ? 1 : 0;
  if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &place, nullptr, target, stayInside, 0, 0.0f, BodySize(Body(strategy)) * kInFront) == 0) {
    return Result::kFailed;
  }
  run.flying = true;
  AddTakeOff(strategy);
  AddLandingAt(strategy, place);
  return Result::kWaiting;
}

Result StartFlightAbout(entityStrategyPinataAnimalInst_s* strategy, Run& run, float seconds) {
  if (!CanFly(Actor(strategy))) {
    return Result::kFailed;
  }
  run.flying = true;
  AddTakeOff(strategy);
  actor::actorMindGoal_s* const about = support::supportPinataActorMindGoalAdd_FlyAroundX(Mind(strategy), seconds);
  GoalAs<actor::actorMindGoal_FlyAround_s>(about)->extra.flyRegion = RegionOf(strategy);
  AddLandingNearby(strategy);
  return Result::kWaiting;
}

Result StartLanding(entityStrategyPinataAnimalInst_s* strategy, Run& run) {
  if (!IsFlying(strategy)) {
    return Result::kPassed;
  }
  run.flying = true;
  AddLandingNearby(strategy);
  return Result::kWaiting;
}

Result PollFlight(entityStrategyPinataAnimalInst_s* strategy, Run& run) {
  if (!GoalListEmpty(Mind(strategy))) {
    return Result::kWaiting;
  }
  const bool failed = Mind(strategy)->_goal.lastExitStatus >= kGoalAborted;
  if (IsFlying(strategy) && !run.fellShort) {
    run.fellShort = true;
    Mind(strategy)->_goal.lastExitStatus = 0;
    AddLandingNearby(strategy);
    return Result::kWaiting;
  }
  EndFlight(strategy, run);
  return failed || run.fellShort ? Result::kFailed : Result::kPassed;
}

void EndFlight(entityStrategyPinataAnimalInst_s* strategy, Run& run) {
  if (!run.flying) {
    return;
  }
  run.flying = false;
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(strategy), 0);
  // As at the end of FlyAround: one that has strayed out of the garden is put back at its edge.
  const uint8_t* const flags = BodyFlags(Body(strategy));
  if (flags[kFlagInGarden] == 0 && flags[kFlagRunning] == 0) {
    ml::mlVec place;
    support::supportPinataActorGetNearestSafeInRegion(Actor(strategy), &place, kRegionEdge, 0, 1);
    support::supportPinataActorPosWarp(Actor(strategy), &place);
  }
}

}  // namespace detip::native::entity::custom
