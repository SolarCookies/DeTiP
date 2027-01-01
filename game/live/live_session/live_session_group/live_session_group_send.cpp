// live_session_group_send, native: sending a game message to the members of a session (stage 1
// game/live/live_session/live_session_group/live_session_group_send.cpp): to the host, to one member key or to every
// member key of the session, each on the voice and data channel through the outbox (or, when asked, packed into the
// outbox's own storage and sent at once).

#include "core/native.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kSendToHost = 0;
constexpr uint32_t kSendToMember = 1;
constexpr uint32_t kSendToAll = 2;

// What the sends give back when nothing was sent: the instance (or its group) the original returns as a word.
uint32_t AddressWord(const void* pointer) {
  return pointer != nullptr ? 1u : 0u;
}

}  // namespace

// liveSessionSendMessage(sessionKey, sendToType, memberKey, a, msgId, properties, data, extra, extraBits): the message
// sent by the session of the key (101 the current one), never at once. Returns what the group's send returns.
uint32_t liveSessionSendMessage(uint32_t sessionKey, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits) {
  liveSessionInst_s* inst = SessionInst(sessionKey);
  return liveSessionGroupSendMessage(inst, sendToType, memberKey, 1, msgId, properties, data, extra, extraBits, 0);
}
DETIP_NATIVE(sub_822340F8, liveSessionSendMessage);

// liveSessionGroupSendMessage(inst, sendToType, memberKey, a, msgId, properties, data, extra, extraBits, sendNow):
// while the session is in the lobby, activating or active, the message goes to the host's address (type 0), to the
// member of the key (type 1, none for -1) or to every member key in the session (type 2). Returns the last send's
// result, or the instance when nothing was sent (natively nonzero for an instance, as the original's word).
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* inst, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, uint32_t sendNow) {
  if (inst == nullptr) {
    return 0;
  }
  if (!IsConnected(inst)) {
    return AddressWord(inst);
  }
  if (sendToType == kSendToHost) {
    return meLiveSessionGroupSendToSingleBox(inst, 0xFFFFFFFFu, &inst->hostAddress, 1, msgId, properties, data, extra, extraBits, sendNow);
  }
  if (sendToType == kSendToMember) {
    if (static_cast<int8_t>(memberKey) == -1) {
      return AddressWord(inst);
    }
    return meLiveSessionGroupSendToSingleBox(inst, memberKey, nullptr, 1, msgId, properties, data, extra, extraBits, sendNow);
  }
  if (sendToType != kSendToAll) {
    return AddressWord(inst);
  }
  uint32_t result = AddressWord(inst);
  const int32_t count = static_cast<int32_t>(inst->group.uniqueRemoteCount);
  for (int32_t i = 0; i < count; ++i) {
    const uint32_t key = static_cast<uint8_t>(inst->group.uniqueRemoteKeys[i]);
    result = meLiveSessionGroupSendToSingleBox(inst, key, nullptr, 1, msgId, properties, data, extra, extraBits, sendNow);
  }
  return result;
}
DETIP_NATIVE(sub_82234160, liveSessionGroupSendMessage);

// meLiveSessionGroupSendToSingleBox(inst, memberKey, address, a, msgId, properties, data, extra, extraBits, sendNow):
// the message for the address given, or else the member's (a member in use only). Normally it goes into the outbox;
// with sendNow it is packed alone into the outbox's own storage and sent on the voice and data socket at once. Returns
// the send's result; the group (nonzero) when the member is not in use, 0 when it has no address.
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* inst, uint32_t memberKey, const liveNetworkAddress_s* address, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, uint32_t sendNow) {
  const liveNetworkAddress_s* to = address;
  if (to == nullptr) {
    liveSessionGroup_s* group = &inst->group;
    const liveSessionUser_s* member = GroupMember(group, memberKey);
    if (member == nullptr || (member->properties & kUserInUse) == 0) {
      return AddressWord(group);
    }
    to = liveSessionGroupGetAddress(group, memberKey);
    if (to == nullptr) {
      return 0;
    }
  }
  if (sendNow == 0) {
    return liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, kChannelVoiceAndData, msgId, properties, data, extra, extraBits, to, 0, 1, 0, 0);
  }
  liveMsgsOutboxInst_s* outbox = liveMsgsOutboxGetWorkspace();
  liveMsgsStorageClearIndividualsBuffer(outbox->pingStorage);
  liveMsgsOutboxSendEx(&outbox->pingStorage, kSessionKeyCurrent, kChannelVoiceAndData, msgId, properties, data, extra, extraBits, to, 0, 0, 1, 1);
  liveMsgsStorage_s* storage = outbox->pingStorage;
  const uint32_t bytes = (static_cast<uint32_t>(storage->dataSizeInBits) + 7) >> 3;
  return static_cast<uint32_t>(liveNetworkSocketSendTo(&liveMsgsPostofficeGetWorkspace()->channels[kChannelVoiceAndData].socket, to, storage->data, bytes));
}
DETIP_NATIVE(sub_822342A0, meLiveSessionGroupSendToSingleBox);

}  // namespace detip::native::live
