// live_search_inst_live, native: the online session search (stage 1
// game/live/live_search/live_search_inst/live_search_inst_live.cpp): a session search into a results buffer, each
// result parsed by the game and probed for its quality of service.

#include <cstring>

#include "core/native.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kMaxResults = 50;
constexpr uint32_t kQosTypeResults = 3;
constexpr uint32_t kQosListenFlags = 13;  // XNET_QOS_LISTEN_ENABLE | SET_DATA | SET_BITSPERSEC
constexpr uint32_t kQosListenSize = 61;   // the session info and its key

// The Live search's switch from searching or complete to another state, as liveSearchInstLiveSetMode inlines it.
void LeaveState(liveSearchInst_s* search) {
  const int32_t state = static_cast<int32_t>(search->state);
  if (state == 1) {
    std::memset(&liveSearchGetLive()->overlapped, 0, sizeof(platform::AsyncResult_s));
  } else if (state == 2) {
    liveSearchResultsRelease();
    liveQosInstRelease(&search->qos);
  }
}

}  // namespace

// liveSearchInstLiveStartQosListen() (name proposed): the matchmaking session answers QoS probes with the current
// session's info and key. Returns 0. Retail reads the current session with no test of it.
int32_t liveSearchInstLiveStartQosListen() {
  liveSessionInst_s* current = liveSessionGetWorkspace()->current;
  uint8_t data[64] = {};
  std::memcpy(data, &current->info, sizeof(current->info));
  data[60] = static_cast<uint8_t>(current->key);
  liveSessionInst_s* inst = liveSessionInstGetMatchmakingSession();
  if (inst != nullptr) {
    platform::online::QosListen(&inst->info.sessionId, data, kQosListenSize, 0, kQosListenFlags);
  }
  return 0;
}
DETIP_NATIVE(sub_82232FD8, liveSearchInstLiveStartQosListen);

// liveSearchInstLiveBegin(search, procedure, numProperties, properties, numContexts, contexts): a search by the
// default user: the search asked for the buffer size, the buffer allocated, and the search started; the search then
// searching. Returns 0.
int32_t liveSearchInstLiveBegin(liveSearchInst_s* search, uint32_t procedure, uint32_t numProperties, const platform::online::UserProperty_s* properties, uint32_t numContexts, const platform::online::UserContext_s* contexts) {
  liveSearchLive_s* live = liveSearchGetLive();
  const uint32_t userIndex = static_cast<uint32_t>(liveUserGroupGetWorkspace()->defaultUser);
  uint32_t resultsSize = 0;
  platform::online::SessionSearch(procedure, userIndex, kMaxResults, search->numUsers, 0, 0, nullptr, nullptr, &resultsSize, nullptr, &live->overlapped);
  platform::online::SessionSearchResults_s* buffer = static_cast<platform::online::SessionSearchResults_s*>(liveMemAlloc(resultsSize));
  live->results = buffer;
  const uint32_t result = platform::online::SessionSearch(procedure, userIndex, kMaxResults, search->numUsers, numProperties & 0xFFFF, numContexts & 0xFFFF, properties, contexts, &resultsSize, buffer, &live->overlapped);
  if (result != 0 && result != kErrorIoPending) {
    platform::AsyncGetExtendedError(&live->overlapped);
  }
  if (static_cast<int32_t>(search->state) != 1) {
    LeaveState(search);
    search->state = 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82233068, liveSearchInstLiveBegin);

// liveSearchInstLiveSetMode(search, mode): leaving searching clears the overlapped, leaving complete releases the
// results and probes. None cleans up; complete parses every result (through the game's parseLiveData) into the
// results list and probes them, then frees the buffers. Returns 0.
int32_t liveSearchInstLiveSetMode(liveSearchInst_s* search, uint32_t mode) {
  if (search->state == mode) {
    return 0;
  }
  LeaveState(search);
  search->state = mode;
  if (mode == 0) {
    meLiveSearchInstLiveCleanup(search);
    return 0;
  }
  if (mode != 2) {
    return 0;
  }
  liveSearchLive_s* live = liveSearchGetLive();
  void* parsed = liveMemAlloc(search->parseDataSize);
  liveSearchResultsRelease();
  platform::online::SessionSearchResults_s* header = live->results;
  for (uint32_t i = 0; i < header->resultCount; ++i) {
    const platform::online::SessionSearchResult_s* result = &header->results[i];
    search->parseLiveData(search->owner, result, parsed);
    liveSearchResultsAddResult(result, parsed, search->parseDataSize);
    header = live->results;
  }
  if (header->resultCount != 0) {
    liveQosInstInit(&search->qos, kQosTypeResults, 0, nullptr, nullptr, nullptr);
  }
  liveMemFree(parsed);
  liveMemFree(live->results);
  live->results = nullptr;
  return 0;
}
DETIP_NATIVE(sub_82233188, liveSearchInstLiveSetMode);

// meLiveSearchInstLiveCleanup(search): the probes released, the overlapped cleared and the results buffer freed.
void meLiveSearchInstLiveCleanup(liveSearchInst_s* search) {
  liveQosInstRelease(&search->qos);
  liveSearchLive_s* live = liveSearchGetLive();
  std::memset(&live->overlapped, 0, sizeof(live->overlapped));
  if (live->results) {
    liveMemFree(live->results);
    live->results = nullptr;
  }
}
DETIP_NATIVE(sub_822332D8, meLiveSearchInstLiveCleanup);

}  // namespace detip::native::live
