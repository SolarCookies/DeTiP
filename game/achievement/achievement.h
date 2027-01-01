#pragma once

// achievement, native: the per controller achievement queues (stage 1 game/achievement), each function marked with its
// guest symbol where it is defined.

#include <cstdint>

#include "game/achievement/achievement_types.h"

namespace detip::native::achievement {

// The workspace (the guest's at 0x83D268A8), a native allocation made on first use. appMainInit clears it, and the
// game queues entries into it in place.
achievementWorkspace_s* achievementGetWorkspace();

int32_t achievementMainTick();
void meWriteNextAchievement(uint8_t index);

// Native only, what the scene control's award does inline in the original: the achievement queued for the controller's
// player in the first free entry of its queue (false when all are taken), and whether a write is in flight for it.
bool achievementQueueAdd(uint32_t index, uint32_t achievementId, uint64_t xuid);
uint32_t achievementQueueIsBusy(uint32_t index);

}  // namespace detip::native::achievement
