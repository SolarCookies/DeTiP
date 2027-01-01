#pragma once

// entity_body_pinata_blink, native: the functions of entity_body_pinata_blink.cpp.

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityBodyPinataBlinkStartLoop(entityBodyPinataBlink_s* blink, uint32_t loop);
void entityBodyPinataBlinkTick(entityBodyPinataBlink_s* blink, entityBodyPinataEyes_s* eyes, entityBodyPinataInst_s* body);
int32_t entityBodyPinataBlink_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataBlink_s* blink);

}  // namespace detip::native::entity
