#pragma once

// thread, native: the structures of stage 1 game/thread/thread_types.h on host data: spin locks, the message mailboxes
// and the thread table.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"

namespace detip::native::platform {

using Handle = uint32_t;  // as game/fs/fs_pending.h: a number the platform hands out for an event

}  // namespace detip::native::platform

namespace detip::native::thread {

// threadSpinLock_s: the owning thread's id, -1 when free.
struct threadSpinLock_s {
  int32_t lockedThread;  // +0x00
};

// threadSpinLockNested_s: a spin lock its owner can take again.
struct threadSpinLockNested_s {
  int32_t lockedThread;  // +0x00
  int32_t lockCount;     // +0x04 extra times the owner took it
};

// threadMsg_s: the header of a message, its payload after it (threadMsgGetPayload).
struct threadMsg_s {
  ds::dsLinkedQueueNode_s node;  // +0x00
  uint32_t msgId;                // +0x04 threadMsgId_e
  uint32_t sender;               // +0x08 thread id
  uint32_t destination;          // +0x0C thread id
};

// A thread's mailbox: the memory its messages come from, the lock, the queue and the event that wakes the thread.
struct threadMsgMailbox_s {
  ds::dsMemoryContainer_s memory;     // +0x00
  threadSpinLockNested_s lock;        // +0x20
  ds::dsLinkedQueueSentinel_s queue;  // +0x28
  platform::Handle event;             // +0x30
};

inline constexpr int kThreadCount = 8;

// The thread module's globals (0x83A54EC0 on the guest). The thread id's TLS slot is the platform's thread slot.
struct threadMsgWorkspace_s {
  uint32_t threadIdTlsIndex;                    // +0x00 unused natively
  uint8_t unknown_04[4];                        // +0x04
  threadMsgMailbox_s mailboxes[kThreadCount];   // +0x08
  int32_t initialised;                          // +0x1A8
};

// One thread of the thread table (0x83A54E60 on the guest).
struct threadMainThread_s {
  uint32_t handle;        // +0x00 the platform's handle of the thread
  uint8_t unknown_04[4];  // +0x04
  int32_t started;        // +0x08 set by the thread itself in threadMainInitThread
  int32_t flag;           // +0x0C a thread with either flag set is not resumed (meaning unknown)
};

inline constexpr int kMainThreadCount = 6;

// A node of the singly linked chains the folded list walk (threadSpinLockNestedUnlock, sub_8220AEA0) follows: each
// node's first field is the next.
struct threadListNode_s {
  Ptr<threadListNode_s> next;
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/thread/thread_types.h).
static_assert(sizeof(threadSpinLock_s) == 0x4 && sizeof(threadSpinLockNested_s) == 0x8 && sizeof(threadMsg_s) == 0x10);
static_assert(sizeof(threadMsgMailbox_s) == 0x34 && sizeof(threadMsgWorkspace_s) == 0x1AC && sizeof(threadMainThread_s) == 0x10);
#endif

}  // namespace detip::native::thread
