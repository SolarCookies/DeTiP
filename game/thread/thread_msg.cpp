// thread_msg, native: messages between the game's threads, one mailbox (memory, lock, queue, wake event) per thread.

#include <cassert>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rest.h"
#include "game/thread/thread.h"
#include "game/thread/thread_pending.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"
#include "platform/platform_win32.h"

namespace detip::native::thread {

namespace {

constexpr uint32_t kMailboxMemory = 16384;
constexpr uint32_t kWaitSignalled = 0;  // HandleWait's answer when the event was set (WAIT_OBJECT_0)

// The byte size of each message type (threadMsgId_e) on the guest, header included (the table at 0x820E8F60).
constexpr uint32_t kGuestMessageSizes[] = {0, 16, 16, 16, 20, 16, 24, 16, 16, 20, 16, 16, 14900, 48, 20, 16, 16, 16, 16, 16, 16, 236, 36, 36, 28, 36, 24};
constexpr uint32_t kGuestHeaderBytes = 16;

// The payload starts after the native header, aligned for any field.
constexpr uint32_t kPayloadOffset = (sizeof(threadMsg_s) + 7) & ~7u;

// The native size of a message: the payloads are other modules' structures, which in 64 bit mode may hold pointers.
// No field of a guest structure grows more than twice natively, so the payload gets twice the guest's bytes.
uint32_t MessageSize(uint32_t msgId) {
  const uint32_t guest = kGuestMessageSizes[msgId];
  const uint32_t payload = guest > kGuestHeaderBytes ? guest - kGuestHeaderBytes : 0;
#if DETIP_NATIVE_POINTER_BITS == 32
  return kPayloadOffset + payload;
#else
  return kPayloadOffset + payload * 2;
#endif
}

// threadSpinLockNestedUnlock as the retail build inlines it.
void NestedUnlock(threadSpinLockNested_s* lock) {
  threadSpinLockNestedUnlock(lock);
}

}  // namespace

threadMsgWorkspace_s* threadMsgGetWorkspace() {
  static threadMsgWorkspace_s* const workspace = static_cast<threadMsgWorkspace_s*>(AllocateCleared(sizeof(threadMsgWorkspace_s)));
  return workspace;
}

threadMainThread_s* threadMainGetThreads() {
  static threadMainThread_s* const threads = static_cast<threadMainThread_s*>(AllocateCleared(sizeof(threadMainThread_s) * kMainThreadCount));
  return threads;
}

namespace {

// A thread without a game slot reached a table kept per slot: reported once per thread, and slot 0's entry given as
// before the check (a debug build stops here instead).
uint32_t SlotMissing() {
  thread_local bool reported = false;
  if (!reported) {
    reported = true;
    platform::LogError("thread: a thread the game never gave a slot (platform thread {}) reached a table kept per slot; it is given slot 0's entry (docs/native_threading.md 4.3)", platform::CurrentThreadId());
  }
  assert(false && "a thread without a game slot reached a table kept per slot");
  return 0;
}

}  // namespace

uint32_t threadCurrentId() {
  const uint32_t slot = platform::CurrentThreadSlot();
  if (slot < static_cast<uint32_t>(kThreadCount)) [[likely]] {
    return slot;
  }
  return SlotMissing();
}

uint32_t threadCurrentOwner() {
  return platform::CurrentThreadSlot();
}

}  // namespace detip::native::thread

namespace detip::native::ml {

// The same slot as threadCurrentId: each game thread's id, given it as it starts (meThreadStart, and the main thread in
// main_ReleaseNotOptBuild). While this was a link stub answering 0, the render job thread drew its models with the game
// thread's draw workspace, so the game thread's draw mode and basis leaked into the jobs' records now and then.
uint32_t mlThreadId() {
  return thread::threadCurrentId();
}

}  // namespace detip::native::ml

namespace detip::native::thread {

// threadMsgInit(): every thread's mailbox made: 16 KB of message memory, a free lock, an empty queue and its wake event
// ("Thread Pool n"; the "Inbox n" name is formatted first and overwritten).
void threadMsgInit() {
  threadMsgWorkspace_s* workspace = threadMsgGetWorkspace();
  for (int i = 0; i < kThreadCount; ++i) {
    threadMsgMailbox_s& mailbox = workspace->mailboxes[i];
    ds::dsMemoryContainer_s& memory = mailbox.memory;
    std::memset(&memory, 0, sizeof(memory));
    memory.firstUnit.node.prevPtr = nullptr;
    memory.firstUnit.node.nextPtr = nullptr;
    memory.firstUnit.sizeAllocated = kMailboxMemory;
    uint8_t* const base = static_cast<uint8_t*>(gl::glMemAlloc(kMailboxMemory));
    memory.lastUnit = &memory.firstUnit;
    memory.firstUnit.base = base;
    memory.firstUnit.top = base;
    memory.allocSize = kMailboxMemory;
    memory.alwaysClear = 0;
    mailbox.lock.lockedThread = -1;
    mailbox.lock.lockCount = 0;
    mailbox.queue.first = nullptr;
    mailbox.queue.last = nullptr;
    char name[32];
    std::snprintf(name, sizeof(name), "Inbox %d", i);
    std::snprintf(name, sizeof(name), "Thread Pool %d", i);
    mailbox.event = platform::EventCreate(0, 0, name);
  }
  workspace->initialised = 1;
}
DETIP_NATIVE(sub_8228D598, threadMsgInit);

// threadMsgCreate(msgId, destination, msgPtr): a new message of msgId's size queued in destination's mailbox, from the
// running thread, into *msgPtr. The mailbox stays locked until threadMsgSend.
void threadMsgCreate(uint32_t msgId, uint32_t destination, threadMsg_s** msgPtr) {
  threadMsgMailbox_s& mailbox = threadMsgGetWorkspace()->mailboxes[destination];
  threadSpinLockNestedLock(&mailbox.lock);
  threadMsg_s* msg = static_cast<threadMsg_s*>(ds::dsMemoryContainerAlloc(&mailbox.memory, MessageSize(msgId), 1, 8));
  ds::dsLinkedQueueSentinel_s& queue = mailbox.queue;
  if (queue.first == nullptr) {
    queue.first = &msg->node;
  }
  if (ds::dsLinkedQueueNode_s* last = queue.last) {
    last->next = &msg->node;
  }
  queue.last = &msg->node;
  msg->msgId = msgId;
  msg->node.next = nullptr;
  msg->sender = threadCurrentOwner();
  msg->destination = destination;
  *msgPtr = msg;
}
DETIP_NATIVE(sub_8228D690, threadMsgCreate);

// threadMsgSend(msg): the destination's mailbox unlocked (threadMsgCreate locked it) and its thread woken. The guest
// returns SetEvent's result, which no caller reads.
void threadMsgSend(threadMsg_s* msg) {
  threadMsgMailbox_s& mailbox = threadMsgGetWorkspace()->mailboxes[msg->destination];
  NestedUnlock(&mailbox.lock);
  platform::EventSet(mailbox.event);
}
DETIP_NATIVE(sub_8228D748, threadMsgSend);

// threadMsgGetNextMail(): the running thread's next message, taken off its queue, or null when there is none (then its
// message memory is freed, every message being handled).
threadMsg_s* threadMsgGetNextMail() {
  threadMsgMailbox_s& mailbox = threadMsgGetWorkspace()->mailboxes[threadCurrentId()];
  threadSpinLockNestedLock(&mailbox.lock);
  ds::dsLinkedQueueSentinel_s& queue = mailbox.queue;
  ds::dsLinkedQueueNode_s* const node = queue.first;
  if (node == queue.last) {
    queue.last = nullptr;
  }
  if (node != nullptr) {
    ds::dsLinkedQueueNode_s* const next = node->next;
    node->next = nullptr;
    queue.first = next;
  } else {
    ds::dsMemoryContainerFreeAll(&mailbox.memory, 1);
  }
  NestedUnlock(&mailbox.lock);
  return reinterpret_cast<threadMsg_s*>(node);
}
DETIP_NATIVE(sub_8228D790, threadMsgGetNextMail);

uint32_t threadMsgGetId(const threadMsg_s* msg) {
  return msg->msgId;
}

void* threadMsgGetPayload(threadMsg_s* msg) {
  return reinterpret_cast<uint8_t*>(msg) + kPayloadOffset;
}

bool threadMsgWaitForMail(uint32_t timeoutMs) {
  const platform::Handle event = threadMsgGetWorkspace()->mailboxes[threadCurrentId()].event;
  return platform::HandleWait(event, timeoutMs) == kWaitSignalled;
}

}  // namespace detip::native::thread
