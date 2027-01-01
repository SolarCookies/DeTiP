#pragma once

// entity_strategy_pinata_animal_imap, native: what the influence map strategies share when they look for a spot on a
// ground of the animal's influence map (feeding ground, sleeping area): the reach of the animal (its scaled radius
// plus the length of its body's front offset in world space) and the search over the ground's cells for a free astar
// waypoint whose spot is clear (stage 1 entity_strategy_pinata_animal_imap.h).

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_support_move.h"
#include "game/imap/imap_types.h"

namespace detip::native::entity::strategy::ground {

// The cell search mode the grounds ask for.
inline constexpr uint32_t kCellSearchMode = 3;

// The animal's scaled radius (its body actor's scale times the body radius, as the original multiplies them).
inline float ClearRadius(actor::actorBodyInst_s* body) {
  return move::BodySize(body);
}

// The room the animal's body needs to stand.
inline float Reach(actor::actorBodyInst_s* body) {
  return move::StandSpace(body);
}

// The first cell of cells (imapCoord_s blocks) with a free waypoint within reach whose spot, written to dest, is clear
// for the radius clearRadius() gives; 1 when one was found, else 0.
template <typename ClearRadiusFn>
int32_t FindSpot(avatar::avatarInst_s* actor, imap::imapInst_s* map, ds::dsList2_s* cells, ml::mlVec* dest, ClearRadiusFn clearRadius) {
  actor::actorBodyInst_s* body = ActorBody(actor);
  app::appScene_s* scene = actor->scene;
  const astar::aStarSurfaceTable_s* filter = move::PathSurfaces(actor);
  const uint32_t count = cells->listSize;
  const float reach = Reach(body);
  int32_t found = 0;
  for (uint32_t i = 0; i < count && found == 0; ++i) {
    const auto* cell = reinterpret_cast<const imap::imapCoord_s*>(static_cast<uint8_t*>(cells->base) + static_cast<int32_t>(cells->blockSize) * static_cast<int32_t>(i));
    if (support::supportPinataIMapCellGetUnoccupiedAStarWp(map, cell, dest, kCellSearchMode, reach, filter, scene) == 0) {
      continue;
    }
    const float radius = clearRadius();
    if (scene::sceneAStarIsPositionRadiusAllClear(app::appSceneGetAStarWorkspace(scene), dest, radius, filter) != 0) {
      found = 1;
    }
  }
  return found;
}

}  // namespace detip::native::entity::strategy::ground
