// live_msgs_acks, native: the voice and data packets that want an acknowledgement (stage 1
// game/live/live_msgs/live_msgs_acks.cpp): kept with the messages that asked for it, resent until the receipt comes or
// the retries run out, and counted per user as packets in flight.

#include <cstring>

#include "core/native.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"
#include "game/os/os.h"
#include "ml/ml_net.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kFieldId = 0;
constexpr uint32_t kFieldSequence = 1;
constexpr uint32_t kFieldProperties = 2;
constexpr uint32_t kFieldSize = 3;
constexpr uint32_t kPacketHeaderBits = 16;
constexpr uint32_t kMsgHeaderBits = 38;
constexpr uint32_t kChainLimitBits = 10058;  // a storage's data less one message header
constexpr uint32_t kPropertyAckRequired = 4;
constexpr uint32_t kPropertiesAcked = 0x0C;  // AckRequired or AckReceipt
constexpr uint8_t kRequestTimeouts = 100;
constexpr float kRequestRetry = 1.0f;  // 8215C734

liveSessionUser_s* NextUser(const liveNetworkAddress_s* address, liveSessionUser_s* after) {
  return liveSessionEntryFindMemberInActiveSessions(address, 0, after);
}

// The byte and bit of a sequence number in a user's record of packets in flight.
uint8_t& PacketByte(liveSessionUser_s* user, uint32_t sequence) {
  return user->packets->bytes[sequence >> 3];
}

uint32_t PacketBit(uint32_t sequence) {
  return 1u << (sequence & 7);
}

liveMsgsStorage_s* NextOf(ds::dsLinkedListNode_s* node) {
  return OwnerOf<liveMsgsStorage_s>(static_cast<ds::dsLinkedListNode_s*>(node->nextPtr));
}

// A storage and the storages chained to it returned to the store.
void ReturnWithChain(liveMsgsStorage_s* storage) {
  liveMsgsStorage_s* chained = NextOf(&storage->chain);
  while (chained != nullptr) {
    liveMsgsStorage_s* next = NextOf(&chained->link);
    liveMsgsStorageReturnToStorage(chained);
    chained = next;
  }
  liveMsgsStorageReturnToStorage(storage);
}

uint32_t CompressFrom(const uint8_t* data, uint32_t field, uint32_t offset) {
  uint32_t result = 0;
  net::netPackInstCompressFrom(liveMsgsGetPack(), data, &result, field, offset);
  return result;
}

}  // namespace

// liveMsgsAcksTick(): on the frames that send, every ack request whose retry time has passed is resent with its chain
// (and counted once more as in flight by each user of its address), until its retries run out, nobody has the address
// any more or there is no session; then it goes back to the store.
void liveMsgsAcksTick() {
  if (!HeldBackClient()) {
    if (liveMsgsOutboxGetWorkspace()->sendingThisFrame == 0) {
      return;
    }
  }
  liveMsgsStorageInst_s* store = liveMsgsStorageGetWorkspace();
  liveMsgsStorage_s* request = NextOf(&liveMsgsInboxGetWorkspace()->acks);
  while (request != nullptr) {
    const liveNetworkAddress_s* address = &request->address;
    liveMsgsStorage_s* next = NextOf(&request->link);
    bool keep = false;
    if (NextUser(address, nullptr) != nullptr) {
      const float retry = request->retryTimer;
      const float elapsed = os::osTickGetSecondsSinceTime(&request->sentAtCpuTime);
      if (!(elapsed > retry)) {
        request = next;
        continue;
      }
      const uint8_t attempts = static_cast<uint8_t>(request->sentAttempts + 1);
      const int32_t maxTimeouts = request->maxTimeouts;
      request->sentAttempts = attempts;
      const uint32_t sequence = CompressFrom(request->data, kFieldSequence, 0) & 0xFFFF;
      for (liveSessionUser_s* user = NextUser(address, nullptr); user != nullptr; user = NextUser(address, user)) {
        uint8_t& byte = PacketByte(user, sequence);
        if ((byte & PacketBit(sequence)) == 0) {
          byte = static_cast<uint8_t>(byte | PacketBit(sequence));
          ++user->packetsInFlight;
        }
      }
      keep = static_cast<int32_t>(attempts) <= maxTimeouts && liveSessionInstIsActiveOrInLobby() != 0;
    }
    if (keep) {
      SpinLock(store->lock);
      request->sentAtCpuTime = static_cast<int64_t>(platform::QueryPerformanceCounter());
      SpinUnlock(store->lock);
      liveMsgsOutboxResendFromAck(request);
      for (liveMsgsStorage_s* chained = NextOf(&request->chain); chained != nullptr; chained = NextOf(&chained->link)) {
        liveMsgsOutboxResendFromAck(chained);
      }
    } else {
      ReturnWithChain(request);
    }
    request = next;
  }
}
DETIP_NATIVE(sub_8222E5F0, liveMsgsAcksTick);

// liveMsgsAcksProcessRequest(channel, storage): the packet's messages that want an ack (or carry no id) copied into a
// chain of storages for its address, a new one each time the chain's total passes a storage's room. An ack packet
// after the first message ends the copy. A chain of more than one message joins the ack list, to be resent every
// second up to 100 times; otherwise it goes back to the store.
void liveMsgsAcksProcessRequest(uint32_t channel, liveMsgsStorage_s* storage) {
  const uint8_t* data = storage->data;
  const liveNetworkAddress_s* address = &storage->address;
  uint8_t header[2] = {0, 0};
  ml::mlNetCompressBlob(data, 0, header, 0, kPacketHeaderBits);
  uint32_t offset = kPacketHeaderBits;
  const uint32_t packetBits = (((static_cast<uint32_t>(header[0]) << 8) | header[1]) + 2) * 8;
  CompressFrom(data, kFieldId, kPacketHeaderBits);
  liveMsgsStorage_s* unit = meLiveMsgsAcksRequestSetupNewStorageUnit(storage, nullptr);
  liveMsgsStorage_s* first = unit;
  uint32_t copied = 0;
  uint32_t messages = 0;
  uint32_t total = 0;
  bool done = false;
  if (packetBits <= kPacketHeaderBits) {
    liveMsgsStorageReturnToStorage(unit);
    return;
  }
  while (offset < packetBits) {
    if (done || packetBits - offset < kMsgHeaderBits) {
      break;
    }
    const uint32_t msgBits = CompressFrom(data, kFieldSize, offset) & 0xFFFF;
    if (msgBits < kMsgHeaderBits) {
      break;
    }
    ++messages;
    const uint32_t id = CompressFrom(data, kFieldId, offset) & 0xFFFF;
    const uint32_t properties = CompressFrom(data, kFieldProperties, offset);
    if (messages > 1 && id == 0 && properties == kPropertyAckRequired) {
      done = true;
      continue;
    }
    done = false;
    if (id == 0 || (CompressFrom(data, kFieldProperties, offset) & kPropertiesAcked) != 0) {
      total += msgBits;
      ++copied;
      if (total > kChainLimitBits) {
        unit = meLiveMsgsAcksRequestSetupNewStorageUnit(storage, unit);
      }
      liveMsgsStorageAddData(unit, 1, data, msgBits, offset, address, 4, 5);
    }
    offset += msgBits;
  }
  if (copied <= 1) {
    liveMsgsStorageReturnToStorage(unit);
    return;
  }
  liveMsgsStorage_s* request = first;
  request->maxTimeouts = kRequestTimeouts;
  request->retryTimer = kRequestRetry;
  liveMsgsStorageInst_s* store = liveMsgsStorageGetWorkspace();
  SpinLock(store->lock);
  request->sentAtCpuTime = static_cast<int64_t>(platform::QueryPerformanceCounter());
  SpinUnlock(store->lock);
  request->sentAttempts = 0;
  LinkAfterFirst(&liveMsgsInboxGetWorkspace()->acks, &first->link);
}
DETIP_NATIVE(sub_8222E7D0, liveMsgsAcksProcessRequest);

// liveMsgsAcksRemoveAcksForPlayer(address): every ack request to the address returned to the store, and the record of
// packets in flight of every user of the address cleared.
void liveMsgsAcksRemoveAcksForPlayer(const liveNetworkAddress_s* address) {
  if (address->addressSet == 0) {
    return;
  }
  liveMsgsStorage_s* request = NextOf(&liveMsgsInboxGetWorkspace()->acks);
  while (request != nullptr) {
    liveMsgsStorage_s* next = NextOf(&request->link);
    if (liveNetworkAddressAreEqual(address, &request->address) != 0) {
      liveMsgsStorageReturnToStorage(request);
    }
    request = next;
  }
  for (liveSessionUser_s* user = NextUser(address, nullptr); user != nullptr; user = NextUser(address, user)) {
    liveSessionUserPacketRecord_s* record = user->packets;
    std::memset(record->bytes, 0, record->size);
    user->packetsWrapped = 0;
    user->packetsLast = 0;
    user->packetsInFlight = 0;
  }
}
DETIP_NATIVE(sub_8222EA28, liveMsgsAcksRemoveAcksForPlayer);

// liveMsgsAcksUpdatePacketsSent(address, sequence): for every user of the address, the packet no longer in flight
// (one less counted when it was), and the last sequence number noted, or 1023 and the wrapped flag once a lower one
// comes.
void liveMsgsAcksUpdatePacketsSent(const liveNetworkAddress_s* address, uint32_t sequence) {
  const uint32_t number = sequence & 0xFFFF;
  for (liveSessionUser_s* user = NextUser(address, nullptr); user != nullptr; user = NextUser(address, user)) {
    uint8_t& byte = PacketByte(user, number);
    if (byte & PacketBit(number)) {
      --user->packetsInFlight;
    }
    uint8_t& again = PacketByte(user, number);
    again = static_cast<uint8_t>(again & ~PacketBit(number));
    if (user->packetsWrapped != 0) {
      continue;
    }
    const uint32_t wrapped = number < user->packetsLast ? 1u : 0u;
    user->packetsWrapped = static_cast<int32_t>(wrapped);
    user->packetsLast = wrapped != 0 ? 1023u : number;
  }
}
DETIP_NATIVE(sub_8222EAE8, liveMsgsAcksUpdatePacketsSent);

// meLiveMsgsAcksFindReceipt(sequence, address, a) (name proposed, by its place in the beta): the ack request of that
// sequence number to the address, or null.
liveMsgsStorage_s* meLiveMsgsAcksFindReceipt(uint32_t sequence, const liveNetworkAddress_s* address, uint32_t a) {
  const uint32_t number = sequence & 0xFFFF;
  for (liveMsgsStorage_s* request = NextOf(&liveMsgsInboxGetWorkspace()->acks); request != nullptr;) {
    liveMsgsStorage_s* next = NextOf(&request->link);
    if (number == request->sequence && liveNetworkAddressAreEqual(address, &request->address) != 0) {
      return request;
    }
    request = next;
  }
  return nullptr;
}
DETIP_NATIVE(sub_8222EBC0, meLiveMsgsAcksFindReceipt);

// meLiveMsgsAcksRequestSetupNewStorageUnit(storage, previous): a copy of storage's header and address with no data
// and no links, chained to previous when there is one. Returns it.
liveMsgsStorage_s* meLiveMsgsAcksRequestSetupNewStorageUnit(liveMsgsStorage_s* storage, liveMsgsStorage_s* previous) {
  liveMsgsStorageInst_s* store = liveMsgsStorageGetWorkspace();
  SpinLock(store->lock);
  liveMsgsStorage_s* unit = meLiveMsgsStorageGetFromStorage(5);
  SpinUnlock(store->lock);
  *unit = *storage;
  unit->link.prevPtr = nullptr;
  unit->link.nextPtr = nullptr;
  liveMsgsStorageClearIndividualsBuffer(unit);
  unit->address = storage->address;
  if (previous != nullptr) {
    LinkAfterFirst(&previous->chain, &unit->link);
  }
  return unit;
}
DETIP_NATIVE(sub_8222EC48, meLiveMsgsAcksRequestSetupNewStorageUnit);

}  // namespace detip::native::live
