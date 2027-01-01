// live_access_words, native: more of live_access.cpp's accessors, and the sends as modules declare them with untyped data.

#include <cstdint>

#include "game/live/live.h"

namespace detip::native::live {

uint64_t liveUserGroupGetXuid(uint32_t user) {
  return liveUserGroupGetWorkspace()->users[user].userId;
}

// The message buffers and sends under void pointers: the live module's own.
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* header, const void* data, uint32_t bits, uint32_t sendNow) {
  return liveSessionGroupSendMessage(session, sendToType, memberKey, a, msgId, properties, header, static_cast<const uint8_t*>(data), bits, sendNow);
}

// The header word is 0 from every caller, no header.
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, [[maybe_unused]] uint32_t header, const void* data, uint32_t bits, uint32_t sendNow) {
  return liveSessionGroupSendMessage(session, sendToType, memberKey, a, msgId, properties, nullptr, static_cast<const uint8_t*>(data), bits, sendNow);
}

void liveSessionSendMessage(uint32_t sessionKey, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, [[maybe_unused]] uint32_t header, const void* data, uint32_t bits) {
  liveSessionSendMessage(sessionKey, sendToType, memberKey, a, msgId, properties, nullptr, static_cast<const uint8_t*>(data), bits);
}

void liveSessionSendMessage(uint32_t sessionKey, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* header, const void* data, uint32_t bits) {
  liveSessionSendMessage(sessionKey, sendToType, memberKey, a, msgId, properties, header, static_cast<const uint8_t*>(data), bits);
}

// The data without its bits' extra: the word after it is 0 from every caller.
uint32_t liveSessionSendMessage(uint32_t sessionKey, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, [[maybe_unused]] uint32_t extra, uint32_t bits) {
  return liveSessionSendMessage(sessionKey, sendToType, memberKey, a, msgId, properties, data, static_cast<const uint8_t*>(nullptr), bits);
}

}  // namespace detip::native::live
