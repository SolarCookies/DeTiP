#pragma once

// presence, native: the rich presence queues (stage 1 game/presence), each function marked with its guest symbol where
// it is defined.

#include <cstdint>

#include "game/presence/presence_types.h"

namespace detip::native::presence {

// The workspace (the guest's at 0x83DBCCC0), a native allocation made on first use. appMainInit clears it.
presenceWorkspace_s* presenceGetWorkspace();

// An entry of a controller's queue, which the player fills in place (player_inst.cpp).
presenceQueueEntry_s* presenceGetQueueEntry(uint8_t index, uint32_t entry);

int32_t presenceTick();
uint32_t mePresenceGetFreeEntry(uint8_t index, int32_t type, uint32_t propertyID);
void mePresenceWriteEntry(uint8_t index);

}  // namespace detip::native::presence
