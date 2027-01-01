// entity_strategy_pinata_animal_id_imapfeedingground, native: the IMapFeedingGround strategy: the animal heads for a
// free spot of its feeding ground, then eats.

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr int32_t kStrategyIdEat = 1128;
constexpr uint32_t kCellSearchMode = 3;
constexpr uint32_t kNoMap = 0xFFFFFFFFu;

// The first cell of cells (a dsList2_s of imap coordinates) with a free waypoint within the animal's reach whose spot,
// written to dest, is clear for clearRadius (stage 1 entity_strategy_pinata_animal_imap.h, FindSpot). 1 when one was
// found, else 0.
int32_t FindSpot(avatar::avatarInst_s* actor, const imap::imapInst_s* map, const ds::dsList2_s* cells, mlVec* dest, float clearRadius) {
  actor::actorBodyInst_s* body = ActorBody(actor);
  app::appScene_s* scene = actor->scene;
  const astar::aStarSurfaceTable_s* filter = PathSurfaces(actor);
  const uint32_t count = cells->listSize;
  const float reach = StandSpace(body);
  int32_t found = 0;
  for (uint32_t i = 0; i < count && found == 0; ++i) {
    const auto* cell = reinterpret_cast<const imap::imapCoord_s*>(static_cast<uint8_t*>(cells->base) + cells->blockSize * i);
    if (support::supportPinataIMapCellGetUnoccupiedAStarWp(map, cell, dest, kCellSearchMode, reach, filter, scene) == 0) {
      continue;
    }
    if (scene::sceneAStarIsPositionRadiusAllClear(app::appSceneGetAStar(scene), dest, clearRadius, filter) != 0) {
      found = 1;
    }
  }
  return found;
}

}  // namespace

// entityStrategyPinataAnimalIdIMapFeedingGroundCanDo(strategy): 1 for an animal with a feeding ground that uses them and
// has no parent relationship, else 0.
float entityStrategyPinataAnimalIdIMapFeedingGroundCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (AnimalMind(actor)->_imap.mapHandle == kNoMap) {
    return 0.0f;
  }
  if ((JuiceFlags(actor) & kJuiceFeedingGround) == 0) {
    return 0.0f;
  }
  return CountRelations(actor, kRelationParent) != 0 ? 0.0f : 1.0f;
}
DETIP_NATIVE(sub_8246CE40, entityStrategyPinataAnimalIdIMapFeedingGroundCanDo);

// meFindDestinationOnFeedingGround(strategy, actor, map, cells): the first cell of the feeding ground with a free
// astar waypoint within the animal's reach whose spot is clear for its scaled radius (taken once, before the search);
// the spot becomes the destination. 1 when one was found, else 0.
static int32_t meFindDestinationOnFeedingGround(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, imap::imapInst_s* map, ds::dsList2_s* cells) {
  const float clearRadius = BodySize(ActorBody(actor));
  return FindSpot(actor, map, cells, &strategy->_feedingGround.destinationWp, clearRadius);
}
DETIP_NATIVE(sub_8246D110, meFindDestinationOnFeedingGround);

// entityStrategyPinataAnimalIdIMapFeedingGroundIntendToDo(strategy): 1 when the animal's feeding ground could be built
// and has a free spot to go to, else 0. The cell list and the map are destroyed again.
float entityStrategyPinataAnimalIdIMapFeedingGroundIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  Ptr<imap::imapInst_s> map = nullptr;
  ds::dsList2_s cells{};
  float intends = 0.0f;
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t built = support::supportPinataAnimalIMapBuildFeedingGround(ActorMind(actor), actor, &map, &cells);
  if (built != 0) {
    if (meFindDestinationOnFeedingGround(strategy, actor, map, &cells) != 0) {
      intends = 1.0f;
    }
    ds::dsList2Destruct(&cells);
  }
  if (map != nullptr) {
    imap::imapInstDestroy(map);
  }
  return intends;
}
DETIP_NATIVE(sub_8246CED8, entityStrategyPinataAnimalIdIMapFeedingGroundIntendToDo);

// entityStrategyPinataAnimalIdIMapFeedingGroundInit(strategy): the default astar avoidance, then a meander to the
// destination at a speed of 0.85 to 1.15, within the wander radius (16 at least), walking, running or (in the garden)
// either.
void entityStrategyPinataAnimalIdIMapFeedingGroundInit(entityStrategyPinataAnimalInst_s* strategy) {
  MeanderToDestination(strategy, &strategy->_feedingGround.destinationWp, kMeanderSpeedBase);
}
DETIP_NATIVE(sub_8246CF70, entityStrategyPinataAnimalIdIMapFeedingGroundInit);

// entityStrategyPinataAnimalIdIMapFeedingGroundTick(strategy): once the move is over the animal eats (or does
// something else when it cannot); a move that failed without its flag set also ends in something else.
void entityStrategyPinataAnimalIdIMapFeedingGroundTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t reached = 0;
  if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0) {
    if (TryToDo(strategy, kStrategyIdEat) != 0) {
      return;
    }
  } else if (reached != 0) {
    return;
  }
  DoSomething(strategy);
}
DETIP_NATIVE(sub_8246D090, entityStrategyPinataAnimalIdIMapFeedingGroundTick);

}  // namespace detip::native::entity
