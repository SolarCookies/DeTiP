#include "platform/platform_thread.h"

#include <chrono>

#include <SDL3/SDL_cpuinfo.h>
#include <SDL3/SDL_thread.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <pthread.h>
#endif

#include "core/profile.h"

namespace detip::native::platform {

void Event::Set() {
  {
    std::lock_guard lock(mutex_);
    set_ = true;
  }
  if (autoReset_) {
    signal_.notify_one();
  } else {
    signal_.notify_all();
  }
}

void Event::Reset() {
  std::lock_guard lock(mutex_);
  set_ = false;
}

bool Event::IsSet() const {
  std::lock_guard lock(mutex_);
  return set_;
}

void Event::Wait() {
  std::unique_lock lock(mutex_);
  signal_.wait(lock, [&] { return set_; });
  if (autoReset_) set_ = false;
}

bool Event::WaitFor(Ticks timeout) {
  std::unique_lock lock(mutex_);
  if (!signal_.wait_for(lock, std::chrono::nanoseconds(timeout), [&] { return set_; })) return false;
  if (autoReset_) set_ = false;
  return true;
}

Thread::Thread(std::string name, ThreadPriority priority, std::function<void()> body) : name_(std::move(name)) {
  thread_ = std::thread([name = name_, priority, body = std::move(body)] {
    SetCurrentThreadName(name);
    SetCurrentThreadPriority(priority);
    body();
  });
}

Thread::~Thread() {
  Join();
}

Thread& Thread::operator=(Thread&& other) {
  if (this != &other) {
    Join();
    name_ = std::move(other.name_);
    thread_ = std::move(other.thread_);
  }
  return *this;
}

void Thread::Join() {
  if (thread_.joinable()) thread_.join();
}

// The system's thread name (Linux keeps 15 characters and the terminator; Apple names only the calling thread), and the
// profiler's (core/profile.h), which copies it.
void SetCurrentThreadName(const std::string& name) {
#if defined(_WIN32)
  const std::wstring wide(name.begin(), name.end());
  SetThreadDescription(GetCurrentThread(), wide.c_str());
#elif defined(__APPLE__)
  pthread_setname_np(name.c_str());
#elif !defined(__SWITCH__)  // the console's threads have no names
  pthread_setname_np(pthread_self(), name.substr(0, 15).c_str());
#endif
  DETIP_THREAD_NAME(name.c_str());
}

namespace {

// Windows' background mode lowers the thread's priority and that of its disk reads. It also marks the memory the thread
// fills as the first to be paged out, which what it reads for the game is not to be, so that is put back.
bool SetBackground() {
#if defined(_WIN32)
  if (!SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN)) return false;
  MEMORY_PRIORITY_INFORMATION memory{.MemoryPriority = MEMORY_PRIORITY_NORMAL};
  return SetThreadInformation(GetCurrentThread(), ThreadMemoryPriority, &memory, sizeof(memory)) != 0;
#else
  return SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
#endif
}

}  // namespace

bool SetCurrentThreadPriority(ThreadPriority priority) {
  switch (priority) {
    case ThreadPriority::kBackground: return SetBackground();
    case ThreadPriority::kLow: return SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
    case ThreadPriority::kNormal: return SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_NORMAL);
    case ThreadPriority::kHigh: return SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    case ThreadPriority::kTimeCritical: return SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_TIME_CRITICAL);
  }
  return false;
}

namespace {
thread_local uint32_t tCurrentSlot = kNoSlot;
}  // namespace

void SetCurrentThreadSlot(uint32_t slot) {
  tCurrentSlot = slot;
}

uint32_t CurrentThreadSlot() {
  return tCurrentSlot;
}

uint32_t CpuCount() {
  const int cores = SDL_GetNumLogicalCPUCores();
  return cores > 0 ? static_cast<uint32_t>(cores) : 1;
}

void YieldThread() {
  std::this_thread::yield();
}

}  // namespace detip::native::platform
