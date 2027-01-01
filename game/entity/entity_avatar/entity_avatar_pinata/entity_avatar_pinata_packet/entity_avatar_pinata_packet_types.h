#pragma once

// entity_avatar_pinata_packet, native (stage 2): the seed and fertiliser packets the player pours onto the garden
// (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_packet.cpp). A packet is 3856 bytes on
// the guest, its parameters 616 (the fence's meGetSize, 82338FB8, which the guest's table shares): a pinata avatar, then
// the packet's own part (entityAvatarPinataPacketInst_s, guest +0xEC0 on), found with PacketOf.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor), an avatar

}  // namespace detip::native::cursor

namespace detip::native::entity {

// entityAvatarPinataPacketInst_s: the packet's own fields, guest +0xEC0 to +0xF10 (named from its serialiser).
struct entityAvatarPinataPacketInst_s {
  int32_t mode;                            // +0xEC0 kPacketMode*
  uint32_t contents;                       // +0xEC4 what it pours (665 to 669)
  uint32_t unknown_EC8;                    // +0xEC8 1 from the constructor; its use ability is 169 while set, 170 while not
  int32_t usesLeft;                        // +0xECC
  uint32_t loopedOnce;                     // +0xED0
  uint32_t on;                             // +0xED4 it pours each frame once set
  ml::mlVec target;                        // +0xED8
  ml::mlVec lastTarget;                    // +0xEE4
  float targetArea;                        // +0xEF0 the paint's radius
  uint32_t canPour;                        // +0xEF4 the target's ground takes it
  Ptr<cursor::cursorInst_s> parentCursor;  // +0xEF8 the cursor that holds it
  float pourTimer;                         // +0xEFC a client's time to the next pour message
  ml::mlVec pourFrom;                      // +0xF00 the cursor's position at the last pour
  uint8_t unknown_F0C[4];                  // +0xF0C
};

// entityAvatarPinataPacketInst_s.mode (8 fades the packet out once it is used up).
inline constexpr int32_t kPacketModeRest = 1;
inline constexpr int32_t kPacketModePickedUp = 2;
inline constexpr int32_t kPacketModePouring = 3;
inline constexpr int32_t kPacketModeEmptyOutOf = 4;
inline constexpr int32_t kPacketModeSuckInto = 5;
inline constexpr int32_t kPacketModeSucking = 6;
inline constexpr int32_t kPacketModeSuckOutOf = 7;
inline constexpr int32_t kPacketModeDone = 8;

// The messages the packet answers: its mode asked (310, answered at +4 and +8) and set (311, the mode at +4, answered
// at +8), its cursor set (631), its name printed (261: the buffer at +4, its size at +8) and its drop (660, +12 set when
// it was in use).
struct entityAvatarPinataPacketMsgMode_s {
  obj::objMsg_s head;
  int32_t mode;
  uint32_t handled;
};

struct entityAvatarPinataPacketMsgCursor_s {
  obj::objMsg_s head;
  Ptr<cursor::cursorInst_s> cursor;
};

struct entityAvatarPinataPacketMsgName_s {
  obj::objMsg_s head;
  Ptr<char> buffer;
  uint32_t size;
};

struct entityAvatarPinataPacketMsgDropped_s {
  obj::objMsg_s head;
  uint8_t unknown_04[8];
  int32_t inUse;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataPacketInst_s) == 3856 - 0xEC0 && offsetof(entityAvatarPinataPacketInst_s, target) == 0xED8 - 0xEC0);
static_assert(offsetof(entityAvatarPinataPacketInst_s, parentCursor) == 0xEF8 - 0xEC0 && offsetof(entityAvatarPinataPacketInst_s, pourFrom) == 0xF00 - 0xEC0);
#endif

// The packet's own part of an avatar.
inline entityAvatarPinataPacketInst_s* PacketOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataPacketInst_s>(avatar);
}

// The packet's stats (its juice's stats unit's data), null without a unit.
inline const stats::statsAvatarPacket_s* PacketStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarPacket_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
