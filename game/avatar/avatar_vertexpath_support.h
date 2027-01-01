#pragma once

// avatar, native: what the vertex path files share: the vertex path record (db::dbVertexPath_s, game/db/db_types.h,
// which the model loader fills) and an actor's current visit.

#include <cstdint>

#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"

namespace detip::native::avatar {

// The actor's current vertex path visit (the last block of its body's visits), or null.
inline avatarVertexPathVisit_s* CurrentVisit(actor::actorBodyInst_s* body) {
  ds::dsList2_s* visits = actor::actorBodyGetVertexPathVisits(body);
  uint8_t* top = visits->top;
  return top != visits->base.get() ? reinterpret_cast<avatarVertexPathVisit_s*>(top - visits->blockSize) : nullptr;
}

}  // namespace detip::native::avatar
