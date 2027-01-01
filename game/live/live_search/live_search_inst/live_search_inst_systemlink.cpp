// live_search_inst_systemlink, native: the system link session search (stage 1
// game/live/live_search/live_search_inst/live_search_inst_systemlink.cpp): a search message broadcast every second
// until the timeout or 50 replies, each reply (with our nonce, one per address) kept, then parsed by the game and
// probed.

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kMsgSearch = 15;
constexpr uint32_t kMsgSearchReply = 21;
constexpr int32_t kMaxReplies = 50;
constexpr uint32_t kQosTypeResults = 3;
constexpr float kSearchTimeout = 3.0f;                         // 8212B3DC
constexpr float kExpired = std::bit_cast<float>(0x3A83126Fu);  // 0.001, 8204A4A0

// The search message (15): the game's name, whether the searcher is in a session and its join code, its nonce, its
// NAT type and its users (88 bytes, the words big endian).
constexpr uint32_t kSearchMsgBytes = 88;
constexpr uint32_t kSearchMsgInSession = 64;
constexpr uint32_t kSearchMsgJoinCode = 68;
constexpr uint32_t kSearchMsgNonce = 72;
constexpr uint32_t kSearchMsgNat = 80;
constexpr uint32_t kSearchMsgUsers = 84;

// The reply message (21): the nonce it answers at +64.
constexpr uint32_t kReplyNonce = 64;

liveSearchReply_s* ReplyAt(ds::dsList2_s* list, uint32_t index) {
  return reinterpret_cast<liveSearchReply_s*>(list->base + list->blockSize * index);
}

uint32_t ReplyHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context) {
  return meLiveSearchInstSystemLinkMessageHandler(user, data, bit, address, context);
}

}  // namespace

// liveSearchInstSystemLinkTickSearch(search): while searching, the timeout counts down: it, or 50 results, completes
// the search; otherwise the search message goes out again each second. Returns 0.
int32_t liveSearchInstSystemLinkTickSearch(liveSearchInst_s* search) {
  if (search->state != 1) {
    return 0;
  }
  liveSearchSystemLink_s* systemLink = liveSearchGetSystemLink();
  const float frame = app::appGetDeltaTick();
  float timeout = systemLink->timeout;
  bool complete = false;
  if (timeout > 0.0f) {
    timeout -= frame;
    systemLink->timeout = timeout;
    if (!(timeout > 0.0f)) {
      systemLink->timeout = 0.0f;
      complete = true;
    }
  }
  if (!complete && (timeout < kExpired || liveSearchGetResults()->count >= kMaxReplies)) {
    complete = true;
  }
  if (complete) {
    liveSearchInstSystemLinkSetMode(search, 2);
    return 0;
  }
  float resend = systemLink->resend;
  if (resend > 0.0f) {
    resend -= frame;
    systemLink->resend = resend;
    if (!(resend > 0.0f)) {
      systemLink->resend = 1.0f;
      meLiveSearchInstSystemLinkSendSearchMessage();
      return 0;
    }
  }
  if (!(resend >= kExpired)) {
    systemLink->resend = 1.0f;
    meLiveSearchInstSystemLinkSendSearchMessage();
  }
  return 0;
}
DETIP_NATIVE(sub_82233348, liveSearchInstSystemLinkTickSearch);

// liveSearchInstSystemLinkSetMode(search, mode): leaving none registers the reply handler, leaving complete releases
// the results and probes. None cleans up. Searching starts the timers and the replies list and sends the search.
// Complete parses every reply (through the game's parseSystemLinkData) into a result, probes them and clears the
// replies. Returns 0.
int32_t liveSearchInstSystemLinkSetMode(liveSearchInst_s* search, uint32_t mode) {
  liveSearchSystemLink_s* systemLink = liveSearchGetSystemLink();
  const int32_t state = static_cast<int32_t>(search->state);
  if (static_cast<uint32_t>(state) == mode) {
    return 0;
  }
  if (state == 0) {
    systemLink->handler = liveMsgsInboxRegisterHandler(ReplyHandler, 11, 26, 0, nullptr);
  } else if (state == 2) {
    liveSearchResultsRelease();
    liveQosInstRelease(&search->qos);
  }
  search->state = mode;
  if (mode < 1) {
    meLiveSearchInstSystemLinkCleanup(search);
    return 0;
  }
  if (mode == 1) {
    systemLink->timeout = kSearchTimeout;
    systemLink->resend = 1.0f;
    ds::dsList2_s* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
    ds::dsList2ConstructX(list, sizeof(liveSearchReply_s), 4, 0);
    systemLink->replies = list;
    meLiveSearchInstSystemLinkSendSearchMessage();
    return 0;
  }
  if (mode >= 3) {
    return 0;
  }
  void* parsed = liveMemAlloc(search->parseDataSize);
  liveSearchResultsRelease();
  ds::dsList2_s* list = systemLink->replies;
  const uint32_t count = list->listSize;
  if (count != 0) {
    for (uint32_t i = 0; i < count; ++i) {
      liveSearchReply_s* reply = ReplyAt(list, i);
      search->parseSystemLinkData(search->owner, reply->data, parsed);
      const uint32_t size = search->parseDataSize;
      Ptr<liveSearchResultsUnit_s> unitPtr;
      liveSearchResultsUnitInit(&unitPtr, size);
      liveSearchResultsUnit_s* unit = unitPtr;
      const auto* xnaddr = reinterpret_cast<const platform::online::XnAddr_s*>(reply->reply);
      const auto* xnkid = reinterpret_cast<const platform::online::XnKid_s*>(reply->reply + 36);
      const auto* xnkey = reinterpret_cast<const platform::online::XnKey_s*>(reply->reply + 44);
      liveSearchResultsUnitSetup(unit, xnaddr, xnkid, xnkey, parsed, size);
      liveSearchResults_s* results = liveSearchGetResults();
      LinkAfterFirst(&results->sentinel, &unit->link);
      ++results->count;
      list = systemLink->replies;
    }
    liveQosInstInit(&search->qos, kQosTypeResults, 0, nullptr, nullptr, nullptr);
    list = systemLink->replies;
  }
  if (list != nullptr) {
    meLiveSearchInstSystemLinkClearList();
  }
  return 0;
}
DETIP_NATIVE(sub_82233428, liveSearchInstSystemLinkSetMode);

// meLiveSearchInstSystemLinkMessageHandler(user, data, bit, address, context): a search reply (message 21) carrying
// our nonce, from an address not yet heard, kept with a copy of its data. The data buffer it was unpacked into is
// released again. Returns 0.
uint32_t meLiveSearchInstSystemLinkMessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context) {
  uint32_t value = 0;
  net::netPackInstCompressFrom(liveMsgsGetPack(), data, &value, 0, bit);
  if ((value & 0xFFFF) != kMsgSearchReply) {
    return 0;
  }
  uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(0));
  uint8_t message[kSearchReplyBytes] = {};
  uint32_t extraBits = 0;
  liveMsgsInstUnpackUsingStaticBufferForEx(data, message, buffer, &extraBits, bit);
  if (liveNetworkNonceAreEqual(liveSystemLinkGetWorkspace()->nonce, message + kReplyNonce) != 0) {
    ds::dsList2_s* list = liveSearchGetSystemLink()->replies;
    uint32_t known = 0;
    for (uint8_t* unit = list->base; unit < list->top && known == 0; unit += sizeof(liveSearchReply_s)) {
      known = static_cast<uint32_t>(liveNetworkAddressAreEqual(address, &reinterpret_cast<liveSearchReply_s*>(unit)->address));
    }
    if (known == 0) {
      const uint32_t bytes = (extraBits + 7) >> 3;
      liveSearchReply_s* reply = static_cast<liveSearchReply_s*>(ds::dsList2Insert(list));
      uint8_t* copy = static_cast<uint8_t*>(liveMemAlloc(bytes));
      reply->data = copy;
      if (bytes != 0 && copy != buffer) {
        std::memcpy(copy, buffer, bytes);
      }
      std::memcpy(reply->reply, message, kSearchReplyBytes);
      reply->address = *address;
    }
  }
  ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_82233628, meLiveSearchInstSystemLinkMessageHandler);

// meLiveSearchInstSystemLinkClearList(): every reply's data freed and the replies list emptied.
void meLiveSearchInstSystemLinkClearList() {
  ds::dsList2_s* list = liveSearchGetSystemLink()->replies;
  const int32_t count = list->listSize;
  for (int32_t i = 0; i < count; ++i) {
    liveSearchReply_s* reply = ReplyAt(list, static_cast<uint32_t>(i));
    liveMemFree(reply->data);
    reply->data = nullptr;
    list = liveSearchGetSystemLink()->replies;
  }
  list->listSize = 0;
  list->top = list->base;
}
DETIP_NATIVE(sub_822337E0, meLiveSearchInstSystemLinkClearList);

// meLiveSearchInstSystemLinkCleanup(search): the reply handler unregistered, the probes released and the replies list
// cleared and freed.
void meLiveSearchInstSystemLinkCleanup(liveSearchInst_s* search) {
  liveSearchSystemLink_s* systemLink = liveSearchGetSystemLink();
  liveMsgsInboxUnregisterHandler(systemLink->handler);
  systemLink->handler = 0;
  liveQosInstRelease(&search->qos);
  if (!systemLink->replies) {
    return;
  }
  meLiveSearchInstSystemLinkClearList();
  ds::dsList2_s* list = systemLink->replies;
  ds::dsList2Destruct(list);
  gl::glMemFree(list);
  systemLink->replies = nullptr;
}
DETIP_NATIVE(sub_82233858, meLiveSearchInstSystemLinkCleanup);

// meLiveSearchInstSystemLinkSendSearchMessage(): the search broadcast: the game's name, the in session flag and join
// code, our nonce, the NAT type and the users searching (message 15).
void meLiveSearchInstSystemLinkSendSearchMessage() {
  liveSearchSystemLink_s* systemLink = liveSearchGetSystemLink();
  uint8_t message[kSearchMsgBytes] = {};
  std::memcpy(message + kSearchMsgNonce, liveSystemLinkGetWorkspace()->nonce, 8);
  libcmt::strncpy_s(reinterpret_cast<char*>(message), 64, liveSearchGetWorkspace()->name, 63);
  StoreMsgWord(message + kSearchMsgInSession, systemLink->inSession);
  StoreMsgWord(message + kSearchMsgJoinCode, systemLink->joinCode);
  StoreMsgWord(message + kSearchMsgNat, static_cast<uint32_t>(liveSessionGetNatType()));
  StoreMsgWord(message + kSearchMsgUsers, liveSearchGetWorkspace()->numUsers);
  Ptr<liveMsgsStorage_s> storage = nullptr;
  liveMsgsOutboxSendEx(&storage, 0, kChannelBroadcast, kMsgSearch, 0, message, nullptr, 0, nullptr, 0, 1, 0, 1);
}
DETIP_NATIVE(sub_822338D8, meLiveSearchInstSystemLinkSendSearchMessage);

}  // namespace detip::native::live
