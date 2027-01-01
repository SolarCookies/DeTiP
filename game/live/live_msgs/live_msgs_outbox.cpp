// live_msgs_outbox, native: outgoing messages (stage 1 game/live/live_msgs/live_msgs_outbox.cpp), packed into storages
// per channel and address, terminated into packets and handed to the post office on the frames the send interval
// allows.

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "game/live/live_support.h"
#include "game/obj/obj.h"
#include "ml/ml_net.h"
#include "ml/ml_scalar.h"

namespace detip::native::live {

namespace {

constexpr float kIntervalSlow = std::bit_cast<float>(0x3E800000u);   // 0.25, 82BF142C
constexpr float kIntervalFast = std::bit_cast<float>(0x3D03126Fu);   // 0.032, 82BF1430
constexpr float kIntervalTurbo = std::bit_cast<float>(0x3D83126Fu);  // 0.064, 82BF1434
constexpr float kSendNow = std::bit_cast<float>(0x3A83126Fu);        // 0.001, 8204A4A0
constexpr float kUnreachableRetry = 3.0f;                            // 8212B3DC

constexpr uint32_t kMsgPingRequest = 2;
constexpr uint32_t kMsgPingPadded = 3;  // 3 to 6, by the padding setting
constexpr uint32_t kMsgPingHost = 8;
constexpr uint32_t kPropertyAckRequired = 4;
constexpr uint32_t kPropertyAckReceipt = 8;
constexpr uint32_t kAckReceiptBits = 38;
constexpr uint32_t kChannelHeaderBits = 16;
constexpr uint8_t kChannelHeaderBroadcast[2] = {0xB1, 0xFE};  // the first 16 bits of a broadcast packet
constexpr uint32_t kSequenceFirst = 1;
constexpr uint32_t kSequenceWrap = 1023;
constexpr uint32_t kSequenceRestart = 2;
constexpr uint32_t kErrorUnreachable = 0x80140309u;
constexpr uint32_t kMinPacketBytes = 5;

// The ping padding setting (the guest's word at 0x82BF143C, 0 to 3 for 128 to 1024 bytes); nothing sets it.
constexpr uint32_t kPingPadding = 0;

// The key a message is sent from: the current session's for 101 (100 without one), else the key itself.
uint32_t FromKey(uint32_t key) {
  if ((key & 0xFF) != kSessionKeyCurrent) {
    return key;
  }
  return CurrentKey();
}

// The outbox's sequence number of a message id in the user's table (the first half word of the id's pair). The
// table holds 488 ids; id 488, which the header allows, lands on the inbox's first number, as on the guest.
uint16_t& SequenceOf(liveSessionUser_s* user, uint32_t msgId) {
  uint8_t* bytes = reinterpret_cast<uint8_t*>(user) + offsetof(liveSessionUser_s, sequences) + (msgId & 0xFFFF) * 4;
  return *reinterpret_cast<uint16_t*>(bytes);
}

}  // namespace

// liveMsgsOutboxTick(): a ping requested is sent to every user of the current session's group who is set and not a
// slot user, padded by the ping padding setting. A client the main tick holds back sends anyway; the channels tick on
// the frames that send, and the interval timer decides the next one. Returns 0.
int32_t liveMsgsOutboxTick() {
  static const uint8_t padding[1024] = {};  // the original pads with whatever its frame held
  liveMsgsOutboxInst_s* outbox = liveMsgsOutboxGetWorkspace();
  SpinLock(outbox->lock);
  if (outbox->pingRequested != 0) {
    uint32_t msgId = kMsgPingPadded + 3;
    if (kPingPadding < 1) {
      msgId = kMsgPingPadded;
    } else if (kPingPadding == 1) {
      msgId = kMsgPingPadded + 1;
    } else if (kPingPadding < 3) {
      msgId = kMsgPingPadded + 2;
    }
    liveSessionInst_s* current = liveSessionGetWorkspace()->current;
    liveSessionGroup_s* group = GroupOf(current);
    if (current != nullptr && group != nullptr) {
      const uint32_t count = group->uniqueRemoteCount;
      for (uint32_t i = 0; i < count; ++i) {
        const uint32_t key = static_cast<uint8_t>(group->uniqueRemoteKeys[i]);
        const int32_t signedKey = static_cast<int8_t>(key);
        liveSessionUser_s* user = GroupMember(group, key);
        if (user == nullptr || (user->properties & kUserInUse) == 0 || user->slot != 0) {
          continue;
        }
        user->pingTime = static_cast<int64_t>(platform::QueryPerformanceCounter());
        liveSessionInst_s* inst = group->inst;
        if (inst != nullptr && IsConnected(inst) && signedKey != -1) {
          meLiveSessionGroupSendToSingleBox(inst, key, nullptr, 1, kMsgPingRequest, 0, nullptr, nullptr, 0, 1);
        }
        inst = group->inst;
        if (inst != nullptr && IsConnected(inst) && signedKey != -1) {
          meLiveSessionGroupSendToSingleBox(inst, key, nullptr, 1, msgId, 0, padding, nullptr, 0, 1);
        }
      }
    }
  }
  outbox->pingRequested = 0;
  bool send = outbox->sendingThisFrame != 0;
  if (HeldBackClient()) {
    send = true;
  }
  if (send) {
    for (uint32_t channel = 0; channel < kChannels; ++channel) {
      meLiveMsgsOutboxTickChannel(channel);
    }
  }
  float timer = outbox->timer;
  bool next = false;
  if (timer > 0.0f) {
    timer -= app::appGetDeltaTick();
    outbox->timer = timer;
    if (!(timer > 0.0f)) {
      outbox->timer = 0.0f;
      next = true;
    }
  }
  if (!next && !(timer >= kSendNow)) {
    next = true;
  }
  if (next) {
    outbox->sendingThisFrame = 1;
    outbox->timer = meLiveMsgsOutboxGetIntervalTimer();
  } else {
    outbox->sendingThisFrame = 0;
  }
  SpinUnlock(outbox->lock);
  return 0;
}
DETIP_NATIVE(sub_82230BB0, liveMsgsOutboxTick);

// liveMsgsOutboxSendEx(storagePtr, from, channel, msgId, properties, data, extra, extraBits, address, a, lock,
// terminate, d): one message packed into a storage of the channel that has room for it (the storage *storagePtr holds,
// else a suitable one, with a new sequence number). Ack receipts take 38 bits; a first sequence number drops
// AckRequired. lock takes the store's and the outbox's locks around it; terminate ends the packet. *storagePtr becomes
// the storage. Returns the sequence number.
uint32_t liveMsgsOutboxSendEx(Ptr<liveMsgsStorage_s>* storagePtr, uint32_t from, uint32_t channel, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveNetworkAddress_s* address, uint32_t a, int32_t lock, int32_t terminate, uint32_t d) {
  const bool fresh = storagePtr == nullptr || !*storagePtr;
  liveMsgsStorageInst_s* store = liveMsgsStorageGetWorkspace();
  liveMsgsOutboxInst_s* outbox = liveMsgsOutboxGetWorkspace();
  if (lock != 0) {
    SpinLock(store->lock);
    SpinLock(outbox->lock);
  }
  const uint32_t size = (properties & kPropertyAckReceipt) ? kAckReceiptBits : liveMsgsInstGetPredictedSize(msgId, extraBits);
  const liveNetworkAddress_s* to = channel == 0 ? liveMsgsGetDefaultAddress() : address;
  liveMsgsStorage_s* storage = meLiveMsgsOutboxGetSuitableStorage(channel, size + a, to, fresh ? nullptr : static_cast<liveMsgsStorage_s*>(*storagePtr), 4, d);
  const uint32_t bitOffset = storage->dataSizeInBits;
  liveSessionUser_s* user = liveSessionEntryFindMemberInActiveSessions(to, 0, nullptr);
  uint32_t sequence = kSequenceFirst;
  if (fresh) {
    sequence = meLiveMsgsOutboxGetNewSeqNumber(msgId, user, address);
  }
  uint32_t packed = properties;
  if ((sequence & 0xFFFF) == kSequenceFirst) {
    packed = properties & 0xFF & ~kPropertyAckRequired;
  }
  const uint32_t key = FromKey(from);
  liveMsgsInstPack(storage->data, msgId, sequence, packed, key, data, extra, extraBits, bitOffset);
  storage->dataSizeInBits = static_cast<uint16_t>(storage->dataSizeInBits + size);
  if (lock != 0) {
    SpinUnlock(outbox->lock);
    SpinUnlock(store->lock);
  }
  if (terminate != 0) {
    meLiveMsgsOutboxTerminatePacket(storage, key, channel, to, nullptr, 0, 0, fresh ? 1u : 0u);
  }
  if (storagePtr != nullptr) {
    *storagePtr = storage;
  }
  return sequence;
}
DETIP_NATIVE(sub_82230E28, liveMsgsOutboxSendEx);

// liveMsgsOutboxResendFromAck(storage): a stored packet's data copied into a voice and data storage for its address,
// under the outbox's lock.
void liveMsgsOutboxResendFromAck(const liveMsgsStorage_s* storage) {
  liveMsgsOutboxInst_s* outbox = liveMsgsOutboxGetWorkspace();
  SpinLock(outbox->lock);
  const liveNetworkAddress_s* address = &storage->address;
  const uint32_t bits = storage->dataSizeInBits;
  liveMsgsStorage_s* target = meLiveMsgsOutboxGetSuitableStorage(kChannelVoiceAndData, bits, address, nullptr, 4, 0);
  liveMsgsStorageAddData(target, 1, storage->data, bits, 0, address, 4, 4);
  SpinUnlock(outbox->lock);
}
DETIP_NATIVE(sub_82231020, liveMsgsOutboxResendFromAck);

// liveMsgsOutboxRequestPing(owner) (name proposed, by its place in the beta): the current session's host is sent a
// ping (message 8) when owner has a key in that session and the session is in the lobby or active.
void liveMsgsOutboxRequestPing(liveSessionUser_s* owner) {
  static const uint8_t ping[8] = {};  // the original sends whatever its frame held
  liveSessionInst_s* current = liveSessionGetWorkspace()->current;
  if (current == nullptr) {
    return;
  }
  liveSessionInst_s* inst = current->group.inst;
  uint32_t key = inst->key & 0xFF;
  if (key == kSessionKeyCurrent) {
    key = current->key & 0xFF;
  }
  const uint32_t userKey = static_cast<uint8_t>(owner->memberKeys[key]);
  if (static_cast<int8_t>(userKey) <= -1 || inst == nullptr) {
    return;
  }
  if (!IsConnected(inst)) {
    return;
  }
  meLiveSessionGroupSendToSingleBox(inst, userKey, nullptr, 1, kMsgPingHost, 0, ping, nullptr, 0, 1);
}
DETIP_NATIVE(sub_822310A0, liveMsgsOutboxRequestPing);

// liveMsgsOutboxCanSendThisFrame(): whether this frame sends; always for a client the main tick holds back.
int32_t liveMsgsOutboxCanSendThisFrame() {
  if (HeldBackClient()) {
    return 1;
  }
  return liveMsgsOutboxGetWorkspace()->sendingThisFrame;
}
DETIP_NATIVE(sub_82231168, liveMsgsOutboxCanSendThisFrame);

// meLiveMsgsOutboxTickChannel(channel): every storage of the channel with an address terminated (unless it is
// already) and sent through the post office when it holds more than a header, then returned to the store. A user
// found unreachable is marked so, once. The voice and data channel packs the voice first.
void meLiveMsgsOutboxTickChannel(uint32_t channel) {
  if (channel == kChannelVoiceAndData) {
    liveVoiceSendVoiceData();
  }
  const liveNetworkSocket_s* socket = &liveMsgsPostofficeGetWorkspace()->channels[channel].socket;
  ds::dsLinkedListNode_s* node = liveMsgsOutboxGetWorkspace()->channels[channel].nextPtr;
  while (node != nullptr) {
    liveMsgsStorage_s* storage = OwnerOf<liveMsgsStorage_s>(node);
    ds::dsLinkedListNode_s* next = storage->link.nextPtr;
    if (storage->address.addressSet != 0) {
      const liveNetworkAddress_s* to = &storage->address;
      uint32_t key = liveSessionGetCurrentKey();
      if ((key & 0xFF) == kSessionKeyNone) {
        key = 0;
      }
      if ((storage->properties & kStorageAddedVoice) == 0) {
        meLiveMsgsOutboxTerminatePacket(storage, key, channel, to, nullptr, 0, 1, 1);
      }
      const uint32_t bytes = (static_cast<uint32_t>(storage->dataSizeInBits) + 7) >> 3;
      if (bytes > kMinPacketBytes && bytes <= sizeof(storage->data)) {
        const uint32_t result = static_cast<uint32_t>(liveNetworkSocketSendTo(socket, to, storage->data, bytes));
        if (static_cast<int32_t>(obj::objNetSyncCanSync(result)) < 0 && result == kErrorUnreachable) {
          liveSessionUser_s* user = liveSessionEntryFindMember(to, kSessionKeyCurrent, nullptr);
          if (user != nullptr && (user->properties & kUserUnreachable) == 0) {
            const uint32_t userProperties = user->properties;
            user->timerA = kUnreachableRetry;
            user->properties = userProperties | kUserUnreachable;
          }
        }
      }
    }
    liveMsgsStorageReturnToStorage(storage);
    node = next;
  }
}
DETIP_NATIVE(sub_822311B0, meLiveMsgsOutboxTickChannel);

// meLiveMsgsOutboxGetSuitableStorage(channel, sizeInBits, address, storage, properties, a): a storage for the address
// with room: from the list storage is in, else from the channel's list (the storage appended to it when the channel had
// none). A new storage starts with the channel's 16 bit header (the voice and data channel's counted as 38 bits) and
// takes the address. Returns it.
liveMsgsStorage_s* meLiveMsgsOutboxGetSuitableStorage(uint32_t channel, uint32_t sizeInBits, const liveNetworkAddress_s* address, liveMsgsStorage_s* storage, uint32_t properties, uint32_t a) {
  liveMsgsOutboxInst_s* outbox = liveMsgsOutboxGetWorkspace();
  const bool given = storage != nullptr;
  liveMsgsStorage_s* list = given ? storage : OwnerOf<liveMsgsStorage_s>(static_cast<ds::dsLinkedListNode_s*>(outbox->channels[channel].nextPtr));
  liveMsgsStorage_s* found = meLiveMsgsStorageGetSuitableStorage(list, 1, address, sizeInBits, kStorageCanAddExtraStorage | kStorageMustUseSameAddress, 4);
  if (!given && list == nullptr) {
    Append(&outbox->channels[channel], &found->link);
  }
  if (found->dataSizeInBits != 0) {
    return found;
  }
  if (channel == kChannelVoiceAndData) {
    const uint8_t header[2] = {0, 0};
    liveMsgsStorageAddData(found, 1, header, kChannelHeaderBits, 0, address, 4, 4);
    found->dataSizeInBits = static_cast<uint16_t>(found->dataSizeInBits + kAckReceiptBits);
  } else {
    liveMsgsStorageAddData(found, 1, kChannelHeaderBroadcast, kChannelHeaderBits, 0, address, 4, 4);
  }
  if (address != nullptr && &found->address != address) {
    std::memcpy(&found->address, address, sizeof(liveNetworkAddress_s));
  }
  return found;
}
DETIP_NATIVE(sub_82231308, meLiveMsgsOutboxGetSuitableStorage);

// meLiveMsgsOutboxTerminatePacket(storage, from, channel, address, src, srcBits, ack, newSequence): a broadcast packet
// is only marked terminated. A voice and data packet is padded to a byte, its size written in its first 16 bits, src
// appended, and the packet header packed (a new sequence number, with AckRequired for ack). An acked packet with a
// sequence number is counted as sent and, in a session, handed to the acks.
void meLiveMsgsOutboxTerminatePacket(liveMsgsStorage_s* storage, uint32_t from, uint32_t channel, const liveNetworkAddress_s* address, const uint8_t* src, uint32_t srcBits, uint32_t ack, uint32_t newSequence) {
  if (channel != kChannelVoiceAndData) {
    storage->properties |= kStorageTerminated;
    return;
  }
  const liveNetworkAddress_s* to = &storage->address;
  liveSessionUser_s* user = liveSessionEntryFindMemberInActiveSessions(to, 0, nullptr);
  uint32_t bits = storage->dataSizeInBits;
  uint8_t* data = storage->data;
  if (bits & 7) {
    const uint8_t zero[2] = {0, 0};
    const uint32_t pad = 8 - (bits & 7);
    ml::mlNetCompressBlob(zero, 0, data, bits, pad);
    bits += pad;
    storage->dataSizeInBits = static_cast<uint16_t>(storage->dataSizeInBits + pad);
  }
  const uint16_t size = static_cast<uint16_t>(((static_cast<uint32_t>(storage->dataSizeInBits) + 7) >> 3) + 0x10000 - 2);
  const uint8_t header[2] = {static_cast<uint8_t>(size >> 8), static_cast<uint8_t>(size)};
  ml::mlNetCompressBlob(header, 0, data, 0, 16);
  if (srcBits != 0) {
    uint8_t* dst = data + (bits >> 3);
    const uint32_t bytes = srcBits >> 3;
    if (bytes != 0 && dst != src) {
      std::memcpy(dst, src, bytes);
    }
    storage->dataSizeInBits = static_cast<uint16_t>(storage->dataSizeInBits + srcBits);
  }
  uint32_t properties = ack != 0 ? kPropertyAckRequired : 0;
  const uint32_t sequence = newSequence != 0 ? meLiveMsgsOutboxGetNewSeqNumber(0, user, to) : kSequenceFirst;
  const uint32_t sequence16 = sequence & 0xFFFF;
  if (sequence16 == kSequenceFirst) {
    properties = properties & 0xFF & ~kPropertyAckRequired;
  }
  liveMsgsInstPack(data, 0, sequence, properties, from, nullptr, nullptr, 0, 16);
  storage->properties |= kStorageTerminated;
  if (ack == 0 || sequence16 == kSequenceFirst) {
    return;
  }
  storage->sequence = static_cast<uint16_t>(sequence);
  liveMsgsAcksUpdatePacketsSent(to, sequence);
  if (liveSessionInstIsActiveOrInLobby() != 0) {
    liveMsgsAcksProcessRequest(kChannelVoiceAndData, storage);
  }
}
DETIP_NATIVE(sub_82231468, meLiveMsgsOutboxTerminatePacket);

// meLiveMsgsOutboxGetIntervalTimer() (IDA: liveMsgsOutboxInit): the time to the next sending frame: 0.064 in turbo
// mode, 1 second outside a session, else the session's connection quality (the lower of its two rates) mapped from
// 0..1 onto 0.25..0.032.
float meLiveMsgsOutboxGetIntervalTimer() {
  if (liveMsgsOutboxGetWorkspace()->turboMode != 0) {
    return kIntervalTurbo;
  }
  liveSessionWorkspace_s* sessions = liveSessionGetWorkspace();
  bool inSession = false;
  for (uint8_t* entry = sessions->keys.base; entry < sessions->keys.top; entry += sizeof(uint32_t)) {
    const uint32_t key = *reinterpret_cast<const uint32_t*>(entry);
    const liveSessionInst_s* inst = key < kSessionKeys ? static_cast<liveSessionInst_s*>(sessions->instances[key]) : nullptr;
    if (inst != nullptr) {
      const int32_t state = inst->mode;
      if (state == kInstStateActive || state == kInstStateActivating) {
        inSession = true;
        break;
      }
    }
  }
  if (!inSession) {
    return 1.0f;
  }
  const liveSessionUsers_s* users = liveSessionUsersGetWorkspace();
  float quality = users->qualityLowest;
  const float other = users->quality208;
  quality = std::min(other, quality);
  return ml::mlMap(quality, 0.0f, 1.0f, kIntervalSlow, kIntervalFast);
}
DETIP_NATIVE(sub_82231648, meLiveMsgsOutboxGetIntervalTimer);

// meLiveMsgsOutboxGetNewSeqNumber(msgId, user, address): the message's next sequence number in the user's table (1
// without a user), skipping 1023 to 2 and every number the acks still hold.
uint32_t meLiveMsgsOutboxGetNewSeqNumber(uint32_t msgId, liveSessionUser_s* user, const liveNetworkAddress_s* address) {
  if (user == nullptr) {
    return kSequenceFirst;
  }
  uint16_t& sequence = SequenceOf(user, msgId);
  do {
    const uint32_t next = static_cast<uint16_t>(sequence + 1);
    sequence = static_cast<uint16_t>(next);
    if (next > kSequenceWrap) {
      sequence = static_cast<uint16_t>(kSequenceRestart);
    }
  } while (meLiveMsgsAcksFindReceipt(sequence, address, 0) != nullptr);
  return sequence;
}
DETIP_NATIVE(sub_82231708, meLiveMsgsOutboxGetNewSeqNumber);

}  // namespace detip::native::live
