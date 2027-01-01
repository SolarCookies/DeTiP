#pragma once

// cursor_netsync, native: what the cursor's net sync files share (cursor_netsync.cpp and cursor_projectedtexture.cpp):
// the pinata packs its messages use, the pack bit counts the original reads inline, the live message steps it inlines
// (a data buffer, the send to every member, to the host or to one member, the buffer let go), the flag and game id
// packers, and the scene of the app's active scene unit.

#include <cstdint>

#include "game/app/app_access.h"
#include "game/cursor/cursor_netsync.h"
#include "game/cursor/cursor_netsync_pending.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_types.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj_types.h"

namespace detip::native::cursor::netsync {

using platform::online::netPackInst_s;

// The channel every cursor message goes on (IgnoreOld and AckRequired), and the bits a game id takes packed.
inline constexpr uint32_t kChannel = 6;
inline constexpr uint32_t kGameIdBits = 21;

// The pinata pack workspace's packs the cursor's messages use (byte offsets into it).
inline constexpr uint32_t kAreaActionPack = 16;
inline constexpr uint32_t kBoolPack = 80;
inline constexpr uint32_t kCalloutTagPack = 272;
inline constexpr uint32_t kToolLevelPack = 368;
inline constexpr uint32_t kAccessoryColourPack = 416;
inline constexpr uint32_t kToolActionValuePack = 432;
inline constexpr uint32_t kToolActionScalePack = 448;
inline constexpr uint32_t kVertexCountPack = 464;
inline constexpr uint32_t kToolActionPack = 608;
inline constexpr uint32_t kCalloutCountPack = 624;

inline netPackInst_s* PinataPack(uint32_t offset) {
  return platform::online::netPackPinataGetPack(offset);
}

// The session key pack a cursor is sent as.
inline netPackInst_s* KeyPack() {
  return platform::online::netPackGetCursorMemberPack();
}

// The bits a pack instance takes, the bits its first entry takes and the bit an entry starts at.
inline uint32_t PackBits(const netPackInst_s* pack) {
  return pack->sizeInBits;
}

inline uint32_t FirstEntryBits(const netPackInst_s* pack) {
  return pack->firstEntry[0].sizeInBits;
}

inline uint32_t EntryBit(const netPackInst_s* pack, uint32_t index) {
  return pack->firstEntry[index].indexInBits;
}

// One entry of a pack written or read at a bit offset.
inline void CompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t offset) {
  platform::online::netPackInstCompressTo(pack, buffer, data, index, offset);
}

inline void CompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t offset) {
  platform::online::netPackInstCompressFrom(pack, buffer, data, index, offset);
}

// A flag written or read at a bit; the bits it took.
inline uint32_t PackBool(uint8_t* buffer, uint32_t value, uint32_t bit) {
  return net::netPackPinataCompressBoolTo(buffer, value, bit);
}

inline uint32_t UnpackBool(const uint8_t* buffer, uint32_t* value, uint32_t bit) {
  return net::netPackPinataCompressBoolFrom(buffer, value, bit);
}

// A game id written or read at a bit (kGameIdBits).
inline void PackGameId(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t bit) {
  net::netPackCommonAvatarTo(buffer, id, bit, 1u);
}

inline void UnpackGameId(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t bit) {
  net::netPackCommonAvatarFrom(buffer, id, bit, 1u);
}

// The object of a game id (gameIdFindOwner(id, 1, 1)).
inline avatar::avatarInst_s* FindOwner(const obj::gameIdComplete_s* id) {
  return game::gameIdFindOwner(id, 1u, 1u);
}

// A session key byte sign extended into the word a pack reads.
inline uint32_t KeyWord(int8_t key) {
  return static_cast<uint32_t>(static_cast<int32_t>(key));
}

// The cursor's session key packed at bit 0; the bits it took.
inline uint32_t PackCursor(uint8_t* buffer, cursorInst_s* cursor) {
  return cursorNetSyncCompressCursorAndSceneTo(buffer, cursor, 0u);
}

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;

// The box's own session (key 0) while it runs a game (states 2 to 4), null otherwise.
inline platform::online::liveSessionInst_s* RunningSession() {
  platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
  if (session == nullptr) {
    return nullptr;
  }
  const int32_t state = platform::online::liveSessionInstGetState(session);
  return state == 2 || state == 4 || state == 3 ? session : nullptr;
}

// Whether a member of the session's table is connected.
inline bool MemberConnected(platform::online::liveSessionMember_s* members, int32_t member) {
  platform::online::liveSessionUser_s* user = platform::online::liveSessionMemberGetUser(members, member);
  return user != nullptr && (*platform::online::liveSessionUserGetFlags(user) & 1u) != 0;
}

// The message sent to each connected member of the running session.
inline void SendToMembers(uint32_t msgId, const uint8_t* buffer, uint32_t bits, uint32_t channel = kChannel) {
  platform::online::liveSessionInst_s* session = RunningSession();
  if (session == nullptr) {
    return;
  }
  const int32_t count = platform::online::liveSessionInstGetMemberCount(session);
  platform::online::liveSessionMember_s* members = platform::online::liveSessionInstGetMembers(session);
  for (int32_t i = 0; i < count; ++i) {
    const uint8_t member = platform::online::liveSessionInstGetMemberListEntry(session, i);
    if (!MemberConnected(members, static_cast<int8_t>(member))) {
      continue;
    }
    const platform::online::liveMsgAddress_s* address = platform::online::liveSessionGroupGetAddress(members, member);
    if (address == nullptr) {
      continue;
    }
    platform::online::liveMsgsOutboxSendEx(0u, 101u, 1u, msgId, channel, nullptr, buffer, bits, address, 0u, 1u, 0u, 0u);
  }
}

using live::SendToHost;

// The message sent to the member of session key `key` alone, while the running session runs and that member is
// connected.
inline void SendToMember(int8_t key, uint32_t msgId, const uint8_t* buffer, uint32_t bits) {
  platform::online::liveSessionInst_s* session = RunningSession();
  if (session == nullptr || key == -1) {
    return;
  }
  platform::online::liveSessionMember_s* members = platform::online::liveSessionInstGetMembers(session);
  if (!MemberConnected(members, key)) {
    return;
  }
  const platform::online::liveMsgAddress_s* address = platform::online::liveSessionGroupGetAddress(members, static_cast<uint8_t>(key));
  if (address == nullptr) {
    return;
  }
  platform::online::liveMsgsOutboxSendEx(0u, 101u, 1u, msgId, kChannel, nullptr, buffer, bits, address, 0u, 1u, 0u, 0u);
}

using app::appSceneGetSceneInState;

inline app::appScene_s* ActiveScene() {
  return appSceneGetSceneInState(1);
}

// Whether the cursor is in the active scene (its messages go out only then).
inline bool InActiveScene(const cursorInst_s* cursor) {
  return cursor->base.scene.get() == ActiveScene();
}

}  // namespace detip::native::cursor::netsync
