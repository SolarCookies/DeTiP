#include "platform/platform_online.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "platform/platform_files.h"
#include "platform/platform_guide.h"
#include "platform/platform_log.h"
#include "platform/platform_win32_internal.h"

namespace detip::native::platform::online {

namespace {

std::atomic<LiveService> gLiveService{LiveService::kNone};
std::string gLiveServer;  // set once at the start, before anything reads it

// An async call ended: its result, what it produced and its extended error (the result's, or the one given), the
// result stored last so a caller polling it sees the rest. Without an async state the extended error is the thread's.
uint32_t Finish(AsyncResult_s* async, uint32_t result, uint32_t produced = 0, uint32_t extendedError = 0) {
  const uint32_t extended = extendedError != 0 ? extendedError : detail::HresultFromWin32(result);
  if (async == nullptr) {
    detail::SetLastExtendedError(extended);
    return result;
  }
  async->internalHigh = produced;
  async->extendedError = extended;
  std::atomic_ref<uint32_t>(async->internalLow).store(result, std::memory_order_release);
  detail::SignalEvent(async->event);
  return result;
}

// A friends enumeration (XFriendsCreateEnumerator's handle): the player, the first friend and how many a step gives,
// and whether its one step was taken. The Live service's answer comes to the step through a weak reference, so a
// handle closed while its step is pending is left alone.
class FriendsEnumerator final : public detail::HandleObject {
 public:
  FriendsEnumerator(uint32_t user, uint32_t start, uint32_t count) : user_(user), start_(start), count_(count) {}

  uint32_t Step(const std::shared_ptr<FriendsEnumerator>& self, void* buffer, uint32_t bufferSize, uint32_t* itemCount, AsyncResult_s* async) {
    {
      std::lock_guard lock(mutex_);
      if (stepped_ || async == nullptr) {
        // The end, as the console's enumerations answer it (one step gives every friend asked for).
        if (itemCount != nullptr) {
          *itemCount = 0;
        }
        if (async != nullptr) {
          return Finish(async, detail::kErrorFunctionFailed, 0, detail::HresultFromWin32(detail::kErrorNoMoreFiles));
        }
        return Finish(nullptr, detail::kErrorNoMoreFiles);
      }
      stepped_ = true;
    }
    if (itemCount != nullptr) {
      *itemCount = 0;
    }
    async->internalHigh = 0;
    async->extendedError = 0;
    std::atomic_ref<uint32_t>(async->internalLow).store(detail::kErrorIoPending, std::memory_order_release);
    const std::weak_ptr<FriendsEnumerator> weak = self;
    const bool asked = guide::ReadFriends([weak, buffer, bufferSize, async](std::vector<guide::Friend> friends) {
      if (const std::shared_ptr<FriendsEnumerator> alive = weak.lock()) {
        alive->Answer(friends, buffer, bufferSize, async);
      }
    });
    if (!asked) {
      Answer({}, buffer, bufferSize, async);
    }
    return detail::kErrorIoPending;
  }

 private:
  // The records of the friends asked for, as many as the buffer holds, and the step ended with their count.
  void Answer(const std::vector<guide::Friend>& friends, void* buffer, uint32_t bufferSize, AsyncResult_s* async) {
    std::lock_guard lock(mutex_);
    const size_t first = std::min<size_t>(start_, friends.size());
    const size_t fits = std::min<size_t>(count_, bufferSize / sizeof(FriendRecord_s));
    const size_t count = std::min(fits, friends.size() - first);
    auto* const records = static_cast<FriendRecord_s*>(buffer);
    for (size_t i = 0; i < count; ++i) {
      const guide::Friend& from = friends[first + i];
      FriendRecord_s record = {};
      record.xuid = from.xuid;
      from.gamertag.copy(record.gamertag, sizeof(record.gamertag) - 1);
      record.state = kFriendOnXbox360 | (from.online ? kFriendOnline : 0u);
      record.presenceLength = static_cast<uint32_t>(from.status.copy(record.presence, std::size(record.presence) - 1));
      std::memcpy(&records[i], &record, sizeof(record));
    }
    LogInfo("online: the friends of player {}: {} given", user_, count);
    Finish(async, detail::kErrorSuccess, static_cast<uint32_t>(count));
  }

  std::mutex mutex_;
  const uint32_t user_;
  const uint32_t start_;
  const uint32_t count_;
  bool stepped_ = false;
};

}  // namespace

void SetLiveService(LiveService service, std::string server) {
  gLiveService = service;
  gLiveServer = std::move(server);
  if (service == LiveService::kMock) {
    LogInfo("online: the first player is signed in to Live (RexLiveless's mock backend)");
  } else if (service == LiveService::kServer) {
    LogInfo("online: the first player is signed in to Live (the RexLiveless server {}) as title {:08X}", gLiveServer.empty() ? "rexliveless.xyz" : gLiveServer, kOnlineTitleId);
  }
}

LiveService GetLiveService() {
  return gLiveService;
}

namespace {

std::atomic<uint64_t> gSystemLinkXuid{0};

#if !defined(_WIN32)
constexpr const char* kDeviceIdFile = "device_id.txt";

// The id in the file, or a new one put there. One that cannot be kept holds for this run.
std::string DeviceId(const std::filesystem::path& file) {
  std::string id;
  if (std::ifstream(file) >> id) return id;
  std::random_device random;
  id = std::format("{:08x}{:08x}{:08x}{:08x}", random(), random(), random(), random());
  std::ofstream out(file, std::ios::trunc);
  out << id << '\n';
  if (!out.flush()) LogWarn("online: {} could not be written, so this device is a new one to others each run", file.string());
  return id;
}
#endif

}  // namespace

void PrepareNetwork() {
#if !defined(_WIN32)
  guide::net::SetDeviceId(DeviceId(PlayerFolder() / kDeviceIdFile));
#endif
}

void SetSystemLinkXuid(uint64_t xuid) {
  gSystemLinkXuid.store(xuid);
  if (xuid != 0) {
    LogInfo("online: System Link is on, the player {:016X} on it", xuid);
  }
}

uint64_t GetSystemLinkXuid() {
  return gSystemLinkXuid.load();
}

uint64_t MakeSystemLinkXuid() {
  constexpr uint64_t kTypeBits = kLocalXuid & 0xFFFF000000000000ull;
  constexpr uint32_t kEnetOffset = 10;
  constexpr uint32_t kEnetBytes = 6;
  guide::net::XnAddr address{};
  guide::net::GetTitleXnAddr(&address);
  uint64_t low = 0;
  for (uint32_t i = 0; i < kEnetBytes; ++i) {
    low = (low << 8) | address[kEnetOffset + i];
  }
  return kTypeBits | low;
}

const std::string& GetLiveServer() {
  return gLiveServer;
}

SignInState GetSignInState(uint32_t user) {
  if (user != 0) {
    return SignInState::kNotSignedIn;
  }
  const bool live = GetLiveService() != LiveService::kNone && !guide::LiveSignInCancelled();
  return live ? SignInState::kSignedInOnline : SignInState::kSignedInLocally;
}

uint64_t GetXuid(uint32_t user) {
  if (user != 0) {
    return 0;
  }
  if (GetSignInState(user) == SignInState::kSignedInOnline) {
    if (const std::optional<guide::Account> account = guide::LiveAccount()) {
      return account->xuid;
    }
  } else if (const uint64_t systemLink = GetSystemLinkXuid(); systemLink != 0) {
    return systemLink;
  }
  return kLocalXuid;
}

uint64_t GetOfflineXuid(uint32_t user) {
  return user == 0 ? kLocalXuid : 0;
}

std::string GetGamertag(uint32_t user) {
  if (user != 0) {
    return "";
  }
  if (GetSignInState(user) == SignInState::kSignedInOnline) {
    if (std::optional<guide::Account> account = guide::LiveAccount()) {
      return std::move(account->gamertag);
    }
  }
  return kLocalGamertag;
}

bool IsOnline() {
  return false;
}

bool CanPlayOnline(uint32_t user) {
  return GetSignInState(user) == SignInState::kSignedInOnline;
}

uint32_t FriendsEnumeratorCreate(uint32_t user, uint32_t start, uint32_t count, uint32_t* bufferSize, Handle* handle) {
  if (count == 0 || handle == nullptr) {
    return Finish(nullptr, detail::kErrorInvalidParameter);
  }
  if (GetSignInState(user) != SignInState::kSignedInOnline) {
    return Finish(nullptr, detail::kErrorNoSuchUser);
  }
  *handle = detail::HandleAdd(std::make_shared<FriendsEnumerator>(user, start, count));
  if (bufferSize != nullptr) {
    *bufferSize = count * static_cast<uint32_t>(sizeof(FriendRecord_s));
  }
  return Finish(nullptr, detail::kErrorSuccess);
}

bool FriendsEnumerate(Handle handle, void* buffer, uint32_t bufferSize, uint32_t* itemCount, AsyncResult_s* async, uint32_t* result) {
  const std::shared_ptr<FriendsEnumerator> enumerator = detail::HandleFindAs<FriendsEnumerator>(handle);
  if (!enumerator) {
    return false;
  }
  *result = buffer != nullptr ? enumerator->Step(enumerator, buffer, bufferSize, itemCount, async) : Finish(async, detail::kErrorInvalidParameter);
  return true;
}

namespace {

// A one step enumeration: its step, and whether it was taken.
class OneStepEnumerator final : public detail::HandleObject {
 public:
  explicit OneStepEnumerator(EnumeratorStep step) : step_(std::move(step)) {}

  uint32_t Step(void* buffer, uint32_t bufferSize, uint32_t* itemCount, AsyncResult_s* async) {
    EnumeratorStep step;
    {
      std::lock_guard lock(mutex_);
      if (stepped_) {
        if (itemCount != nullptr) {
          *itemCount = 0;
        }
        if (async != nullptr) {
          return Finish(async, detail::kErrorFunctionFailed, 0, detail::HresultFromWin32(detail::kErrorNoMoreFiles));
        }
        return Finish(nullptr, detail::kErrorNoMoreFiles);
      }
      stepped_ = true;
      step = std::move(step_);
    }
    if (async == nullptr) {
      uint32_t items = 0;
      const uint32_t result = step(buffer, bufferSize, &items);
      if (itemCount != nullptr) {
        *itemCount = items;
      }
      return Finish(nullptr, result);
    }
    if (itemCount != nullptr) {
      *itemCount = 0;
    }
    async->internalHigh = 0;
    async->extendedError = 0;
    std::atomic_ref<uint32_t>(async->internalLow).store(detail::kErrorIoPending, std::memory_order_release);
    std::thread([step = std::move(step), buffer, bufferSize, async] {
      uint32_t items = 0;
      const uint32_t result = step(buffer, bufferSize, &items);
      Finish(async, result, items);
    }).detach();
    return detail::kErrorIoPending;
  }

 private:
  std::mutex mutex_;
  EnumeratorStep step_;
  bool stepped_ = false;
};

}  // namespace

Handle OneStepEnumeratorCreate(EnumeratorStep step) {
  return detail::HandleAdd(std::make_shared<OneStepEnumerator>(std::move(step)));
}

bool OneStepEnumerate(Handle handle, void* buffer, uint32_t bufferSize, uint32_t* itemCount, AsyncResult_s* async, uint32_t* result) {
  const std::shared_ptr<OneStepEnumerator> enumerator = detail::HandleFindAs<OneStepEnumerator>(handle);
  if (!enumerator) {
    return false;
  }
  *result = buffer != nullptr ? enumerator->Step(buffer, bufferSize, itemCount, async) : Finish(async, detail::kErrorInvalidParameter);
  return true;
}

bool CreateSession(uint32_t user, uint32_t slots, SessionInfo& session) {
  session = {};
  return false;
}

uint32_t FindSessions(uint32_t user, SessionInfo* results, uint32_t maxResults) {
  return 0;
}

bool JoinSession(uint32_t user, const SessionInfo& session) {
  return false;
}

void LeaveSession(uint32_t user) {}

bool InSession() {
  return false;
}

bool AwardAchievement(uint32_t user, uint32_t achievementId) {
  return false;
}

void SetPresence(uint32_t user, uint32_t presenceId) {}

void WriteLeaderboard(uint32_t user, uint32_t board, int64_t score) {}

uint32_t ReadLeaderboard(uint32_t board, uint32_t first, uint32_t count) {
  return 0;
}

uint32_t MarketplaceOfferCount() {
  return 0;
}

}  // namespace detip::native::platform::online
