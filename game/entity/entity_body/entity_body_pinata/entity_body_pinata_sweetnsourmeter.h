#pragma once

// entity_body_pinata_sweetnsourmeter, native: the functions of entity_body_pinata_sweetnsourmeter.cpp. The effects
// update, the value recalculation and the event fix up are the original's file statics meUpdateEffects (8238A688),
// meRecalcSweetNSourMeterValue (8238A7A0) and meFixupEventList (8238A800), named here for the other files that call
// them.

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

int32_t entityBodyPinataSweetNSourMeterGetMode(entityBodyPinataInst_s* body);
void entityBodyPinataSweetNSourMeter_meUpdateEffects(entityBodyPinataInst_s* body, entityBodyPinataSweetNSourMeter_s* meter);
void entityBodyPinata_meRecalcSweetNSourMeterValue(avatar::avatarInst_s* inst, entityBodyPinataSweetNSourMeter_s* meter);
void entityBodyPinata_meFixupEventList(avatar::avatarInst_s* actor, entityBodyPinataSweetNSourMeter_s* meter, uint32_t eventId, int32_t overrideValue);
int32_t entityBodyPinataSweetNSourMeter_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataSweetNSourMeter_s* meter);

}  // namespace detip::native::entity
