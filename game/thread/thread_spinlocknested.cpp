// thread_spinlocknested, native: spin locks the owning thread can take again, and the plain spin lock they build on.

#include <atomic>
#include <thread>

#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
#include <immintrin.h>
#endif

#include "core/native.h"
#include "game/thread/thread.h"

namespace detip::native::thread {

namespace {

// Tries of a spin lock before each yield of the waiting thread's time slice.
constexpr uint32_t kSpinsBeforeYield = 4096;

// Native only: one turn of a spin wait. The core is told the thread is spinning (pause on x86, yield on ARM), which
// frees its pipeline for the other hardware thread of the core and saves power; the original's Xenon loop had a
// hardware thread of its own and needed neither.
void SpinPause() {
#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
  _mm_pause();
#elif defined(_M_ARM64) || defined(__aarch64__) || defined(__arm__)
  __asm__ __volatile__("yield");
#endif
}

// The spin of threadSpinLockLock: lockedThread swapped from -1 (free) to thread, retried until it succeeds (the
// original's lwarx and stwcx. pair), then a full barrier (lwsync). Natively each failed try pauses, and every few
// thousand tries the thread gives its time slice away, so a holder that was preempted gets the core back
// (docs/native_threading.md 11.2). The locks guard a few instructions each, so a try rarely fails.
void SpinUntilLocked(int32_t& lockedThread, uint32_t thread) {
  std::atomic_ref<int32_t> locked(lockedThread);
  uint32_t tries = 0;
  for (;;) {
    int32_t expected = -1;
    if (locked.compare_exchange_strong(expected, static_cast<int32_t>(thread), std::memory_order_acq_rel)) {
      break;
    }
    if (++tries % kSpinsBeforeYield == 0) {
      std::this_thread::yield();
    } else {
      SpinPause();
    }
  }
  std::atomic_thread_fence(std::memory_order_acq_rel);
}

}  // namespace

// threadSpinLockNestedUnlock(head): IDA gives sub_8220AEA0 the beta's name, but the retail code is a list walk folded
// into it: the last node of the singly linked chain *head starts, or null for an empty one.
threadListNode_s* threadSpinLockNestedUnlock(const Ptr<threadListNode_s>* head) {
  threadListNode_s* node = *head;
  if (node == nullptr) {
    return nullptr;
  }
  threadListNode_s* last = node;
  while (node != nullptr) {
    last = node;
    node = node->next;
  }
  return last;
}
DETIP_NATIVE(sub_8220AEA0, threadSpinLockNestedUnlock);

// threadSpinLockNestedUnlock(lock), as the retail build inlines it everywhere: a barrier, then one level less, freed
// at the last. Unmarked: the original has no function of its own for it (the beta's name went to the list walk above).
void threadSpinLockNestedUnlock(threadSpinLockNested_s* lock) {
  std::atomic_thread_fence(std::memory_order_acq_rel);
  const int32_t count = lock->lockCount;
  if (count == 0) {
    std::atomic_ref<int32_t>(lock->lockedThread).store(-1, std::memory_order_release);
  } else {
    lock->lockCount = count - 1;
  }
}

// threadSpinLockLock(spinLock): spins until the lock is free and takes it for the running thread.
void threadSpinLockLock(threadSpinLock_s* spinLock) {
  SpinUntilLocked(spinLock->lockedThread, threadCurrentOwner());
}
DETIP_NATIVE(sub_8228D848, threadSpinLockLock);

// The plain lock's release, inlined by the original: a barrier, then free. Unmarked.
void threadSpinLockUnlock(threadSpinLock_s* spinLock) {
  std::atomic_thread_fence(std::memory_order_acq_rel);
  std::atomic_ref<int32_t>(spinLock->lockedThread).store(-1, std::memory_order_release);
}

// threadSpinLockNestedLock(spinLockNested): one more level when the running thread holds it, else spins until it is
// free and takes it.
void threadSpinLockNestedLock(threadSpinLockNested_s* spinLockNested) {
  const uint32_t thread = threadCurrentOwner();
  if (std::atomic_ref<int32_t>(spinLockNested->lockedThread).load(std::memory_order_relaxed) == static_cast<int32_t>(thread)) {
    ++spinLockNested->lockCount;
    return;
  }
  SpinUntilLocked(spinLockNested->lockedThread, thread);
}
DETIP_NATIVE(sub_8228D8C0, threadSpinLockNestedLock);

}  // namespace detip::native::thread
