#pragma once

// entity_avatar_pinata_houseblock_support, native: what the house block's files share: its juice, the session tests,
// the anim table call, messages sent through a class, and the live message steps (a data buffer, the game id packed
// first, the send to every connected member of the running session, the buffer let go). The helpers live in
// entity::houseblock so they cannot collide with the other entity folders' helpers.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::entity::houseblock {

using avatar::avatarInst_s;

// The bits a game id takes in a message (netPackCommonAvatarTo at bit 0).
inline constexpr uint32_t kGameIdBits = 21;

// The block's juice (the avatar's _teamData), null for none.
inline pinatajuice::pinatajuiceInst_s* Juice(avatarInst_s* avatar) {
  return static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
}

using live::IsClient;
using live::IsHosting;

// An anim set from the avatar's extern table when the entry is there (the caller tests that it has a table).
inline void PlayBlockAnim(avatarInst_s* avatar, const char* name) {
  const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(avatar, name, nullptr);
  if (entry != nullptr) {
    avatar::avatarAnimTableSetAnimFromExternTableEntry(avatar, avatar->_anim.table, entry);
  }
}

using avatar::SendMsg;
using live::GetDataBuffer;

using live::ReleaseDataBuffer;
using live::UnpackLiveMsg;

// The game id of an avatar packed at bit 0 of a send buffer.
inline void PackGameId(uint8_t* buffer, avatarInst_s* avatar) {
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0u, 1u);
}

using live::SendToSessionMembers;

}  // namespace detip::native::entity::houseblock
