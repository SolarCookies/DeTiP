#pragma once

// entity_body_pinata_halo, native: the functions of entity_body_pinata_halo.cpp.

#include <cstdint>

#include "game/entity/entity_body_types.h"
#include "game/scene/scene_fwd.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityBodyPinataHaloShow(entityBodyPinataHalo_s* halo, const char* asset, float time, app::appScene_s* scene);
void entityBodyPinataHaloDestruct(entityBodyPinataHalo_s* halo, app::appScene_s* scene);
void entityBodyPinataHaloTick(entityBodyPinataHalo_s* halo);
int32_t entityBodyPinataHaloEffect_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataHaloEffect_s* effect);
int32_t entityBodyPinataHalo_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataHalo_s* halo);

}  // namespace detip::native::entity
