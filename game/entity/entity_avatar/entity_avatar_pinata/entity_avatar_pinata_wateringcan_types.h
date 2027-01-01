#pragma once

// entity_avatar_pinata_wateringcan, native (stage 2): the structures of the watering can (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_wateringcan.cpp, which reaches them by offset).
// A can is a pinata avatar (guest +0x000 to +0xEC0) and its own part (entityAvatarPinataWateringCanInst_s, guest +0xEC0
// to +0xFA0; entityAvatarPinataWateringCan_meGetSize reports 4000 bytes and 744 of parameters), found with
// WateringCanOf. The names are the ones its _Serialise saves the fields under.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::entity {

// The size of the darken ground texture's asset id text.
inline constexpr uint32_t kWateringCanTextureSize = 128;

// What the can tells whoever holds it: watering stopped (the can and the callback's context), and the water it holds
// changed (the can, the doses it holds, its most, the infinite flag or 0, and the water callback's data).
using entityAvatarPinataWateringCanStopFunc = void (*)(avatar::avatarInst_s* can, void* context);
using entityAvatarPinataWateringCanWaterFunc = void (*)(avatar::avatarInst_s* can, uint32_t current, uint32_t max, uint32_t infinite, void* data);

// The place the can pours at: a position and its radius ("target": "pos", "area").
struct entityAvatarPinataWateringCanTarget_s {
  ml::mlVec pos;  // +0x00
  float area;     // +0x0C
};

// The can's dose ("dose", 36 bytes): its kind, the most doses and those it holds, the share of the current dose left,
// its refill rate and timer, the pause between pours and its timer, and whether it never runs dry.
struct entityAvatarPinataWateringCanDose_s {
  uint32_t type;               // +0x00 the water kind the watering message carries
  uint32_t max;                // +0x04
  uint32_t current;            // +0x08
  float percentageOfCurrent;   // +0x0C
  float refillRate;            // +0x10
  float refillTimer;           // +0x14
  float pourPause;             // +0x18
  float pourPauseTimer;        // +0x1C
  uint32_t infinite;           // +0x20
};

// entityAvatarPinataWateringCanInst_s: the can's own fields, guest +0xEC0 to +0xFA0.
struct entityAvatarPinataWateringCanInst_s {
  int32_t mode;                                         // +0xEC0 kWateringCanMode*
  entityAvatarPinataWateringCanTarget_s target;         // +0xEC4
  entityAvatarPinataWateringCanDose_s dose;             // +0xED4
  uint32_t stopWatering;                                // +0xEF8 asked to stop while pouring again
  uint32_t startWatering;                               // +0xEFC set once the pour reaches its target
  float moveDelta;                                      // +0xF00 the cursor's speed scale while it pours
  float cursorMoveDelta;                                // +0xF04 the cursor's own, kept while it pours
  Ptr<cursor::cursorInst_s> parentCursor;               // +0xF08 the cursor holding it (message 631)
  char darkenGroundTexture[kWateringCanTextureSize];    // +0xF0C an asset id text, from the params
  uint32_t doneDarkeningGround;                         // +0xF8C
  Fn<entityAvatarPinataWateringCanStopFunc> stopCallback;    // +0xF90
  Ptr<void> callbackContext;                            // +0xF94
  Fn<entityAvatarPinataWateringCanWaterFunc> waterCallback;  // +0xF98
  Ptr<void> waterCallbackData;                          // +0xF9C
};

// entityAvatarPinataWateringCanInst_s.mode.
inline constexpr int32_t kWateringCanModeStand = 1;
inline constexpr int32_t kWateringCanModePourInto = 2;
inline constexpr int32_t kWateringCanModePour = 3;
inline constexpr int32_t kWateringCanModePourOutOf = 4;
inline constexpr int32_t kWateringCanModePourIntoAgain = 5;  // the second pour of a held can
inline constexpr int32_t kWateringCanModePourAgain = 6;
inline constexpr int32_t kWateringCanModePourPause = 7;
inline constexpr int32_t kWateringCanModePourOutOfAgain = 8;
inline constexpr int32_t kWateringCanModePickup = 9;
inline constexpr int32_t kWateringCanModePutDown = 10;
inline constexpr int32_t kWateringCanModeOnFloor = 11;

// entityAvatarPinataWateringCanParams_s: the can's own parameters, guest +0x268 to +0x2E8: the texture it darkens the
// ground with.
struct entityAvatarPinataWateringCanParams_s {
  char darkenGroundTexture[kWateringCanTextureSize];
};

static_assert(sizeof(entityAvatarPinataWateringCanDose_s) == 36 && sizeof(entityAvatarPinataWateringCanTarget_s) == 16);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataWateringCanInst_s) == 4000 - 0xEC0 && sizeof(entityAvatarPinataWateringCanParams_s) == 744 - 0x268);
static_assert(offsetof(entityAvatarPinataWateringCanInst_s, stopWatering) == 0xEF8 - 0xEC0 && offsetof(entityAvatarPinataWateringCanInst_s, parentCursor) == 0xF08 - 0xEC0);
static_assert(offsetof(entityAvatarPinataWateringCanInst_s, doneDarkeningGround) == 0xF8C - 0xEC0 && offsetof(entityAvatarPinataWateringCanInst_s, waterCallbackData) == 0xF9C - 0xEC0);
#endif

// A can's own part, its own parameters, and its stats (its juice's stats unit, null without one).
inline entityAvatarPinataWateringCanInst_s* WateringCanOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataWateringCanInst_s>(avatar);
}

inline const entityAvatarPinataWateringCanParams_s* WateringCanParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataWateringCanParams_s>(params);
}

inline const stats::statsAvatarWateringCan_s* WateringCanStats(const avatar::avatarInst_s* avatar) {
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  if (juice == nullptr || juice->statsUnit.get() == nullptr) {
    return nullptr;
  }
  return stats::StatsAs<stats::statsAvatarWateringCan_s>(juice->statsUnit->common.get());
}

}  // namespace detip::native::entity
