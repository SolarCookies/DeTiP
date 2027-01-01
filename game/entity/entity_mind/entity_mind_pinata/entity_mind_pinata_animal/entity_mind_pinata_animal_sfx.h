#pragma once

// entity mind pinata animal sfx, native: the animal's idle sounds: up to three from its sound database, one at a random
// time while it stands still.

#include <cstdint>

#include "game/entity/entity_mind_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityMindPinataAnimalSfxConstruct(entityMindPinataAnimalInst_s* mind, const entityMindPinataAnimalParams_s* params);
void entityMindPinataAnimalSfxTick(entityMindPinataAnimalInst_s* mind);
int32_t entityMindPinataAnimalSfxDatabase_Serialise(serialise::serialiseStream_s* stream, entityMindPinataAnimalSfxDatabase_s* sfxDatabase);

}  // namespace detip::native::entity
