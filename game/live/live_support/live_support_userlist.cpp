// live_support_userlist, native: requests about a user's list of other users (stage 1
// game/live/live_support/live_support_userlist.cpp): an asynchronous service operation per mode, the names copied out
// of the list, the requests kept on a list and ticked one at a time.

#include <cstring>

#include "core/native.h"
#include "game/live/live_support.h"
#include "game/obj/obj.h"

namespace detip::native::live {

namespace {

constexpr const char16_t* kRequestTitle = u"VP2_ONLINE_STATS.dat";  // 0x82137818

// The names of the request's list copied into its 20 strings, as leaving mode 1 does.
void CopyNames(liveSupportRequest_s* request) {
  platform::online::UserListResults_s* list = request->results;
  for (uint32_t i = 0; i < list->count; ++i) {
    const char16_t* name = list->entries[i].name;
    libcmt::wcsncpy_s(request->names[i], kSupportRequestNameChars, name, kSupportRequestNameChars - 1);
  }
}

}  // namespace

// meLiveSupportRequestSetMode(request, mode) (name proposed): leaving mode 1 copies the list's names into the
// request's strings; modes 1 to 3 start the matching operation, its result kept.
void meLiveSupportRequestSetMode(liveSupportRequest_s* request, uint32_t mode) {
  if (static_cast<uint32_t>(request->state) == mode) {
    return;
  }
  if (request->state == 1) {
    CopyNames(request);
  }
  request->state = static_cast<int32_t>(mode);
  const uint32_t user = request->user;
  if (mode == 1) {
    request->result = platform::online::UserListQuery1(user, request->queryKey, 0, kSupportRequestNames, request->size, request->results, &request->overlapped);
  } else if (mode == 2) {
    request->result = platform::online::UserListQuery2(user, request->queryKey, request->size, request->results, &request->overlapped);
  } else if (mode == 3) {
    request->result = platform::online::UserListQuery3(user, request->queryKey, request->size, request->results, kSupportRequestNames, request->queryOut, &request->overlapped);
  }
}
DETIP_NATIVE(sub_8223DEC0, meLiveSupportRequestSetMode);

// liveSupportRequestCreate(a, value, user, b, data, size) (name proposed): a new request for the user with a copy of
// the data, started when the user is signed in to Live and put on the request list; otherwise released. Returns it, or
// null.
liveSupportRequest_s* liveSupportRequestCreate(uint32_t a, uint32_t value, uint32_t user, uint32_t b, const void* data, uint32_t size) {
  liveSupportRequest_s* request = static_cast<liveSupportRequest_s*>(liveMemAlloc(sizeof(liveSupportRequest_s)));
  request->value = value;
  request->user = user;
  request->ask = 2;
  request->state = 0;
  request->result = 0;
  request->queryKeySize = 255;
  request->pumpOut = 0;
  libcmt::wcsncpy_s(request->title, 32, kRequestTitle, 31);
  request->queryKey[0] = 0;
  request->link.prevPtr = nullptr;
  request->link.nextPtr = nullptr;
  for (uint32_t i = 0; i < kSupportRequestNames; ++i) {
    request->names[i][0] = 0;
  }
  std::memset(&request->overlapped, 0, sizeof(request->overlapped));
  request->size = size;
  if (size != 0) {
    void* copy = liveMemAlloc(size);
    request->results = static_cast<platform::online::UserListResults_s*>(copy);
    if (data != nullptr && request->size != 0 && copy != data) {
      std::memcpy(copy, data, request->size);
    }
  }
  const uint32_t userIndex = request->user;
  request->listType = 3;
  if (liveUserGroupGetWorkspace()->users[userIndex].state == kUserStateActiveLive && platform::online::UserGetSigninState(userIndex) == static_cast<uint32_t>(kUserStateActiveLive)) {
    const uint32_t result = platform::online::UserListStart(request->user, request->listType, 0, 0, request->title, request->queryKey, &request->queryKeySize);
    request->result = result;
    if (static_cast<int32_t>(obj::objNetSyncCanSync(result)) >= 0) {
      Append(liveSupportRequestGetList(), &request->link);
      return request;
    }
  }
  liveSupportRequestRelease(request);
  return nullptr;
}
DETIP_NATIVE(sub_8223DFD0, liveSupportRequestCreate);

// liveSupportRequestReleaseAll() (name proposed: the sub process's release): every request released. Returns 0 on the
// guest.
void liveSupportRequestReleaseAll() {
  ds::dsLinkedListNode_s* node = liveSupportRequestGetList()->nextPtr;
  while (node != nullptr) {
    ds::dsLinkedListNode_s* next = node->nextPtr;
    liveSupportRequestRelease(OwnerOf<liveSupportRequest_s>(node));
    node = next;
  }
}
DETIP_NATIVE(sub_8223D8D8, liveSupportRequestReleaseAll);

// liveSupportRequestTick() (name proposed: the sub process's tick): the first request ticked. Returns 0.
int32_t liveSupportRequestTick() {
  ds::dsLinkedListNode_s* node = liveSupportRequestGetList()->nextPtr;
  if (node != nullptr) {
    liveSupportRequest_meTick(OwnerOf<liveSupportRequest_s>(node));
  }
  return 0;
}
DETIP_NATIVE(sub_8223D928, liveSupportRequestTick);

// liveSupportRequestRelease(request) (name proposed): the request out of its mode (mode 1 copies the names first), its
// data freed, taken off the list and freed.
void liveSupportRequestRelease(liveSupportRequest_s* request) {
  const int32_t mode = request->state;
  if (mode != 0) {
    if (mode == 1) {
      CopyNames(request);
    }
    request->state = 0;
  }
  if (request->results) {
    liveMemFree(request->results);
    request->results = nullptr;
    request->size = 0;
  }
  Unlink(&request->link);
  liveMemFree(request);
}
DETIP_NATIVE(sub_8223D960, liveSupportRequestRelease);

}  // namespace detip::native::live
