#pragma once

// entity body pincam resolvehits, native: the pincam body's hit resolution (stage 1
// game/entity/entity_body/entity_body_pincam/entity_body_pincam_resolvehits.cpp). Marked with its guest symbol where it
// is defined.

#include <cstdint>

#include "game/actor/actor_body_types.h"

namespace detip::native::entity {

uint32_t _entityBodyPincamResolveHits(actor::actorBodyInst_s* body);

}  // namespace detip::native::entity
