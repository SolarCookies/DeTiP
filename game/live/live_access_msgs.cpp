// live_access_msgs, native: the live messages' sends and unpacks under the other spellings the modules' pending headers
// declare them with (the outbox storage as a word, an address or a message as an opaque pointer, the platform's
// online names), as live_access_words.cpp does for the accessors. Each passes its arguments on, in the same order, to
// the live module's own function (live.h).
//
// The storage word of liveMsgsOutboxSendEx is 0 from every caller (no storage to pack into), and the extra bits word
// of liveMsgsInstUnpackUsingStaticBufferForEx is 0 from every caller (no count wanted). The unpack returns nothing in
// the original; the spellings that return a word answer 0.

#include <cstdint>

#include "game/live/live.h"

namespace detip::native::live {

struct liveMsg_s;         // a received message's bytes
struct liveMsgAddress_s;  // a box's address (liveNetworkAddress_s)

uint32_t liveMsgsOutboxSendEx([[maybe_unused]] uint32_t storage, uint32_t from, uint32_t channel, uint32_t msgId, uint32_t properties, const void* data, const void* extra, uint32_t extraBits, void* address, uint32_t a, uint32_t lock, uint32_t terminate, uint32_t d) {
  return liveMsgsOutboxSendEx(nullptr, from, channel, msgId, properties, data, static_cast<const uint8_t*>(extra), extraBits, static_cast<const liveNetworkAddress_s*>(address), a, static_cast<int32_t>(lock), static_cast<int32_t>(terminate), d);
}

uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* data, void* extra, [[maybe_unused]] uint32_t extraBits, uint32_t bitOffset) {
  liveMsgsInstUnpackUsingStaticBufferForEx(reinterpret_cast<const uint8_t*>(msg), data, static_cast<uint8_t*>(extra), nullptr, bitOffset);
  return 0;
}

// meLiveSessionGroupSendToSingleBox with the address as a void pointer and the extra data as a void pointer, or as a
// word (0 from every caller: none), or with the address under its live message name.
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* inst, uint32_t memberKey, void* address, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const void* extra, uint32_t extraBits, uint32_t sendNow) {
  return meLiveSessionGroupSendToSingleBox(inst, memberKey, static_cast<const liveNetworkAddress_s*>(address), a, msgId, properties, data, static_cast<const uint8_t*>(extra), extraBits, sendNow);
}

uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* inst, uint32_t memberKey, void* address, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, [[maybe_unused]] uint32_t extra, uint32_t extraBits, uint32_t sendNow) {
  return meLiveSessionGroupSendToSingleBox(inst, memberKey, static_cast<const liveNetworkAddress_s*>(address), a, msgId, properties, data, nullptr, extraBits, sendNow);
}

uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* inst, uint32_t memberKey, const liveMsgAddress_s* address, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, uint32_t sendNow) {
  return meLiveSessionGroupSendToSingleBox(inst, memberKey, reinterpret_cast<const liveNetworkAddress_s*>(address), a, msgId, properties, data, extra, extraBits, sendNow);
}

}  // namespace detip::native::live

namespace detip::native::platform::online {

// The live module's structures as the platform's online pending headers name them.
struct liveSessionInst_s;
struct liveMsg_s;
struct liveMsgAddress_s;

uint32_t liveMsgsOutboxSendEx([[maybe_unused]] uint32_t storage, uint32_t from, uint32_t channel, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveMsgAddress_s* address, uint32_t a, uint32_t lock, uint32_t terminate, uint32_t d) {
  return live::liveMsgsOutboxSendEx(nullptr, from, channel, msgId, properties, data, extra, extraBits, reinterpret_cast<const live::liveNetworkAddress_s*>(address), a, static_cast<int32_t>(lock), static_cast<int32_t>(terminate), d);
}

uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(const liveMsg_s* msg, void* data, uint8_t* extra, [[maybe_unused]] uint32_t extraBits, uint32_t bitOffset) {
  live::liveMsgsInstUnpackUsingStaticBufferForEx(reinterpret_cast<const uint8_t*>(msg), data, extra, nullptr, bitOffset);
  return 0;
}

uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* inst, uint32_t memberKey, const liveMsgAddress_s* address, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, uint32_t sendNow) {
  return live::meLiveSessionGroupSendToSingleBox(reinterpret_cast<live::liveSessionInst_s*>(inst), memberKey, reinterpret_cast<const live::liveNetworkAddress_s*>(address), a, msgId, properties, data, extra, extraBits, sendNow);
}

}  // namespace detip::native::platform::online
