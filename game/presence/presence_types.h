#pragma once

// presence, native: the rich presence queues (stage 1 game/presence/presence.cpp), one per controller, oldest entry
// first, each written to the online service one entry at a time.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/fs/fs_pending.h"

namespace detip::native::presence {

// presenceQueueType_e: what an entry sets. Retail has two more property types than the beta's five (their sizes from
// mePresenceWriteEntry's jump table: 4, 8, 4, 8, 4, 8).
enum presenceQueueType_e : uint32_t {
  presenceQueueType_None = 0,
  presenceQueueType_Context = 1,
  presenceQueueType_PresenceS32 = 2,
  presenceQueueType_PresenceS64 = 3,
  presenceQueueType_PresenceF32 = 4,
  presenceQueueType_PresenceF64 = 5,
  presenceQueueType_Last = 7,
};

// presenceQueueEntry_s: one context or property to set.
struct presenceQueueEntry_s {
  uint32_t type;        // +0x00 presenceQueueType_e
  uint32_t context;     // +0x04 the presence context's value
  uint32_t propertyID;  // +0x08
  uint8_t unknown_0C[4];
  uint64_t value;       // +0x10 4 or 8 bytes by type
};

inline constexpr uint32_t kPresenceQueueEntries = 16;

// presenceQueue_s: the queue of one controller.
struct presenceQueue_s {
  presenceQueueEntry_s list[kPresenceQueueEntries];  // +0x000
  platform::AsyncResult_s overlapped;                // +0x180
  uint32_t isBusy;                                   // +0x19C list[0] is being written
};

inline constexpr uint32_t kPresenceQueues = 4;

// presenceWorkspace_s (the guest's at 0x83DBCCC0): the queues by controller.
struct presenceWorkspace_s {
  presenceQueue_s queue[kPresenceQueues];
};

static_assert(sizeof(presenceQueueEntry_s) == 0x18);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(presenceQueue_s) == 0x1A0 && sizeof(presenceWorkspace_s) == 0x680);
#endif

}  // namespace detip::native::presence
