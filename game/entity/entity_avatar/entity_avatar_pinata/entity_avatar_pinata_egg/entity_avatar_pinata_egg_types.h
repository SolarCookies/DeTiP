#pragma once

// entity_avatar_pinata_egg, native (stage 2): the egg's structures (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg.cpp, which reaches them by offset). An egg is
// 4888 bytes on the guest (entityAvatarPinataEgg_meGetSize, 823342D8), its parameters 624: a pinata avatar, then the
// egg's own part (entityAvatarPinataEggInst_s, guest +0xEC0 on), found with EggOf.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments, unknown_NN padding for what is not pinned yet; the names are the ones entityAvatarPinataEggInst_Serialise
// saves the fields under. The sizes and offsets are checked against the guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "game/tags/tags.h"

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl, glModelTexOverrideAlloc)

}  // namespace detip::native::gl

namespace detip::native::scene {

struct scenePinataFoodSource_s;

}  // namespace detip::native::scene

namespace detip::native::entity {

// The egg's modes (entityAvatarPinataEggSetMode).
enum eggMode_e : int32_t {
  kEggModeLaid = 0,
  kEggModeWobble = 1,          // laid: waits out its timer
  kEggModeBreak = 2,           // breaks open, the baby comes out
  kEggModePreHatch = 3,        // the baby is loaded: waits out its timer again
  kEggModeLoading = 4,         // the baby's bundles load
  kEggModePreHatchAgain = 5,
  kEggModeBreakTwin = 6,       // breaks open with twins
  kEggModeSmashed = 7,
  kEggModeCarried = 8,
  kEggModeEaten = 9,
  kEggModeHatched = 10,
  kEggModeHiddenA = 11,        // hidden for a cutscene
  kEggModeHiddenB = 12,        // hidden, or from a crate
  kEggModeHiddenC = 13,        // picked up by a cursor
  kEggModeOnStork = 14,
  kEggModeGone = 15,
};

// entityAvatarPinataEggDino_s: a dinosaur egg's colour and its three switches (8 bytes, saved by
// entityAvatarPinataEggDino_Serialise, 823383E0, which stage 1 keeps in the fence's files).
struct entityAvatarPinataEggDino_s {
  int32_t colour;        // +0x00 1 when unset
  uint8_t switches[3];   // +0x04 1 when unset
  uint8_t unknown_07;
};

// entityAvatarPinataEggDragon_s: a dragon egg's switches when it has them, the surface its textures come from and its
// five switches (12 bytes, saved by entityAvatarPinataEggDragon_Serialise, 82338560).
struct entityAvatarPinataEggDragon_s {
  int32_t set;           // +0x00 the switches below are set
  uint8_t surface;       // +0x04
  uint8_t switches[5];   // +0x05
  uint8_t unknown_0A[2];
};

// entityAvatarPinataEggInst_s: the egg's own fields, guest +0xEC0 to +0x1318.
struct entityAvatarPinataEggInst_s {
  float vy;                                            // +0xEC0 the fall's speed
  uint32_t still;                                      // +0xEC4 on the ground
  int32_t mode;                                        // +0xEC8 eggMode_e
  int32_t prevMode;                                    // +0xECC
  float timer;                                         // +0xED0 -1 for an egg that never hatches by itself
  Ptr<avatar::avatarInst_s> actorBaby;                 // +0xED4
  Ptr<avatar::avatarInst_s> secondBaby;                // +0xED8
  float babyScale;                                     // +0xEDC
  Ptr<gl::glModelTexOverride_s> texOverride;           // +0xEE0 the light texture's override
  Ptr<void> lightTexture;                              // +0xEE4 the light texture over the model, null for none
  int32_t fx;                                          // +0xEE8 the emitter that follows it, -1 for none; not saved
  Ptr<scene::scenePinataFoodSource_s> foodSource;      // +0xEEC
  Ptr<avatar::avatarInst_s> targetHome;                // +0xEF0 the home it goes to; the home's egg points back
  support::supportPinataAvatarEatData_s eatData;       // +0xEF4
  uint32_t createdEgg;                                 // +0xF18
  uint32_t createdSpecialEgg;                          // +0xF1C
  pinataavatar::pinataavatarLoadUnit_u babyBundles;    // +0xF20 the baby's stats tag's bundles
  pinataavatar::pinataavatarLoadUnit_u babyBundles2;   // +0x10F8 the second stats tag's
  uint32_t isDead;                                     // +0x12D0
  obj::gameIdComplete_s storkId;                       // +0x12D4 the stork's id while it is patched up
  obj::gameIdComplete_s homeId;                        // +0x12DA the home's
  Ptr<avatar::avatarInst_s> stork;                     // +0x12E0 the stork carrying it
  uint32_t held;                                       // +0x12E4 held up: it does not fall or hatch
  uint32_t isWildcard;                                 // +0x12E8
  int32_t wildcardId;                                  // +0x12EC
  uint32_t isTwin;                                     // +0x12F0
  uint32_t isVariant;                                  // +0x12F4
  int32_t variantIndex;                                // +0x12F8
  entityAvatarPinataEggDino_s dinoEgg;                 // +0x12FC
  entityAvatarPinataEggDragon_s dragonEgg;             // +0x1304
  int32_t babyTag;                                     // +0x1310 1 for a new egg until it begins
  uint8_t unknown_1314[4];                             // +0x1314
};

// entityAvatarPinataEggParams_s: the egg's own parameters, guest +0x268 to +0x270. Nothing reads them by name.
struct entityAvatarPinataEggParams_s {
  uint8_t unknown_268[8];
};

// An egg's own part of an avatar.
inline entityAvatarPinataEggInst_s* EggOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataEggInst_s>(avatar);
}

inline const entityAvatarPinataEggInst_s* EggOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataEggInst_s>(avatar);
}

// The stats of an egg (its own juice's stats unit), null without a unit.
inline const stats::statsAvatarEgg_s* EggStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarEgg_s>(unit->common.get()) : nullptr;
}

// The species an egg stands for: the mod species it hatches, else its stats' own (docs/native_fabric_pinatas.md 3.6).
inline int32_t EggBabyTag(const avatar::avatarInst_s* avatar) {
  const int32_t babyTag = EggOf(avatar)->babyTag;
  return babyTag >= tags::kFirstModTag ? babyTag : EggStats(avatar)->produceDb;
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataEggDino_s) == 8 && sizeof(entityAvatarPinataEggDragon_s) == 12);
static_assert(sizeof(entityAvatarPinataEggInst_s) == 4888 - 0xEC0 && sizeof(entityAvatarPinataEggParams_s) == 624 - 0x268);
static_assert(offsetof(entityAvatarPinataEggInst_s, texOverride) == 3808 - 0xEC0 && offsetof(entityAvatarPinataEggInst_s, eatData) == 3828 - 0xEC0);
static_assert(offsetof(entityAvatarPinataEggInst_s, createdEgg) == 3864 - 0xEC0 && offsetof(entityAvatarPinataEggInst_s, babyBundles) == 3872 - 0xEC0);
static_assert(offsetof(entityAvatarPinataEggInst_s, babyBundles2) == 4344 - 0xEC0 && offsetof(entityAvatarPinataEggInst_s, isDead) == 4816 - 0xEC0);
static_assert(offsetof(entityAvatarPinataEggInst_s, storkId) == 4820 - 0xEC0 && offsetof(entityAvatarPinataEggInst_s, homeId) == 4826 - 0xEC0);
static_assert(offsetof(entityAvatarPinataEggInst_s, stork) == 4832 - 0xEC0 && offsetof(entityAvatarPinataEggInst_s, isWildcard) == 4840 - 0xEC0);
static_assert(offsetof(entityAvatarPinataEggInst_s, dinoEgg) == 4860 - 0xEC0 && offsetof(entityAvatarPinataEggInst_s, dragonEgg) == 4868 - 0xEC0);
static_assert(offsetof(entityAvatarPinataEggInst_s, babyTag) == 4880 - 0xEC0);
#endif

}  // namespace detip::native::entity
