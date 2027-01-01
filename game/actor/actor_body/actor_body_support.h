#pragma once

// actor body, native: what the native body, move controller and body state files share: the serialise steps their
// _Serialise functions repeat, the body's flag bytes, and the constants they load.

#include <cstdint>

#include "game/actor/actor_body.h"
#include "game/actor/actor_body_pending.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_support.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::actor {

// The structure type id of an unregistered sub structure (the sub structure macro's).
inline constexpr uint32_t kNodeSubStructure = 19;

// A member structure of nodeType between a begin and an end, `body` in between (run only when the begin succeeds). A
// failed begin or end clears the member on a read and fails the stream.
template <typename T, typename Body>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

// A member structure through its own serialiser, whose result is not kept.
template <typename T>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  SerialiseMember(stream, member, name, nodeType, registerPointer, [&] { serialise(stream, member); });
}

// A sub structure (node type 19, not registered) whose end is not checked: only a failed begin fails it. `size` is
// the bytes a failed read clears, from `member` on.
template <typename Body>
void SerialiseSubStructure(serialise::serialiseStream_s* stream, void* member, uint32_t size, const char* name, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, kNodeSubStructure, 0) != 0) {
    body();
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialiseStreamRW_Failed(stream, member, size);
}

// The structure's size, unless it already has one: the native size of what is being serialised.
template <typename T>
void SetSize(serialise::serialiseStream_s* stream) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(T)));
}

// The body's flag bytes (its _flag.bitArray's base), one bit per actorBodyFlagId_e.
inline uint8_t* BodyFlags(actorBodyInst_s* body) {
  return body->_flag.bitArray.base;
}

// The actor's body as the body's own actor sees it (the actor's +0x970), null for none.
inline actorBodyInst_s* BodyOf(avatar::avatarInst_s* actor) {
  return ActorOf(actor)->body;
}

}  // namespace detip::native::actor
