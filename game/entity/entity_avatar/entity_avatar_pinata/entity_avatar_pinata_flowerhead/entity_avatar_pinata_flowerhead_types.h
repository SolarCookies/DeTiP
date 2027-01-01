#pragma once

// entity_avatar_pinata_flowerhead, native (stage 2): the structures of a flower head, the flower a plant grows that
// pinatas eat and squash (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead.cpp
// and its netsync file, which reach them by offset). A head is a pinata avatar (guest +0x000 to +0xEC0) and its own part
// (entityAvatarPinataFlowerHeadInst_s, guest +0xEC0 to +0x1268; its meGetSize reports 4712 bytes and 872 of
// parameters), found with FlowerHeadOf. The names are the ones its _Serialise saves the fields under.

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

// The size of the asset id texts the head's parameters carry.
inline constexpr uint32_t kFlowerHeadAssetTextSize = 128;

// entityAvatarPinataFlowerHeadInst_s: the head's own fields, guest +0xEC0 to +0x1268.
struct entityAvatarPinataFlowerHeadInst_s {
  int32_t mode;                                          // +0xEC0 kFlowerHeadMode*
  int32_t prevMode;                                      // +0xEC4 the mode before it was squashed or carried
  int32_t wantedMode;                                    // +0xEC8 the mode a scene insert puts it in (on the host)
  float peakHeight;                                      // +0xECC the fall's
  float peakPitch;                                       // +0xED0
  float peakRoll;                                        // +0xED4
  float timer;                                           // +0xED8 until it wilts (mode 3)
  uint32_t fireOffParticleEffect;                        // +0xEDC frames left of its particles (6 while lit)
  Ptr<bif::bifColourDisp_s> colourDisp;                  // +0xEE0 its colour displacement, made when it spins
  Ptr<scene::scenePinataFoodSource_s> foodSource;        // +0xEE4
  support::supportPinataAvatarEatData_s eatData;         // +0xEE8
  support::supportPinataAvatarSquashScaleEffect_s squashEffect;  // +0xF0C its +0x1E0 holds a patch up task (+0x10EC)
  support::supportPinataAvatarHarvest_s harvestData;     // +0x10F0 its wobble asset from the parameters
  uint32_t shouldNotifyAnimalsOnRest;                    // +0x1254
  uint32_t specialAbility;                               // +0x1258 the plant's; also the kind of animal it attracts
  uint8_t unknown_125C[12];                              // +0x125C
};

// entityAvatarPinataFlowerHeadInst_s.mode.
inline constexpr int32_t kFlowerHeadModeAbilitiesOn = 0;
inline constexpr int32_t kFlowerHeadModeLying = 1;
inline constexpr int32_t kFlowerHeadModeFalling = 2;
inline constexpr int32_t kFlowerHeadModeResting = 3;
inline constexpr int32_t kFlowerHeadModeExploded = 4;
inline constexpr int32_t kFlowerHeadModeSquashed = 5;
inline constexpr int32_t kFlowerHeadModeEaten = 6;
inline constexpr int32_t kFlowerHeadModePickedUp = 7;
inline constexpr int32_t kFlowerHeadModeHarvested = 8;
inline constexpr int32_t kFlowerHeadModeWeedCarried = 9;
inline constexpr int32_t kFlowerHeadModeOwned = 10;
inline constexpr int32_t kFlowerHeadModeCarried = 11;

// entityAvatarPinataFlowerHeadParams_s: the head's own parameters, guest +0x268 to +0x368: its squash effect's asset
// and its harvest wobble's.
struct entityAvatarPinataFlowerHeadParams_s {
  char squashAsset[kFlowerHeadAssetTextSize];  // +0x268
  char wobbleAsset[kFlowerHeadAssetTextSize];  // +0x2E8
};

// The live create's params (332 bytes on the guest): the pinata avatar's part (the guest's unpacked bytes,
// _pinataavatarNetSyncGetCreateParamsSize reports 304; the generic params with the scene's key first, the scene state
// at +28), then the head's.
inline constexpr uint32_t kFlowerHeadPinataAvatarParamsSize = 304;
inline constexpr uint32_t kFlowerHeadParamsSceneState = 28;

struct entityAvatarPinataFlowerHeadCreateParams_s {
  uint8_t pinataavatar[kFlowerHeadPinataAvatarParamsSize];  // +0x000 an obj::objNetSyncCreateParams_s first
  int32_t mode;                                             // +0x130
  int32_t wantedMode;                                       // +0x134
  int32_t prevMode;                                         // +0x138
  uint32_t originReason;                                    // +0x13C the colour displacement's, when it spins
  uint32_t targetReason;                                    // +0x140
  uint32_t lit;                                             // +0x144
  uint32_t spins;                                           // +0x148
};

static_assert(sizeof(entityAvatarPinataFlowerHeadCreateParams_s) == 332 && offsetof(entityAvatarPinataFlowerHeadCreateParams_s, spins) == 328);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataFlowerHeadInst_s) == 4712 - 0xEC0 && sizeof(entityAvatarPinataFlowerHeadParams_s) == 872 - 0x268);
static_assert(offsetof(entityAvatarPinataFlowerHeadInst_s, eatData) == 3816 - 0xEC0 && offsetof(entityAvatarPinataFlowerHeadInst_s, squashEffect) == 3852 - 0xEC0);
static_assert(offsetof(entityAvatarPinataFlowerHeadInst_s, harvestData) == 4336 - 0xEC0 && offsetof(entityAvatarPinataFlowerHeadInst_s, shouldNotifyAnimalsOnRest) == 4692 - 0xEC0);
#endif

// A head's own part, its stats (its juice's stats unit, null without one) and its own parameters.
inline entityAvatarPinataFlowerHeadInst_s* FlowerHeadOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataFlowerHeadInst_s>(avatar);
}

inline const stats::statsAvatarFlowerHead_s* FlowerHeadStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarFlowerHead_s>(unit->common.get()) : nullptr;
}

inline const entityAvatarPinataFlowerHeadParams_s* FlowerHeadParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataFlowerHeadParams_s>(params);
}

}  // namespace detip::native::entity
