#pragma once

// pinataactor_body_space, native: how much room a pinata's body takes. The original has the second as a function
// (supportPinataActorGetStandSpaceForFreeSpace) and writes it out in some twenty more places.

#include "game/avatar/avatar_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::pinataactor {

// The body's size: its radius, scaled by its actor.
inline float BodySize(const actor::actorBodyInst_s* body) {
  return body->radius * body->actor->scale.z;
}

// The room the body needs to stand: its size plus the length of its hit sphere's offset, turned by its actor's matrix.
inline float StandSpace(const actor::actorBodyInst_s* body) {
  const ml::mlVec& offset = reinterpret_cast<const pinataactorBodyInst_s*>(body)->hit.sphere.offset;
  return BodySize(body) + Length(TransformVector(offset, body->actor->_mtx.basis));
}

}  // namespace detip::native::pinataactor
