#pragma once

// entity body pinata animal pulse, native: an animal's colour pulse, a cosine wave whose rate blends from a start to an
// end number of pulses a second (stage 1 entity_body_pinata_animal_pulse.cpp).

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityBodyPinataAnimalPulsePreAnimUpdate(entityBodyPinataAnimalInst_s* body);
int32_t entityBodyPinataAnimalPulse_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalPulse_s* pulse);

}  // namespace detip::native::entity
