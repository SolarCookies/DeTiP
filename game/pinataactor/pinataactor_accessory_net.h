#pragma once

// pinataactor accessory, native: the accessories' live messages (wave 4; stage 1 pinataactor_accessory.cpp): a new
// accessory, one removed and all removed sent to the session, and the first two handled. The signatures are the ones
// pinataactor_accessory_pending.h and pinataactor_pending.h declare.

#include <cstdint>

#include "game/avatar/avatar_types.h"

namespace detip::native::live {

struct liveMsg_s;

// The live message data buffer let go (inlined by the original). (As in pinataactor_pending.h.)
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// Native in game/live (live.h), copied here because live.h's types clash with pinataactor_types_pending.h:
// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40), liveMsgsInstUnpackUsingStaticBufferForEx(src, data, extra,
// extraBitsPtr, bitOffset) (sub_822308F0) and liveSessionSendMessage(sessionKey, sendToType, memberKey, a, msgId,
// properties, data, extra, extraBits) (sub_822340F8).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void liveMsgsInstUnpackUsingStaticBufferForEx(const uint8_t* src, void* data, uint8_t* extra, uint32_t* extraBitsPtr, uint32_t bitOffset);
uint32_t liveSessionSendMessage(uint32_t sessionKey, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits);

}  // namespace detip::native::live

namespace detip::native::pinataactor {

void mePinataactorAccessorySendMessageWithTag(avatar::avatarInst_s* actor, int32_t tag, int32_t colour, uint32_t animated);
uint32_t pinataactorAccessoryHandleLiveMsgNew(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
void mePinataactorAccessorySendMessage(avatar::avatarInst_s* actor, uint32_t removeAll, uint32_t fromNetwork);
void mePinataactorAccessorySendRemoveMessage(avatar::avatarInst_s* actor, int32_t tag, uint32_t explode);
uint32_t pinataactorAccessoryHandleLiveMsgRemove(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::pinataactor
