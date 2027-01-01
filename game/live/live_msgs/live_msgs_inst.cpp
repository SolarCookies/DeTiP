// live_msgs_inst, native: one message in a packet (stage 1 game/live/live_msgs/live_msgs_inst.cpp): its 38 bit header
// (id, sequence number, properties, size, sender) packed with the message pack, followed by its data and any extra
// data, and the data buffers messages are unpacked into.

#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"
#include "ml/ml_net.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kOwnMsgs = 51;
constexpr uint32_t kHeaderBits = 38;
constexpr uint32_t kPropertyAckReceipt = 8;

// The data bits of the live module's own messages, ids 0 to 50 (the guest's table at 0x820EB930).
constexpr uint32_t kMsgSizes[kOwnMsgs] = {0, 0, 0, 1024, 2048, 4096, 8192, 64, 64, 40, 0, 0, 8, 64, 0, 704, 72, 880, 48, 16, 0, 576, 136, 0, 0, 16, 0, 0, 40, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 80, 16, 16, 0, 0, 488, 8, 0};

// liveMsgsContents_e
constexpr uint32_t kFieldId = 0;
constexpr uint32_t kFieldSequence = 1;
constexpr uint32_t kFieldProperties = 2;
constexpr uint32_t kFieldSize = 3;
constexpr uint32_t kFieldFrom = 4;

// The data bits of a message, by its id: the module's table, else the game's callback.
uint32_t MsgSizeInBits(uint32_t msgId) {
  const uint32_t id = msgId & 0xFFFF;
  if (id < kOwnMsgs) {
    return kMsgSizes[id];
  }
  return liveMsgsGetWorkspace()->getSizeInBitsFromIdFn(msgId);
}

uint32_t Unpack(const uint8_t* data, uint32_t field, uint32_t offset) {
  uint32_t result = 0;
  net::netPackInstCompressFrom(liveMsgsGetPack(), data, &result, field, offset);
  return result;
}

}  // namespace

// The data bits of a message, for the inbox (stage 1 repeats the lookup there).
uint32_t liveMsgsSizeInBits(uint32_t msgId) {
  return MsgSizeInBits(msgId);
}

// liveMsgsInstQueueForAddress(list, src, sizeInBits, srcBit, address, a, b) (name proposed): a new storage with the
// bits of src for the address, appended to list. Null when the address is not set.
liveMsgsStorage_s* liveMsgsInstQueueForAddress(ds::dsLinkedListNode_s* list, const uint8_t* src, uint32_t sizeInBits, uint32_t srcBit, const liveNetworkAddress_s* address, uint32_t a, uint32_t b) {
  if (address->addressSet == 0) {
    return nullptr;
  }
  liveMsgsStorage_s* storage = liveMsgsStorageGetFromStorage(b);
  liveMsgsStorageAddData(storage, 1, src, sizeInBits, srcBit, address, 4, 2);
  storage->address = *address;
  Append(list, &storage->link);
  return storage;
}
DETIP_NATIVE(sub_822306A0, liveMsgsInstQueueForAddress);

// liveMsgsInstPack(dst, msgId, sequence, properties, from, data, extra, extraBits, bitOffset): a message at bitOffset
// of dst: its data (by the id's size) and extra data after a header, then the header. An ack receipt is the header
// alone. Returns the message's bits.
uint32_t liveMsgsInstPack(uint8_t* dst, uint32_t msgId, uint32_t sequence, uint32_t properties, uint32_t from, const void* data, const uint8_t* extra, uint32_t extraBits, uint32_t bitOffset) {
  uint32_t bits = kHeaderBits;
  if ((properties & kPropertyAckReceipt) == 0) {
    bits = MsgSizeInBits(msgId);
    if (bits != 0) {
      ml::mlNetCompressBlob(static_cast<const uint8_t*>(data), 0, dst, bitOffset + kHeaderBits, bits);
    }
    bits += kHeaderBits;
    if (extraBits != 0) {
      ml::mlNetCompressBlob(extra, 0, dst, bits + bitOffset, extraBits);
    }
    bits += extraBits;
  }
  const uint32_t fields[] = {msgId & 0xFFFF, sequence & 0xFFFF, properties & 0xFF, bits, from & 0xFF};
  for (uint32_t field = kFieldId; field <= kFieldFrom; ++field) {
    const uint32_t value = fields[field];
    net::netPackInstCompressTo(liveMsgsGetPack(), dst, &value, field, bitOffset);
  }
  return bits;
}
DETIP_NATIVE(sub_82230778, liveMsgsInstPack);

// liveMsgsInstUnpackUsingStaticBufferForEx(src, data, extra, extraBitsPtr, bitOffset): the message at bitOffset of src
// unpacked: its data into data and the rest of its bits into extra; *extraBitsPtr becomes the extra bits (0 for an ack
// receipt, which has no data).
void liveMsgsInstUnpackUsingStaticBufferForEx(const uint8_t* src, void* data, uint8_t* extra, uint32_t* extraBitsPtr, uint32_t bitOffset) {
  if (Unpack(src, kFieldProperties, bitOffset) & kPropertyAckReceipt) {
    if (extraBitsPtr != nullptr) {
      *extraBitsPtr = 0;
    }
    return;
  }
  const uint32_t msgId = Unpack(src, kFieldId, bitOffset) & 0xFFFF;
  const uint32_t total = Unpack(src, kFieldSize, bitOffset) & 0xFFFF;
  const uint32_t bits = MsgSizeInBits(msgId);
  if (bits != 0 && data != nullptr) {
    ml::mlNetCompressBlob(src, bitOffset + kHeaderBits, static_cast<uint8_t*>(data), 0, bits);
  }
  const uint32_t extraBits = total - bits - kHeaderBits;
  if (extraBitsPtr != nullptr) {
    *extraBitsPtr = extraBits;
  }
  if (extraBits != 0 && extra != nullptr) {
    ml::mlNetCompressBlob(src, bits + bitOffset + kHeaderBits, extra, 0, extraBits);
  }
}
DETIP_NATIVE(sub_822308F0, liveMsgsInstUnpackUsingStaticBufferForEx);

// liveMsgsInstGetPredictedSize(msgId, extraBits): the bits a message of that id takes with its header and extra data.
uint32_t liveMsgsInstGetPredictedSize(uint32_t msgId, uint32_t extraBits) {
  return MsgSizeInBits(msgId) + extraBits + kHeaderBits;
}
DETIP_NATIVE(sub_82230A40, liveMsgsInstGetPredictedSize);

// liveMsgsInstAreEqual(a, aOffset, b) (IDA: meLiveMsgsInstGetDetails; name from the beta's liveMsgsInstAreEqual):
// whether the message at aOffset of a and the one at the start of b have the same id, sequence number and properties.
uint32_t liveMsgsInstAreEqual(const uint8_t* a, uint32_t aOffset, const uint8_t* b) {
  const uint32_t aId = Unpack(a, kFieldId, aOffset);
  const uint32_t bId = Unpack(b, kFieldId, 0);
  if ((aId & 0xFFFF) != (bId & 0xFFFF)) {
    return 0;
  }
  const uint32_t aSequence = Unpack(a, kFieldSequence, aOffset);
  const uint32_t bSequence = Unpack(b, kFieldSequence, 0);
  if ((aSequence & 0xFFFF) != (bSequence & 0xFFFF)) {
    return 0;
  }
  const uint32_t aProperties = Unpack(a, kFieldProperties, aOffset);
  const uint32_t bProperties = Unpack(b, kFieldProperties, 0);
  return aProperties == bProperties ? 1u : 0u;
}
DETIP_NATIVE(sub_82230AA8, liveMsgsInstAreEqual);

// meLiveMsgsInstGetDataBuffer(clear): a data buffer nobody uses (a new one at the end when all are), its use counted;
// cleared when asked.
void* meLiveMsgsInstGetDataBuffer(uint32_t clear) {
  ds::dsList2_s* list = liveMsgsGetDataBuffers();
  uint8_t* top = list->top;
  liveMsgsDataBuffer_s* found = nullptr;
  for (uint8_t* unit = list->base; unit < top; unit += sizeof(liveMsgsDataBuffer_s)) {
    liveMsgsDataBuffer_s* buffer = reinterpret_cast<liveMsgsDataBuffer_s*>(unit);
    if (buffer->uses == 0) {
      found = buffer;
    }
    if (found != nullptr) {
      break;
    }
  }
  if (found == nullptr) {
    if (top == list->max) {
      ds::meRealloc(list, list->allocSize);
      top = list->top;
    }
    list->listSize = static_cast<uint16_t>(list->listSize + 1);
    list->top = top + list->blockSize;
    found = reinterpret_cast<liveMsgsDataBuffer_s*>(top);
    std::memset(found->data, 0, sizeof(found->data));
    found->uses = 0;
  }
  ++found->uses;
  if (clear != 0) {
    std::memset(found->data, 0, sizeof(found->data));
  }
  return found->data;
}
DETIP_NATIVE(sub_8222ED40, meLiveMsgsInstGetDataBuffer);

// meLiveMsgsInstReleaseDataBuffer(buffer): a data buffer from meLiveMsgsInstGetDataBuffer let go, its use count lowered.
// The original inlines it at every caller, so it has no guest function; this is the one the other modules call.
void meLiveMsgsInstReleaseDataBuffer(void* buffer) {
  ReleaseDataBuffer(buffer);
}

}  // namespace detip::native::live
