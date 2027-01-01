// live_xts_local, native: XTS, the title's own web service (xenontv_pending.h, app_pending.h): the crates' delivery
// (XTS_PinataServiceGift) and the received crates' check (XTS_PinataServiceRetrieveForUser), which the game only calls
// for a player signed in to Live.
//
// Without a Live service there is no title service to reach, as on a console whose service is gone: its start fails,
// the digital objects console goes inactive and a crate sent to someone else is rolled back to its sender
// (appMainDigitalObjectsGiftData).
//
// With RexLiveless's mock Live (platform_online.h) the service is a mock too, answering at once on the game thread so a
// replay gets the same answers at the same frames: it starts and grants the gift permission, so the digital objects
// console goes active and the game lists the player's friends for a crate (the friends list's digital objects check);
// it takes every crate sent to a friend (the crate is delivered, the friends being canned), and holds none for the
// player. A crate the player sends to themselves never reaches it (the gift to self path, flag 0x10).
//
// Signed in to a RexLiveless server the service is the server's crate API (platform_guide.h SendCrate, ReceiveCrates),
// under the native program's own title (kOnlineTitleId): a crate goes to the friend, who collects it at their next
// check, and the crates sent to the player come in at theirs. The answers come from a later frame, on the game thread
// (platform::guide::Frame), to the same callbacks the console's service answered.
//
// A photo the player submits (XTS_PhotoSubmit, from the journal's photos) goes to the Live service too
// (platform_guide.h SubmitPhoto): the server keeps it with the game's photo record under the title, the mock takes it.
// Its task runs until the service answers, from a later frame on the game thread, so a replay sees it end at the same
// frame; the photo's id is the result the game is handed then.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "game/app/app.h"
#include "game/app/app_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_digitalobjects_ida.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_garden_pending.h"
#include "game/xenontv/xenontv_pending.h"
#include "platform/platform_guide.h"
#include "platform/platform_log.h"
#include "platform/platform_online.h"

namespace detip::native::platform::online {

namespace {

constexpr uint32_t kSuccess = 0;
constexpr uint32_t kUnreachable = 0x80072743u;  // HRESULT_FROM_WIN32(WSAENETUNREACH): there is no service to reach
constexpr uint32_t kMockTask = 1;               // the one task the mock service hands out, always done

constexpr uint32_t kFailed = 0x80004005u;      // E_FAIL: the server did not take the crate, or could not be asked

bool HasService() {
  return GetLiveService() != LiveService::kNone;
}

bool HasServer() {
  return GetLiveService() == LiveService::kServer;
}

// The server's answer to a retrieval, which XTS_PinataServiceRetrieveForUser_OnCommit hands back to
// PinataServiceRetrieveParseResults as its response: the crates handed over and how many more wait.
struct ServerResponse {
  std::vector<guide::Crate> crates;
  uint32_t waiting = 0;
};

// The photo submits under way (XTS_PhotoSubmit's tasks): each done once the Live service answers.
struct PhotoTask {
  bool done = false;
  bool ok = false;
  uint32_t id = 0;
  uint32_t* result = nullptr;  // where the game wants the photo's id, written once the task is continued after its end
};

struct PhotoTasks {
  std::mutex mutex;
  std::map<uint32_t, std::shared_ptr<PhotoTask>> running;
  uint32_t next = 0x100;  // task handles, apart from the mock service's one (kMockTask)
};

PhotoTasks& Photos() {
  static PhotoTasks tasks;
  return tasks;
}

constexpr int32_t kTaskRunning = 2;              // XTS_TaskContinue: still under way
constexpr int32_t kTaskFailed = static_cast<int32_t>(0x80500001u);  // the service did not take it

}  // namespace

// XTS_PinataInitialize: the service set up for the console's logger, its task done at once.
uint32_t XtsInitialize([[maybe_unused]] void* logger, [[maybe_unused]] const char* profile, [[maybe_unused]] const char* logName, uint32_t* task) {
  if (task != nullptr) {
    *task = HasService() ? kMockTask : 0;
  }
  return HasService() ? kSuccess : kUnreachable;
}

uint32_t XtsSetNetworkEventHandler([[maybe_unused]] void* handler) {
  return kSuccess;
}

// XTS_TaskContinue: every task of the mock is done (0); without a service none can go on.
uint32_t XtsTaskContinue([[maybe_unused]] uint32_t task) {
  return HasService() ? kSuccess : kUnreachable;
}

uint32_t XtsTaskClose([[maybe_unused]] uint32_t task) {
  return kSuccess;
}

// XTS_WebServicesSecurityHasPermission: the gift permission, granted by the mock.
int32_t XtsWebServicesSecurityHasPermission([[maybe_unused]] uint32_t user, [[maybe_unused]] const char16_t* permission, uint8_t* granted, uint32_t* task) {
  if (granted != nullptr) {
    *granted = HasService() ? 1 : 0;
  }
  if (task != nullptr) {
    *task = HasService() ? kMockTask : 0;
  }
  return static_cast<int32_t>(HasService() ? kSuccess : kUnreachable);
}

// XTS_PinataServiceGift: the crate taken by the mock service for its receiver, committed at once; or sent to the server,
// committed or rolled back when it answers. The game's description and data are copied for that answer.
void PinataServiceGift(uint32_t userIndex, uint64_t sendTo, const char16_t* description, uint32_t size, const void* data, uint32_t context) {
  if (!HasServer()) {
    LogInfo("online: the mock title service delivers a crate of {} bytes to {:016X}", size, sendTo);
    app::XTS_PinataServiceGift_OnCommit(userIndex, sendTo, description, size, data, context);
    return;
  }
  auto text = std::make_shared<std::u16string>(description != nullptr ? description : u"");
  const auto* const bytes = static_cast<const uint8_t*>(data);
  auto crate = std::make_shared<std::vector<uint8_t>>(bytes, bytes + size);
  LogInfo("online: a crate of {} bytes goes to {:016X} through the server", size, sendTo);
  const auto answer = [userIndex, sendTo, context, text, crate](bool sent) {
    const uint32_t length = static_cast<uint32_t>(crate->size());
    if (sent) {
      app::XTS_PinataServiceGift_OnCommit(userIndex, sendTo, text->c_str(), length, crate->data(), context);
    } else {
      app::XTS_PinataServiceGift_OnRollback(userIndex, sendTo, text->c_str(), length, crate->data(), kFailed);
    }
  };
  if (!guide::SendCrate(sendTo, *text, *crate, answer)) {
    answer(false);
  }
}

// XTS_PinataServiceRetrieveForUser: the crates held for the player, none with the mock (the check ends at once); from
// the server, the check ends when it answers.
void PinataServiceRetrieveForUser(uint32_t userIndex, uint32_t maxResults, [[maybe_unused]] uint32_t context) {
  if (!HasServer()) {
    app::XTS_PinataServiceRetrieveForUser_OnCommit(userIndex, 0, nullptr);
    return;
  }
  const bool asked = guide::ReceiveCrates(maxResults, [userIndex](bool ok, std::vector<guide::Crate> crates, uint32_t waiting) {
    if (!ok) {
      app::XTS_PinataServiceRetrieveForUser_OnRollback(userIndex, 0, kFailed);
      return;
    }
    if (!crates.empty()) {
      LogInfo("online: {} crates come from the server ({} more wait)", crates.size(), waiting);
    }
    const ServerResponse response{std::move(crates), waiting};
    app::XTS_PinataServiceRetrieveForUser_OnCommit(userIndex, 0, &response);
  });
  if (!asked) {
    app::XTS_PinataServiceRetrieveForUser_OnRollback(userIndex, 0, kFailed);
  }
}

// XTS_PinataServiceRetrieveForUser_ParseResults: the gifts of the answer, as many as are asked for, each with its
// description and data (the server's answer, a ServerResponse); the mock's answer (none) holds no gifts.
int32_t PinataServiceRetrieveParseResults(const void* response, uint32_t maxResults, uint32_t* count, PinataServiceResult_s* results, uint32_t* total) {
  *count = 0;
  *total = 0;
  if (response == nullptr) {
    return 0;
  }
  const auto* const answer = static_cast<const ServerResponse*>(response);
  const size_t given = std::min<size_t>(answer->crates.size(), maxResults);
  for (size_t i = 0; i < given; ++i) {
    const guide::Crate& crate = answer->crates[i];
    PinataServiceResult_s& result = results[i];
    result = {};
    crate.description.copy(result.description, std::size(result.description) - 1);
    result.size = static_cast<uint32_t>(crate.data.size());
    std::memcpy(result.data, crate.data.data(), std::min(crate.data.size(), sizeof(result.data)));
  }
  *count = static_cast<uint32_t>(given);
  *total = static_cast<uint32_t>(given) + answer->waiting;
  return 0;
}

// XTS_PhotoSubmit(user, stats, size, data, result, timeout, task): the photo (its JPEG) and the game's photo record sent
// to the Live service, a task handed back that runs until the service answers. Without a service there is none to
// reach, which the game reports as it did for an unreachable title server.
int32_t PhotoSubmit([[maybe_unused]] uint32_t user, const void* stats, uint32_t size, const void* data, uint32_t* result, [[maybe_unused]] uint32_t timeout, uint32_t* task) {
  if (!HasService() || data == nullptr || size == 0 || task == nullptr) {
    return static_cast<int32_t>(kUnreachable);
  }
  const auto* const record = static_cast<const uint8_t*>(stats);
  std::vector<uint8_t> statsBytes;
  if (record != nullptr) {
    statsBytes.assign(record, record + sizeof(support::supportPinataPhotoStats_s));
  }
  const auto* const jpeg = static_cast<const uint8_t*>(data);
  auto photo = std::make_shared<PhotoTask>();
  photo->result = result;
  PhotoTasks& tasks = Photos();
  uint32_t handle = 0;
  {
    std::lock_guard lock(tasks.mutex);
    handle = tasks.next++;
    tasks.running[handle] = photo;
  }
  LogInfo("online: a photo of {} bytes goes to the Live service", size);
  const bool sent = guide::SubmitPhoto(std::move(statsBytes), std::vector<uint8_t>(jpeg, jpeg + size), [photo](bool ok, uint32_t id) {
    std::lock_guard lock(Photos().mutex);
    photo->ok = ok;
    photo->id = id;
    photo->done = true;
    if (ok) {
      LogInfo("online: the Live service took the photo as {}", id);
    }
  });
  if (!sent) {
    std::lock_guard lock(tasks.mutex);
    tasks.running.erase(handle);
    return static_cast<int32_t>(kUnreachable);
  }
  *task = handle;
  return 0;
}

// XTS_TaskContinue(task) for a photo submit: running until the service answers, then 0 with the photo's id written to
// the game's result, or a failure. Any other task is the mock's, always done.
int32_t TaskContinue(uint32_t task) {
  PhotoTasks& tasks = Photos();
  std::lock_guard lock(tasks.mutex);
  const auto found = tasks.running.find(task);
  if (found == tasks.running.end()) {
    return HasService() ? 0 : static_cast<int32_t>(kUnreachable);
  }
  PhotoTask& photo = *found->second;
  if (!photo.done) {
    return kTaskRunning;
  }
  if (!photo.ok) {
    return kTaskFailed;
  }
  if (photo.result != nullptr) {
    *photo.result = photo.id;
  }
  return 0;
}

// XTS_TaskClose(task): the task let go; a photo submit still running is forgotten (its answer goes nowhere).
uint32_t TaskClose(uint32_t task) {
  PhotoTasks& tasks = Photos();
  std::lock_guard lock(tasks.mutex);
  tasks.running.erase(task);
  return kSuccess;
}

}  // namespace detip::native::platform::online
