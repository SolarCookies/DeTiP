#pragma once

// thread, native: the game's threads, spin locks and the messages between threads (stage 1 game/thread). The game's
// thread id is the platform's thread slot (platform::CurrentThreadSlot).

#include <cstdint>

#include "game/thread/thread_types.h"

namespace detip::native::thread {

// The module's globals: the mailboxes and the thread table (made cleared on first use, as the guest's start cleared).
threadMsgWorkspace_s* threadMsgGetWorkspace();
threadMainThread_s* threadMainGetThreads();

// The game's id of the running thread (0 to 7), for the tables kept per slot. Inlined everywhere in the original.
// Native only: a thread the game never gave a slot (platform::kNoSlot) has no entry in those tables; threadCurrentId
// reports it once per thread and answers slot 0, as before the check, and a debug build stops there
// (docs/native_threading.md 4.3).
uint32_t threadCurrentId();
// Native only: the running thread's slot as a lock owner and a message's sender, platform::kNoSlot for a thread
// without one, so such a thread never passes for slot 0 when it takes a lock slot 0 holds.
uint32_t threadCurrentOwner();

// thread_main.cpp
void threadMainResumeAllThreads();
void threadMainInitThread();
uint32_t meThreadStart(uint32_t threadParameter);
// Native only: the slot made the calling thread's (platform::SetCurrentThreadSlot) and the thread named by the slot's
// role for debuggers and the profiler (docs/native_threading.md 7.6): main, live s1, render jobs s2, vision s3, file s4,
// imap s5, boot movie s7.
void threadMainSetCurrentSlot(uint32_t slot);

// thread_msg.cpp
void threadMsgInit();
void threadMsgCreate(uint32_t msgId, uint32_t destination, threadMsg_s** msg);
void threadMsgSend(threadMsg_s* msg);
threadMsg_s* threadMsgGetNextMail();
uint32_t threadMsgGetId(const threadMsg_s* msg);
void* threadMsgGetPayload(threadMsg_s* msg);
// Native only: the running thread asleep until mail is sent to it (its mailbox's wake event) or timeoutMs pass
// (kWaitForMailForever for no limit). It may wake for mail it already took, so a caller checks what it waits for again
// (docs/native_threading.md 11.2). Returns whether mail woke it.
inline constexpr uint32_t kWaitForMailForever = 0xFFFFFFFFu;
bool threadMsgWaitForMail(uint32_t timeoutMs);

// thread_spinlocknested.cpp
threadListNode_s* threadSpinLockNestedUnlock(const Ptr<threadListNode_s>* head);
void threadSpinLockNestedUnlock(threadSpinLockNested_s* lock);
void threadSpinLockLock(threadSpinLock_s* spinLock);
void threadSpinLockUnlock(threadSpinLock_s* spinLock);
void threadSpinLockNestedLock(threadSpinLockNested_s* spinLockNested);

}  // namespace detip::native::thread
