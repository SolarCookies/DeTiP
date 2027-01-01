// live_search_inst, native: the session search (stage 1 game/live/live_search/live_search_inst.cpp), on the online
// service or system link (a broadcast and the replies to it): its start up, tick and end.

#include <cstring>

#include "core/native.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

// The game's name: a format and its two strings (the guest's at 0x82119D30, 0x82119D20 and 0x82119CF8).
constexpr const char* kNameFormat = "%s %s";
constexpr const char* kNameFirst = "Pi";
constexpr const char* kNameSecond = "welcomes you to this system link game.";
constexpr uint32_t kSearchNetworkLive = 1;
constexpr uint32_t kSearchNetworkSystemLink = 2;
constexpr uint32_t kSearchNetworkNone = 3;
constexpr uint32_t kStateSearching = 1;
constexpr uint32_t kStateComplete = 2;
constexpr float kSearchTimeout = 3.0f;  // 8212B3DC

}  // namespace

// liveSearchInstInit(params): the search set up from the params' search callbacks and data size, no network, one
// user, the game's name formatted, and the results, the Live search and the system link timers cleared. Returns 0.
int32_t liveSearchInstInit(const liveMainParams_s* params) {
  liveSearchInst_s* search = liveSearchGetWorkspace();
  search->state = 0;
  search->network = kSearchNetworkNone;
  search->parseDataSize = params->parseDataSize;
  search->parseSystemLinkData = params->parseSystemLinkData;
  search->numUsers = 1;
  search->name[0] = 0;
  search->parseLiveData = params->parseLiveData;
  libcmt::sprintf_s(search->name, sizeof(search->name), kNameFormat, kNameFirst, kNameSecond);
  liveSearchResults_s* results = liveSearchGetResults();
  results->sentinel.prevPtr = nullptr;
  results->count = 0;
  results->sentinel.nextPtr = nullptr;
  liveSearchLive_s* live = liveSearchGetLive();
  live->results = nullptr;
  std::memset(&live->overlapped, 0, sizeof(live->overlapped));
  liveSearchSystemLink_s* systemLink = liveSearchGetSystemLink();
  systemLink->replies = nullptr;
  systemLink->timeout = kSearchTimeout;
  systemLink->resend = 1.0f;
  return 0;
}
DETIP_NATIVE(sub_822339D0, liveSearchInstInit);

// liveSearchRelease() (name proposed: the search sub process's release): the search ended and both kinds cleaned up.
// Returns 0.
int32_t liveSearchRelease() {
  liveSearchInstEnd();
  meLiveSearchInstLiveCleanup(liveSearchGetWorkspace());
  meLiveSearchInstSystemLinkCleanup(liveSearchGetWorkspace());
  return 0;
}
DETIP_NATIVE(sub_82233AC8, liveSearchRelease);

// liveSearchTick() (name proposed: the search sub process's tick): a system link search ticks; a Live search completes
// once its overlapped is no longer pending. Returns 0.
int32_t liveSearchTick() {
  liveSearchInst_s* search = liveSearchGetWorkspace();
  const uint32_t network = search->network;
  if (network == kSearchNetworkSystemLink) {
    liveSearchInstSystemLinkTickSearch(search);
    return 0;
  }
  if (network == kSearchNetworkLive && search->state == kStateSearching && liveSearchGetLive()->overlapped.internalLow != kErrorIoPending) {
    liveSearchInstLiveSetMode(search, kStateComplete);
  }
  return 0;
}
DETIP_NATIVE(sub_82233B10, liveSearchTick);

// liveSearchInstEnd(): a running search stopped (a Live search's results and probes released, or its overlapped
// cleared), and the search reset to no network. Returns 0 on the guest, which no caller reads.
void liveSearchInstEnd() {
  liveSearchInst_s* search = liveSearchGetWorkspace();
  const int32_t state = static_cast<int32_t>(search->state);
  if (state == 0) {
    return;
  }
  const uint32_t network = search->network;
  if (network == kSearchNetworkLive) {
    if (state == static_cast<int32_t>(kStateSearching)) {
      std::memset(&liveSearchGetLive()->overlapped, 0, sizeof(platform::AsyncResult_s));
    } else if (state == static_cast<int32_t>(kStateComplete)) {
      liveSearchResultsRelease();
      liveQosInstRelease(&search->qos);
    }
    search->state = 0;
    meLiveSearchInstLiveCleanup(search);
  } else if (network == kSearchNetworkSystemLink) {
    liveSearchInstSystemLinkSetMode(search, 0);
  }
  search->owner = nullptr;
  search->network = kSearchNetworkNone;
}
DETIP_NATIVE(sub_82233B90, liveSearchInstEnd);

liveSearchInst_s* liveSearchGetInst() {
  return liveSearchGetWorkspace();
}

int32_t liveSearchInstGetState() {
  return static_cast<int32_t>(liveSearchGetWorkspace()->state);
}

void liveSearchInstSetNetwork(liveSearchInst_s* search, uint32_t network) {
  search->network = network;
}

void liveSearchInstSetContext(liveSearchInst_s* search, uint32_t context) {
  search->owner = reinterpret_cast<void*>(static_cast<uintptr_t>(context));
}

void liveSearchInstSetNumUsers(uint32_t users) {
  liveSearchGetWorkspace()->numUsers = users;
}

void liveSearchInstSystemLinkStart() {
  constexpr uint32_t kNetworkSystemLink = 2;
  liveSearchInst_s* const search = liveSearchGetWorkspace();
  search->owner = nullptr;
  search->network = kNetworkSystemLink;
  liveSearchSystemLink_s* const systemLink = liveSearchGetSystemLink();
  systemLink->joinCode = 0;
  systemLink->inSession = 0;
  liveSearchInstSystemLinkSetMode(search, 1);
}

}  // namespace detip::native::live
