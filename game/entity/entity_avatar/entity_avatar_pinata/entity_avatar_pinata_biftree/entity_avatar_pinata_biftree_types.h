#pragma once

// entity_avatar_pinata_biftree, native: the structures of a tree (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/, which reaches them by offset). A tree is
// 4384 bytes on the guest (entityAvatarPinataBifTree_meGetSize, 82313408), its parameters 744: a pinata avatar, then
// the tree's own part (entityAvatarPinataBifTreeInst_s, guest +0xEC0 on), found with BifTreeOf.
//
// Same conventions as the plant's types (entity_avatar_pinata_bifplant_types.h): guest field order, Ptr and Fn for
// addresses, guest offsets in the comments, unknown_NN padding for what is not pinned yet; the names are the ones
// entityAvatarPinataBifTreeInst_Serialise saves the fields under, or proposed where it saves none. The fields the
// plant's shared helpers (entity_avatar_pinata_bifplant_create.h) read carry the plant's names. The sizes and offsets
// are checked against the guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/bif/bif_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core_types.h"

namespace detip::native::entity {

// The size of the tree's name (its parameters' and its own).
inline constexpr uint32_t kBifTreeNameSize = 128;

// perchPathLink_s (perchPathLink_Serialise, 823136F8; 8 bytes): a perch branch's path and the climb path it hangs
// from, both vertex path branch ids.
struct perchPathLink_s {
  int32_t mayaPathId;  // +0x00 the perch branch
  int32_t branchId;    // +0x04 the climb path it hangs from
};

// entityAvatarPinataBifTreeInst_s: the tree's own fields, guest +0xEC0 to +0x1120.
struct entityAvatarPinataBifTreeInst_s {
  ds::dsLinkedListNode_s listNode;                                // +0xEC0 its node in the catalyst relay list
  entityAvatarPinataBifTreeVibration_s vibration;                 // +0xEC8 the shake an anim event starts
  uint8_t unknown_EE8[4];                                         // +0xEE8
  int32_t mode;                                                   // +0xEEC kBifTreeMode*
  int32_t wantedMode;                                             // +0xEF0 the mode a scene insert puts it in
  int32_t prevMode;                                               // +0xEF4 the mode it goes back to
  uint32_t isHappy;                                               // +0xEF8
  uint32_t isPermanentlyHappy;                                    // +0xEFC watered for good
  float happyTimer;                                               // +0xF00 (name proposed) not saved
  uint32_t happyHandle;                                           // +0xF04 (name proposed) -1 for none, -1 again on a read
  char name[kBifTreeNameSize];                                    // +0xF08 from its parameters
  Ptr<bif::bifSpecAnimCounter_s> animCounter;                     // +0xF88 the mixer and its next stream
  Ptr<bif::bifFactory_s> factory;                                 // +0xF8C the bif part factory
  Ptr<bif::bifPartInst_s> collaboration;                          // +0xF90 the bif part manager ("bifPart")
  ds::dsList2_s perchPathLinks;                                   // +0xF94 perchPathLink_s blocks
  bif::bifWatermeter_s watermeter;                                // +0xFA8
  uint32_t isBeingWatered;                                        // +0xFF0
  float waitForWaterTimer;                                        // +0xFF4 0 when the tree may take water
  float projectileHitDelayTimer;                                  // +0xFF8 above 0 while bif part impacts are ignored
  float pathObjectTimer;                                          // +0xFFC
  bif::bifLifespan_s lifespan;                                    // +0x1000
  bif::bifColourDisp_s colourDisp;                                // +0x1034
  uint32_t volume;                                                // +0x1078 bifVolume_s: set once the animated cylinder is
  uint32_t isPastGrowthSpurt;                                     // +0x107C
  float growthSpurtHeightMax;                                     // +0x1080
  int32_t requiredTicks;                                          // +0x1084 the ticks before the growth spurt is checked
  int32_t growingBifPartCount;                                    // +0x1088 the factory's parts in existence; 0 once grown
  int32_t numGrowthStages;                                        // +0x108C
  int32_t curGrowthStage;                                         // +0x1090
  int32_t animBlendMode;                                          // +0x1094 33, or 34 when its stats say so
  Ptr<entityAvatarPinataBifPlantGrowthStage_s> partGrowthStages;  // +0x1098 numGrowthStages of them
  uint32_t preferredSurfaces;                                     // +0x109C a bit per diggable surface type it grows on
  float excludedSurfaceTimer;                                     // +0x10A0
  uint8_t prevSurface;                                            // +0x10A4 the surface type it stood on last
  uint8_t unknown_10A5[3];                                        // +0x10A5
  ds::dsLinkedListNode_s catalystsWaitingToBeAddedList;           // +0x10A8 entityAvatarPinataBifPlantCatalyst_s nodes after it
  int32_t numCatalystsAdded;                                      // +0x10B0
  int32_t maturity;                                               // +0x10B4 2 growing, 4 mature, 8 old
  uint32_t wasWarningAboutWater;                                  // +0x10B8
  int32_t value;                                                  // +0x10BC the juice's basic value
  int32_t numFruitProduced;                                       // +0x10C0
  uint32_t receivedBoostFertiliser;                               // +0x10C4
  uint32_t shouldStartTimer;                                      // +0x10C8 also set when the mode came from another box
  int32_t fadeChannel;                                            // +0x10CC (name proposed) the model channel of MORPH_TARGET_ANGY, -1 for none
  float fadeTimer;                                                // +0x10D0 (name proposed) also the seed hole check's wait
  uint8_t unknown_10D4[4];                                        // +0x10D4
  support::supportAvatarExplode_s explodeData;                    // +0x10D8
  uint32_t catalystMask;                                          // +0x1110 the catalyst kinds it takes
  float stuntedAlertTimer;                                        // +0x1114
  uint32_t stuntedAlertHandle;                                    // +0x1118 an xui handle, -1 for none
  uint32_t cheatFlags;                                            // +0x111C kBifTreeCheat*
};

// entityAvatarPinataBifTreeInst_s.mode (entityAvatarPinataBifTreeMode_e; the beta's names where they line up).
inline constexpr int32_t kBifTreeModeNone = 0;
inline constexpr int32_t kBifTreeModeYoung = 1;                    // growing
inline constexpr int32_t kBifTreeModeGrown = 2;                    // past the growth spurt
inline constexpr int32_t kBifTreeModeMature = 3;                   // producing
inline constexpr int32_t kBifTreeModeWaitForOldAge = 4;            // old, with produce
inline constexpr int32_t kBifTreeModeOldAged = 5;                  // old and bare
inline constexpr int32_t kBifTreeModeDying = 6;
inline constexpr int32_t kBifTreeModeDecoy = 7;
inline constexpr int32_t kBifTreeModeTolerateExcludedSurface = 8;  // on a surface it does not grow on
inline constexpr int32_t kBifTreeModeMarkedForSale = 9;
inline constexpr int32_t kBifTreeModeMarkedForPacking = 10;
inline constexpr int32_t kBifTreeModeNetSync = 11;
inline constexpr int32_t kBifTreeModeExplode = 12;
inline constexpr int32_t kBifTreeModeRestartAnims = 13;
inline constexpr int32_t kBifTreeModeDelete = 14;                  // out of bounds or gone

// entityAvatarPinataBifTreeInst_s.cheatFlags, the bits a vision card sets (message 438): always happy, bif part anim
// duration set on insert, all three delayed catalysts, a random count of them, grown (it counts for no player stats)
// and the bif parts told of each new growth stage group.
inline constexpr uint32_t kBifTreeCheatAlwaysHappy = 1u << 31;
inline constexpr uint32_t kBifTreeCheatRandomCatalysts = 1u << 30;
inline constexpr uint32_t kBifTreeCheatThreeCatalysts = 1u << 29;
inline constexpr uint32_t kBifTreeCheatSpedUp = 1u << 28;
inline constexpr uint32_t kBifTreeCheatTellGroups = 1u << 27;
inline constexpr uint32_t kBifTreeCheatGrown = 1u << 26;

// entityAvatarPinataBifTreeParams_s: the tree's own parameters, guest +0x268 to +0x2E8: its name.
struct entityAvatarPinataBifTreeParams_s {
  char name[kBifTreeNameSize];  // +0x268
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataBifTreeInst_s) == 4384 - 0xEC0 && sizeof(entityAvatarPinataBifTreeParams_s) == 744 - 0x268);
static_assert(offsetof(entityAvatarPinataBifTreeInst_s, vibration) == 3784 - 0xEC0 && offsetof(entityAvatarPinataBifTreeInst_s, mode) == 3820 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifTreeInst_s, name) == 3848 - 0xEC0 && offsetof(entityAvatarPinataBifTreeInst_s, animCounter) == 3976 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifTreeInst_s, perchPathLinks) == 3988 - 0xEC0 && offsetof(entityAvatarPinataBifTreeInst_s, watermeter) == 4008 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifTreeInst_s, lifespan) == 4096 - 0xEC0 && offsetof(entityAvatarPinataBifTreeInst_s, colourDisp) == 4148 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifTreeInst_s, volume) == 4216 - 0xEC0 && offsetof(entityAvatarPinataBifTreeInst_s, partGrowthStages) == 4248 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifTreeInst_s, prevSurface) == 4260 - 0xEC0 && offsetof(entityAvatarPinataBifTreeInst_s, catalystsWaitingToBeAddedList) == 4264 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifTreeInst_s, shouldStartTimer) == 4296 - 0xEC0 && offsetof(entityAvatarPinataBifTreeInst_s, explodeData) == 4312 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifTreeInst_s, catalystMask) == 4368 - 0xEC0 && offsetof(entityAvatarPinataBifTreeInst_s, cheatFlags) == 4380 - 0xEC0);
static_assert(sizeof(perchPathLink_s) == 8);
#endif

// A tree's own part and its own parameters.
inline entityAvatarPinataBifTreeInst_s* BifTreeOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataBifTreeInst_s>(avatar);
}

inline const entityAvatarPinataBifTreeInst_s* BifTreeOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataBifTreeInst_s>(avatar);
}

inline const entityAvatarPinataBifTreeParams_s* BifTreeParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataBifTreeParams_s>(params);
}

// The stats of a tree (its juice's stats unit), null without a unit.
inline const stats::statsAvatarBifTree_s* BifTreeStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarBifTree_s>(unit->common.get()) : nullptr;
}

// A tree's stats record's common part.
inline const stats::statsCommon_s* AsCommonStats(const stats::statsAvatarBifTree_s* stats) {
  return &stats->bifcommon.avatarCommon.common;
}

}  // namespace detip::native::entity
