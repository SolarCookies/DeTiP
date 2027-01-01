// entity_strategy_pinata_animal_id_imapwander, native: the IMapWander strategy: the animal wanders to a cell its
// influence maps favour. IMapExplore's CanDo sits here too, and the Tick serves both, as in stage 1.

#include <algorithm>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr uint32_t kCellSearchMode = 3;
constexpr uint32_t kNoMap = 0xFFFFFFFFu;

// The cells the wander accepts: only those with an unoccupied A* spot (0x8), best first (0x20), in any region (3).
constexpr uint32_t kWithinRangeFlags = 0x28;
constexpr uint32_t kWithinRangeRegion = 3;

// The stats' wander values, 0 without stats (the original then reads near guest address 0).
struct WanderStats {
  float freshness = 0.0f;
  float low = 0.0f;
  float high = 0.0f;
  float weights[3] = {0.0f, 0.0f, 0.0f};
};

WanderStats ReadWanderStats(avatar::avatarInst_s* actor) {
  WanderStats values;
  stats::statsActorAnimal_s* stats = ActorStats(actor);
  if (stats != nullptr) {
    // The influence map wander's staleness band, the range of results it takes and its food, friend and freshness weights.
    const stats::statsActorAnimal_ImapStrategies_ImapWander_s& wander = stats->imapStrategies.imapWander;
    values.freshness = wander.staleDuration;
    values.low = wander.donutMin;
    values.high = wander.donutMax;
    values.weights[0] = wander.foodWeight;
    values.weights[1] = wander.friendFoeWeight;
    values.weights[2] = wander.freshnessWeight;
  }
  return values;
}

}  // namespace

// entityStrategyPinataAnimalIdIMapWanderInit(strategy): the default astar avoidance, then a meander to the destination
// at a speed of 0.85 to 1.15, within the wander radius (16 at least), walking, running or (in the garden) either.
void entityStrategyPinataAnimalIdIMapWanderInit(entityStrategyPinataAnimalInst_s* strategy) {
  MeanderToDestination(strategy, &strategy->_wander.destinationWp, kMeanderSpeedBase);
}
DETIP_NATIVE(sub_8246E5E0, entityStrategyPinataAnimalIdIMapWanderInit);

// entityStrategyPinataAnimalIdIMapWander_meFindDestination(strategy, mind, actor): the animal's fresh map (within its
// stats' wander band) and its own map are summed by the stats' weights into a results map, whose cells within the
// stats' range are searched in order for a free astar waypoint whose spot is clear for the animal; the first becomes
// the destination. 1 when one was found, else 0. The map's slot is in use (its count raised) while it searches.
int32_t entityStrategyPinataAnimalIdIMapWander_meFindDestination(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind, avatar::avatarInst_s* actor) {
  const WanderStats wander = ReadWanderStats(actor);
  app::appScene_s* scene = actor->scene;
  scene::sceneAStarWorkspace_s* astar = app::appSceneGetAStar(scene);
  int32_t found = 0;
  imap::imapSystemMapEntry_s* entry = IMapEntry(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->_imap.mapHandle);
  imap::imapInst_s* info = entry->inst;
  ++entry->userCount;
  const imap::imapData_s* header = info->data;
  const float low = header->leastFresh;
  const float high = header->mostFresh;
  const float band = high - wander.freshness;
  const float bottom = std::max(low, band);
  const float middle = (high - bottom) * 0.5f + bottom;
  imap::imapInst_s* fresh = imap::imapCombineCreateMapFromFreshness(info, bottom, high, middle);
  imap::imapData_s* base = info->data;
  // The weights: the animal's map's second influence, its first, and the fresh map's first.
  const imap::imapCombineInfluenceWeight_s weights[3] = {
      {0, 1, wander.weights[1]},
      {0, 0, wander.weights[0]},
      {1, 0, wander.weights[2]},
  };
  const Ptr<imap::imapInst_s> maps[2] = {info, fresh};
  imap::imapInst_s* results = imap::meCreateResultsMap(info->scene, base, base->width, base->depth);
  imap::imapCombineCreateMapFromMultiMapInfluenceWeightedSum(results, maps, 2, weights, 3);
  ds::dsList2_s cells{};
  if (imap::imapAnalysisFindWithinRangeInclusive(results, kWithinRangeFlags, kWithinRangeRegion, wander.low, wander.high, scene, &cells) != 0) {
    const uint32_t count = cells.listSize;
    const uint32_t stride = cells.blockSize;
    uint8_t* blocks = cells.base;
    mlVec spot;
    for (uint32_t i = 0; i < count && found == 0; ++i) {
      actor::actorBodyInst_s* body = ActorBody(actor);
      const float clearRadius = BodySize(body);
      const float reach = StandSpace(body);
      const astar::aStarSurfaceTable_s* filter = PathSurfaces(actor);
      const auto* cell = reinterpret_cast<const imap::imapCoord_s*>(blocks + stride * i);
      if (support::supportPinataIMapCellGetUnoccupiedAStarWp(results, cell, &spot, kCellSearchMode, reach, filter, scene) == 0) {
        continue;
      }
      if (scene::sceneAStarIsPositionRadiusAllClear(astar, &spot, clearRadius, PathSurfaces(actor)) == 0) {
        continue;
      }
      found = 1;
      strategy->_wander.destinationWp = spot;
    }
  }
  imap::imapInstDestroy(fresh);
  imap::imapInstDestroy(results);
  ds::dsList2Destruct(&cells);
  imap::imapSystemMapEntry_s* done = IMapEntry(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->_imap.mapHandle);
  --done->userCount;
  return found;
}
DETIP_NATIVE(sub_8246E750, entityStrategyPinataAnimalIdIMapWander_meFindDestination);

// entityStrategyPinataAnimalIdIMapWanderIntendToDo(strategy): 1 when there is somewhere to wander, else 0.
float entityStrategyPinataAnimalIdIMapWanderIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t found = entityStrategyPinataAnimalIdIMapWander_meFindDestination(strategy, ActorMind(actor), actor);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8246E590, entityStrategyPinataAnimalIdIMapWanderIntendToDo);

// entityStrategyPinataAnimalIdIMapWanderTick(strategy) (IMapExplore's too): once the move is over, or failed without
// its flag (the original reads the flag even when the move did not write it; natively it starts at 0), the animal does
// something else.
void entityStrategyPinataAnimalIdIMapWanderTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t reached = 0;
  if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0 && reached != 0) {
    return;
  }
  DoSomething(strategy);
}
DETIP_NATIVE(sub_8246E700, entityStrategyPinataAnimalIdIMapWanderTick);

// entityStrategyPinataAnimalIdIMapExploreCanDo(strategy): 1 unless the animal has a parent relationship or its mind has
// no influence map (its handle is -1).
float entityStrategyPinataAnimalIdIMapExploreCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  float result = 0.0f;
  if (CountRelations(actor, kRelationParent) == 0 && mind->_imap.mapHandle != kNoMap) {
    result = 1.0f;
  }
  return result;
}
DETIP_NATIVE(sub_8246CA00, entityStrategyPinataAnimalIdIMapExploreCanDo);

}  // namespace detip::native::entity
