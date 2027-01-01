#pragma once

// entity body pincam postanim, native: the pincam body's post anim steps (stage 1
// game/entity/entity_body/entity_body_pincam/entity_body_pincam_postanim.cpp). Each function is marked with its guest
// symbol where it is defined.
//
// The post anim update (8238D7A0) is the pinata body's table slot as much as the pincam's: the native pinata actor
// body's pending header declares it in its own namespace, so it is defined there.

#include "game/actor/actor_body_types.h"

namespace detip::native::pinataactor {

void _pinataactorBodyPostAnimUpdate(actor::actorBodyInst_s* body);

}  // namespace detip::native::pinataactor

namespace detip::native::entity {

void _entityBodyPincamPostAnimBuild(actor::actorBodyInst_s* body);

}  // namespace detip::native::entity
