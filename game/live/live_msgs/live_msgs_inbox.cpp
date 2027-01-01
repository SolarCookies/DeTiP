// live_msgs_inbox, native: incoming packets (stage 1 game/live/live_msgs/live_msgs_inbox.cpp): read off both sockets
// by the live thread, checked (session, duplicates, newer messages, sequence numbers), handed to the registered
// handlers by message id, and kept for a retry when a handler asks for one.

#include <algorithm>
#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/ds/ds_list2.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/os/os.h"
#include "ml/ml_net.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kHeaderBits = 38;
constexpr uint32_t kPacketHeaderBits = 16;
constexpr uint8_t kChannelHeaderBroadcast[2] = {0xB1, 0xFE};
constexpr uint32_t kPropertyIgnoreOld = 2;
constexpr uint32_t kPropertyAckRequired = 4;
constexpr uint32_t kPropertyAckReceipt = 8;
constexpr uint32_t kSequenceFirst = 1;
constexpr uint32_t kMsgAckReceipt = 0;
constexpr uint32_t kMsgPingRequest = 2;
constexpr uint32_t kMsgPingHost = 8;
constexpr uint32_t kMsgVoice = 28;
constexpr uint32_t kMsgPingBandwidth = 7;

constexpr uint32_t kErrorNoSession = 0x80140A0Au;
constexpr uint32_t kErrorRecentDuplicate = 0x80140A0Bu;
constexpr uint32_t kErrorDuplicate = 0x80140A0Cu;
constexpr uint32_t kErrorNewerMessage = 0x80140A0Du;
constexpr uint32_t kErrorSequence = 0x80140A0Eu;
constexpr uint32_t kHandlerRetry = 0x00140A05u;  // a handler wants the message again later
constexpr uint32_t kHandlerUserGone = 0x00140611u;
constexpr uint32_t kSequenceNewer = 0x00140A02u;
constexpr uint32_t kSequenceOlder = 0x00140A03u;

constexpr float kRetryDefault = -1.0f;                                // 820F5ABC: a handler's retry of -1 means one second
constexpr float kRetrySoon = std::bit_cast<float>(0x3F000000u);       // 0.5, 820CC70C
constexpr float kRetryNow = std::bit_cast<float>(0x3A83126Fu);        // 0.001, 8204A4A0
constexpr float kThreadReadTime = std::bit_cast<float>(0x3DCCCCCDu);  // 0.1, 8215C720
constexpr float kBandwidthBase = 6.0f;                                // 821319B0
constexpr float kBandwidthScale = std::bit_cast<float>(0x3D2AAAABu);  // 1/24, 821612BC
constexpr uint32_t kDelayedRetries = 900;

// liveMsgsContents_e
constexpr uint32_t kFieldId = 0;
constexpr uint32_t kFieldSequence = 1;
constexpr uint32_t kFieldProperties = 2;
constexpr uint32_t kFieldSize = 3;

// The app scenes the inbox makes active while it runs (appSceneId_e): the game's, else the front end's.
constexpr int32_t kSceneGame = 1;
constexpr int32_t kSceneFrontEnd = 29;

uint32_t Unpack(const uint8_t* data, uint32_t field, uint32_t offset) {
  uint32_t result = 0;
  net::netPackInstCompressFrom(liveMsgsGetPack(), data, &result, field, offset);
  return result;
}

ds::dsLinkedListNode_s* ReceivedList(uint32_t channel) {
  return &liveMsgsInboxGetWorkspace()->channels[channel].received;
}

ds::dsLinkedListNode_s* DelayedList(uint32_t channel) {
  return &liveMsgsInboxGetWorkspace()->channels[channel].delayed;
}

liveMsgsStorage_s* FirstOf(ds::dsLinkedListNode_s* sentinel) {
  return OwnerOf<liveMsgsStorage_s>(static_cast<ds::dsLinkedListNode_s*>(sentinel->nextPtr));
}

liveMsgsStorage_s* NextOf(liveMsgsStorage_s* storage) {
  return OwnerOf<liveMsgsStorage_s>(static_cast<ds::dsLinkedListNode_s*>(storage->link.nextPtr));
}

bool IsActiveOrInLobby() {
  return liveSessionInstIsActiveOrInLobby() != 0;
}

// The scene unit whose scene is `scene`, or null.
const app::appSceneUnit_s* UnitOfScene(const app::appScene_s* scene) {
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.scene == scene) {
      return &unit;
    }
  }
  return nullptr;
}

// The scene unit of the id, or null.
app::appSceneUnit_s* UnitOfId(int32_t id) {
  for (app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.id == id) {
      return &unit;
    }
  }
  return nullptr;
}

liveMsgsInboxHandler_s* HandlerAt(uint8_t* unit) {
  return reinterpret_cast<liveMsgsInboxHandler_s*>(unit);
}

}  // namespace

// liveMsgsInboxTick(): both channels' received packets processed and returned to the store, with the game scene made
// active meanwhile (the front end's when there is no game scene); afterwards the scene of the old active scene's id.
// Returns 0.
int32_t liveMsgsInboxTick() {
  app::appSceneWorkspace_s* scenes = app::appSceneGetWorkspace();
  int32_t activeId = kSceneFrontEnd;
  const app::appSceneUnit_s* active = scenes->activeScene;
  if (active != nullptr && active->scene) {
    if (const app::appSceneUnit_s* unit = UnitOfScene(active->scene)) {
      activeId = unit->id;
    }
  }
  app::appSceneUnit_s* restore = UnitOfId(activeId);
  int32_t runId = kSceneFrontEnd;
  const app::appSceneUnit_s* game = UnitOfId(kSceneGame);
  if (game != nullptr && game->scene) {
    if (const app::appSceneUnit_s* unit = UnitOfScene(game->scene)) {
      runId = unit->id;
    }
  }
  scenes->activeScene = UnitOfId(runId);
  for (uint32_t channel = 0; channel < kChannels; ++channel) {
    meLiveMsgsInboxTickChannel(channel);
    for (liveMsgsStorage_s* storage = FirstOf(ReceivedList(channel)); storage != nullptr; storage = FirstOf(ReceivedList(channel))) {
      meLiveMsgsInboxProcessPacket(channel, storage->data, storage->dataSizeInBits, &storage->address, 1);
      liveMsgsStorageReturnToStorage(storage);
    }
  }
  scenes->activeScene = restore;
  return 0;
}
DETIP_NATIVE(sub_8222EE18, liveMsgsInboxTick);

// liveMsgsInboxRegisterHandler(handler, min, max, iAmWhiteNoise, context): a handler for the message ids min to max.
// Returns its id, the next one no handler has (wrapping past 0 to 1).
uint32_t liveMsgsInboxRegisterHandler(liveMsgsInboxHandlerFunc handler, uint32_t min, uint32_t max, int32_t iAmWhiteNoise, void* context) {
  liveMsgsInboxInst_s* inbox = liveMsgsInboxGetWorkspace();
  ds::dsList2_s* list = &inbox->handlers;
  uint8_t* top = list->top;
  uint8_t* base = list->base;
  uint32_t id = inbox->nextHandlerId;
  uint8_t* unit = base;
  while (unit < top) {
    if (HandlerAt(unit)->id != id) {
      unit += sizeof(liveMsgsInboxHandler_s);
      continue;
    }
    ++id;
    inbox->nextHandlerId = id;
    if (id == 0) {
      id = 1;
      inbox->nextHandlerId = id;
    }
    unit = base;
  }
  liveMsgsInboxHandler_s* added = static_cast<liveMsgsInboxHandler_s*>(ds::dsList2InsertAndClear(list));
  added->handler = handler;
  const uint32_t handle = inbox->nextHandlerId;
  added->id = handle;
  added->min = static_cast<uint16_t>(min);
  added->max = static_cast<uint16_t>(max);
  added->iAmWhiteNoise = iAmWhiteNoise;
  added->context = context;
  return handle;
}
DETIP_NATIVE(sub_8222EF98, liveMsgsInboxRegisterHandler);

// liveMsgsInboxUnregisterHandler(id): the handler of that id removed (nothing for 0).
void liveMsgsInboxUnregisterHandler(uint32_t id) {
  if (id == 0) {
    return;
  }
  ds::dsList2_s* list = &liveMsgsInboxGetWorkspace()->handlers;
  liveMsgsInboxHandler_s* found = nullptr;
  for (uint8_t* unit = list->base; unit < list->top; unit += sizeof(liveMsgsInboxHandler_s)) {
    if (HandlerAt(unit)->id == id) {
      found = HandlerAt(unit);
      break;
    }
  }
  ds::dsList2RemoveBlock(list, found);
}
DETIP_NATIVE(sub_8222F038, liveMsgsInboxUnregisterHandler);

// meLiveMsgsInboxHandleGeneralMessage(channel, data, bits, totalBits, bit, msgBits, voice, end, rest): the packet
// header read. A voice and data packet's first 16 bits give its message bytes (voice follows them); a broadcast
// packet is all messages after its 16 bit header. Returns 0 when the message bits are out of range.
uint32_t meLiveMsgsInboxHandleGeneralMessage(uint32_t channel, const uint8_t* data, uint32_t bits, uint32_t* totalBits, uint32_t* bit, int32_t* msgBits, const uint8_t** voice, uint32_t* end, uint32_t* rest) {
  if (channel == kChannelVoiceAndData) {
    uint8_t header[2] = {0, 0};
    ml::mlNetCompressBlob(data, *bit, header, 0, kPacketHeaderBits);
    const uint32_t bytes = (static_cast<uint32_t>(header[0]) << 8) | header[1];
    const uint32_t total = bytes << 3;
    const int32_t messages = static_cast<int32_t>(total - kHeaderBits);
    *totalBits = total;
    *msgBits = messages;
    const uint32_t start = *bit + kPacketHeaderBits;
    *bit = start;
    if (messages < 0 || messages >= static_cast<int32_t>(kStorageDataBits)) {
      return 0;
    }
    const uint32_t stop = start + total;
    *end = stop;
    *rest = bits - stop;
    *voice = data + bytes + 2;
    return 1;
  }
  const int32_t messages = static_cast<int32_t>(bits - kPacketHeaderBits);
  *totalBits = bits;
  *msgBits = messages;
  *bit += kPacketHeaderBits;
  if (messages < 0 || messages >= static_cast<int32_t>(kStorageDataBits)) {
    return 0;
  }
  *end = bits;
  *voice = nullptr;
  return 1;
}
DETIP_NATIVE(sub_8222F080, meLiveMsgsInboxHandleGeneralMessage);

// liveMsgsInboxProcessReceivedData(channel, data, size, address, a): a packet just received (always in the receive
// buffer) looked through for ping requests (answered, and the ping noted for the bandwidth follow up) and host pings
// (stamped with the time they came), then queued on the channel's received list. A broadcast packet must start with
// its header; a packet from an unknown address is dropped. Returns whether it was queued.
uint32_t liveMsgsInboxProcessReceivedData(uint32_t channel, const uint8_t* data, uint32_t size, const liveNetworkAddress_s* address, uint32_t a) {
  uint8_t* buffer = liveMsgsGetReceiveBuffer();
  uint32_t totalBits = 0;
  uint32_t bit = 0;
  int32_t msgBits = 0;
  const uint8_t* voice = nullptr;
  uint32_t end = 0;
  uint32_t rest = 0;
  liveSessionUser_s* user = nullptr;
  if (size == 0) {
    return 0;
  }
  const uint32_t bits = size << 3;
  meLiveMsgsInboxHandlePingFollowup(bits);
  if (channel != kChannelVoiceAndData) {
    uint8_t header[2] = {0, 0};
    ml::mlNetCompressBlob(buffer, 0, header, 0, kPacketHeaderBits);
    if (header[0] != kChannelHeaderBroadcast[0] || header[1] != kChannelHeaderBroadcast[1]) {
      return 0;
    }
  }
  if (address != nullptr) {
    if (address->addressSet == 0) {
      return 0;
    }
    user = liveSessionEntryFindMemberInActiveSessions(address, 0, nullptr);
  }
  if (meLiveMsgsInboxHandleGeneralMessage(channel, buffer, bits, &totalBits, &bit, &msgBits, &voice, &end, &rest) == 0) {
    return 0;
  }
  while (bit < end && end - bit >= kHeaderBits) {
    const uint32_t messageBits = Unpack(buffer, kFieldSize, bit) & 0xFFFF;
    if (messageBits < kHeaderBits) {
      break;
    }
    const uint32_t id = Unpack(buffer, kFieldId, bit);
    Unpack(buffer, kFieldSequence, bit);
    const uint32_t properties = Unpack(buffer, kFieldProperties, bit);
    if ((properties & kPropertyAckReceipt) == 0) {
      const uint32_t msgId = id & 0xFFFF;
      if (msgId == kMsgPingRequest) {
        if (user != nullptr) {
          liveMsgsOutboxRequestPing(user);
          if (user->pingReceived == 0) {
            user->pingReceivedTime = static_cast<int64_t>(platform::QueryPerformanceCounter());
            user->pingReceived = 1;
            liveMsgsInboxGetWorkspace()->pingFollowupDue = 1;
          }
        }
      } else if (msgId == kMsgPingHost) {
        meLiveMsgsInboxHandlePingRTT(buffer, bit, address);
      }
    }
    bit += messageBits;
  }
  liveMsgsInstQueueForAddress(ReceivedList(channel), buffer, bits, 0, address, 1, 2);
  return 1;
}
DETIP_NATIVE(sub_8222F180, liveMsgsInboxProcessReceivedData);

// meLiveMsgsInboxProcessPacket(channel, data, bits, address, a) (name proposed): every message of a received packet:
// ack receipts end the acks they answer; ack packets (id 0) and pings are checked their own way, everything else in
// full (and not at all after a failed ack packet), then recorded and handed to the handlers. A user that went away
// during a handler is looked up again; one that is no longer set is forgotten. Returns 1, or 0 for a bad header.
uint32_t meLiveMsgsInboxProcessPacket(uint32_t channel, const uint8_t* data, uint32_t bits, const liveNetworkAddress_s* address, uint32_t a) {
  uint32_t totalBits = 0;
  uint32_t bit = 0;
  int32_t msgBits = 0;
  const uint8_t* voice = nullptr;
  uint32_t end = 0;
  uint32_t rest = 0;
  uint32_t failedPacket = 0;
  liveSessionUser_s* user = liveSessionEntryFindMemberInActiveSessions(address, 0, nullptr);
  if (user != nullptr) {
    liveSessionUserHeardFrom(user);
  }
  if (meLiveMsgsInboxHandleGeneralMessage(channel, data, bits, &totalBits, &bit, &msgBits, &voice, &end, &rest) == 0) {
    return 0;
  }
  while (bit < end && end - bit >= kHeaderBits) {
    const uint32_t messageBits = Unpack(data, kFieldSize, bit) & 0xFFFF;
    if (messageBits < kHeaderBits) {
      break;
    }
    const uint32_t id = Unpack(data, kFieldId, bit) & 0xFFFF;
    const uint32_t sequence = Unpack(data, kFieldSequence, bit) & 0xFFFF;
    const uint32_t properties = Unpack(data, kFieldProperties, bit);
    const uint32_t flags = properties & 0xFF;
    if (properties & kPropertyAckReceipt) {
      const uint32_t answered = Unpack(data, kFieldSequence, bit) & 0xFFFF;
      for (;;) {
        liveMsgsStorage_s* request = meLiveMsgsAcksFindReceipt(answered, address, 0);
        if (request == nullptr) {
          break;
        }
        liveMsgsStorageReturnToStorage(request);
      }
    } else if (id == 0) {
      failedPacket = meLiveMsgsInboxCanProcessPacket(user, id, sequence, flags, channel, data, bit, address) != 0 ? 1u : 0u;
      meLiveMsgsInboxStoreSequenceInformation(user, bits, id, sequence, flags, messageBits, channel, data, bit, &voice, address, 1, failedPacket);
    } else if (id == 2 || id == 8) {
      if (meLiveMsgsInboxCanProcessPing(user, id, sequence, flags, channel, data, bit, address) == 0) {
        meLiveMsgsInboxStoreSequenceInformation(user, bits, id, sequence, flags, messageBits, channel, data, bit, &voice, address, 1, failedPacket);
      }
    } else if (id >= 3 && id <= 6) {
      // The pings' answers: handled by the outbox and the post office's thread already.
    } else if (failedPacket == 0 && meLiveMsgsInboxCanProcess(user, id, sequence, flags, channel, data, bit, address) == 0) {
      if (meLiveMsgsInboxStoreSequenceInformation(user, bits, id, sequence, flags, messageBits, channel, data, bit, &voice, address, 1, 0) == kHandlerUserGone) {
        user = liveSessionEntryFindMemberInActiveSessions(address, 0, nullptr);
      }
    }
    bit += messageBits;
    if (user != nullptr && (user->properties & kUserInUse) == 0) {
      user = nullptr;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8222F3B8, meLiveMsgsInboxProcessPacket);

// meLiveMsgsInboxTickChannel(channel): the channel's delayed messages count down their retry; one that is due is
// handed to the handlers again: done with when it is handled (or nobody wants it), else delayed once more, up to 900
// times.
void meLiveMsgsInboxTickChannel(uint32_t channel) {
  liveMsgsStorage_s* storage = FirstOf(DelayedList(channel));
  while (storage != nullptr) {
    liveMsgsStorage_s* next = NextOf(storage);
    CountDown(storage->retryTimer);
    if (storage->retryTimer < kRetryNow) {
      float retry = 0.0f;
      liveSessionUser_s* user = liveSessionEntryFindMemberInActiveSessions(&storage->address, 0, nullptr);
      const uint32_t id = Unpack(storage->data, kFieldId, 0) & 0xFFFF;
      const uint32_t result = meLiveMsgsInboxAllowHandlerToProcessMsg(user, channel, id, storage->data, 0, &storage->address, nullptr, &retry);
      if (result == 0) {
        liveMsgsStorageReturnToStorage(storage);
      } else if (result == kHandlerRetry) {
        storage->retryTimer = retry == kRetryDefault ? 1.0f : retry;
        storage->maxTimeouts = 100;
        const uint16_t retries = static_cast<uint16_t>(storage->retries + 1);
        storage->retries = retries;
        if (retries >= kDelayedRetries) {
          liveMsgsStorageReturnToStorage(storage);
        }
      }
    }
    storage = next;
  }
}
DETIP_NATIVE(sub_8222F7C0, meLiveMsgsInboxTickChannel);

// meLiveMsgsInboxCanProcess(user, id, sequence, properties, channel, data, bit, address): 0 when the message may be
// handled: on the voice and data channel only in a session and not a recent duplicate; no duplicate of its sequence
// number (ack receipts aside); with IgnoreOld, no newer message of its kind waiting; an acceptable sequence number.
uint32_t meLiveMsgsInboxCanProcess(liveSessionUser_s* user, uint32_t id, uint32_t sequence, uint32_t properties, uint32_t channel, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  if (channel == kChannelVoiceAndData) {
    if (!IsActiveOrInLobby()) {
      return kErrorNoSession;
    }
    if (meLiveMsgsInboxCheckForRecentDuplicates(data, bit, address) != 0) {
      return kErrorRecentDuplicate;
    }
  }
  if ((properties & kPropertyAckReceipt) == 0 && meLiveMsgsInboxCheckForDuplicates(user, id, sequence, channel) != 0) {
    return kErrorDuplicate;
  }
  if ((properties & 0xFF & kPropertyIgnoreOld) && meLiveMsgsInboxCheckForNewerMessage(sequence, channel, data, bit, address) != 0) {
    return kErrorNewerMessage;
  }
  if (user != nullptr && meLiveMsgsInboxCanHandleSequenceNumber(user, sequence, properties, channel, data, bit) == 0) {
    return kErrorSequence;
  }
  return 0;
}
DETIP_NATIVE(sub_8222F930, meLiveMsgsInboxCanProcess);

// meLiveMsgsInboxCanProcessPacket(user, id, sequence, properties, channel, data, bit, address): as
// meLiveMsgsInboxCanProcess, without the newer message test.
uint32_t meLiveMsgsInboxCanProcessPacket(liveSessionUser_s* user, uint32_t id, uint32_t sequence, uint32_t properties, uint32_t channel, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  if (channel == kChannelVoiceAndData) {
    if (!IsActiveOrInLobby()) {
      return kErrorNoSession;
    }
    if (meLiveMsgsInboxCheckForRecentDuplicates(data, bit, address) != 0) {
      return kErrorRecentDuplicate;
    }
  }
  if ((properties & kPropertyAckReceipt) == 0 && meLiveMsgsInboxCheckForDuplicates(user, id, sequence, channel) != 0) {
    return kErrorDuplicate;
  }
  if (user != nullptr && meLiveMsgsInboxCanHandleSequenceNumber(user, sequence, properties, channel, data, bit) == 0) {
    return kErrorSequence;
  }
  return 0;
}
DETIP_NATIVE(sub_8222FA68, meLiveMsgsInboxCanProcessPacket);

// meLiveMsgsInboxCanProcessPing(user, id, sequence, properties, channel, data, bit, address): as
// meLiveMsgsInboxCanProcess, up to the duplicate test.
uint32_t meLiveMsgsInboxCanProcessPing(liveSessionUser_s* user, uint32_t id, uint32_t sequence, uint32_t properties, uint32_t channel, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  if (channel == kChannelVoiceAndData) {
    if (!IsActiveOrInLobby()) {
      return kErrorNoSession;
    }
    if (meLiveMsgsInboxCheckForRecentDuplicates(data, bit, address) != 0) {
      return kErrorRecentDuplicate;
    }
  }
  if ((properties & kPropertyAckReceipt) == 0 && meLiveMsgsInboxCheckForDuplicates(user, id, sequence, channel) != 0) {
    return kErrorDuplicate;
  }
  return 0;
}
DETIP_NATIVE(sub_8222FB60, meLiveMsgsInboxCanProcessPing);

// meLiveMsgsInboxCheckForRecentDuplicates(data, bit, address): whether the voice and data channel's received list
// holds the same message from the same address.
uint32_t meLiveMsgsInboxCheckForRecentDuplicates(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  uint32_t found = 0;
  for (liveMsgsStorage_s* storage = FirstOf(ReceivedList(kChannelVoiceAndData)); storage != nullptr && found == 0; storage = NextOf(storage)) {
    found = static_cast<uint32_t>(liveNetworkAddressAreEqual(address, &storage->address));
    if (found != 0) {
      found = liveMsgsInstAreEqual(data, bit, storage->data);
    }
  }
  return found;
}
DETIP_NATIVE(sub_8222FC18, meLiveMsgsInboxCheckForRecentDuplicates);

// meLiveMsgsInboxCheckForDuplicates(user, id, sequence, channel): whether the user's record of the message id holds
// the sequence number; only on the voice and data channel, and never for a first sequence number.
uint32_t meLiveMsgsInboxCheckForDuplicates(liveSessionUser_s* user, uint32_t id, uint32_t sequence, uint32_t channel) {
  const uint32_t number = sequence & 0xFFFF;
  if (number == kSequenceFirst || channel != kChannelVoiceAndData || user == nullptr) {
    return 0;
  }
  const liveSessionUserSequenceRecord_s& record = user->records[id & 0xFFFF];
  for (int32_t i = 0; i < static_cast<int32_t>(kSequenceRecords) && i < static_cast<int32_t>(record.count); ++i) {
    if (record.numbers[i] == number) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8222FC90, meLiveMsgsInboxCheckForDuplicates);

// meLiveMsgsInboxCheckForNewerMessage(sequence, channel, data, bit, address): whether the channel's received list
// holds a newer copy of the message from the address. Older copies found on the way are returned to the store.
uint32_t meLiveMsgsInboxCheckForNewerMessage(uint32_t sequence, uint32_t channel, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  uint32_t found = 0;
  liveMsgsStorage_s* storage = FirstOf(ReceivedList(channel));
  while (storage != nullptr && found == 0) {
    liveMsgsStorage_s* next = NextOf(storage);
    const uint8_t* copy = storage->data;
    if (liveNetworkAddressAreEqual(address, &storage->address) != 0 && liveMsgsInstAreEqual(data, bit, copy) != 0) {
      const uint32_t result = liveMsgsCompareSequence(sequence, Unpack(copy, kFieldSequence, 0) & 0xFFFF);
      if (result == kSequenceNewer) {
        found = 1;
      } else if (result == kSequenceOlder) {
        liveMsgsStorageReturnToStorage(storage);
      }
    }
    storage = next;
  }
  return found;
}
DETIP_NATIVE(sub_8222FD08, meLiveMsgsInboxCheckForNewerMessage);

// meLiveMsgsInboxAllowHandlerToProcessMsg(user, channel, id, data, bit, address, voice, retry): the message handed on:
// ack receipts answered, voice to the voice manager, anything else to every handler whose range holds its id (white
// noise handlers only while the inbox handles white noise). *retry becomes 0.5 for a handler that wants the message
// again. Returns the last handler's nonzero result, 0 without one (or outside a session on the voice and data channel).
uint32_t meLiveMsgsInboxAllowHandlerToProcessMsg(liveSessionUser_s* user, uint32_t channel, uint32_t id, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, const uint8_t** voice, float* retry) {
  *retry = 0.0f;
  uint32_t result = 0;
  if (channel == kChannelVoiceAndData && !IsActiveOrInLobby()) {
    return 0;
  }
  const uint32_t msgId = id & 0xFFFF;
  if (msgId == kMsgAckReceipt) {
    meLiveMsgsInboxHandleSendReceipt(channel, data, bit, address);
    return 0;
  }
  if (msgId == kMsgVoice) {
    liveVoiceHandleVoiceMessage(liveVoiceManagerGetWorkspace()->engine, data, bit, voice);
    return 0;
  }
  liveMsgsInboxInst_s* inbox = liveMsgsInboxGetWorkspace();
  ds::dsList2_s* list = &inbox->handlers;
  uint8_t* base = list->base;
  uint8_t* top = list->top;
  if (base >= top) {
    return 0;
  }
  const uint32_t count = static_cast<uint32_t>(top - base - 1) / sizeof(liveMsgsInboxHandler_s) + 1;
  for (uint32_t i = 0; i < count; ++i) {
    const liveMsgsInboxHandler_s* handler = HandlerAt(base + i * sizeof(liveMsgsInboxHandler_s));
    if (inbox->handleWhiteNoise == 0 && handler->iAmWhiteNoise != 0) {
      continue;
    }
    if (msgId > handler->max || msgId < handler->min) {
      continue;
    }
    const uint32_t handled = handler->handler(user, data, bit, address, handler->context);
    if (handled != 0) {
      if (handled == kHandlerRetry) {
        *retry = kRetrySoon;
      }
      result = handled;
    }
  }
  return result;
}
DETIP_NATIVE(sub_8222FDF0, meLiveMsgsInboxAllowHandlerToProcessMsg);

// meLiveMsgsInboxCanHandleSequenceNumber(user, sequence, properties, channel, data, bit): whether the sequence number
// is acceptable: always the first one and anything on the broadcast channel; on the voice and data channel a newer
// one (which becomes the user's last for the id) or, without IgnoreOld, an older one.
uint32_t meLiveMsgsInboxCanHandleSequenceNumber(liveSessionUser_s* user, uint32_t sequence, uint32_t properties, uint32_t channel, const uint8_t* data, uint32_t bit) {
  if ((sequence & 0xFFFF) == kSequenceFirst || channel < kChannelVoiceAndData) {
    return 1;
  }
  if (channel != kChannelVoiceAndData) {
    return 0;
  }
  uint16_t& slot = user->lastSequence[Unpack(data, kFieldId, bit) & 0xFFFF];
  const uint32_t result = liveMsgsCompareSequence(slot, sequence);
  if (static_cast<int32_t>(obj::objNetSyncCanSync(result)) < 0) {
    return 0;
  }
  if (result == kSequenceNewer) {
    slot = static_cast<uint16_t>(sequence);
    return 1;
  }
  if (result == kSequenceOlder) {
    return (properties & kPropertyIgnoreOld) == 0 ? 1u : 0u;
  }
  return 0;
}
DETIP_NATIVE(sub_8222FF70, meLiveMsgsInboxCanHandleSequenceNumber);

// meLiveMsgsInboxTickThreadChannel(channel): for up to 0.1 seconds, every packet waiting on the channel's socket read
// into the receive buffer and processed. Returns 1 when nothing was waiting, else 0.
uint32_t meLiveMsgsInboxTickThreadChannel(uint32_t channel) {
  const liveNetworkSocket_s* socket = &liveMsgsPostofficeGetWorkspace()->channels[channel].socket;
  int32_t readable = 0;
  liveNetworkSocketSelect(socket, &readable);
  if (readable == 0) {
    return 1;
  }
  const int64_t start = static_cast<int64_t>(platform::QueryPerformanceCounter());
  float elapsed = 0.0f;
  while (elapsed < kThreadReadTime) {
    liveNetworkAddress_s from{};
    const int32_t received = platform::online::SocketReceiveFrom(socket->socket, liveMsgsGetReceiveBuffer(), kStorageDataBytes, 0, &from.address);
    from.addressSet = 1;
    if (received == -1) {
      platform::online::SocketGetLastError();
    }
    liveMsgsInboxProcessReceivedData(channel, liveMsgsGetReceiveBuffer(), static_cast<uint32_t>(received), &from, 1);
    liveNetworkSocketSelect(socket, &readable);
    elapsed = os::osTickGetSecondsSinceTime(&start);
    if (readable == 0) {
      break;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82230038, meLiveMsgsInboxTickThreadChannel);

// meLiveMsgsInboxHandlePingRTT(data, bit, address): a host ping's data overwritten with the time it arrived (the
// counter's 64 bits, big endian as the guest's message holds them).
void meLiveMsgsInboxHandlePingRTT(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  uint8_t* buffer = liveMsgsGetReceiveBuffer();
  uint8_t time[8] = {};
  liveMsgsInstUnpackUsingStaticBufferForEx(buffer, time, nullptr, nullptr, bit);
  StoreMsg64(time, platform::QueryPerformanceCounter());
  const uint32_t msgId = Unpack(buffer, kFieldId, bit) & 0xFFFF;
  Unpack(buffer, kFieldSize, bit);
  const uint32_t bits = liveMsgsSizeInBits(msgId);
  if (bits != 0) {
    ml::mlNetCompressBlob(time, 0, buffer, bit + kHeaderBits, bits);
  }
}
DETIP_NATIVE(sub_82230178, meLiveMsgsInboxHandlePingRTT);

// meLiveMsgsInboxHandlePingFollowup(bits): after a ping, every user that pinged is sent the bandwidth it showed: the
// packet's bits over the seconds since the ping, less 6 and over 24, kept within 0 and 1 (1 for no time), with the
// session's connection quality.
void meLiveMsgsInboxHandlePingFollowup(uint32_t bits) {
  liveMsgsInboxInst_s* inbox = liveMsgsInboxGetWorkspace();
  if (inbox->pingFollowupDue == 0) {
    return;
  }
  liveSessionUsers_s* users = liveSessionUsersGetWorkspace();
  for (ds::dsLinkedListNode_s* node = users->sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    liveSessionUser_s* user = OwnerOf<liveSessionUser_s>(node);
    if (user->pingReceived == 0) {
      continue;
    }
    if (IsActiveOrInLobby()) {
      const float seconds = os::osTickGetSecondsSinceTime(&user->pingReceivedTime);
      float bandwidth = 1.0f;
      if (seconds != 0.0f) {
        const float total = static_cast<float>(static_cast<double>(static_cast<int64_t>(static_cast<uint64_t>(bits))));
        const int64_t rate = static_cast<int64_t>(static_cast<double>(total / seconds));
        const float whole = static_cast<float>(static_cast<double>(static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint32_t>(rate)))));
        const float scaled = (whole - kBandwidthBase) * kBandwidthScale;
        bandwidth = scaled > 1.0f ? 1.0f : (std::max(0.0f, scaled));
      }
      uint8_t message[8];
      StoreMsgFloat(message, bandwidth);
      StoreMsgFloat(message + 4, users->qualityLowest);
      const uint32_t key = CurrentKey();
      const liveNetworkAddress_s* address = key < kSessionKeys ? &user->addresses[key] : nullptr;
      if (address != nullptr && address->addressSet != 0) {
        liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, kChannelVoiceAndData, kMsgPingBandwidth, 0, message, nullptr, 0, address, 0, 1, 0, 0);
      }
    }
    user->pingReceived = 0;
  }
  inbox->pingFollowupDue = 0;
}
DETIP_NATIVE(sub_82230250, meLiveMsgsInboxHandlePingFollowup);

// meLiveMsgsInboxHandleSendReceipt(channel, data, bit, address): a message that asked for an ack is answered with an
// ack receipt of its sequence number, packed under the store's and the outbox's locks.
void meLiveMsgsInboxHandleSendReceipt(uint32_t channel, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address) {
  if ((Unpack(data, kFieldProperties, bit) & kPropertyAckRequired) == 0 || address == nullptr) {
    return;
  }
  const uint32_t sequence = Unpack(data, kFieldSequence, bit) & 0xFFFF;
  liveMsgsStorageInst_s* store = liveMsgsStorageGetWorkspace();
  liveMsgsOutboxInst_s* outbox = liveMsgsOutboxGetWorkspace();
  SpinLock(store->lock);
  SpinLock(outbox->lock);
  liveMsgsStorage_s* storage = meLiveMsgsOutboxGetSuitableStorage(channel, kHeaderBits, address, nullptr, 4, 0);
  const uint32_t from = CurrentKey();
  liveMsgsInstPack(storage->data, 0, sequence, kPropertyAckReceipt, from, nullptr, nullptr, 0, storage->dataSizeInBits);
  storage->dataSizeInBits = static_cast<uint16_t>(storage->dataSizeInBits + kHeaderBits);
  SpinUnlock(outbox->lock);
  SpinUnlock(store->lock);
}
DETIP_NATIVE(sub_82230418, meLiveMsgsInboxHandleSendReceipt);

// meLiveMsgsInboxStoreSequenceInformation(user, bits, id, sequence, properties, msgBits, channel, data, bit, voice,
// address, a, b) (name proposed, by its place in the beta): the message's sequence number recorded for the user (voice
// and data channel, not a first number, not an ack receipt, a user that is not local), the message handed to the
// handlers, and queued on the channel's delayed list when a handler asked for a retry. Returns the handlers' result.
uint32_t meLiveMsgsInboxStoreSequenceInformation(liveSessionUser_s* user, uint32_t bits, uint32_t id, uint32_t sequence, uint32_t properties, uint32_t msgBits, uint32_t channel, const uint8_t* data, uint32_t bit, const uint8_t** voice, const liveNetworkAddress_s* address, uint32_t a, uint32_t b) {
  if (user != nullptr && (sequence & 0xFFFF) != kSequenceFirst && (properties & kPropertyAckReceipt) == 0 && channel == kChannelVoiceAndData && (user->properties & kUserLocal) == 0) {
    liveSessionUserSequenceRecord_s& record = user->records[id & 0xFFFF];
    record.numbers[record.next] = static_cast<uint16_t>(sequence);
    const int32_t count = static_cast<int32_t>(record.count) + 1;
    record.count = static_cast<uint32_t>(count);
    if (count > static_cast<int32_t>(kSequenceRecords)) {
      record.count = kSequenceRecords;
    }
    const int32_t index = static_cast<int32_t>(record.next) + 1;
    record.next = static_cast<uint32_t>(index);
    if (index >= static_cast<int32_t>(kSequenceRecords)) {
      record.next = 0;
    }
  }
  float delay = 0.0f;
  const uint32_t result = meLiveMsgsInboxAllowHandlerToProcessMsg(user, channel, id, data, bit, address, voice, &delay);
  if (delay > 0.0f) {
    liveMsgsStorage_s* queued = liveMsgsInstQueueForAddress(DelayedList(channel), data, msgBits, bit, address, 1, 3);
    if (queued != nullptr) {
      if (delay == kRetryDefault) {
        queued->maxTimeouts = 0;
        queued->retryTimer = 1.0f;
        return result;
      }
      queued->retryTimer = delay;
      queued->maxTimeouts = 0;
    }
  }
  return result;
}
DETIP_NATIVE(sub_82230530, meLiveMsgsInboxStoreSequenceInformation);

}  // namespace detip::native::live
