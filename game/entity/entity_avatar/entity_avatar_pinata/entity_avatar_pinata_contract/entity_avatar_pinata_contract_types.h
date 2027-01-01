#pragma once

// entity_avatar_pinata_contract, native (stage 2): the contract, a pinata avatar that appears, plays its anims through
// its modes and leaves when its last one ends (stage 1 game/entity/entity_avatar/entity_avatar_pinata/
// entity_avatar_pinata_contract.cpp). A contract is 3784 bytes on the guest, its parameters 616
// (entityAvatarPinataContract_meGetSize, 82327B68): a pinata avatar, then the contract's own part
// (entityAvatarPinataContractInst_s, guest +0xEC0 on), found with ContractOf.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"

namespace detip::native::platform::online {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::platform::online

namespace detip::native::entity {

// entityAvatarPinataContractInst_s: the contract's own fields, guest +0xEC0 to +0xEC8 (the names its _Serialise saves
// them under).
struct entityAvatarPinataContractInst_s {
  int32_t mode;                           // +0xEC0 kContractMode*
  Ptr<avatar::avatarInst_s> ownerAvatar;  // +0xEC4
};

// entityAvatarPinataContractInst_s.mode.
inline constexpr int32_t kContractModeStanding = 1;
inline constexpr int32_t kContractModeAppearing = 2;
inline constexpr int32_t kContractModeLeaving = 3;

// Message 124, a live message from another box: the message, the bit its data starts at, a third word and its id.
struct entityAvatarPinataContractMsgLive_s {
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t liveId;
  uint8_t unknown_12[2];
};

// Messages 160 (an avatar gone), 362 (the owner set) and 363 (whether it has an owner, answered at +4).
struct entityAvatarPinataContractMsgAvatar_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

struct entityAvatarPinataContractMsgAnswer_s {
  obj::objMsg_s head;
  uint32_t answer;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataContractInst_s) == 3784 - 0xEC0 && offsetof(entityAvatarPinataContractMsgLive_s, liveId) == 16);
#endif

// The contract's own part of an avatar.
inline entityAvatarPinataContractInst_s* ContractOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataContractInst_s>(avatar);
}

}  // namespace detip::native::entity
