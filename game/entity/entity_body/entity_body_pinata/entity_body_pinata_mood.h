#pragma once

// entity_body_pinata_mood, native: the functions of entity_body_pinata_mood.cpp.

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

int32_t entityBodyPinataMood_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataMood_s* mood);

}  // namespace detip::native::entity
