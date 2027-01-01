// presence, native: per controller queues of rich presence contexts and properties (stage 1
// game/presence/presence.cpp), written to the online service one at a time.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/live/live_online_pending.h"
#include "game/presence/presence.h"

namespace detip::native::presence {

namespace {

constexpr uint32_t kErrorIoPending = 997;
constexpr uint32_t kContextPresence = 0x8001;  // X_CONTEXT_PRESENCE

}  // namespace

presenceWorkspace_s* presenceGetWorkspace() {
  static presenceWorkspace_s* const workspace = New<presenceWorkspace_s>();
  return workspace;
}

presenceQueueEntry_s* presenceGetQueueEntry(uint8_t index, uint32_t entry) {
  return &presenceGetWorkspace()->queue[index].list[entry];
}

// presenceTick(): a finished write drops its entry from the front of its queue; a failed one is retried and an idle
// queue with an entry starts writing it. Nonzero while some controller still has a write to do.
int32_t presenceTick() {
  int32_t pending = 0;
  for (uint32_t index = 0; index < kPresenceQueues; ++index) {
    presenceQueue_s& queue = presenceGetWorkspace()->queue[index];
    if (queue.isBusy != 0) {
      if (queue.overlapped.internalLow == kErrorIoPending) {
        pending = 1;
        continue;
      }
      if (platform::AsyncGetResult(&queue.overlapped, nullptr, 0) == 0) {
        // The original moves 360 bytes, the fifteen entries after the front one.
        std::memmove(&queue.list[0], &queue.list[1], sizeof(presenceQueueEntry_s) * (kPresenceQueueEntries - 1));
        queue.list[kPresenceQueueEntries - 1].type = presenceQueueType_None;
        queue.isBusy = 0;
        std::memset(&queue.overlapped, 0, sizeof(queue.overlapped));
        continue;
      }
    } else if (queue.list[0].type == presenceQueueType_None) {
      continue;
    }
    mePresenceWriteEntry(static_cast<uint8_t>(index));
    pending = 1;
  }
  return pending;
}
DETIP_NATIVE(sub_82254A60, presenceTick);

// mePresenceGetFreeEntry(index, type, propertyID): where controller index queues a new entry: the first free one, or
// a waiting entry (never the front one, which may be in flight) that sets the same context or property. 15 when the
// queue is full.
uint32_t mePresenceGetFreeEntry(uint8_t index, int32_t type, uint32_t propertyID) {
  const presenceQueue_s& queue = presenceGetWorkspace()->queue[index];
  for (uint32_t entry = 0; entry < kPresenceQueueEntries; ++entry) {
    const int32_t entryType = static_cast<int32_t>(queue.list[entry].type);
    if (entryType == 0) {
      return entry;
    }
    if (entry != 0 && entryType == type && (entryType == presenceQueueType_Context || queue.list[entry].propertyID == propertyID)) {
      return entry;
    }
  }
  return kPresenceQueueEntries - 1;
}
DETIP_NATIVE(sub_82254B38, mePresenceGetFreeEntry);

// mePresenceWriteEntry(index): starts writing the front entry of controller index's queue.
void mePresenceWriteEntry(uint8_t index) {
  presenceQueue_s& queue = presenceGetWorkspace()->queue[index];
  const presenceQueueEntry_s& front = queue.list[0];
  const uint32_t type = front.type;
  if (type == presenceQueueType_Context) {
    platform::online::UserSetContextEx(index, kContextPresence, front.context, &queue.overlapped);
  } else if (type >= presenceQueueType_PresenceS32 && type <= presenceQueueType_Last) {
    const uint32_t size = (type % 2 == 0) ? 4u : 8u;
    platform::online::UserSetPropertyEx(index, front.propertyID, size, &front.value, &queue.overlapped);
  }
  queue.isBusy = 1;
}
DETIP_NATIVE(sub_82254B98, mePresenceWriteEntry);

}  // namespace detip::native::presence
