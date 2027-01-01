#pragma once

// Threads and the waiting the standard library leaves out. std::thread, std::mutex, std::atomic and
// std::counting_semaphore are used as they are; this adds what the game's threads needed from the console:
//
// * Event: a signal threads wait on, reset by hand or by the one wait it releases (the kernel's events).
// * Thread: a std::thread that names itself and takes a priority, so a debugger and a profiler can tell them apart.
// * A per thread slot number the game gives each of its threads (it kept one in thread local storage and its maths
//   indexes per thread scratch by it).

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include "platform/platform_time.h"

namespace detip::native::platform {

class Event {
 public:
  enum class Mode : uint8_t {
    kManual,  // stays set until Reset; releases every waiter
    kAuto,    // a wait that returns takes the signal, so each Set releases one waiter
  };

  explicit Event(Mode mode, bool initiallySet = false) : autoReset_(mode == Mode::kAuto), set_(initiallySet) {}
  Event(const Event&) = delete;
  Event& operator=(const Event&) = delete;

  void Set();
  void Reset();
  bool IsSet() const;

  void Wait();
  // Waits at most `timeout`; true when the event was set, false when the time ran out.
  bool WaitFor(Ticks timeout);

 private:
  mutable std::mutex mutex_;
  std::condition_variable signal_;
  const bool autoReset_;
  bool set_;
};

enum class ThreadPriority : uint8_t {
  kBackground,  // low, and where the system can its reads of the disk go behind every other thread's
  kLow,
  kNormal,
  kHigh,
  kTimeCritical,
};

// A joining thread that names itself and sets its priority before it runs `body`. Destroying a Thread waits for it.
class Thread {
 public:
  Thread() = default;
  Thread(std::string name, ThreadPriority priority, std::function<void()> body);
  ~Thread();
  Thread(Thread&&) = default;
  Thread& operator=(Thread&&);
  Thread(const Thread&) = delete;
  Thread& operator=(const Thread&) = delete;

  bool Joinable() const { return thread_.joinable(); }
  void Join();
  const std::string& Name() const { return name_; }

 private:
  std::string name_;
  std::thread thread_;
};

// Names the calling thread (shown by debuggers and profilers).
void SetCurrentThreadName(const std::string& name);
// Sets the calling thread's priority. False when the system refused.
bool SetCurrentThreadPriority(ThreadPriority priority);

// The slot of a thread the game never gave one (the render thread, the audio threads, the writers): no table kept per
// slot accepts it, and as a lock's owner it never passes for the main thread's slot 0 (docs/native_threading.md 4.3).
inline constexpr uint32_t kNoSlot = 0xFFFFu;

// The calling thread's slot number, which the game gives each thread it makes. kNoSlot for a thread never given one.
void SetCurrentThreadSlot(uint32_t slot);
uint32_t CurrentThreadSlot();

// Logical processor cores.
uint32_t CpuCount();

// Gives the rest of the calling thread's time slice away.
void YieldThread();

}  // namespace detip::native::platform
