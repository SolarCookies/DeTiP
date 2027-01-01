#pragma once

// pinataavatar, native: what the pinata avatar's files share: its part and juice from an avatar, the juice's stats,
// the stats words the original reads by offset that stats_types.h leaves unnamed, a message sent to an object's own
// handler, and the words of a message after its id.

#include <cstdint>
#include <cstring>

#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::pinataavatar {

// The pinata avatar's own part of an avatar (guest +0x960).
inline pinataavatarInst_s* PartOf(avatar::avatarInst_s* avatar) {
  return entity::avatar_support::PinataAvatarOf(avatar);
}

using pinatajuice::JuiceOf;

// The stats data of a juice's stats unit, null without either.
inline const stats::statsCommon_s* StatsOf(const pinatajuice::pinatajuiceInst_s* juice) {
  if (juice == nullptr) {
    return nullptr;
  }
  const stats::statsManagerUnit_s* unit = juice->statsUnit;
  return unit != nullptr ? static_cast<const stats::statsCommon_s*>(unit->common) : nullptr;
}

// The avatar's target group handle (defined in pinataavatar_inst.cpp, where the reason it is not the field is given).
support::supportPinataTargetHandle_s* TargetGroupOf(avatar::avatarInst_s* avatar);

using avatar::SendMsg;

// A message as the words after its id, for the messages that carry plain numbers and pointers.
struct pinataavatarMsgWords_s {
  obj::objMsg_s head;
  uint32_t arg[8];
};

// The messages that carry pointers, by their fields.
struct pinataavatarMsgAvatar_s {  // 19, 160, 189, 319, 321, 573: the avatar the message is about
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

}  // namespace detip::native::pinataavatar
