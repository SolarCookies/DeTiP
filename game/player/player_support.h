#pragma once

// player, native: what the player's files share: the just for fun player test the original inlines everywhere, the big
// endian words of the records the player's messages carry (the original stores them unaligned with stw, so a message
// keeps the guest's byte order on the wire), and the serialise step of a structure owned through a pointer.

#include <cstdint>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/player/player.h"
#include "game/serialise/serialise.h"

namespace detip::native::player {

// The level and credits the just for fun mode's tutorial player counts with.
inline constexpr uint32_t kJustForFunLevel = 9999;
inline constexpr uint32_t kJustForFunCredits = 999999999;

// The tutorial player of the just for fun mode, whose credits and level never change.
inline bool IsJustForFunPlayer(const playerInst_s* player) {
  const playerInstWorkspace_s* workspace = playerGetWorkspace();
  return workspace->justForFunFlag != 0 && workspace->tutorialPlayer.get() == player;
}

// A word stored or read big endian at an address that need not be aligned, as the original's stw and lwz do.
inline void StoreWordBigEndian(uint8_t* at, uint32_t value) {
  for (uint32_t index = 0; index < 4; ++index) {
    at[index] = static_cast<uint8_t>(value >> (24 - index * 8));
  }
}

inline uint32_t LoadWordBigEndian(const uint8_t* at) {
  uint32_t value = 0;
  for (uint32_t index = 0; index < 4; ++index) {
    value = (value << 8) | at[index];
  }
  return value;
}

// The record of a player message to the session (credits, points, level, time): the player's key, then a big endian
// word.
struct playerMsgRecord_s {
  uint8_t key;
  uint8_t value[4];
};

// The session messages' channel and the "every member" send.
inline constexpr uint32_t kMsgChannel = 6;
inline constexpr uint32_t kSendToAll = 2;

// A read or a read stub stream.
inline bool IsReading(const serialise::serialiseStream_s* stream) {
  const uint32_t type = stream->streamType;
  return type == serialise::kStreamRead || type == serialise::kStreamReadStub;
}

// A member structure of size bytes between a begin (registering its address) and an end, its own steps in between
// (body, run only when the begin succeeds): a failed begin or end fails the member, clearing it on a read (stage 1
// actor_serialise.h, SerialiseMember). RWStructure does the same for a member with a type of its own.
template <typename Body>
void SerialiseMember(serialise::serialiseStream_s* stream, void* member, const char* name, uint32_t type, uint32_t size, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, type, 1u) != 0) {
    body();
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, member, size);
}

// A member structure whose end is not checked (stage 1 actor_serialise.h, SerialiseSubStructure): only a failed begin
// fails it. Not registered.
template <typename Body>
void SerialiseSubStructure(serialise::serialiseStream_s* stream, void* member, const char* name, uint32_t type, uint32_t size, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, type, 0u) != 0) {
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, member, size);
}

// A structure owned through a pointer field (stage 1 player_serialise.h, OwnedStructure): a read finds its node and,
// when there is one, allocates it cleared (size bytes) and stores it in the field; any other stream writes the one the
// field holds, if any. Its own serialiser runs between the begin and the end, whose results are not checked. The node
// type goes in sign extended, as the original's li loads it.
template <typename T>
void SerialiseOwnedStructure(serialise::serialiseStream_s* stream, Ptr<T>* field, const char* name, int32_t type, uint32_t size, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  const uint32_t nodeType = static_cast<uint32_t>(type);
  if (IsReading(stream)) {
    serialise::serialiseTreeNode_s* node = serialise::serialiseStreamReadFindStructureNodeX(stream, nodeType, name, 1u);
    if (node == nullptr) {
      return;
    }
    T* structure = static_cast<T*>(gl::glMemAllocCleared(size));
    serialise::serialiseStreamReadBeginStructureX2(stream, node, structure, name, nodeType);
    *field = structure;
    serialise(stream, structure);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  T* structure = field->get();
  if (structure == nullptr) {
    return;
  }
  serialise::serialiseStreamWriteBeginStructureX(stream, structure, name, nodeType, 1u);
  serialise(stream, structure);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace detip::native::player
