#pragma once

// entity_avatar_pinata_vegetable, native (stage 2): the structures of a vegetable growing in the garden (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable.cpp and its folder, which reach them by
// offset, the shared ones through entity_avatar_support2.h's vegetable namespace). A vegetable is a pinata avatar
// (guest +0x000 to +0xEC0) and its own part (entityAvatarPinataVegetableInst_s, guest +0xEC0 to +0x12B0;
// entityAvatarPinataVegetable_meGetSize reports 4784 bytes and 872 of parameters), found with VegetableOf. The names
// are the ones its _Serialise saves the fields under; stage 1's names for them are in the comments.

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

// The size of the vegetable's land anim name and of its parameters' asset id texts.
inline constexpr uint32_t kVegetableAnimNameSize = 50;
inline constexpr uint32_t kVegetableAssetTextSize = 128;

// entityAvatarPinataVegetableInst_s: the vegetable's own fields, guest +0xEC0 to +0x12B0.
struct entityAvatarPinataVegetableInst_s {
  Ptr<bif::bifColourDisp_s> colourDisp;            // +0xEC0
  Ptr<bif::bifLifespan_s> lifespan;                // +0xEC4 glMemAlloc'd, 52 bytes
  int32_t mode;                                    // +0xEC8 kVegetableMode*
  int32_t prevMode;                                // +0xECC stage 1 kPlantState: the mode before it was carried or squashed
  int32_t wantedMode;                              // +0xED0 stage 1 kStem: the mode a scene insert puts it in
  int32_t nextWantedMode;                          // +0xED4 stage 1 kGrowth: the mode it takes once it has landed
  int32_t maturity;                                // +0xED8 stage 1 kKind: 4 mature, 8 rotten
  Ptr<scene::scenePinataFoodSource_s> foodSource;  // +0xEDC
  float timer;                                     // +0xEE0
  uint32_t matureValueScale;                       // +0xEE4 stage 1 kValueA: the juice value of a mature vegetable
  uint32_t oldValueScale;                          // +0xEE8 stage 1 kValueB: the others'
  char landAnim[kVegetableAnimNameSize];           // +0xEEC its anim, with its size added
  uint8_t unknown_F1E[2];                          // +0xF1E
  uint32_t createdFromPlant;                       // +0xF20 its stem: it lands on its stem
  support::supportPinataAvatarSquashScaleEffect_s squashEffect;  // +0xF24 its +0x1E0 holds the owner's patch up task
  support::supportPinataAvatarEatData_s eatData;   // +0x1108
  support::supportPinataAvatarHarvest_s harvestData;  // +0x112C its wobble asset from the parameters
  float health;                                    // +0x1290 stage 1 kScale: 1 for a big vegetable, else 0
  uint32_t shouldStartTimer;                       // +0x1294 the lifespan starts when it rests; saved as a float
  int32_t settleFrames;                            // +0x1298 frames until it settles on the ground, -1 once settled
  int32_t size;                                    // +0x129C 1, 2 or 3: "120", "150" or "200" added to the anim name
  uint32_t shouldNotifyAnimalsOnRest;              // +0x12A0
  uint32_t netCorrection;                          // +0x12A4 a position from the host to land at
  float netCorrectionX;                            // +0x12A8
  float netCorrectionZ;                            // +0x12AC
};

// entityAvatarPinataVegetableInst_s.mode.
inline constexpr int32_t kVegetableModeGrowing = 1;
inline constexpr int32_t kVegetableModeThrown = 2;
inline constexpr int32_t kVegetableModeResting = 3;
inline constexpr int32_t kVegetableModePickedUp = 4;
inline constexpr int32_t kVegetableModeKilled = 5;
inline constexpr int32_t kVegetableModeRotten = 6;
inline constexpr int32_t kVegetableModeExploded = 7;
inline constexpr int32_t kVegetableModeSquashed = 8;
inline constexpr int32_t kVegetableModeEaten = 9;
inline constexpr int32_t kVegetableModeHarvested = 10;
inline constexpr int32_t kVegetableModeCarried = 11;
inline constexpr int32_t kVegetableModeHeld = 12;
inline constexpr int32_t kVegetableModeOwned = 13;
inline constexpr int32_t kVegetableMaturityMature = 4;
inline constexpr int32_t kVegetableMaturityRotten = 8;

// entityAvatarPinataVegetableParams_s: the vegetable's own parameters, guest +0x268 to +0x368: its squash effect's
// asset and its harvest wobble's.
struct entityAvatarPinataVegetableParams_s {
  char squashAsset[kVegetableAssetTextSize];  // +0x268
  char wobbleAsset[kVegetableAssetTextSize];  // +0x2E8
};

// The lifespan the create messages carry (bifLifespan's net sync data, 24 bytes, entity_avatar_pinata_bifplant_create.h's
// plantLifespanSync_s): its last four times, its mode and the mode before.
struct entityAvatarPinataVegetableLifespanSync_s {
  float timeUntilOldAge;
  float timeUntilDieing;
  float timeUntilDead;
  float excludedSurfaceTime;
  int32_t mode;
  int32_t prevMode;
};

// The vegetable's part of a create message's params (stage 1 support2's vegetable::kParams*): the fields of the nine
// entries and the lifespan.
struct entityAvatarPinataVegetableCreatePart_s {
  int32_t mode;                                       // +0x00 entry 0
  int32_t wantedMode;                                 // +0x04 entry 1
  int32_t nextWantedMode;                             // +0x08 entry 2
  int32_t prevMode;                                   // +0x0C entry 3
  uint32_t matureValueScale;                          // +0x10 entry 4
  uint32_t oldValueScale;                             // +0x14 entry 5
  uint32_t hasLifespan;                               // +0x18
  entityAvatarPinataVegetableLifespanSync_s lifespan;  // +0x1C
};

// The digital object versions' part after it: the carrying cursor's session key (version 1), then the big flag (entry
// 7), the maturity (entry 6) and the size (entry 8).
struct entityAvatarPinataVegetableDOCreatePart_s {
  entityAvatarPinataVegetableCreatePart_s part;  // +0x00
  uint8_t carrier;                               // +0x34 0xFE for none
  uint8_t unknown_35[3];
  uint32_t big;                                  // +0x38
  int32_t maturity;                              // +0x3C
  int32_t size;                                  // +0x40
};

// The live version keeps the three straight after the lifespan.
struct entityAvatarPinataVegetableLiveCreatePart_s {
  entityAvatarPinataVegetableCreatePart_s part;  // +0x00
  uint32_t big;                                  // +0x34
  int32_t maturity;                              // +0x38
  int32_t size;                                  // +0x3C
};

// The pinata avatar's part of each version's create params (the guest's unpacked bytes, which have no native layout
// yet: _pinataavatarNetSyncGetCreateParamsSize reports 304, the version 1 and 2 ones 272 and 200), the scene state at
// +28 of the live one's.
inline constexpr uint32_t kVegetablePinataAvatarParamsSize = 304;
inline constexpr uint32_t kVegetablePinataAvatarDOV1ParamsSize = 272;
inline constexpr uint32_t kVegetablePinataAvatarDOV2ParamsSize = 200;
inline constexpr uint32_t kVegetableParamsSceneState = 28;

struct entityAvatarPinataVegetableCreateParams_s {
  uint8_t pinataavatar[kVegetablePinataAvatarParamsSize];  // +0x000
  entityAvatarPinataVegetableLiveCreatePart_s vegetable;   // +0x130
};

struct entityAvatarPinataVegetableDOV1CreateParams_s {
  uint8_t pinataavatar[kVegetablePinataAvatarDOV1ParamsSize];  // +0x000
  entityAvatarPinataVegetableDOCreatePart_s vegetable;         // +0x110
};

// Version 2's params (264 bytes on the guest, entityAvatarPinataVegetable DOV2 params size, though its unpack writes the
// size at +0x108: the native struct holds all it writes).
struct entityAvatarPinataVegetableDOV2CreateParams_s {
  uint8_t pinataavatar[kVegetablePinataAvatarDOV2ParamsSize];  // +0x000
  entityAvatarPinataVegetableDOCreatePart_s vegetable;         // +0x0C8
};

static_assert(sizeof(entityAvatarPinataVegetableCreatePart_s) == 52 && sizeof(entityAvatarPinataVegetableDOCreatePart_s) == 68);
static_assert(offsetof(entityAvatarPinataVegetableDOV1CreateParams_s, vegetable) == 272 && offsetof(entityAvatarPinataVegetableDOV1CreateParams_s, vegetable.carrier) == 324);
static_assert(offsetof(entityAvatarPinataVegetableCreateParams_s, vegetable.size) == 364);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataVegetableInst_s) == 4784 - 0xEC0 && sizeof(entityAvatarPinataVegetableParams_s) == 872 - 0x268);
static_assert(offsetof(entityAvatarPinataVegetableInst_s, foodSource) == 3804 - 0xEC0 && offsetof(entityAvatarPinataVegetableInst_s, landAnim) == 3820 - 0xEC0);
static_assert(offsetof(entityAvatarPinataVegetableInst_s, squashEffect) == 3876 - 0xEC0 && offsetof(entityAvatarPinataVegetableInst_s, eatData) == 4360 - 0xEC0);
static_assert(offsetof(entityAvatarPinataVegetableInst_s, harvestData) == 4396 - 0xEC0 && offsetof(entityAvatarPinataVegetableInst_s, health) == 4752 - 0xEC0);
static_assert(offsetof(entityAvatarPinataVegetableInst_s, settleFrames) == 4760 - 0xEC0 && offsetof(entityAvatarPinataVegetableInst_s, netCorrection) == 4772 - 0xEC0);
#endif

// A vegetable's own part, its own parameters and its stats (its juice's stats unit, null without one).
inline entityAvatarPinataVegetableInst_s* VegetableOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataVegetableInst_s>(avatar);
}

inline const entityAvatarPinataVegetableInst_s* VegetableOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataVegetableInst_s>(avatar);
}

inline const entityAvatarPinataVegetableParams_s* VegetableParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataVegetableParams_s>(params);
}

inline const stats::statsAvatarVegetable_s* VegetableStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarVegetable_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
