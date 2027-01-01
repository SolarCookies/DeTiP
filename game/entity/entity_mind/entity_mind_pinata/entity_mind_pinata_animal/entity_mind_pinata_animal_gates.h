#pragma once

// entity mind pinata animal gates, native: the gates an animal mind opens, closes and keeps out of its paths, and their
// save.

#include <cstdint>

#include "game/entity/entity_mind_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityMindPinataAnimalGatesTick(entityMindPinataAnimalInst_s* mind);
void entityMindPinataAnimalGatesAddGateAsNotInPath(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* gate);
void entityMindPinataAnimal_meSetGateToOpenOrClose(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* gate, uint32_t open);
int32_t entityMindPinataAnimalGateInst_Serialise(serialise::serialiseStream_s* stream, entityMindPinataAnimalGateInst_s* gate);

}  // namespace detip::native::entity
