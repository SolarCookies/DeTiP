#pragma once

// entity_avatar_pinata_money, native (stage 2): the coins pinatas and props drop (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money.cpp and its net sync). A coin is 3848 bytes
// on the guest, its parameters 640 (entityAvatarPinataMoney_meGetSize, 8234E3C8): a pinata avatar, then the coin's own
// part (entityAvatarPinataMoneyInst_s, guest +0xEC0 on), found with MoneyOf.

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

// The coin's tuning, from its parameters (the names its _Serialise saves them under).
struct entityAvatarPinataMoneyTuning_s {
  float collectRate;      // the share of its distance to the cursor kept each frame while sucked up
  float collectDistance;  // the least reach a cursor has
  float pickUpDistance;   // closer to the cursor than this it is picked up
  float disappearHeight;
};

// entityAvatarPinataMoneyInst_s: the coin's own fields, guest +0xEC0 to +0xF08.
struct entityAvatarPinataMoneyInst_s {
  ml::mlVec vp;                              // +0xEC0 its velocity
  int32_t mode;                              // +0xECC kMoneyMode*
  Ptr<cursor::cursorInst_s> collector;       // +0xED0 the cursor collecting it; cleared on a read
  float distance;                            // +0xED4 to the collector
  entityAvatarPinataMoneyTuning_s tuning;    // +0xED8
  float rot;                                 // +0xEE8 its spin
  float pickedUpTime;                        // +0xEEC
  alignas(8) uint8_t flareTexture[avatar::kAidSize];  // +0xEF0 assetId_s
  float originalScale;                       // +0xEF8
  uint32_t canBeCollected;                   // +0xEFC
  uint32_t givenToHelper;                    // +0xF00 a helper took it, or it was credited: nobody is credited again
  uint8_t unknown_F04[4];                    // +0xF04
};

// entityAvatarPinataMoneyInst_s.mode.
inline constexpr int32_t kMoneyModeFlying = 1;      // thrown out, falling and bouncing
inline constexpr int32_t kMoneyModeSettled = 2;     // stopped bouncing, on the ground next frame
inline constexpr int32_t kMoneyModeOnGround = 3;    // waiting for a cursor in reach
inline constexpr int32_t kMoneyModePickedUp = 5;    // shrinks and glows, then is gone
inline constexpr int32_t kMoneyModeGone = 6;
inline constexpr int32_t kMoneyModeToPickUp = 7;    // picked up next frame
inline constexpr int32_t kMoneyModeCollecting = 8;  // sucked up by its collector's cursor
inline constexpr int32_t kMoneyModeStill = 9;       // stopped where it is

// entityAvatarPinataMoneyParams_s: the coin's own parameters, guest +0x268 to +0x280.
struct entityAvatarPinataMoneyParams_s {
  entityAvatarPinataMoneyTuning_s tuning;            // +0x268
  alignas(8) uint8_t flareTexture[avatar::kAidSize];  // +0x278
};

// The create params of a coin (328 bytes of the guest's unpacked message, which hold no pointers, so they are the same
// in both pointer modes): its mode, its move while it flies and its two flags.
inline constexpr uint32_t kMoneyCreateParamsSize = 328;

struct entityAvatarPinataMoneyCreateParams_s {
  uint8_t unknown_000[304];
  uint32_t mode;            // +0x130
  ml::mlVec velocity;       // +0x134
  uint32_t canBeCollected;  // +0x140
  uint32_t givenToHelper;   // +0x144
};

static_assert(sizeof(entityAvatarPinataMoneyCreateParams_s) == kMoneyCreateParamsSize && offsetof(entityAvatarPinataMoneyCreateParams_s, canBeCollected) == 320);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataMoneyInst_s) == 3848 - 0xEC0 && offsetof(entityAvatarPinataMoneyInst_s, flareTexture) == 3824 - 0xEC0);
static_assert(offsetof(entityAvatarPinataMoneyInst_s, givenToHelper) == 3840 - 0xEC0 && sizeof(entityAvatarPinataMoneyParams_s) == 640 - 0x268);
#endif

// The coin's own part of an avatar and of its parameters.
inline entityAvatarPinataMoneyInst_s* MoneyOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataMoneyInst_s>(avatar);
}

inline const entityAvatarPinataMoneyInst_s* MoneyOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataMoneyInst_s>(avatar);
}

inline const entityAvatarPinataMoneyParams_s* MoneyParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataMoneyParams_s>(params);
}

// A coin's stats (its juice's stats unit's data), null without a unit.
inline const stats::statsAvatarMoney_s* MoneyStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarMoney_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
