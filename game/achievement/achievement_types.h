#pragma once

// achievement, native: the achievement queues (stage 1 game/achievement/achievement_types.h), one per controller, each
// written to the online service one entry at a time.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/fs/fs_pending.h"
#include "game/live/live_online_pending.h"

namespace detip::native::achievement {

// achievementQueueEntry_s: one achievement waiting to be written for a player.
struct achievementQueueEntry_s {
  uint32_t achievementId;  // +0x00
  uint8_t unknown_04[4];   // +0x04
  uint64_t playerXUID;     // +0x08
  uint32_t toBeAwarded;    // +0x10
  uint8_t unknown_14[4];   // +0x14
};

inline constexpr uint32_t kAchievementQueueEntries = 15;

// achievementQueue_s: the queue of one controller.
struct achievementQueue_s {
  achievementQueueEntry_s list[kAchievementQueueEntries];    // +0x000
  platform::AsyncResult_s overlapped;                        // +0x168
  uint32_t isBusy;                                           // +0x184 a write is in flight
  platform::online::UserAchievement_s achievementInfo;       // +0x188 what the write in flight awards
};

inline constexpr uint32_t kAchievementQueues = 4;

// achievementWorkspace_s (the guest's at 0x83D268A8): the queues by controller.
struct achievementWorkspace_s {
  achievementQueue_s queue[kAchievementQueues];
};

static_assert(sizeof(achievementQueueEntry_s) == 0x18);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(achievementQueue_s, overlapped) == 0x168 && offsetof(achievementQueue_s, isBusy) == 0x184 && sizeof(achievementQueue_s) == 0x190);
static_assert(sizeof(achievementWorkspace_s) == 0x640);
#endif

}  // namespace detip::native::achievement
