#pragma once

// entity_avatar_pinata_bud, native: the structures of a bud growing on a plant or tree (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/, which reaches them by offset). A bud is a
// pinata avatar (guest +0x000 to +0xEC0) and its own part (entityAvatarPinataBudInst_s, guest +0xEC0 to +0x1280;
// entityAvatarPinataBud_meGetSize reports 4736 bytes and 872 of parameters), found with BudOf. The names are the ones its
// _Serialise saves the fields under; stage 1's and bif_pending.h's names for them are in the comments.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/bif/bif_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_avatar_types.h"

namespace detip::native::scene {

struct scenePinataFoodSource_s;

}  // namespace detip::native::scene

namespace detip::native::entity {

// The size of the bud's parameters' asset id texts.
inline constexpr uint32_t kBudAssetTextSize = 128;

// entityAvatarPinataBudInst_s: the bud's own fields, guest +0xEC0 to +0x1280.
struct entityAvatarPinataBudInst_s {
  int32_t mode;                                                  // +0xEC0 kBudMode*
  int32_t prevMode;                                              // +0xEC4 the mode before it was squashed or picked up
  int32_t wantedMode;                                            // +0xEC8 bif_pending.h's mode: the mode a scene insert puts it in
  int32_t nextWantedMode;                                        // +0xECC bif_pending.h's mode request: the mode it takes once it lands
  int32_t maturity;                                              // +0xED0 bif_pending.h's current mode
  Ptr<avatar::avatarLocator_s> locUnit;                          // +0xED4 its parent's locator it sits on
  Ptr<avatar::avatarInst_s> attachedToAvatar;                    // +0xED8 bif_pending.h's owner: the plant or tree it grows on
  Ptr<bif::bifPartGroupBudInst_s> owner;                         // +0xEDC bif_pending.h's bud: the bif part it grows from
  Ptr<bif::bifColourDisp_s> colourDisp;                          // +0xEE0
  float timer;                                                   // +0xEE4
  float peakPitch;                                               // +0xEE8 its fall's peak (supportPinataAvatarTickFall)
  float peakRoll;                                                // +0xEEC
  float peakHeight;                                              // +0xEF0
  Ptr<scene::scenePinataFoodSource_s> foodSource;                // +0xEF4 its food source once it lies on the floor
  float initialScale;                                            // +0xEF8 the scale its parent's bud scale multiplies
  support::supportPinataAvatarSquashScaleEffect_s squashEffect;  // +0xEFC its +0x1E0 holds the owner's patch up task
  float fadeDuration;                                            // +0x10E0
  support::supportPinataAvatarEatData_s eatData;                 // +0x10E4
  support::supportPinataAvatarHarvest_s harvestData;             // +0x1108 its wobble asset from the parameters
  float willFallIfAttackedTimer;                                 // +0x126C
  float animCycleDurationScale;                                  // +0x1270 bif_pending.h's bud data
  uint32_t shouldNotifyAnimalsOnRest;                            // +0x1274
  uint32_t pausedCount;                                          // +0x1278
  int32_t tempMode;                                              // +0x127C the mode it left last
};

// entityAvatarPinataBudInst_s.mode, by what the bud does in each.
inline constexpr int32_t kBudModeNone = 0;
inline constexpr int32_t kBudModeResting = 1;      // timed: rotting (10) once its timer is out
inline constexpr int32_t kBudModeGrowing = 2;      // on its parent: grown (5) once its anim ends
inline constexpr int32_t kBudModeFalling = 3;
inline constexpr int32_t kBudModeLanding = 4;
inline constexpr int32_t kBudModeGrown = 5;
inline constexpr int32_t kBudModeOffFloor = 6;     // its food source off its cube
inline constexpr int32_t kBudModeSprouting = 7;
inline constexpr int32_t kBudModeSprouted = 8;
inline constexpr int32_t kBudModeWobbling = 9;     // off its parent, wobbling once its timer is out
inline constexpr int32_t kBudModeRotting = 10;
inline constexpr int32_t kBudModeRemoved = 11;
inline constexpr int32_t kBudModeSquashed = 12;
inline constexpr int32_t kBudModeEaten = 13;
inline constexpr int32_t kBudModeHarvested = 14;
inline constexpr int32_t kBudModeSold = 15;

// entityAvatarPinataBudParams_s: the bud's own parameters, guest +0x268 to +0x368: its squash effect's asset and its
// harvest wobble's.
struct entityAvatarPinataBudParams_s {
  char squashAsset[kBudAssetTextSize];  // +0x268
  char wobbleAsset[kBudAssetTextSize];  // +0x2E8
};

// The bud's part of its create messages' params (stage 1 entity_avatar_pinata_bud_create.h), at a base that differs by
// version (304 live, 272 version 1, 200 version 2): its modes, its values, its parent and its food source.
struct entityAvatarPinataBudCreatePart_s {
  int32_t mode;                    // +0x00
  int32_t wantedMode;              // +0x04
  int32_t nextWantedMode;          // +0x08
  int32_t prevMode;                // +0x0C
  float timer;                     // +0x10 value 0
  float initialScale;              // +0x14 value 1
  float colourBlend;               // +0x18 value 2: its colour display's target's blend time, taken as its blend timer
  uint32_t colourOrigin;           // +0x1C value 3
  uint32_t colourTarget;           // +0x20 value 4
  uint32_t onParent;               // +0x24 value 5
  uint32_t parentUid;              // +0x28 the bif part's uid
  obj::gameIdComplete_s parentId;  // +0x2C the plant or tree's game id
  uint8_t unknown_32[2];
  uint32_t hasFoodSource;          // +0x34
  uint32_t foodSourceOn;           // +0x38
};

static_assert(sizeof(entityAvatarPinataBudCreatePart_s) == 60);

// The pinata avatar's part of each version's create params (the guest's unpacked bytes, which have no native layout
// yet), the scene state at +28 of the live one's and +24 of version 1's.
inline constexpr uint32_t kBudPinataAvatarParamsSize = 304;
inline constexpr uint32_t kBudPinataAvatarDOV1ParamsSize = 272;
inline constexpr uint32_t kBudPinataAvatarDOV2ParamsSize = 200;
inline constexpr uint32_t kBudParamsSceneState = 28;
inline constexpr uint32_t kBudDOV1ParamsSceneState = 24;

// The live create params (364 bytes on the guest, the egg's params size, which the class table shares).
struct entityAvatarPinataBudCreateParams_s {
  uint8_t pinataavatar[kBudPinataAvatarParamsSize];  // +0x000
  entityAvatarPinataBudCreatePart_s bud;             // +0x130
};

// Version 1's (the flower head's params size, which the class table shares).
struct entityAvatarPinataBudDOV1CreateParams_s {
  uint8_t pinataavatar[kBudPinataAvatarDOV1ParamsSize];  // +0x000
  entityAvatarPinataBudCreatePart_s bud;                 // +0x110
};

// Version 2's (the fruit's version 2 params size, 260 bytes on the guest, which the class table shares).
struct entityAvatarPinataBudDOV2CreateParams_s {
  uint8_t pinataavatar[kBudPinataAvatarDOV2ParamsSize];  // +0x000
  entityAvatarPinataBudCreatePart_s bud;                 // +0x0C8
};

static_assert(sizeof(entityAvatarPinataBudCreateParams_s) == 364 && sizeof(entityAvatarPinataBudDOV2CreateParams_s) == 260);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataBudInst_s) == 4736 - 0xEC0 && sizeof(entityAvatarPinataBudParams_s) == 872 - 0x268);
static_assert(offsetof(entityAvatarPinataBudInst_s, foodSource) == 3828 - 0xEC0 && offsetof(entityAvatarPinataBudInst_s, squashEffect) == 3836 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBudInst_s, eatData) == 4324 - 0xEC0 && offsetof(entityAvatarPinataBudInst_s, harvestData) == 4360 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBudInst_s, willFallIfAttackedTimer) == 4716 - 0xEC0 && offsetof(entityAvatarPinataBudInst_s, tempMode) == 4732 - 0xEC0);
#endif

// A bud's own part, its own parameters and its stats (its juice's stats unit, null without one).
inline entityAvatarPinataBudInst_s* BudOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataBudInst_s>(avatar);
}

inline const entityAvatarPinataBudInst_s* BudOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataBudInst_s>(avatar);
}

inline const entityAvatarPinataBudParams_s* BudParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataBudParams_s>(params);
}

// A bud's stats record (its juice's stats unit's, null without one).
inline const stats::statsAvatarBud_s* BudStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarBud_s>(unit->common.get()) : nullptr;
}

// The bif part a bud grows from, as a part.
inline bif::bifPartInst_s* BudPart(bif::bifPartGroupBudInst_s* bud) {
  return &bud->__bifPartGroup.__bifPart;
}

}  // namespace detip::native::entity
