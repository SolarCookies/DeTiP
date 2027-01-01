#pragma once

// entity body pinata animal impact, native: what a spade hit does to an animal (stage 1
// entity_body_pinata_animal_impact.cpp).

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityBodyPinataAnimal_meHandleSpadeHit(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalImpact_s* hit, uint32_t strength, uint32_t player, cursor::cursorInst_s* cursor);
void entityBodyPinataAnimal_meHandleHiredHelpSpadeHit(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalImpact_s* impact, uint32_t kind, avatar::avatarInst_s* actor);
int32_t entityBodyPinataAnimalImpact_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalImpact_s* impact);

}  // namespace detip::native::entity
