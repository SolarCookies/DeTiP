// entity_strategy_pinata_animal_id_wander, native: an animal wanders about the garden.

#include <algorithm>
#include <bit>
#include <cstddef>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id12.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id12;

namespace {

constexpr int32_t kStrategyIdWander = 1235;
constexpr int32_t kStrategyIdAfterWander = 1092;  // tried after a finished move by a body with +1094
constexpr int32_t kSubStateMoving = 102;
constexpr int32_t kSubStateDone = 151;
constexpr uint32_t kInterruptWander = 0x10000080;

// The relation type whose relations block a wander (counted by meCountById).
constexpr uint32_t kRelationBlocksWander = 3;

// The body's flags (by their guest offset in the body).
constexpr uint32_t kBodyStopWander = 1062;
constexpr uint32_t kBodySubGardenStay = 1067;
constexpr uint32_t kBodyStaysOnGrid = 1092;
constexpr uint32_t kBodyTriesAfterWander = 1094;
constexpr uint32_t kBodyWantsWander = 1139;
constexpr uint32_t kBodyWanderLimited = 1140;

// The garden regions the wander restricts itself to.
constexpr uint32_t kRegionInside = 2;
constexpr uint32_t kRegionPerimeter = 3;
constexpr uint32_t kRegionExcluded = 4;  // the region flag that excludes it from the search

constexpr float kWanderLimit = 15.0f;      // 0x82109684
constexpr float kWanderBlockTime = 4.0f;   // 0x8216118C
constexpr float kGridMargin = 4.0f;        // 0x8216118C
constexpr float kMinArriveRadius = 16.0f;  // 0x8200843C
constexpr float kRangeMargin = 0.1f;       // 0x8215C720
constexpr float kSizeFactor = 2.0f;        // 0x820E6F80
constexpr float kSizeMargin = 1.0f;        // 0x8215C734
constexpr uint32_t kSearchKind = 5;        // the A* search's source kind for a wander point

static_assert(offsetof(WanderParams_s, fixedSpeed) == 80);

// The crossing settings of the mind kept for the wander.
void KeepCrossing(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind) {
  strategy->_wander.canCrossReluctant = reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces;
  strategy->_wander.canCrossBoundary = entityMindPinataAnimalInstGetWillCrossBoundarySurface(EntityAnimalMindOf(mind));
}

// meConfigureRegionRestrictions(actor, region, enable): with enable, *region is the scene's region of kind 3, or for a
// rested animal without its body's +1067 the region of kind 2, with the kind 3 region flagged excluded (4). Without, a
// rested animal without +1067 has its kind 3 exclusion cleared (a tail call; the original returns its result).
void meConfigureRegionRestrictions(avatar::avatarInst_s* actor, scene::sceneRegion_s** region, int32_t enable) {
  garden::gardenMain_s* garden = ActorGarden(actor);
  const bool restricted = !(IsRested(actor) && ActorBodyFlag(actor, kBodySubGardenStay) == 0);
  if (enable == 0) {
    if (!restricted) {
      garden::gardenRegionSetExclusionRegion(garden, kRegionPerimeter, 0);
    }
    return;
  }
  scene::sceneRegionWorkspace_s* regions = app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden));
  if (restricted) {
    *region = scene::sceneRegionWorkspaceFindFirstOfKind(regions, kRegionPerimeter);
    return;
  }
  *region = scene::sceneRegionWorkspaceFindFirstOfKind(regions, kRegionInside);
  // Retail quirk: without a kind 3 region the flags are set through address 0.
  scene::sceneRegionSetFlags(scene::sceneRegionWorkspaceFindFirstOfKind(regions, kRegionPerimeter), kRegionExcluded);
}
DETIP_NATIVE(sub_824A2D10, meConfigureRegionRestrictions);

// meFindDestinationWithinRangeOfWp(out, minRange, body, actor, pos, maxRange): an unoccupied spot on the A* grid for
// the body's cylinder (its size, out to its stand space) between minRange (at least the size) and maxRange (at least
// that plus twice the size plus 1) of pos, inside the actor's allowed region; the kind 3 restriction of a rested animal
// without its body's +1067 is lifted again afterwards. 1 when one was found, in out (and, for a body with +1094, not in
// a trap), else 0.
int32_t meFindDestinationWithinRangeOfWp(ml::mlVec* out, float minRange, actor::actorBodyInst_s* body, avatar::avatarInst_s* actor, const ml::mlVec* pos, float maxRange) {
  scene::sceneRegion_s* region = nullptr;
  const float size = BodySize(body);
  const float inner = std::max(minRange, size);
  const float paddedInner = inner + kRangeMargin;
  const float span = size * kSizeFactor + inner + kSizeMargin;
  const float outer = std::max(maxRange, paddedInner);
  scene::sceneAStar_s* aStar = app::appSceneGetAStar(actor->scene);
  const astar::aStarSurfaceTable_s* surfaceTable = scene::scenePathObjectGetSurfaceTable(actor->_pathObject.pathObject);
  meConfigureRegionRestrictions(actor, &region, 1);
  const float radius = std::max(span, outer);
  const float reach = StandSpace(body);
  const int32_t found = scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(aStar, nullptr, pos, inner, radius, size, region, nullptr, out, kSearchKind, 0, reach, surfaceTable, 0, 0);
  if (IsRested(actor) && ActorBodyFlag(actor, kBodySubGardenStay) == 0) {
    garden::gardenRegionSetExclusionRegion(ActorGarden(actor), kRegionPerimeter, 0);
  }
  if (found == 0) {
    return 0;
  }
  if (BodyFlag(body, kBodyTriesAfterWander) != 0 && support::supportPinataAnimalIsPositionInTrap(actor, out) == 0) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_824A2978, meFindDestinationWithinRangeOfWp);

// meFindDestinationWithinRangeOfActor(out, holder, mind, body, actor): a destination within the actor's wander range
// (its parameters' +1504 to +1508) of its position; when found it is kept as the holder's wander destination and 1
// returned, else 0. The mind is not read.
int32_t meFindDestinationWithinRangeOfActor(ml::mlVec* out, entityStrategyPinataAnimalInst_s* holder, actor::actorMindInst_s* mind, actor::actorBodyInst_s* body, avatar::avatarInst_s* actor) {
  stats::statsActorCommon_s* params = OwnStats(actor);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  if (meFindDestinationWithinRangeOfWp(out, *stats::statsActorCommonGetWanderRangeMin(params), body, actor, &pos, *stats::statsActorCommonGetWanderRangeMax(params)) == 0) {
    return 0;
  }
  holder->_wander.destinationWp = *out;
  return 1;
}
DETIP_NATIVE(sub_824A28E0, meFindDestinationWithinRangeOfActor);

// meHelperIsOffAStar(actor): the actor's position clamped into the A* grid (its half size less 4), moved to the
// closest node (the node of index -1 without a graph or a node) and set.
void meHelperIsOffAStar(avatar::avatarInst_s* actor) {
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  const float bound = static_cast<float>(garden::gardenMainGetAStarHalfSize(ActorGarden(actor))) - kGridMargin;
  pos.x = std::min(std::max(-bound, pos.x), bound);
  pos.z = std::min(std::max(-bound, pos.z), bound);
  astar::aStarData_s* data = scene::sceneAStarGetData(app::appSceneGetAStar(actor->scene));
  int32_t index = -1;
  int32_t node = 0;
  if (data != nullptr && astar::aStarDataPPGetClosestNodeToPosition(data, &pos, &node)) {
    index = node;
  }
  // Retail quirk: without a graph the node is read through address 0.
  const uint8_t* nodes = data->nodes;
  pos = *reinterpret_cast<const ml::mlVec*>(nodes + static_cast<ptrdiff_t>(data->nodeStride) * index);
  support::supportPinataActorPosWarp(actor, &pos);
}
DETIP_NATIVE(sub_824A3070, meHelperIsOffAStar);

// What the wander checks first: an animal whose tag classifies as 0 may panic and self destruct (true: the wander does
// nothing more); any other one is put back on the A* grid unless its body's +1092, +1062, +1139 or +1140 is set.
bool PanickedOrPutOnGrid(avatar::avatarInst_s* actor) {
  if (support::supportPinataTagClassify(actor->_pinata.tag) == 0) {
    return support::supportPinataActorPanicSelfDestruct(actor) != 0;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (BodyFlag(body, kBodyStaysOnGrid) == 0 && BodyFlag(body, kBodyStopWander) == 0 && BodyFlag(body, kBodyWantsWander) == 0 && BodyFlag(body, kBodyWanderLimited) == 0) {
    meHelperIsOffAStar(actor);
  }
  return false;
}

// meBeginMove(strategy): the animal stands, then meanders to the wander's destination at the wander's speed: its fixed
// speed for an animal flagged so (the heartbroken query), else a random one between the walk (an animal of tag class
// 0) or run bounds; at most 1 when its owner's +1520 is set, and arriving within at least 16 (its owner's +1128).
void meBeginMove(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  avatar::avatarInst_s* avatar = mind->actor;
  actor::actorMindGoalListClear(mind);
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStanding);
  const WanderParams_s* params = ParamsGet<WanderParams_s>(strategy, kStrategyIdWander);
  const int32_t fixed = support::supportPinataMsg_Send_GetHeartbroken(avatar);
  float speed;
  if (fixed != 0) {
    speed = params->fixedSpeed;
  } else {
    const bool walk = avatar->_pinata.tagClass == 0;
    const float random = actor::RandomUnit();
    const float low = walk ? params->walkSpeedMin : params->runSpeedMin;
    const float high = walk ? params->walkSpeedMax : params->runSpeedMax;
    speed = low + (high - low) * random;
  }
  // Retail quirk: without an owner record the owner's fields are read at guest addresses 1520 and 1128.
  if (*stats::statsActorCommonGetSlowWander(JuiceStats(avatar)) != 0) {
    speed = std::min(speed, 1.0f);
  }
  float radius = *stats::statsActorCommonGetMeanderArriveRadius(JuiceStats(Actor(strategy)));
  radius = std::max(radius, kMinArriveRadius);
  entityStrategyPinataAnimalMoveMeanderToDestinationEx(strategy, &strategy->_wander.destinationWp, speed, 0.0f, radius, 0, 2, 0);
  strategy->subState = kSubStateMoving;
}
DETIP_NATIVE(sub_824A2B68, meBeginMove);

// meAlterMovementPreferrences(strategy, willCross, reluctant, restore): the mind's surface crossing set for the wander
// (restore 0: the current settings saved to the non null outputs first; boundaries crossed by an animal that is rested,
// without its body's +1067 and with +1139; reluctant surfaces crossed by the special tags 390 to 393 and 403 and by
// such an animal) or put back from the outputs (restore 1; 1 for a null one). Tag 383 always crosses reluctant
// surfaces.
void meAlterMovementPreferrences(entityStrategyPinataAnimalInst_s* strategy, uint32_t* willCross, uint32_t* reluctant, int32_t restore) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  actor::actorMindInst_s* mind = ActorMind(actor);
  auto* animalMind = reinterpret_cast<entityMindPinataAnimalInst_s*>(mind);
  if (tag == 383) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 1);
    return;
  }
  uint32_t crossBoundary;
  uint32_t crossReluctant;
  if (restore == 0) {
    if (willCross != nullptr) {
      *willCross = entityMindPinataAnimalInstGetWillCrossBoundarySurface(EntityAnimalMindOf(mind));
    }
    if (reluctant != nullptr) {
      *reluctant = animalMind->willCrossReluctantSurfaces;
    }
    crossBoundary = 0;
    crossReluctant = ((tag >= 390 && tag <= 393) || tag == 403) ? 1u : 0u;
    actor::actorBodyInst_s* body = ActorBody(actor);
    if (IsRested(actor) && BodyFlag(body, kBodySubGardenStay) == 0 && BodyFlag(body, kBodyWantsWander) != 0) {
      crossBoundary = 1;
      crossReluctant = 1;
    }
  } else {
    crossBoundary = willCross != nullptr ? *willCross : 1u;
    crossReluctant = reluctant != nullptr ? *reluctant : 1u;
  }
  if (static_cast<int32_t>(crossBoundary) != static_cast<int32_t>(entityMindPinataAnimalInstGetWillCrossBoundarySurface(EntityAnimalMindOf(mind)))) {
    AdjustSurfaceCosts(mind, crossBoundary);
  }
  if (static_cast<int32_t>(crossReluctant) != static_cast<int32_t>(animalMind->willCrossReluctantSurfaces)) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), crossReluctant);
  }
}
DETIP_NATIVE(sub_824A2E40, meAlterMovementPreferrences);

// meRetryMove(strategy): once per wander, a new destination within its owner's retry range (+1512 to +1516) of the
// last one, and the move begins again: 1 then, else 0.
int32_t meRetryMove(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (strategy->_wander.hasRetried != 0) {
    return 0;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  strategy->_wander.hasRetried = 1;
  stats::statsActorCommon_s* owner = OwnStats(actor);
  const ml::mlVec from = strategy->_wander.destinationWp;
  if (meFindDestinationWithinRangeOfWp(&strategy->_wander.destinationWp, *stats::statsActorCommonGetRetryRangeMin(owner), body, actor, &from, *stats::statsActorCommonGetRetryRangeMax(owner)) == 0) {
    return 0;
  }
  meBeginMove(strategy);
  return 1;
}
DETIP_NATIVE(sub_824A2FB8, meRetryMove);

}  // namespace

// entityStrategyPinataAnimalIdWanderRelease(strategy) (name proposed, 824A26A0 has none in IDA): reluctant surfaces
// avoided again and the surface costs put back.
void entityStrategyPinataAnimalIdWanderRelease(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
  AdjustSurfaceCosts(mind, 0);
}
DETIP_NATIVE(sub_824A26A0, entityStrategyPinataAnimalIdWanderRelease);

// entityStrategyPinataAnimalIdWanderCanDo(strategy): 1 unless the animal's juice has a relation that blocks a wander
// (type 3), it is neither rested nor has its body's +1139 set, its paths keep failing, or it is in a sub garden with
// its body's +1067 set.
float entityStrategyPinataAnimalIdWanderCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  pinatajuice::pinatajuiceRelationQuery_s query{};
  query.type = kRelationBlocksWander;
  query.result = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  ds::dsListIterateAll(JuiceOf(actor)->juiceRelations.units, pinatajuice::meCountById, &query);
  float result = 0.0f;
  if (query.result == 0 && (IsRested(actor) || ActorBodyFlag(actor, kBodyWantsWander) != 0) && support::supportPinataAStarHasPathingFailedLots(Actor(strategy)) == 0) {
    result = (support::supportSceneIsThisASubGardenScene(actor->scene) != 0 && BodyFlag(body, kBodySubGardenStay) != 0) ? 0.0f : 1.0f;
  }
  return result;
}
DETIP_NATIVE(sub_824A2388, entityStrategyPinataAnimalIdWanderCanDo);

// entityStrategyPinataAnimalIdWanderIntendToDo(strategy): 1 when a destination within the wander range is found, first
// with the wander's own movement preferences, else willing to cross reluctant surfaces; the mind's crossing settings
// of the found destination are kept for the wander.
float entityStrategyPinataAnimalIdWanderIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  uint32_t willCross = 0;
  uint32_t reluctant = 0;
  ml::mlVec destination;
  meAlterMovementPreferrences(strategy, &willCross, &reluctant, 0);
  strategy->_wander.canCrossReluctant = 0;
  const int32_t found = meFindDestinationWithinRangeOfActor(&destination, strategy, mind, body, actor);
  if (found != 0) {
    KeepCrossing(strategy, mind);
  }
  meAlterMovementPreferrences(strategy, &willCross, &reluctant, 1);
  if (found != 0) {
    return 1.0f;
  }
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 1);
  const int32_t foundReluctant = meFindDestinationWithinRangeOfActor(&destination, strategy, mind, body, actor);
  if (foundReluctant != 0) {
    KeepCrossing(strategy, mind);
  }
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), reluctant);
  return foundReluctant != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824A2460, entityStrategyPinataAnimalIdWanderIntendToDo);

// entityStrategyPinataAnimalIdWanderInit(strategy): a panicking ordinary animal self destructs instead; a special one
// off the A* grid is put back on it. The kept crossing settings are applied, the retry cleared, a 15 second limit set
// for an animal whose body has +1140 but not +1139, and the move begins.
void entityStrategyPinataAnimalIdWanderInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (PanickedOrPutOnGrid(actor)) {
    return;
  }
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), strategy->_wander.canCrossReluctant);
  AdjustSurfaceCosts(mind, strategy->_wander.canCrossBoundary);
  strategy->_wander.hasRetried = 0;
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (BodyFlag(body, kBodyWantsWander) == 0 && BodyFlag(body, kBodyWanderLimited) != 0) {
    strategy->_wander.perimeterTimeout = kWanderLimit;
  } else {
    strategy->_wander.perimeterTimeout = 0.0f;
  }
  meBeginMove(strategy);
}
DETIP_NATIVE(sub_824A2570, entityStrategyPinataAnimalIdWanderInit);

// entityStrategyPinataAnimalIdWanderTick(strategy): the wander ends (the animal picks something else) when the body's
// +1062 is set or its time limit runs out. While moving (102), a finished move retries once more (unless interrupted
// by 0x10000080 or its flag says stop; a body with +1094 first tries strategy 1092); a failed one or an interrupt
// blocks Wander for 4 seconds. After the move (151) the goals finish, a retry follows, or the animal picks again.
void entityStrategyPinataAnimalIdWanderTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptWander);
  if (BodyFlag(body, kBodyStopWander) != 0) {
    DoSomething(strategy);
    return;
  }
  if (PanickedOrPutOnGrid(actor)) {
    return;
  }
  if (std::bit_cast<uint32_t>(strategy->_wander.perimeterTimeout) != 0) {
    const float timer = CountDown(strategy->_wander.perimeterTimeout, actor->_timer.secs);
    strategy->_wander.perimeterTimeout = timer;
    if (timer == 0.0f) {
      DoSomething(strategy);
      return;
    }
  }
  const int32_t subState = strategy->subState;
  if (subState == kSubStateDone) {
    if (GoalListEmpty(mind) && meRetryMove(strategy) == 0) {
      DoSomething(strategy);
    }
    return;
  }
  if (subState != kSubStateMoving) {
    return;
  }
  uint32_t stop = 0;
  if (entityStrategyPinataAnimalMoveTickX(strategy, &stop) == 0) {
    if (interrupted == 0) {
      if (stop == 0) {
        DoSomething(strategy);
      }
      return;
    }
  } else if (interrupted == 0 && stop == 0) {
    if (BodyFlag(body, kBodyTriesAfterWander) != 0 && TryToDo(strategy, kStrategyIdAfterWander) != 0) {
      return;
    }
    if (meRetryMove(strategy) != 0) {
      return;
    }
  }
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdWander, kWanderBlockTime);
  DoSomething(strategy);
}
DETIP_NATIVE(sub_824A2720, entityStrategyPinataAnimalIdWanderTick);

}  // namespace detip::native::entity
