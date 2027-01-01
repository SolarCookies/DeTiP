#pragma once

// entity mind pinata animal pathignore, native: the avatars an animal's path finding ignores for a tick: the extra
// path costs their nodes get and take back.

#include "game/entity/entity_mind_types.h"

namespace detip::native::entity {

void entityMindPinataAnimalPathIgnorePreTick(entityMindPinataAnimalInst_s* mind);
void entityMindPinataAnimalPathIgnorePostTick(entityMindPinataAnimalInst_s* mind);
void entityMindPinataAnimalPathIgnoreAdd(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity
