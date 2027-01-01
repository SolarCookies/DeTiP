#pragma once

// entity_avatar_pinata_fruit, native: the structures of a fruit growing on its tree, falling and lying in the garden
// (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit.cpp and its folder, which reach
// them by offset). A fruit is a pinata avatar (guest +0x000 to +0xEC0) and its own part (entityAvatarPinataFruitInst_s,
// guest +0xEC0 to +0x1288; entityAvatarPinataFruit_meGetSize reports 4744 bytes and 872 of parameters), found with
// FruitOf. The names are the ones its _Serialise saves the fields under; stage 1's names for them are in the comments.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_avatar_types.h"

namespace detip::native::scene {

struct scenePinataFoodSource_s;

}  // namespace detip::native::scene

namespace detip::native::entity {

// The size of the fruit's parameters' asset id texts.
inline constexpr uint32_t kFruitAssetTextSize = 128;

// entityAvatarPinataFruitInst_s: the fruit's own fields, guest +0xEC0 to +0x1288.
struct entityAvatarPinataFruitInst_s {
  Ptr<scene::scenePinataFoodSource_s> foodSource;                  // +0xEC0
  float scaleCycle;                                                // +0xEC4 stage 1's grown amount, 0 to 1
  float finalScale;                                                // +0xEC8 the height scale it grows to
  int32_t mode;                                                    // +0xECC kFruitMode*
  int32_t prevMode;                                                // +0xED0 the mode before it was squashed, carried or marked
  int32_t wantedMode;                                              // +0xED4 stage 1's floor action: the mode a scene insert puts it in
  int32_t nextWantedMode;                                          // +0xED8 the mode it takes once it has landed
  float timer;                                                     // +0xEDC
  Ptr<support::supportPinataAvatarProducePoint_s> producePoints;   // +0xEE0 the tree's produce point it hangs on
  float peakHeight;                                                // +0xEE4 its fall's peak (supportPinataAvatarTickFall)
  float peakPitch;                                                 // +0xEE8
  float peakRoll;                                                  // +0xEEC
  int32_t health;                                                  // +0xEF0 kFruitHealth*: picks its juice size and value bonus
  float scaleStep;                                                 // +0xEF4 the growth a second
  int32_t maturity;                                                // +0xEF8 stage 1's stage: 2 growing, 4 ripe, 8 rotten
  support::supportPinataAvatarSquashScaleEffect_s squashEffect;    // +0xEFC its +0x1E0 holds the owner's patch up task
  support::supportPinataAvatarEatData_s eatData;                   // +0x10E0
  support::supportPinataAvatarHarvest_s harvestData;               // +0x1104 its wobble asset from the parameters
  float willFallIfAttackedTimer;                                   // +0x1268
  uint32_t shouldStartTimer;                                       // +0x126C
  float colourDisplacementTimer;                                   // +0x1270
  uint32_t shouldNotifyAnimalsOnRest;                              // +0x1274 stage 1's rest value: set once the cursor dropped it
  uint32_t waitingForTree;                                         // +0x1278 a fruit made over the net waits for its tree
  Ptr<avatar::avatarInst_s> tree;                                  // +0x127C the patch up's slot for its tree
  int32_t treePoint;                                               // +0x1280 the index of the tree's produce point
  uint32_t haveSentLiveMatureMsg;                                  // +0x1284
};

// entityAvatarPinataFruitInst_s.mode (the beta's entityAvatarPinataFruitMode_e where it has a name).
inline constexpr int32_t kFruitModeGrow = 1;
inline constexpr int32_t kFruitModePause = 2;
inline constexpr int32_t kFruitModeRipe = 3;
inline constexpr int32_t kFruitModeRot = 4;
inline constexpr int32_t kFruitModeDie = 5;
inline constexpr int32_t kFruitModeFall = 6;
inline constexpr int32_t kFruitModeLand = 7;
inline constexpr int32_t kFruitModeRest = 8;
inline constexpr int32_t kFruitModeSelectedByCursor = 9;
inline constexpr int32_t kFruitModeOwned = 10;
inline constexpr int32_t kFruitModeSquashed = 11;
inline constexpr int32_t kFruitModeBeingEaten = 12;
inline constexpr int32_t kFruitModeBeingHarvested = 13;
inline constexpr int32_t kFruitModeMarkedForSale = 14;
inline constexpr int32_t kFruitModeMarkedForPacking = 15;
inline constexpr int32_t kFruitModeDestroyed = 16;

// entityAvatarPinataFruitInst_s.health (entityAvatarPinataFruitHealth_e) and .maturity.
inline constexpr int32_t kFruitHealthGood = 1;
inline constexpr int32_t kFruitHealthRotten = 2;
inline constexpr int32_t kFruitHealthExploded = 3;
inline constexpr int32_t kFruitMaturityGrowing = 2;
inline constexpr int32_t kFruitMaturityRipe = 4;
inline constexpr int32_t kFruitMaturityRotten = 8;

// entityAvatarPinataFruitParams_s: the fruit's own parameters, guest +0x268 to +0x368: its squash effect's asset and
// its harvest wobble's.
struct entityAvatarPinataFruitParams_s {
  char squashAsset[kFruitAssetTextSize];  // +0x268
  char wobbleAsset[kFruitAssetTextSize];  // +0x2E8
};

// The fruit's part of its create messages' params (stage 1 entity_avatar_pinata_fruit_create.h's Layout): the eight
// entries, then a fruit on a tree's game id and the tree pack's three entries.
struct entityAvatarPinataFruitCreatePart_s {
  float timer;                   // +0x00 entry 0
  int32_t mode;                  // +0x04 entry 1
  int32_t wantedMode;            // +0x08 entry 2
  int32_t nextWantedMode;        // +0x0C entry 3
  int32_t prevMode;              // +0x10 entry 4
  uint32_t onTree;               // +0x14 entry 5
  obj::gameIdComplete_s treeId;  // +0x18
  uint8_t unknown_1E[2];
  int32_t treePoint;             // +0x20 tree entry 0
  float scaleCycle;              // +0x24 tree entry 1
  float scaleStep;               // +0x28 tree entry 2
};

// What follows it: whether it had a food source and whether that could be eaten, then its health (entry 7) and maturity
// (entry 6).
struct entityAvatarPinataFruitCreateFood_s {
  uint32_t hasFood;    // +0x00
  uint32_t foodOn;     // +0x04
  int32_t health;      // +0x08
  int32_t maturity;    // +0x0C
};

// The pinata avatar's part of each version's create params (the guest's unpacked bytes, which have no native layout
// yet: _pinataavatarNetSyncGetCreateParamsSize reports 304, the version 1 and 2 ones 272 and 200), the scene state at
// +28 of the live one's and its scene key byte at +2.
inline constexpr uint32_t kFruitPinataAvatarParamsSize = 304;
inline constexpr uint32_t kFruitPinataAvatarDOV1ParamsSize = 272;
inline constexpr uint32_t kFruitPinataAvatarDOV2ParamsSize = 200;
inline constexpr uint32_t kFruitParamsSceneKey = 2;
inline constexpr uint32_t kFruitParamsSceneState = 28;

// The live create params (364 bytes on the guest; the egg's params size, which the class table shares).
struct entityAvatarPinataFruitCreateParams_s {
  uint8_t pinataavatar[kFruitPinataAvatarParamsSize];  // +0x000
  entityAvatarPinataFruitCreatePart_s fruit;           // +0x130
  entityAvatarPinataFruitCreateFood_s food;            // +0x15C
};

// Version 1's (336 bytes on the guest): the squashing cursor's session key after the tree's fields.
struct entityAvatarPinataFruitDOV1CreateParams_s {
  uint8_t pinataavatar[kFruitPinataAvatarDOV1ParamsSize];  // +0x000
  entityAvatarPinataFruitCreatePart_s fruit;               // +0x110
  uint8_t carrier;                                         // +0x13C 0xFE for none
  uint8_t unknown_13D[3];
  entityAvatarPinataFruitCreateFood_s food;                // +0x140
};

// Version 2's (260 bytes on the guest).
struct entityAvatarPinataFruitDOV2CreateParams_s {
  uint8_t pinataavatar[kFruitPinataAvatarDOV2ParamsSize];  // +0x000
  entityAvatarPinataFruitCreatePart_s fruit;               // +0x0C8
  entityAvatarPinataFruitCreateFood_s food;                // +0x0F4
};

static_assert(sizeof(entityAvatarPinataFruitCreatePart_s) == 44 && sizeof(entityAvatarPinataFruitCreateFood_s) == 16);
static_assert(sizeof(entityAvatarPinataFruitCreateParams_s) == 364 && sizeof(entityAvatarPinataFruitDOV1CreateParams_s) == 336);
static_assert(sizeof(entityAvatarPinataFruitDOV2CreateParams_s) == 260 && offsetof(entityAvatarPinataFruitDOV1CreateParams_s, carrier) == 316);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataFruitInst_s) == 4744 - 0xEC0 && sizeof(entityAvatarPinataFruitParams_s) == 872 - 0x268);
static_assert(offsetof(entityAvatarPinataFruitInst_s, producePoints) == 3808 - 0xEC0 && offsetof(entityAvatarPinataFruitInst_s, squashEffect) == 3836 - 0xEC0);
static_assert(offsetof(entityAvatarPinataFruitInst_s, eatData) == 4320 - 0xEC0 && offsetof(entityAvatarPinataFruitInst_s, harvestData) == 4356 - 0xEC0);
static_assert(offsetof(entityAvatarPinataFruitInst_s, willFallIfAttackedTimer) == 4712 - 0xEC0 && offsetof(entityAvatarPinataFruitInst_s, treePoint) == 4736 - 0xEC0);
#endif

// The juice health a fruit's health gives (the guest's table of words at 0x82BF7BC8, read only), converted as the
// original does (an integer through fcfid). Its health is 0 to 3.
inline constexpr int32_t kFruitJuiceSizes[] = {0, 1, 0, 0};

inline float FruitJuiceSize(int32_t health) {
  return static_cast<float>(kFruitJuiceSizes[health]);
}

// A fruit's own part, its own parameters and its stats (its juice's stats unit, null without one).
inline entityAvatarPinataFruitInst_s* FruitOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataFruitInst_s>(avatar);
}

inline const entityAvatarPinataFruitInst_s* FruitOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataFruitInst_s>(avatar);
}

inline const entityAvatarPinataFruitParams_s* FruitParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataFruitParams_s>(params);
}

inline const stats::statsAvatarFruit_s* FruitStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarFruit_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
