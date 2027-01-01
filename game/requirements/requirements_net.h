#pragma once

// requirements, native: the requirement memories on the network (wave 4): the memories of an object packed into a
// create message and unpacked from one, the remembered events sent to the session's boxes, and a received one handled.
// The pending declarations in pinataactor_netsync_pending.h, pinataactor_pending.h and requirements_pending.h have the
// same signatures.

#include <cstdint>

#include "game/avatar/avatar_types.h"

namespace detip::native::live {

struct liveMsg_s;

}  // namespace detip::native::live

namespace detip::native::requirements {

// requirements_manager.cpp
void requirementsManagerPackMemories(uint8_t* buffer, avatar::avatarInst_s* obj, uint32_t* bits);
void requirementsManagerUnpackMemories(const uint8_t* buffer, uint32_t* bits, uint8_t* memories, uint32_t* count);
uint32_t requirementsManagerGetPackedMemoriesSize(avatar::avatarInst_s* obj);
void requirementsManagerSendEvent(uint32_t event, avatar::avatarInst_s* obj, avatar::avatarInst_s* actor, uint32_t value);

// requirements_memory.cpp
void requirementsMemorySendEvent(avatar::avatarInst_s* obj, uint32_t event);
uint32_t requirementsMemoryHandleEventMsg(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);

// A live message sent to every connected member of the running session (key 0's instance in states 2 to 4), as the
// original inlines it after packing one.
void requirementsSendToSessionMembers(uint32_t msgId, const uint8_t* buffer, uint32_t bits);

}  // namespace detip::native::requirements
