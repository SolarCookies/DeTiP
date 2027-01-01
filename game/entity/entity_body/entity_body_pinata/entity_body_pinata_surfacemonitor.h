#pragma once

// entity_body_pinata_surfacemonitor, native: the functions of entity_body_pinata_surfacemonitor.cpp. The paving update
// is the original's file static meUpdatePaving (82389D98), named here for the position monitor that calls it.

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityBodyPinataSurfaceMonitorTick(entityBodyPinataInst_s* body);
int32_t entityBodyPinataSurfaceMonitor_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataSurfaceMonitor_s* surfaceMonitor);
void entityBodyPinataSweetNSourMeterTick(entityBodyPinataInst_s* body, entityBodyPinataSweetNSourMeter_s* meter);
void entityBodyPinata_meUpdatePaving(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, garden::gardenMain_s* garden);
void entityBodyPinata_meReleasePavingSlab(avatar::avatarInst_s* slab);  // native only: the release both callers inline

}  // namespace detip::native::entity
