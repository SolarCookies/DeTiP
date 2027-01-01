#pragma once

// entity_body_pinata_deflect, native: the functions of entity_body_pinata_deflect.cpp.

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityBodyPinataDeflectSetPriorityFromLogicalSize(entityBodyPinataInst_s* body);
void entityBodyPinataDeflectSignalContact(entityBodyPinataInst_s* body, avatar::avatarInst_s* other);
int32_t entityBodyPinataDeflect_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataDeflect_s* deflect);

}  // namespace detip::native::entity
