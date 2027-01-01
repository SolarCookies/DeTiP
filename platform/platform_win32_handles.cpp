// platform_win32: the handle table, the last error, threads, thread local slots, events, waits and sleeping.

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <format>
#include <mutex>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <utility>

#include <SDL3/SDL_timer.h>

#include "platform/platform_log.h"
#include "platform/platform_thread.h"
#include "platform/platform_win32_internal.h"

namespace detip::native::platform {

namespace {

using detail::HandleObject;
using detail::WaitResult;

constexpr uint32_t kWaitObject0 = 0;
constexpr uint32_t kWaitTimeout = 258;
constexpr uint32_t kWaitFailed = 0xFFFFFFFFu;
constexpr uint32_t kWaitIoCompletion = 192;
constexpr uint32_t kInfinite = 0xFFFFFFFFu;

// Handles count up in fours from here, as a Win32 process's do, and skip 0 and kInvalidHandle when they wrap.
constexpr Handle kFirstHandle = 0x100;
constexpr Handle kHandleStep = 4;

constexpr uint32_t kTlsSlots = 64;  // TLS_MINIMUM_AVAILABLE
constexpr uint32_t kTlsOutOfIndexes = 0xFFFFFFFFu;

std::optional<Ticks> TimeoutTicks(uint32_t milliseconds) {
  if (milliseconds == kInfinite) {
    return std::nullopt;
  }
  return static_cast<Ticks>(milliseconds) * 1'000'000u;
}

// The table of open handles. It is made once and never destroyed: game threads still wait on their handles while the
// program's statics are torn down at exit.
class HandleTable {
 public:
  static HandleTable& Get() {
    static HandleTable* const table = new HandleTable;
    return *table;
  }

  Handle Add(std::shared_ptr<HandleObject> object) {
    std::lock_guard lock(mutex_);
    for (;;) {
      const Handle handle = next_;
      next_ += kHandleStep;
      if (next_ < kFirstHandle || next_ == kInvalidHandle) {
        next_ = kFirstHandle;
      }
      if (!objects_.contains(handle)) {
        objects_.emplace(handle, std::move(object));
        return handle;
      }
    }
  }

  std::shared_ptr<HandleObject> Find(Handle handle) {
    std::lock_guard lock(mutex_);
    const auto found = objects_.find(handle);
    return found != objects_.end() ? found->second : nullptr;
  }

  bool Remove(Handle handle) {
    std::shared_ptr<HandleObject> removed;
    {
      std::lock_guard lock(mutex_);
      const auto found = objects_.find(handle);
      if (found == objects_.end()) {
        return false;
      }
      removed = std::move(found->second);
      objects_.erase(found);
    }
    return true;  // the object goes once its last holder lets go, outside the lock
  }

 private:
  std::mutex mutex_;
  std::unordered_map<Handle, std::shared_ptr<HandleObject>> objects_;
  Handle next_ = kFirstHandle;
};

// An event behind a handle.
class EventObject final : public HandleObject {
 public:
  EventObject(bool manualReset, bool initiallySet) : event_(manualReset ? Event::Mode::kManual : Event::Mode::kAuto, initiallySet) {}

  void Set() { event_.Set(); }
  void Reset() { event_.Reset(); }

  WaitResult Wait(std::optional<Ticks> timeout) override {
    if (!timeout) {
      event_.Wait();
      return WaitResult::kSignalled;
    }
    return event_.WaitFor(*timeout) ? WaitResult::kSignalled : WaitResult::kTimedOut;
  }

 private:
  Event event_;
};

// A thread behind a handle: its id, its suspend count (it runs once that is 0), and its exit code once it ends. A
// waiter is released when it ends.
class ThreadObject final : public HandleObject {
 public:
  ThreadObject(uint32_t id, uint32_t suspendCount) : id_(id), suspendCount_(suspendCount) {}

  uint32_t Id() const { return id_; }

  void Resume() {
    {
      std::lock_guard lock(mutex_);
      if (suspendCount_ == 0) {
        return;
      }
      --suspendCount_;
      if (suspendCount_ != 0) {
        return;
      }
    }
    changed_.notify_all();
  }

  void WaitUntilResumed() {
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [&] { return suspendCount_ == 0; });
  }

  void Exit(uint32_t code) {
    {
      std::lock_guard lock(mutex_);
      exited_ = true;
      exitCode_ = code;
    }
    changed_.notify_all();
  }

  uint32_t ExitCode() const {
    std::lock_guard lock(mutex_);
    return exited_ ? exitCode_ : kThreadStillActive;
  }

  void SetProcessor(uint32_t processor) {
    std::lock_guard lock(mutex_);
    processor_ = processor;
  }

  WaitResult Wait(std::optional<Ticks> timeout) override {
    std::unique_lock lock(mutex_);
    if (!timeout) {
      changed_.wait(lock, [&] { return exited_; });
      return WaitResult::kSignalled;
    }
    return changed_.wait_for(lock, std::chrono::nanoseconds(*timeout), [&] { return exited_; }) ? WaitResult::kSignalled : WaitResult::kTimedOut;
  }

 private:
  const uint32_t id_;
  mutable std::mutex mutex_;
  std::condition_variable changed_;
  uint32_t suspendCount_;
  bool exited_ = false;
  uint32_t exitCode_ = 0;
  uint32_t processor_ = 0;  // the console's hardware thread; kept, the host places threads itself
};

// Thread ids count up in fours from 4, as Win32's do; never 0 (the render device's "no owner") or -1 (a free spin
// lock).
std::atomic<uint32_t> gNextThreadId = 4;

thread_local uint32_t tThreadId = 0;
thread_local std::shared_ptr<ThreadObject> tThreadObject;
thread_local uint32_t tLastError = 0;
thread_local uint32_t tLastExtendedError = 0;
thread_local std::array<uint32_t, kTlsSlots> tTlsValues = {};
thread_local std::deque<std::function<void()>> tCompletions;

std::atomic<uint32_t> gTlsSlotsUsed = 0;

uint32_t NewThreadId() {
  return gNextThreadId.fetch_add(4);
}

// The calling thread's object, made the first time a thread the platform did not start (the main thread) asks.
const std::shared_ptr<ThreadObject>& CurrentThreadObject() {
  if (!tThreadObject) {
    tThreadObject = std::make_shared<ThreadObject>(CurrentThreadId(), 0);
  }
  return tThreadObject;
}

// Runs the calling thread's queued completions; whether there were any.
bool RunCompletions() {
  if (tCompletions.empty()) {
    return false;
  }
  // A completion may start another read, which queues for the next alertable sleep, not this one.
  std::deque<std::function<void()>> ready = std::exchange(tCompletions, {});
  for (std::function<void()>& completion : ready) {
    completion();
  }
  return true;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Shared with the other parts (platform_win32_internal.h)
// ---------------------------------------------------------------------------------------------------------------------

namespace detail {

Handle HandleAdd(std::shared_ptr<HandleObject> object) {
  return object ? HandleTable::Get().Add(std::move(object)) : kInvalidHandle;
}

std::shared_ptr<HandleObject> HandleFind(Handle handle) {
  return HandleTable::Get().Find(handle);
}

void SignalEvent(Handle event) {
  if (event == 0) {
    return;
  }
  if (const std::shared_ptr<EventObject> object = HandleFindAs<EventObject>(event)) {
    object->Set();
  }
}

void QueueCompletion(std::function<void()> completion) {
  tCompletions.push_back(std::move(completion));
}

void SetLastExtendedError(uint32_t error) {
  tLastExtendedError = error;
}

uint32_t LastExtendedError() {
  return tLastExtendedError;
}

}  // namespace detail

// ---------------------------------------------------------------------------------------------------------------------
// Handles, the last error
// ---------------------------------------------------------------------------------------------------------------------

int32_t HandleClose(Handle handle) {
  if (!HandleTable::Get().Remove(handle)) {
    SetLastError(detail::kErrorInvalidHandle);
    return 0;
  }
  return 1;
}

uint32_t HandleWait(Handle handle, uint32_t timeout) {
  const std::shared_ptr<HandleObject> object = detail::HandleFind(handle);
  if (!object) {
    SetLastError(detail::kErrorInvalidHandle);
    return kWaitFailed;
  }
  switch (object->Wait(TimeoutTicks(timeout))) {
    case WaitResult::kSignalled: return kWaitObject0;
    case WaitResult::kTimedOut: return kWaitTimeout;
    case WaitResult::kNotWaitable: break;
  }
  SetLastError(detail::kErrorInvalidHandle);
  return kWaitFailed;
}

uint32_t GetLastError() {
  return tLastError;
}

uint32_t LastError() {
  return tLastError;
}

void SetLastError(uint32_t error) {
  tLastError = error;
}

// ---------------------------------------------------------------------------------------------------------------------
// Threads and thread local slots
// ---------------------------------------------------------------------------------------------------------------------

Handle ThreadCreate(uint32_t stackSize, ThreadEntry entry, void* parameter, uint32_t flags, uint32_t* threadId) {
  if (entry == nullptr) {
    SetLastError(detail::kErrorInvalidParameter);
    return kInvalidHandle;
  }
  const uint32_t id = NewThreadId();
  auto object = std::make_shared<ThreadObject>(id, (flags & kThreadCreateSuspended) != 0 ? 1u : 0u);
  const Handle handle = detail::HandleAdd(object);
  try {
    // Detached: the thread holds its own object, and a game thread that never returns must not hold up the exit.
    std::thread([object, entry, parameter] {
      tThreadId = object->Id();
      tThreadObject = object;
      SetCurrentThreadName(std::format("game thread {}", object->Id()));
      object->WaitUntilResumed();
      object->Exit(entry(parameter));
    }).detach();
  } catch (const std::system_error& error) {
    LogError("platform: a thread could not be started: {}", error.what());
    HandleClose(handle);
    SetLastError(detail::kErrorNotEnoughMemory);
    return kInvalidHandle;
  }
  if (threadId != nullptr) {
    *threadId = id;
  }
  return handle;
}

void ResumeThread(uint32_t handle) {
  if (const std::shared_ptr<ThreadObject> thread = detail::HandleFindAs<ThreadObject>(handle)) {
    thread->Resume();
  } else {
    SetLastError(detail::kErrorInvalidHandle);
  }
}

void ThreadSetProcessor(Handle thread, uint32_t processor) {
  if (const std::shared_ptr<ThreadObject> object = detail::HandleFindAs<ThreadObject>(thread)) {
    object->SetProcessor(processor);
  }
}

uint32_t ThreadGetExitCode(Handle thread) {
  if (const std::shared_ptr<ThreadObject> object = detail::HandleFindAs<ThreadObject>(thread)) {
    return object->ExitCode();
  }
  SetLastError(detail::kErrorInvalidHandle);
  return 0;
}

uint32_t CurrentThreadId() {
  if (tThreadId == 0) {
    tThreadId = NewThreadId();
  }
  return tThreadId;
}

Handle CurrentThreadHandle() {
  return detail::HandleAdd(CurrentThreadObject());
}

uint32_t TlsAlloc() {
  uint32_t used = gTlsSlotsUsed.load();
  do {
    if (used >= kTlsSlots) {
      return kTlsOutOfIndexes;
    }
  } while (!gTlsSlotsUsed.compare_exchange_weak(used, used + 1));
  return used;
}

void TlsSetValue(uint32_t index, uint32_t value) {
  if (index < kTlsSlots) {
    tTlsValues[index] = value;
  } else {
    SetLastError(detail::kErrorInvalidParameter);
  }
}

uint32_t TlsGetValue(uint32_t index) {
  if (index < kTlsSlots) {
    return tTlsValues[index];
  }
  SetLastError(detail::kErrorInvalidParameter);
  return 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Events and sleeping
// ---------------------------------------------------------------------------------------------------------------------

Handle EventCreate(int32_t manualReset, int32_t initialState, const char* name) {
  return detail::HandleAdd(std::make_shared<EventObject>(manualReset != 0, initialState != 0));
}

void* EventCreate() {
  return reinterpret_cast<void*>(static_cast<uintptr_t>(EventCreate(0, 0, nullptr)));
}

int32_t EventSet(Handle event) {
  const std::shared_ptr<EventObject> object = detail::HandleFindAs<EventObject>(event);
  if (!object) {
    SetLastError(detail::kErrorInvalidHandle);
    return 0;
  }
  object->Set();
  return 1;
}

int32_t EventReset(Handle event) {
  const std::shared_ptr<EventObject> object = detail::HandleFindAs<EventObject>(event);
  if (!object) {
    SetLastError(detail::kErrorInvalidHandle);
    return 0;
  }
  object->Reset();
  return 1;
}

uint32_t SleepEx(uint32_t milliseconds, int32_t alertable) {
  // Completions are only ever queued by the thread itself, so those waiting now are all an alertable sleep will see.
  if (alertable != 0 && RunCompletions()) {
    return kWaitIoCompletion;
  }
  SleepMilliseconds(milliseconds);
  return 0;
}

void SleepMilliseconds(uint32_t milliseconds) {
  if (milliseconds == 0) {
    std::this_thread::yield();
  } else {
    SDL_Delay(milliseconds);
  }
}

}  // namespace detip::native::platform
