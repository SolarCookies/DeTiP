#pragma once

// entity_avatar_pinata_crate_support, native: what the crate's files share: the crate's juice, the session tests, its
// anims, the stored units, the thread's random seed the crate draws from, and its model blown into parts. The helpers
// live in entity::crate so they cannot collide with the other entity folders' helpers. Nothing here reads the scene's
// structures or the net packs, so every crate file may include it (the model's parts are in
// entity_avatar_pinata_crate_parts.h, which the net sync files do not include).

#include <cstdint>
#include <cstring>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/live/live_session/live_session_send.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::platform::online {

struct liveSessionInst_s;  // a live session

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own); a
// session's state at +12 (0 idle) and its word at +484 (set on the box that hosts it). Read inline. (As in
// avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

}  // namespace detip::native::platform::online

namespace detip::native::entity::crate {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

// The crate tags that store anything (the factory's and the store's crates), and the plain crate.
inline constexpr int32_t kTagCrate = 172;
inline constexpr int32_t kTagCrateStore = 173;
inline constexpr int32_t kTagCrateStore2 = 174;

// What a crate holds when it holds avatars (or nothing), and coins.
inline constexpr int32_t kTagNone = 1;
inline constexpr int32_t kTagCoins = 2148;

// The float constants the crate reads (0x8215C734, 0x8215C724, 0x820CC70C).

// An avatar's juice (its _teamData), null for none.
inline pinatajuice::pinatajuiceInst_s* Juice(avatarInst_s* avatar) {
  return static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
}

inline const pinatajuice::pinatajuiceInst_s* Juice(const avatarInst_s* avatar) {
  return static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
}

using live::IsClient;
using live::IsHosting;

// Whether this box is a client of a running session: the box's session is running (its state nonzero) and this box
// does not host it.
inline bool ClientOfRunningSession() {
  const platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
  return session != nullptr && platform::online::liveSessionInstGetState(session) != 0 && platform::online::liveSessionInstGetIsHost(session) == 0;
}

// Whether the crate is one of the storage crates (tags 173 and 174).
inline bool IsStoreCrate(const avatarInst_s* crate) {
  const int32_t tag = crate->_pinata.tag;
  return tag == kTagCrateStore || tag == kTagCrateStore2;
}

using avatar::PlayAnim;
using avatar::SendMsg;

// The juice's properties with `clear` taken off and `set` put on, stored only when they change. Returns them.
inline uint32_t SetJuiceFlags(pinatajuice::pinatajuiceInst_s* juice, uint32_t clear, uint32_t set) {
  const uint32_t flags = juice->props;
  const uint32_t changed = (flags & ~clear) | set;
  if (changed != flags) {
    juice->props = changed;
  }
  return changed;
}

// The juice's properties the crate's avatars carry: packed (bit 2) and being unpacked (bit 3), and a crate being sent
// (bit 21).
inline constexpr uint32_t kJuicePacked = 0x4;
inline constexpr uint32_t kJuiceUnpacked = 0x8;
inline constexpr uint32_t kJuicePackedMask = 0xC;
inline constexpr uint32_t kJuiceSending = 1u << 21;

// A stored unit by index, and the unit's params read as words at a byte offset (the stored objects' create params are
// the guest's unpacked bytes: their own classes' parts have no native layout here).
inline entityAvatarPinataCrateStorageUnit_s* Unit(avatarInst_s* crate, uint32_t index) {
  return &CrateOf(crate)->storage.units[index];
}

inline uint32_t ParamsWord(const obj::objNetSyncCreateParams_s* params, uint32_t offset) {
  uint32_t word;
  std::memcpy(&word, reinterpret_cast<const uint8_t*>(params) + offset, sizeof(word));
  return word;
}

inline void SetParamsWord(obj::objNetSyncCreateParams_s* params, uint32_t offset, uint32_t word) {
  std::memcpy(reinterpret_cast<uint8_t*>(params) + offset, &word, sizeof(word));
}

// The stored params' class of a pinata actor (19), its parent class of the pinata avatars (22), and where the tag of
// each version's params is: version 1's at +56 for an actor, +52 otherwise; version 2's at +40 and +36.
inline constexpr uint32_t kClassPinataActor = 19;
inline constexpr uint32_t kClassPinataAvatar = 22;

// An avatar taken out of its scene unless it is in the delete list already.
inline void RemoveFromScene(avatarInst_s* avatar) {
  if (avatar->deleteListNode.prevPtr.get() == nullptr) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
    scene::meRemoveInst(avatar);
  }
}

using ml::NextRandomSeed;
using ml::RandomUnit;

// A random index below `count` as the crate draws one: a first draw over one less than count that lands at or past the
// last index takes the last; any other is drawn again.
inline uint32_t DrawIndex(uint32_t count) {
  const uint32_t last = count - 1;
  const uint32_t first = NextRandomSeed();
  const float span = static_cast<float>(last);
  if (!(static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(RandomUnit(first) * span))) < last)) {
    return last;
  }
  const uint32_t second = NextRandomSeed();
  return static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(RandomUnit(second) * span)));
}

// A host pointer handed to a support function that declares the argument as a guest word (the support module's
// supportPinataMsg_BroadcastToScene_AvatarPacked value and supportPinataMsg_Send_CursorHasNewTargetEx token). It only
// holds in 32 bit pointer mode; the support declarations take a pointer once consolidated.
inline uint32_t PointerWord(const void* pointer) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

// The juice's interaction state sent, unless a session is running a game on this box as a client.
inline void SendInteraction(pinatajuice::pinatajuiceInst_s* juice, uint32_t possible) {
  if (ClientOfRunningSession()) {
    return;
  }
  pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, possible, juice->floaticons.pulseActive);
}

}  // namespace detip::native::entity::crate
