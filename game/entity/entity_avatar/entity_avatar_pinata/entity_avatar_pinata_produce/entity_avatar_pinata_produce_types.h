#pragma once

// entity_avatar_pinata_produce, native (stage 2): the structures of a produce, what plants and homes give (fruit, eggs
// and the like) (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce.cpp and its net
// sync files, which reach them by offset). A produce is a pinata avatar (guest +0x000 to +0xEC0) and its own part
// (entityAvatarPinataProduceInst_s, guest +0xEC0 to +0x1250; entityAvatarPinataProduce_meGetSize reports 4688 bytes and
// 872 of parameters), found with ProduceOf. The names are the ones its _Serialise saves the fields under.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_avatar_types.h"

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced

}  // namespace detip::native::gl

namespace detip::native::scene {

struct scenePinataFoodSource_s;

}  // namespace detip::native::scene

namespace detip::native::entity {

// The size of the asset id texts the produce's parameters carry.
inline constexpr uint32_t kProduceAssetTextSize = 128;

// entityAvatarPinataProduceInst_s: the produce's own fields, guest +0xEC0 to +0x1250.
struct entityAvatarPinataProduceInst_s {
  Ptr<scene::scenePinataFoodSource_s> foodSource;          // +0xEC0
  int32_t mode;                                            // +0xEC4 kProduceMode*
  int32_t prevMode;                                        // +0xEC8 the mode after a carry (317, 679); the create messages' owner flag
  int32_t wantedMode;                                      // +0xECC the mode it takes when put in a scene
  float damping;                                           // +0xED0 its fall's bounce, 0.75 to start with
  uint32_t shouldNotifyAnimalsOnRest;                      // +0xED4
  support::supportPinataAvatarSquashScaleEffect_s squashEffect;  // +0xED8 its +0x1E0 holds the owner's patch up task (+0x10B8)
  support::supportPinataAvatarEatData_s eatData;           // +0x10BC
  support::supportPinataAvatarHarvest_s harvestData;       // +0x10E0 its wobble asset from the parameters
  Ptr<gl::glModelTexOverride_s> colourOverride;            // +0x1244 the model's "swap" texture
  Ptr<void> colourTexture;                                 // +0x1248 the colour texture's asset data
  uint8_t unknown_124C[4];                                 // +0x124C
};

// entityAvatarPinataProduceInst_s.mode.
inline constexpr int32_t kProduceModeVisible = 0;
inline constexpr int32_t kProduceModeHidden = 1;
inline constexpr int32_t kProduceModeResting = 2;
inline constexpr int32_t kProduceModeFalling = 3;
inline constexpr int32_t kProduceModeLanding = 4;
inline constexpr int32_t kProduceModeBeingEaten = 5;
inline constexpr int32_t kProduceModeBeingHarvested = 6;
inline constexpr int32_t kProduceModeHeld = 7;
inline constexpr int32_t kProduceModeSquashed = 8;
inline constexpr int32_t kProduceModeOwned = 9;
inline constexpr int32_t kProduceModeTaken = 10;     // message 679
inline constexpr int32_t kProduceModeAttached = 11;  // message 317

// entityAvatarPinataProduceParams_s: the produce's own parameters, guest +0x268 to +0x368: its squash effect's asset and
// its harvest wobble's.
struct entityAvatarPinataProduceParams_s {
  char squashAsset[kProduceAssetTextSize];  // +0x268
  char wobbleAsset[kProduceAssetTextSize];  // +0x2E8
};

// The create params of the live, version 1 and version 2 create messages: the pinata avatar's part (the guest's
// unpacked bytes, which have no native layout yet: the generic params with the scene's key first, the scene state at
// +28), then the produce's (version 1 adds the carrying cursor's session key).
inline constexpr uint32_t kProducePinataAvatarParamsSize = 304;
inline constexpr uint32_t kProduceParamsSceneState = 28;

struct entityAvatarPinataProduceCreateParams_s {
  uint8_t pinataavatar[kProducePinataAvatarParamsSize];  // +0x000
  int32_t mode;                                          // +0x130 entry 0
  int32_t prevMode;                                      // +0x134 entry 1
  uint8_t carrier;                                       // +0x138 version 1: the carrying cursor's session key, 0xFE for none
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataProduceInst_s) == 4688 - 0xEC0 && sizeof(entityAvatarPinataProduceParams_s) == 872 - 0x268);
static_assert(offsetof(entityAvatarPinataProduceInst_s, squashEffect) == 3800 - 0xEC0 && offsetof(entityAvatarPinataProduceInst_s, eatData) == 4284 - 0xEC0);
static_assert(offsetof(entityAvatarPinataProduceInst_s, harvestData) == 4320 - 0xEC0 && offsetof(entityAvatarPinataProduceInst_s, colourOverride) == 4676 - 0xEC0);
#endif

// A produce's own part, its own parameters and its stats (its juice's stats unit, null without one).
inline entityAvatarPinataProduceInst_s* ProduceOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataProduceInst_s>(avatar);
}

inline const entityAvatarPinataProduceParams_s* ProduceParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataProduceParams_s>(params);
}

inline const stats::statsAvatarProduce_s* ProduceStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarProduce_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
