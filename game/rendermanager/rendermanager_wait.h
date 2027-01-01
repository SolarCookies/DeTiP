#pragma once

// rendermanager_wait, native only: how the game thread (slot 0) and the render job thread (slot 2) wait for each other
// (docs/native_threading.md 11.2). On the Xenon each spun on a hardware thread of its own; natively a waiting thread
// sleeps, so it gives its core back. None of it changes what either thread does once the wait is over: the words are
// the original's, set and read at the same points, and only the time a thread spends asleep differs.

#include <atomic>
#include <cstdint>

namespace detip::native::rendermanager {

// The longest the game thread sleeps between two looks at a render job's busy word (milliseconds). The word is cleared
// by the job's finished mail, which wakes it at once; the limit covers a word cleared without mail (a scene purge
// clears the screen mask's on the render job thread).
inline constexpr uint32_t kJobWaitSleepMs = 1;

// A flag word another thread waits on, set and its waiters woken.
inline void WaitWordSet(int32_t& word, int32_t value) {
  std::atomic_ref<int32_t> ref(word);
  ref.store(value, std::memory_order_release);
  ref.notify_all();
}

// The calling thread asleep while the flag word holds `value` (WaitWordSet wakes it).
inline void WaitWordWhile(int32_t& word, int32_t value) {
  std::atomic_ref<int32_t> ref(word);
  while (ref.load(std::memory_order_acquire) == value) {
    ref.wait(value, std::memory_order_acquire);
  }
}

}  // namespace detip::native::rendermanager
