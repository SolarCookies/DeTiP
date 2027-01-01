#pragma once

// entity scenecontrol pinata store group, native: what the store, challenges and journal controllers share beyond
// entity_scenecontrol_support.h: the sub structure step of their serialisers (stage 1 actor_serialise.h's
// SerialiseSubStructure, whose end is not checked), the live session tests they inline and the bit writers of the
// store's live messages.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_pending.h"
#include "game/live/live_session/live_session_send.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity::scenecontrol {

// A structure in place whose end is not checked (the sub structure macro): a begin, its serialiser and an end; only a
// failed begin fails it, a read then clearing the structure.
template <typename T>
void RWSubStructure(serialise::serialiseStream_s* stream, T* structure, const char* name, uint32_t structureType, uint32_t registerPointer, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, structure, name, structureType, registerPointer) != 0) {
    serialise(stream, structure);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, structure, static_cast<uint32_t>(sizeof(T)));
}

// The bits a game id takes in a live message.
inline constexpr uint32_t kGameIdBits = 21;

// Whether a live session is in play: the current one in a state, with +0x1EC set and +0x1E4 clear.
inline bool IsSessionInPlay() {
  live::liveSessionInst_s* const session = live::liveSessionsGetInstance(live::kSessionKeyCurrent);
  return session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetPlaying(session) != 0 && live::liveSessionInstGetEnding(session) == 0;
}

// Whether the current session is running (states 2, 3 and 4), as the message senders test it.
inline bool IsSessionRunning(const live::liveSessionInst_s* session) {
  const int32_t state = live::liveSessionInstGetState(session);
  return state == 2 || state == 4 || state == 3;
}

// Whether a session member (its index, -1 for none) has a connected player.
inline bool IsMemberConnected(const live::liveSessionInst_s* session, int32_t member) {
  return member != -1 && live::liveSessionInstIsMemberConnected(session, static_cast<uint8_t>(member)) != 0;
}

using live::SendToHost;

// A value packed with the pinata bool pack at `bit`; the bits up to its end.
inline uint32_t PackFlag(uint8_t* buffer, uint32_t flag, uint32_t bit) {
  net::netPackInstCompressTo(net::netPackPinataGetBoolPack(), buffer, &flag, 0, bit);
  return net::netPackInstGetFirstEntryBits(net::netPackPinataGetBoolPack()) + bit;
}

}  // namespace detip::native::entity::scenecontrol
