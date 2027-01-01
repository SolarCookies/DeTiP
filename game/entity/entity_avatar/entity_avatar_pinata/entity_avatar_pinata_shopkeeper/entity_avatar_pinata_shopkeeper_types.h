#pragma once

// entity_avatar_pinata_shopkeeper, native (stage 2): the shop keepers of the garden's stores (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_shopkeeper.cpp). A keeper is 3792 bytes on the
// guest, its parameters 616 (the camera target's meGetSize, 8231FB10, which the guest's table shares): a pinata avatar,
// then the keeper's own part (entityAvatarPinataShopKeeperInst_s, guest +0xEC0 on), found with ShopKeeperOf.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"

namespace detip::native::entity {

// entityAvatarPinataShopKeeperInst_s: the keeper's own fields, guest +0xEC0 to +0xED0.
struct entityAvatarPinataShopKeeperInst_s {
  int32_t mode;                       // +0xEC0 kShopKeeperMode*
  uint8_t unknown_EC4[4];             // +0xEC4
  uint32_t restLoops;                 // +0xEC8 how many times the stand anim loops before a rest
  Ptr<avatar::avatarInst_s> partner;  // +0xECC an avatar that plays the keeper's anims with it
};

// entityAvatarPinataShopKeeperInst_s.mode: each an anim of the keeper's anim table.
inline constexpr int32_t kShopKeeperModeStand = 0;
inline constexpr int32_t kShopKeeperModeRest = 1;
inline constexpr int32_t kShopKeeperModeGreeting = 2;
inline constexpr int32_t kShopKeeperModeFarewell = 3;
inline constexpr int32_t kShopKeeperModeChuffed = 4;
inline constexpr int32_t kShopKeeperModeShifty = 5;
inline constexpr int32_t kShopKeeperModeSlotMachineHit = 6;   // and 7
inline constexpr int32_t kShopKeeperModeSlotMachinePull = 8;  // and 9
inline constexpr int32_t kShopKeeperModeWheelMoveMax = 10;
inline constexpr int32_t kShopKeeperModeIntoGossip = 11;
inline constexpr int32_t kShopKeeperModeGossip = 12;
inline constexpr int32_t kShopKeeperModeGossipWait = 13;      // no anim of its own
inline constexpr int32_t kShopKeeperModeOutOfGossip = 14;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataShopKeeperInst_s) == 3792 - 0xEC0 && offsetof(entityAvatarPinataShopKeeperInst_s, partner) == 3788 - 0xEC0);
#endif

// The keeper's own part of an avatar.
inline entityAvatarPinataShopKeeperInst_s* ShopKeeperOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataShopKeeperInst_s>(avatar);
}

}  // namespace detip::native::entity
