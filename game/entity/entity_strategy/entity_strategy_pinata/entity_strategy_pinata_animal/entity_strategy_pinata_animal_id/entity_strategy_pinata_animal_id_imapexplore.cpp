// entity_strategy_pinata_animal_id_imapexplore, native: the IMapExplore strategy: the animal explores the cells of its
// influence map it has not seen for a while. (Its CanDo and Tick are in entity_strategy_pinata_animal_id_imapwander.cpp,
// as in stage 1.)

#include <algorithm>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr uint32_t kCellSearchMode = 3;

}  // namespace

// entityStrategyPinataAnimalIdIMapExploreIntendToDo(strategy): 1 when there is somewhere to explore, else 0.
float entityStrategyPinataAnimalIdIMapExploreIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t found = entityStrategyPinataAnimalIdIMapExplore_meFindDestination(strategy, ActorMind(actor), actor);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8246CA90, entityStrategyPinataAnimalIdIMapExploreIntendToDo);

// entityStrategyPinataAnimalIdIMapExploreInit(strategy): the default astar avoidance, then a meander to the
// destination at a speed of 0.85 to 1.15, within the wander radius (16 at least), walking, running or (in the garden)
// either.
void entityStrategyPinataAnimalIdIMapExploreInit(entityStrategyPinataAnimalInst_s* strategy) {
  MeanderToDestination(strategy, &strategy->_explore.destinationWp, kMeanderSpeedBase);
}
DETIP_NATIVE(sub_8246CAE0, entityStrategyPinataAnimalIdIMapExploreInit);

// entityStrategyPinataAnimalIdIMapExplore_meFindDestination(strategy, mind, actor): a map of the cells of the animal's
// influence map fresh within its stats' explore range is built, and a random one of its nearest cells with a free
// astar waypoint whose spot is clear for the animal becomes the destination. 1 when one was found, else 0. The map's
// slot is in use (its count raised) while it searches.
int32_t entityStrategyPinataAnimalIdIMapExplore_meFindDestination(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind, avatar::avatarInst_s* actor) {
  int32_t found = 0;
  // Retail quirk: without stats the original reads guest address 1876; natively the range is then 0.
  stats::statsActorAnimal_s* stats = ActorStats(actor);
  const float range = stats != nullptr ? *stats::statsActorAnimalGetExploreRange(stats) : 0.0f;
  actor::actorBodyInst_s* body = ActorBody(actor);
  const astar::aStarSurfaceTable_s* filter = PathSurfaces(actor);
  app::appScene_s* scene = actor->scene;
  const uint32_t handle = reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->_imap.mapHandle;
  imap::imapSystemMapEntry_s* entry = IMapEntry(handle);
  ++entry->userCount;
  imap::imapInst_s* info = entry->inst;
  // The animal's reach: its scaled radius plus its body's front offset turned by the body actor's matrix.
  const float reach = StandSpace(body);
  const imap::imapData_s* header = info->data;
  const float low = header->leastFresh;
  const float high = header->mostFresh;
  const float band = high - range;
  const float bottom = std::max(low, band);
  const float middle = (high - bottom) * 0.5f + bottom;
  imap::imapInst_s* map = imap::imapCombineCreateMapFromFreshness(info, bottom, high, middle);
  // The nearest random cell over the whole map, from (0, 0) to (width - 1, depth - 1) (the original also hands on the
  // map's data, 9, 3 and a distance of -1 (0x820F5ABC), which the native search does not take).
  const imap::imapData_s* mapHeader = map->data;
  const imap::imapCoord_s from = {0, 0};
  const imap::imapCoord_s to = {mapHeader->width - 1, mapHeader->depth - 1};
  imap::imapCoord_s cell;
  imap::imapAnalysisFindNearestRandom(map, &from, &to, scene, &cell);
  mlVec spot;
  if (support::supportPinataIMapCellGetUnoccupiedAStarWp(map, &cell, &spot, kCellSearchMode, reach, filter, scene) != 0) {
    const float clearRadius = BodySize(ActorBody(actor));
    if (scene::sceneAStarIsPositionRadiusAllClear(app::appSceneGetAStar(scene), &spot, clearRadius, PathSurfaces(actor)) != 0) {
      found = 1;
      strategy->_explore.destinationWp = spot;
    }
  }
  imap::imapInstDestroy(map);
  imap::imapSystemMapEntry_s* done = IMapEntry(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->_imap.mapHandle);
  --done->userCount;
  return found;
}
DETIP_NATIVE(sub_8246CC00, entityStrategyPinataAnimalIdIMapExplore_meFindDestination);

}  // namespace detip::native::entity
