#pragma once

// entity body pinata animal colour cycle, native: the colour cycle of the maned animal (tag 69), whose colour
// displacement moves from one mane node to the next (stage 1 entity_body_pinata_animal_colourcycle.cpp).

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityBodyPinataAnimalColourCycleConstruct(entityBodyPinataAnimalColourCycle_s* cycle, avatar::avatarInst_s* actor);
void entityBodyPinataAnimalColourCyclePreAnimUpdate(entityBodyPinataAnimalColourCycle_s* cycle, avatar::avatarInst_s* actor);
void entityBodyPinataAnimalColourCycleDraw(entityBodyPinataAnimalColourCycle_s* cycle, avatar::avatarInst_s* actor);
void entityBodyPinataAnimalColourCycleClear(entityBodyPinataAnimalColourCycle_s* cycle, avatar::avatarInst_s* actor);
int32_t entityBodyPinataAnimalColourCycle_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalColourCycle_s* colourCycle);
int32_t sprintf_s_20(char* buffer, const char* format, ...);

}  // namespace detip::native::entity
