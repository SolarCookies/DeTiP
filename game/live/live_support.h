#pragma once

// live, native: what the live files share (stage 1 game/live/live_support.h and live_session_inst_support.h): the
// session instance of a key as retail inlines it, the group slot lookups, the lists of nodes linked through their first
// words, the spin locks, the frame timers and the release of a message data buffer.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/big_endian.h"
#include "game/live/live.h"
#include "game/live/live_pending.h"
#include "game/thread/thread.h"

namespace detip::native::live {

// A list member's owner: the struct whose first member is its link (a storage, a session user, a talker, a result).
template <typename T>
T* OwnerOf(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<T*>(node);
}

template <typename T>
const T* OwnerOf(const ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<const T*>(node);
}

// The inlined link of an item after the first node of the list a node is in (the sentinel, back along prev).
inline void LinkAfterFirst(ds::dsLinkedListNode_s* node, ds::dsLinkedListNode_s* item) {
  while (node->prevPtr) {
    node = node->prevPtr;
  }
  ds::dsLinkedListNode_s* next = node->nextPtr;
  node->nextPtr = item;
  item->prevPtr = node;
  item->nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = item;
  }
}

// The inlined unlink of a list node: its neighbours joined and its own links cleared.
inline void Unlink(ds::dsLinkedListNode_s* item) {
  if (item->prevPtr) {
    item->prevPtr->nextPtr = item->nextPtr;
  }
  if (item->nextPtr) {
    item->nextPtr->prevPtr = item->prevPtr;
  }
  item->prevPtr = nullptr;
  item->nextPtr = nullptr;
}

// The inlined append of an item at the end of the list after node.
inline void Append(ds::dsLinkedListNode_s* node, ds::dsLinkedListNode_s* item) {
  ds::dsLinkedListNode_s* last = node;
  while (last->nextPtr) {
    last = last->nextPtr;
  }
  last->nextPtr = item;
  item->prevPtr = last;
  item->nextPtr = nullptr;
}

// The session instance of a key, as retail inlines it everywhere: the current one for 101, else the instance of that
// key. Retail indexes the array with any key; natively a key past the two instances has none.
inline liveSessionInst_s* SessionInst(uint32_t key) {
  liveSessionWorkspace_s* sessions = liveSessionGetWorkspace();
  const uint32_t index = key & 0xFF;
  if (index == kSessionKeyCurrent) {
    return sessions->current;
  }
  return index < kSessionKeys ? static_cast<liveSessionInst_s*>(sessions->instances[index]) : nullptr;
}

// The key of the current session (its low byte), 100 without one.
inline uint32_t CurrentKey() {
  const liveSessionInst_s* current = liveSessionGetWorkspace()->current;
  return current == nullptr ? kSessionKeyNone : (current->key & 0xFF);
}

// A session key with 101 taken as the current session's (100 without one), all its other bits kept.
inline uint32_t ResolveKey(uint32_t key) {
  return (key & 0xFF) == kSessionKeyCurrent ? CurrentKey() : key;
}

// The slot of a member key in a group (the key's low byte sign extended, as retail indexes it). Retail reads the slot
// before the first for a negative key; natively there is none.
inline liveSessionGroupSlot_s* GroupSlot(liveSessionGroup_s* group, uint32_t key) {
  const int32_t index = static_cast<int8_t>(key);
  if (group == nullptr || index < 0 || index >= static_cast<int32_t>(kGroupSlots)) {
    return nullptr;
  }
  return &group->slots[index];
}

// The member of a key in a group, null for none.
inline liveSessionUser_s* GroupMember(liveSessionGroup_s* group, uint32_t key) {
  liveSessionGroupSlot_s* slot = GroupSlot(group, key);
  return slot != nullptr ? static_cast<liveSessionUser_s*>(slot->member) : nullptr;
}

// A member in use (its properties' bit 0).
inline bool MemberInUse(const liveSessionUser_s* member) {
  return member != nullptr && (member->properties & kUserInUse) != 0;
}

// The group of an instance, null without one.
inline liveSessionGroup_s* GroupOf(liveSessionInst_s* inst) {
  return inst != nullptr ? &inst->group : nullptr;
}

// The session sends and takes messages only in the lobby, activating or active (tested in retail's order).
inline bool IsConnected(const liveSessionInst_s* inst) {
  const int32_t mode = inst->mode;
  return mode == kInstStateLobby || mode == kInstStateActive || mode == kInstStateActivating;
}

// slw by a key: 1 << key, 0 when the shift's bit 5 is set.
inline uint32_t KeyBit(uint32_t key) {
  return (key & 0x20) != 0 ? 0u : 1u << (key & 0x1F);
}

// threadSpinLockLock and its unlock, which retail inlines as a barrier and the lock freed.
inline void SpinLock(thread::threadSpinLock_s& lock) {
  thread::threadSpinLockLock(&lock);
}

inline void SpinUnlock(thread::threadSpinLock_s& lock) {
  thread::threadSpinLockUnlock(&lock);
}

// A timer taken down by the frame's seconds and held at 0, as the live files inline it.
inline void CountDown(float& timer) {
  const float left = timer;
  if (left > 0.0f) {
    const float next = left - app::appGetDeltaTick();
    timer = next;
    if (!(next > 0.0f)) {
      timer = 0.0f;
    }
  }
}

// The release of a message data buffer, inlined everywhere: the buffer found in the list of buffers and its use count
// lowered. Retail quirk: a buffer not in the list lowers the word at guest address 1264; natively nothing happens.
inline void ReleaseDataBuffer(void* buffer) {
  ds::dsList2_s* buffers = liveMsgsGetDataBuffers();
  liveMsgsDataBuffer_s* found = nullptr;
  for (uint8_t* unit = buffers->base; unit < buffers->top && found == nullptr; unit += buffers->blockSize) {
    if (unit == buffer) {
      found = reinterpret_cast<liveMsgsDataBuffer_s*>(unit);
    }
  }
  if (found != nullptr) {
    --found->uses;
  }
}

// The message sent by the outbox to each member in use of the instance's session (the group's unique remote keys in
// order, each to its address), from the current session on the voice and data channel. The loop retail inlines at
// every broadcast to a session.
inline void SendToMembers(liveSessionInst_s* inst, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits) {
  const int32_t count = static_cast<int32_t>(inst->group.uniqueRemoteCount);
  for (int32_t i = 0; i < count; ++i) {
    const uint32_t key = static_cast<uint8_t>(inst->group.uniqueRemoteKeys[i]);
    if (!MemberInUse(GroupMember(&inst->group, key))) {
      continue;
    }
    const liveNetworkAddress_s* address = liveSessionGroupGetAddress(&inst->group, key);
    if (address != nullptr) {
      liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, kChannelVoiceAndData, msgId, properties, data, extra, extraBits, address, 0, 1, 0, 0);
    }
  }
}

// The client test the outbox and the acks inline: a client whose main tick is held back sends every frame.
inline bool HeldBackClient() {
  return liveSessionInstIsClient(kSessionKeyCurrent) != 0 && liveMainGetWorkspace()->tickEnabled == 0;
}

// A word at any byte of an unpacked message, and one stored, in host order: the message pack reads and writes the
// words it compresses as host words (net_support.h LoadDataWord), so every message the native program builds and reads
// holds its words this way, floats and 64 bit values too (a 64 bit value as the host lays one out).
inline uint32_t LoadMsgWord(const uint8_t* bytes) {
  uint32_t value;
  std::memcpy(&value, bytes, sizeof(value));
  return value;
}

inline void StoreMsgWord(uint8_t* bytes, uint32_t value) {
  std::memcpy(bytes, &value, sizeof(value));
}

inline float LoadMsgFloat(const uint8_t* bytes) {
  return std::bit_cast<float>(LoadMsgWord(bytes));
}

inline void StoreMsgFloat(uint8_t* bytes, float value) {
  StoreMsgWord(bytes, std::bit_cast<uint32_t>(value));
}

inline uint64_t LoadMsg64(const uint8_t* bytes) {
  uint64_t value;
  std::memcpy(&value, bytes, sizeof(value));
  return value;
}

inline void StoreMsg64(uint8_t* bytes, uint64_t value) {
  std::memcpy(bytes, &value, sizeof(value));
}

// A big endian float and 64 bit value, likewise for data kept in the console's byte order.
inline float LoadBeFloat(const uint8_t* bytes) {
  return std::bit_cast<float>(LoadBig32(bytes));
}

inline void StoreBeFloat(uint8_t* bytes, float value) {
  StoreBig32(bytes, std::bit_cast<uint32_t>(value));
}

inline uint64_t LoadBe64(const uint8_t* bytes) {
  return (static_cast<uint64_t>(LoadBig32(bytes)) << 32) | LoadBig32(bytes + 4);
}

inline void StoreBe64(uint8_t* bytes, uint64_t value) {
  StoreBig32(bytes, static_cast<uint32_t>(value >> 32));
  StoreBig32(bytes + 4, static_cast<uint32_t>(value));
}

}  // namespace detip::native::live
