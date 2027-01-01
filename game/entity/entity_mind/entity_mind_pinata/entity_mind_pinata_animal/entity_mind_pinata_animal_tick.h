#pragma once

// entity mind pinata animal tick, native: the animal mind's tick (its table's tick): its mood, the surfaces it walks
// onto, its ignored avatars, the actor mind's tick, its trap and its gates.

#include "game/actor/actor_types.h"

namespace detip::native::entity {

void _entityMindPinataAnimalTick(actor::actorMindInst_s* mind, pad::padInfo_s* pad);

}  // namespace detip::native::entity
