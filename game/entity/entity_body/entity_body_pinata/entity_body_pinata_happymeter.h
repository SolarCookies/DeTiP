#pragma once

// entity_body_pinata_happymeter, native: the functions of entity_body_pinata_happymeter.cpp. The value recalculation
// and the blend shape set up are the original's file statics meRecalcHappyMeterValue (82387310) and
// meSetupBlendShapeLists (82387370), named here for the other files that call them.

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityBodyPinataHappyMeterTick(entityBodyPinataInst_s* body, entityBodyPinataHappyMeter_s* meter);
void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityBodyPinataHappyMeter_s* meter, uint32_t event, int32_t value);
int32_t entityBodyPinataHappyMeterGetMode(entityBodyPinataInst_s* body);
int32_t entityBodyPinataHappyMeterGetValue(entityBodyPinataInst_s* body);
void entityBodyPinata_meRecalcHappyMeterValue(avatar::avatarInst_s* inst, entityBodyPinataHappyMeter_s* meter);
void entityBodyPinataHappyMeter_meSetupBlendShapeLists(avatar::avatarInst_s* actor, entityBodyPinataHappyMeter_s* meter);
int32_t entityBodyPinataHappyMeter_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataHappyMeter_s* meter);

}  // namespace detip::native::entity
