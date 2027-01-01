// platform_win32: the clocks, notifications, language and region, launch data, physical memory, crashes and the display
// mode. The movie player is platform_win32_movie.cpp's.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <SDL3/SDL_time.h>

#include "core/native_alloc.h"
#include "platform/platform_guide.h"
#include "platform/platform_log.h"
#include "platform/platform_online.h"
#include "platform/platform_win32_internal.h"

namespace detip::native::platform {

namespace {

using detail::HandleObject;
using detail::WaitResult;

// The console's time base: QueryPerformanceFrequency answered 50 MHz.
constexpr int64_t kPerformanceFrequency = 50'000'000;
constexpr Ticks kTicksPerCounter = kTicksPerSecond / static_cast<Ticks>(kPerformanceFrequency);

constexpr uint32_t kLanguageEnglish = 1;         // XC_LANGUAGE_ENGLISH
constexpr uint32_t kLocaleUnitedStates = 36;     // XC_LOCALE_UNITED_STATES
constexpr uint32_t kGameRegionEverywhere = 0xFFFF;

// The notification areas a listener's mask holds and a notification's id names (its top seven bits).
constexpr uint64_t kNotifyAreaSystem = 1;
constexpr uint64_t kNotifyAreaLive = 2;
constexpr uint32_t kNotifyAreaShift = 25;
constexpr uint32_t kNotifySignInChanged = 0x0000000A;  // XN_SYS_SIGNINCHANGED: the signed in players' bits
constexpr uint32_t kMaxUsers = 4;

std::atomic<uint64_t> gStartupCounter = 0;
std::atomic<ExceptionFilter> gExceptionFilter = nullptr;

void FillSystemTime(const SDL_DateTime& from, SystemTime_s* to) {
  to->year = static_cast<uint16_t>(from.year);
  to->month = static_cast<uint16_t>(from.month);
  to->dayOfWeek = static_cast<uint16_t>(from.day_of_week);
  to->day = static_cast<uint16_t>(from.day);
  to->hour = static_cast<uint16_t>(from.hour);
  to->minute = static_cast<uint16_t>(from.minute);
  to->second = static_cast<uint16_t>(from.second);
  to->milliseconds = static_cast<uint16_t>(from.nanosecond / 1'000'000);
}

// A SYSTEMTIME taken as UTC, as SDL's time; nothing for one that is not a real date and time.
std::optional<SDL_Time> TimeFromSystemTime(const SystemTime_s& time) {
  if (time.month < 1 || time.month > 12 || time.day < 1 || static_cast<int>(time.day) > SDL_GetDaysInMonth(time.year, time.month) || time.hour > 23 || time.minute > 59 || time.second > 59 || time.milliseconds > 999) {
    return std::nullopt;
  }
  SDL_DateTime dateTime = {};
  dateTime.year = time.year;
  dateTime.month = time.month;
  dateTime.day = time.day;
  dateTime.hour = time.hour;
  dateTime.minute = time.minute;
  dateTime.second = time.second;
  dateTime.nanosecond = static_cast<int>(time.milliseconds) * 1'000'000;
  dateTime.utc_offset = 0;
  SDL_Time ticks = 0;
  if (!SDL_DateTimeToTime(&dateTime, &ticks)) {
    return std::nullopt;
  }
  return ticks;
}

// A notification listener behind a handle: the notifications of its areas, oldest first. A waiter is released while it
// holds one.
class ListenerObject final : public HandleObject {
 public:
  explicit ListenerObject(uint64_t areas) : areas_(areas) {}

  bool Hears(uint32_t id) const {
    const uint32_t area = id >> kNotifyAreaShift;
    return area < 64 && (areas_ & (uint64_t{1} << area)) != 0;
  }

  void Push(uint32_t id, uint32_t param) {
    {
      std::lock_guard lock(mutex_);
      queue_.push_back({id, param});
    }
    changed_.notify_all();
  }

  bool Take(uint32_t filter, uint32_t* id, uint32_t* param) {
    std::lock_guard lock(mutex_);
    const auto found = std::ranges::find_if(queue_, [&](const Notification& notification) { return filter == 0 || notification.id == filter; });
    if (found == queue_.end()) {
      return false;
    }
    if (id != nullptr) {
      *id = found->id;
    }
    if (param != nullptr) {
      *param = found->param;
    }
    queue_.erase(found);
    return true;
  }

  WaitResult Wait(std::optional<Ticks> timeout) override {
    std::unique_lock lock(mutex_);
    const auto holds = [&] { return !queue_.empty(); };
    if (!timeout) {
      changed_.wait(lock, holds);
      return WaitResult::kSignalled;
    }
    return changed_.wait_for(lock, std::chrono::nanoseconds(*timeout), holds) ? WaitResult::kSignalled : WaitResult::kTimedOut;
  }

 private:
  struct Notification {
    uint32_t id;
    uint32_t param;
  };

  const uint64_t areas_;
  std::mutex mutex_;
  std::condition_variable changed_;
  std::deque<Notification> queue_;
};

// Every listener made, to post to; made once and never destroyed, as the handle table.
struct Listeners {
  std::mutex mutex;
  std::vector<std::weak_ptr<ListenerObject>> all;
  bool startupSent = false;

  static Listeners& Get() {
    static Listeners* const listeners = new Listeners;
    return *listeners;
  }
};

uint32_t SignedInUsers() {
  uint32_t users = 0;
  for (uint32_t user = 0; user < kMaxUsers; ++user) {
    if (online::GetSignInState(user) != online::SignInState::kNotSignedIn) {
      users |= 1u << user;
    }
  }
  return users;
}

// The launch data handed to the next title (none is ever handed to this one).
struct LaunchData {
  std::mutex mutex;
  std::vector<uint8_t> bytes;
  bool set = false;

  static LaunchData& Get() {
    static LaunchData* const data = new LaunchData;
    return *data;
  }
};

// The program ends where the console would have left the title: the log closed first so its last line is kept.
void EndProgram(int code) {
  LogCloseFile();
  std::_Exit(code);
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Clocks
// ---------------------------------------------------------------------------------------------------------------------

uint64_t QueryPerformanceCounter() {
  return GameNow() / kTicksPerCounter;
}

int64_t PerformanceFrequency() {
  return kPerformanceFrequency;
}

void PerformanceCounterStart() {
  gStartupCounter = QueryPerformanceCounter();
}

uint64_t StartupPerformanceCounter() {
  return gStartupCounter;
}

uint64_t platformGetBootCounter() {
  return gStartupCounter;
}

int64_t PerformanceCounterSinceStart() {
  return static_cast<int64_t>(QueryPerformanceCounter() - gStartupCounter);
}

uint32_t TickCount() {
  return static_cast<uint32_t>(GameNow() / 1'000'000u);
}

void SystemTimeGet(SystemTime_s* time) {
  SDL_DateTime dateTime = {};
  if (time == nullptr || !SDL_TimeToDateTime(GameWallClock().utcNanoseconds, &dateTime, false)) {
    return;
  }
  FillSystemTime(dateTime, time);
}

void SystemTimeToLocalTime(const SystemTime_s* utc, SystemTime_s* local) {
  if (utc == nullptr || local == nullptr) {
    return;
  }
  const std::optional<SDL_Time> ticks = TimeFromSystemTime(*utc);
  SDL_DateTime dateTime = {};
  // The game clock's time zone (the recording's when it is virtual) as an offset, else the host's.
  const bool converted = ticks && (GameClockIsVirtual() ? SDL_TimeToDateTime(*ticks + static_cast<SDL_Time>(GameWallClock().utcOffsetSeconds) * 1'000'000'000, &dateTime, false) : SDL_TimeToDateTime(*ticks, &dateTime, true));
  if (!converted) {
    *local = *utc;
    return;
  }
  FillSystemTime(dateTime, local);
}

int32_t SystemTimeToFileTime(const SystemTime_s* time, FileTime_s* fileTime) {
  const std::optional<SDL_Time> ticks = time != nullptr ? TimeFromSystemTime(*time) : std::nullopt;
  if (!ticks || fileTime == nullptr) {
    SetLastError(detail::kErrorInvalidParameter);
    return 0;
  }
  SDL_TimeToWindows(*ticks, &fileTime->lowDateTime, &fileTime->highDateTime);
  return 1;
}

int32_t FileTimeCompare(const FileTime_s* first, const FileTime_s* second) {
  const uint64_t a = (static_cast<uint64_t>(first->highDateTime) << 32) | first->lowDateTime;
  const uint64_t b = (static_cast<uint64_t>(second->highDateTime) << 32) | second->lowDateTime;
  return a < b ? -1 : (a > b ? 1 : 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// Notifications
// ---------------------------------------------------------------------------------------------------------------------

Handle NotifyCreateListener(uint64_t areas) {
  auto listener = std::make_shared<ListenerObject>(areas);
  Listeners& listeners = Listeners::Get();
  {
    std::lock_guard lock(listeners.mutex);
    std::erase_if(listeners.all, [](const std::weak_ptr<ListenerObject>& weak) { return weak.expired(); });
    listeners.all.push_back(listener);
    // A title that has just started is told who is signed in, once, on its first system listener.
    if ((areas & kNotifyAreaSystem) != 0 && !listeners.startupSent) {
      listeners.startupSent = true;
      listener->Push(kNotifySignInChanged, SignedInUsers());
    }
    // A Live listener made after the Live account signed in is told Live is connected (the guide told the ones before).
    if ((areas & kNotifyAreaLive) != 0 && guide::LiveAccount()) {
      listener->Push(guide::kNotifyLiveConnectionChanged, guide::kLiveLogonConnectionEstablished);
    }
  }
  const Handle handle = detail::HandleAdd(std::move(listener));
  return handle != kInvalidHandle ? handle : 0;
}

uint32_t NotifyGetNext(uint32_t listener, uint32_t filter, uint32_t* id, uint32_t* param) {
  const std::shared_ptr<ListenerObject> object = detail::HandleFindAs<ListenerObject>(listener);
  if (!object) {
    SetLastError(detail::kErrorInvalidHandle);
    return 0;
  }
  return object->Take(filter, id, param) ? 1u : 0u;
}

void NotifyPost(uint32_t id, uint32_t param) {
  Listeners& listeners = Listeners::Get();
  std::lock_guard lock(listeners.mutex);
  for (const std::weak_ptr<ListenerObject>& weak : listeners.all) {
    if (const std::shared_ptr<ListenerObject> listener = weak.lock(); listener && listener->Hears(id)) {
      listener->Push(id, param);
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The system
// ---------------------------------------------------------------------------------------------------------------------

uint32_t GetLanguage() {
  return kLanguageEnglish;
}

uint32_t GetLocale() {
  return kLocaleUnitedStates;
}

uint32_t GetGameRegion() {
  return kGameRegionEverywhere;
}

int32_t LoaderGetLaunchDataSize(uint32_t* size) {
  LaunchData& launch = LaunchData::Get();
  std::lock_guard lock(launch.mutex);
  if (!launch.set) {
    return static_cast<int32_t>(detail::kErrorNotFound);
  }
  if (size != nullptr) {
    *size = static_cast<uint32_t>(launch.bytes.size());
  }
  return 0;
}

int32_t LoaderGetLaunchData(void* data, uint32_t size) {
  LaunchData& launch = LaunchData::Get();
  std::lock_guard lock(launch.mutex);
  if (!launch.set) {
    return static_cast<int32_t>(detail::kErrorNotFound);
  }
  if (data != nullptr) {
    std::memcpy(data, launch.bytes.data(), std::min<size_t>(size, launch.bytes.size()));
  }
  return 0;
}

void LoaderSetLaunchData(const void* data, uint32_t size) {
  LaunchData& launch = LaunchData::Get();
  std::lock_guard lock(launch.mutex);
  const auto* const bytes = static_cast<const uint8_t*>(data);
  launch.bytes.assign(bytes, bytes + (data != nullptr ? size : 0u));
  launch.set = true;
}

void LaunchNewImage(const char* image, uint32_t flags) {
  const bool dashboard = image == nullptr || *image == 0;
  LogInfo("platform: the game launches {}; there is nothing else to run, so the program ends", dashboard ? std::string("the dashboard") : std::string(image));
  EndProgram(0);
}

void ShowDirtyDiscError(uint32_t userIndex) {
  LogError("platform: the game could not read its data (the console's dirty disc screen, which it runs on behind); the install may be incomplete");
}

uint32_t PhysicalAllocationSize(const void* block) {
  return static_cast<uint32_t>(native::AllocationSize(block));
}

void PhysicalFree(void* block) {
  native::Free(block);
}

ExceptionFilter SetUnhandledExceptionFilter(ExceptionFilter filter) {
  return gExceptionFilter.exchange(filter);
}

void GetVideoMode(VideoMode_s* mode) {
  if (mode == nullptr) {
    return;
  }
  *mode = {};
  mode->displayWidth = 1280;
  mode->displayHeight = 720;
  mode->isInterlaced = 0;
  mode->isWideScreen = 1;
  mode->isHiDef = 1;
  mode->refreshRate = static_cast<float>(kRetraceRate);
  mode->videoStandard = 1;  // NTSC M
}

}  // namespace detip::native::platform
