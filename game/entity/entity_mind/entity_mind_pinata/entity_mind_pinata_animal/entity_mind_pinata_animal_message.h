#pragma once

// entity mind pinata animal message, native: the animal mind's messages (its table's message handler), and forgetting
// an avatar that leaves.

#include <cstdint>

#include "game/actor/actor_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity {

uint32_t _entityMindPinataAnimalMessageHandler(actor::actorMindInst_s* mind, obj::objMsg_s* msg);

}  // namespace detip::native::entity
