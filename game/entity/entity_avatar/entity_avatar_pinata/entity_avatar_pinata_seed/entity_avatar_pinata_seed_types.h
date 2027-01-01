#pragma once

// entity_avatar_pinata_seed, native: the structures of a seed (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed.cpp and its folder, which reach them by
// offset). A seed is a pinata avatar (guest +0x000 to +0xEC0) and its own part (entityAvatarPinataSeedInst_s, guest
// +0xEC0 to +0x14A8; entityAvatarPinataSeed_meGetSize reports 5288 bytes and 872 of parameters), found with SeedOf. The
// names are the ones its _Serialise saves the fields under; stage 1's names for them are in the comments.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/bif/bif_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::scene {

struct scenePinataFoodSource_s;

}  // namespace detip::native::scene

namespace detip::native::entity {

// The size of the seed's parameters' asset id texts.
inline constexpr uint32_t kSeedAssetTextSize = 128;

// entityAvatarPinataSeedInst_s: the seed's own fields, guest +0xEC0 to +0x14A8.
struct entityAvatarPinataSeedInst_s {
  Ptr<scene::scenePinataFoodSource_s> foodSource;                     // +0xEC0
  Ptr<bif::bifColourDisp_s> colourDisp;                               // +0xEC4 bifColourDispCreate'd
  int32_t mode;                                                       // +0xEC8 kSeedMode*
  int32_t prevMode;                                                   // +0xECC stage 1's plant state
  int32_t wantedMode;                                                 // +0xED0 stage 1's action: the mode a scene insert puts it in
  int32_t nextWantedMode;                                             // +0xED4 stage 1's action mode: the mode it takes once it has landed
  Ptr<support::supportPinataAvatarProducePoint_s> producePoints;      // +0xED8 the produce point it was made at
  float timer;                                                        // +0xEDC stage 1's grow rate in the net sync files
  float peakPitch;                                                    // +0xEE0 its fall's peak (supportPinataAvatarTickFall)
  float peakRoll;                                                     // +0xEE4
  float peakHeight;                                                   // +0xEE8
  float initialScale;                                                 // +0xEEC its timers' scale (entityAvatarPinataSeed_meRandomiseSize)
  int32_t health;                                                     // +0xEF0 kSeedHealth*; stage 1's type in the net sync files
  support::supportPinataAvatarSeedLaunchData_s seedLaunchData;        // +0xEF4 the target of a launch
  float seedLaunchingYaw;                                             // +0xF18
  ml::mlVec targetWp;                                                 // +0xF1C
  int32_t maxNumTrgPosToLookFor;                                      // +0xF28 stage 1's launcher: its launch tries
  uint32_t canBeLaunched;                                             // +0xF2C stage 1's keep and from net: set once a launch is found
  uint32_t wasPlantedInASeedHole;                                     // +0xF30 the bag's from shop flag
  support::supportPinataAvatarSquashScaleEffect_s squashEffect;       // +0xF34 its +0x1E0 holds the owner's patch up task
  uint8_t prevSurface;                                                // +0x1118
  uint8_t unknown_1119[3];
  support::supportPinataAvatarEatData_s eatData;                      // +0x111C
  support::supportPinataAvatarHarvest_s harvestData;                  // +0x1140 its wobble asset from the parameters
  uint8_t unknown_12A4[4];
  pinataavatar::pinataavatarLoadUnit_u loadUnit;                      // +0x12A8 its plant's bundles
  ds::dsList2_s avatarIgnoreList;                                     // +0x1480 the avatars a launched seed passes through
  uint32_t shouldStartTimer;                                          // +0x1494
  Ptr<avatar::avatarInst_s> seedHole;                                 // +0x1498 the seed hole it lies in
  uint32_t shouldNotifyAnimalsOnRest;                                 // +0x149C
  uint32_t plantOnBuy;                                                // +0x14A0 big brother lets it off once
  uint32_t cheatFlags;                                                // +0x14A4 seven flags in its top bits
};

// entityAvatarPinataSeedInst_s.mode (the beta's entityAvatarPinataSeedMode_e).
inline constexpr int32_t kSeedModeNone = 0;
inline constexpr int32_t kSeedModeAttemptLaunch = 1;
inline constexpr int32_t kSeedModeFall = 2;
inline constexpr int32_t kSeedModeLand = 3;
inline constexpr int32_t kSeedModeRest = 4;
inline constexpr int32_t kSeedModeSelectedByCursor = 5;
inline constexpr int32_t kSeedModeOnExcludedSurface = 6;
inline constexpr int32_t kSeedModeSelfSeed = 7;
inline constexpr int32_t kSeedModeSeed = 8;
inline constexpr int32_t kSeedModeRot = 9;
inline constexpr int32_t kSeedModeDie = 10;
inline constexpr int32_t kSeedModeDecoy = 11;
inline constexpr int32_t kSeedModeSquashed = 12;
inline constexpr int32_t kSeedModeBeingEaten = 13;
inline constexpr int32_t kSeedModeBeingHarvested = 14;
inline constexpr int32_t kSeedModeMarkedForSale = 15;
inline constexpr int32_t kSeedModeMarkedForPacking = 16;

// entityAvatarPinataSeedInst_s.health (entityAvatarPinataSeedHealth_e).
inline constexpr int32_t kSeedHealthGood = 1;
inline constexpr int32_t kSeedHealthRotten = 2;
inline constexpr int32_t kSeedHealthDead = 3;

// entityAvatarPinataSeedParams_s: the seed's own parameters, guest +0x268 to +0x368: its squash effect's asset and its
// harvest wobble's.
struct entityAvatarPinataSeedParams_s {
  char squashAsset[kSeedAssetTextSize];  // +0x268
  char wobbleAsset[kSeedAssetTextSize];  // +0x2E8
};

// The seed's part of its create messages' params: the six entries (whose fifth and sixth differ: the live message sends
// the health and the plant on buy flag, the digital object versions the timer and the health), the velocity the unpack
// clears, and the food source's two flags.
struct entityAvatarPinataSeedCreatePart_s {
  int32_t mode;            // +0x00 entry 0
  int32_t wantedMode;      // +0x04 entry 1
  int32_t prevMode;        // +0x08 entry 2
  int32_t nextWantedMode;  // +0x0C entry 3
  ml::mlVec velocity;      // +0x10
};

struct entityAvatarPinataSeedCreateFood_s {
  uint32_t hasFood;  // +0x00
  uint32_t foodOn;   // +0x04
};

// The pinata avatar's part of each version's create params (the guest's unpacked bytes, which have no native layout
// yet: _pinataavatarNetSyncGetCreateParamsSize reports 304, the version 1 and 2 ones 272 and 200), the scene state at
// +28 of the live one's.
inline constexpr uint32_t kSeedPinataAvatarParamsSize = 304;
inline constexpr uint32_t kSeedPinataAvatarDOV1ParamsSize = 272;
inline constexpr uint32_t kSeedPinataAvatarDOV2ParamsSize = 200;
inline constexpr uint32_t kSeedParamsSceneState = 28;

// The live create params (352 bytes on the guest).
struct entityAvatarPinataSeedCreateParams_s {
  uint8_t pinataavatar[kSeedPinataAvatarParamsSize];  // +0x000
  entityAvatarPinataSeedCreatePart_s seed;            // +0x130
  uint8_t unknown_14C[4];
  int32_t health;                                     // +0x150 entry 4
  uint32_t plantOnBuy;                                // +0x154 entry 5
  entityAvatarPinataSeedCreateFood_s food;            // +0x158
};

// The digital object versions' part after the pinata avatar's (version 1 320 bytes on the guest, the fertiliser pile's
// params size; version 2 248): the carrying cursor's session key, the timer and the health.
struct entityAvatarPinataSeedDOCreatePart_s {
  entityAvatarPinataSeedCreatePart_s seed;   // +0x00
  uint8_t carrier;                           // +0x1C 0xFE for none
  uint8_t unknown_1D[3];
  float timer;                               // +0x20 entry 4
  int32_t health;                            // +0x24 entry 5
  entityAvatarPinataSeedCreateFood_s food;   // +0x28
};

struct entityAvatarPinataSeedDOV1CreateParams_s {
  uint8_t pinataavatar[kSeedPinataAvatarDOV1ParamsSize];  // +0x000
  entityAvatarPinataSeedDOCreatePart_s seed;              // +0x110
};

struct entityAvatarPinataSeedDOV2CreateParams_s {
  uint8_t pinataavatar[kSeedPinataAvatarDOV2ParamsSize];  // +0x000
  entityAvatarPinataSeedDOCreatePart_s seed;              // +0x0C8
};

static_assert(sizeof(entityAvatarPinataSeedCreateParams_s) == 352 && sizeof(entityAvatarPinataSeedDOV1CreateParams_s) == 320);
static_assert(sizeof(entityAvatarPinataSeedDOV2CreateParams_s) == 248 && offsetof(entityAvatarPinataSeedDOV1CreateParams_s, seed.carrier) == 300);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataSeedInst_s) == 5288 - 0xEC0 && sizeof(entityAvatarPinataSeedParams_s) == 872 - 0x268);
static_assert(offsetof(entityAvatarPinataSeedInst_s, seedLaunchData) == 3828 - 0xEC0 && offsetof(entityAvatarPinataSeedInst_s, squashEffect) == 3892 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSeedInst_s, eatData) == 4380 - 0xEC0 && offsetof(entityAvatarPinataSeedInst_s, harvestData) == 4416 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSeedInst_s, loadUnit) == 4776 - 0xEC0 && offsetof(entityAvatarPinataSeedInst_s, avatarIgnoreList) == 5248 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSeedInst_s, seedHole) == 5272 - 0xEC0 && offsetof(entityAvatarPinataSeedInst_s, cheatFlags) == 5284 - 0xEC0);
#endif

// The juice health a seed's health gives (the guest's table of words at 0x82BF7BE8, read only), converted as the
// original does (an integer through fcfid). Its health is 0 to 3.
inline constexpr int32_t kSeedJuiceSizes[] = {0, 1, 0, 0};

inline float SeedJuiceSize(int32_t health) {
  return static_cast<float>(kSeedJuiceSizes[health]);
}

// A seed's own part, its own parameters and its stats record (its juice's stats unit's, null without one).
inline entityAvatarPinataSeedInst_s* SeedOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSeedInst_s>(avatar);
}

inline const entityAvatarPinataSeedInst_s* SeedOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSeedInst_s>(avatar);
}

inline const entityAvatarPinataSeedParams_s* SeedParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataSeedParams_s>(params);
}

inline const stats::statsAvatarSeed_s* SeedStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarSeed_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
