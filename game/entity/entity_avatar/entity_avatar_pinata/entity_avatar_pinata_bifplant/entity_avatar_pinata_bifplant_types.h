#pragma once

// entity_avatar_pinata_bifplant, native (stage 2): the plant's structures (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant, whose files reach them by offset). A
// plant is 5872 bytes on the guest (entityAvatarPinataBifPlant_meGetSize, 82307F58), its parameters 744: a pinata
// avatar, then the plant's own part (entityAvatarPinataBifPlantInst_s, guest +0xEC0 on), found with BifPlantOf.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments, unknown_NN padding for what is not pinned yet; the names are the ones entityAvatarPinataBifPlantInst_Serialise
// saves the fields under. The sizes and offsets are checked against the guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/bif/bif_types.h"
#include "game/ds/ds_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_world_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity {

// entityAvatarPinataBifTreeVibration_s (name proposed): the shake of a plant or tree when it is hit (32 bytes,
// _entityAvatarPinataBifTreeVibrationTick 82311458): the rest position, two phases, the amplitude and the amplitude it
// eases to. The plant's soil mark anim event keeps the plant's position and the event's time in it.
struct entityAvatarPinataBifTreeVibration_s {
  ml::mlVec rest;     // +0x00
  float phaseX;       // +0x0C
  uint8_t unknown_10[4];
  float phaseZ;       // +0x14
  float amplitude;    // +0x18
  float target;       // +0x1C
};

// A waiting catalyst (16 bytes, glMemAlloc'd): a node of the plant's catalystsWaitingToBeAddedList, the catalyst and
// the growth stage it waits for (-1 for any).
struct entityAvatarPinataBifPlantCatalyst_s {
  ds::dsLinkedListNode_s node;  // +0x00
  uint32_t catalyst;            // +0x08
  int32_t growthStage;          // +0x0C
};

// A growth stage group (16 bytes, one per stage in partGrowthStages) is the support module's message relay record: the
// list of the stage's parts the collaboration hands back (members; bif::bifSpecInstCollaborationEntry_s, the same
// bytes), whether the relay has sent its finished message (the plant reads it as the relay being busy) and the parts
// of the stage that have grown (finishedGrowing, a count).
using entityAvatarPinataBifPlantGrowthStage_s = support::supportPinataBifMsgRelayGrowthStage_s;

// The plant's asset load units (its own bundles, then two more), each held in the guest's 472 bytes.
inline constexpr uint32_t kBifPlantLoadUnits = 3;

// entityAvatarPinataBifPlantInst_s: the plant's own fields, guest +0xEC0 to +0x16F0.
struct entityAvatarPinataBifPlantInst_s {
  ds::dsLinkedListNode_s listNode;                         // +0xEC0
  entityAvatarPinataBifTreeVibration_s vibration;          // +0xEC8
  uint8_t unknown_EE8[4];                                  // +0xEE8
  int32_t mode;                                            // +0xEEC entityAvatarPinataBifPlantMode_e
  int32_t wantedMode;                                      // +0xEF0 the mode a scene insert puts it in
  int32_t animMode;                                        // +0xEF4 the water reaction: 0 none, 1 react, 2 wait, 3 out of it
  int32_t prevMode;                                        // +0xEF8 the mode it goes back to after packing or the wrong surface
  float timer;                                             // +0xEFC the fade, the weed's act or the water flower's drain
  int32_t animID;                                          // +0xF00 the reaction anim playing
  uint32_t isHappy;                                        // +0xF04 watered this tick
  uint32_t isPermanentlyHappy;                             // +0xF08 watered for good
  uint8_t unknown_F0C[4];                                  // +0xF0C
  int32_t soilFx;                                          // +0xF10 the soil effect's handle, -1 for none; not saved
  char soilFxTag[128];                                     // +0xF14 the soil effect's aid text
  Ptr<bif::bifSpecAnimCounter_s> animCounter;              // +0xF94 the mixer and its next stream
  Ptr<bif::bifFactory_s> factory;                          // +0xF98 the bif part factory
  Ptr<bif::bifPartInst_s> collaboration;                   // +0xF9C the bif part manager ("bifPart")
  bif::bifWatermeter_s watermeter;                         // +0xFA0
  uint32_t isBeingWatered;                                 // +0xFE8
  float waitForWaterTimer;                                 // +0xFEC
  float projectileHitDelayTimer;                           // +0xFF0
  bif::bifLifespan_s lifespan;                             // +0xFF4
  bif::bifColourDisp_s colourDisp;                         // +0x1028
  uint32_t volume;                                         // +0x106C bifVolume_s: set once the cylinder is set from the volume mask
  uint32_t isPastGrowthSpurt;                              // +0x1070
  uint32_t hasTickedMoreThanOnce;                          // +0x1074
  int32_t growingBifPartCount;                             // +0x1078 the factory's parts in existence; 0 once grown
  int32_t numGrowthStages;                                 // +0x107C
  int32_t curGrowthStage;                                  // +0x1080
  Ptr<entityAvatarPinataBifPlantGrowthStage_s> partGrowthStages;  // +0x1084 numGrowthStages of them
  uint32_t wasWarningAboutWater;                           // +0x1088
  ds::dsLinkedListNode_s catalystsWaitingToBeAddedList;    // +0x108C entityAvatarPinataBifPlantCatalyst_s nodes after it
  int32_t numCatalystsAdded;                               // +0x1094
  int32_t maturity;                                        // +0x1098 2 growing, 4 mature, 8 old
  int32_t numSeedsProduced;                                // +0x109C
  uint32_t createFlowerHeads;                              // +0x10A0
  uint32_t receivedBoostFertiliser;                        // +0x10A4
  uint32_t treatSurfaceAsExcluded;                         // +0x10A8 set while a weed's poison is on it
  Ptr<scene::scenePinataFoodSource_s> foodSource;          // +0x10AC
  support::supportPinataAvatarEatData_s eatData;           // +0x10B0
  uint32_t shouldStartTimer;                               // +0x10D4
  uint32_t catalystMask;                                   // +0x10D8 the catalyst kinds it takes
  float stuntedAlertTimer;                                 // +0x10DC also the impact reaction's time left
  uint32_t stuntedAlertHandle;                             // +0x10E0 an xui handle, -1 for none
  char vegRipenAnim[50];                                   // +0x10E4 its vegetable's anim, "...mature_<size>"
  int16_t jointRef;                                        // +0x1116 the head joint, 30 for none
  ml::mlVec curJtWp;                                       // +0x1118 the head joint's position
  ml::mlVec moveData;                                      // +0x1124 the move data's base
  int32_t specialAbility;                                  // +0x1130 the weed's, a bit each (weedSpecialAbility_e)
  Ptr<avatar::avatarInst_s> poisonedBy;                    // +0x1134
  Ptr<avatar::avatarInst_s> attackTarget;                  // +0x1138 the venus flytrap's target
  uint16_t attackAnim;                                     // +0x113C 19 from the constructor
  uint8_t unknown_113E[2];                                 // +0x113E
  int32_t jointMode;                                       // +0x1140 0 by night, 2 by day until the joints follow the light
  Ptr<scene::sceneLookAt_s> lookAt;                        // +0x1144 the light the joints look at
  uint32_t cheatFlags;                                     // +0x1148 kBifPlantCheat*
  uint32_t preferredSurfaces;                              // +0x114C a bit per diggable surface type it grows on
  uint8_t prevSurface;                                     // +0x1150 the surface type it stood on last
  uint8_t unknown_1151[3];                                 // +0x1151
  ml::mlVec diggableSurfaceWp;                             // +0x1154
  float diggableSurfaceRadius;                             // +0x1160
  uint8_t unknown_1164[4];                                 // +0x1164
  pinataavatar::pinataavatarLoadUnit_u loadUnits[kBifPlantLoadUnits];  // +0x1168 its vegetable's or attack's bundles first
};

// The cheat flags a vision card sets (cheatFlags): grown at once, sped up, three delayed catalysts or a random number.
inline constexpr uint32_t kBifPlantCheatGrown = 1u << 27;
inline constexpr uint32_t kBifPlantCheatSpedUp = 1u << 28;
inline constexpr uint32_t kBifPlantCheatThreeCatalysts = 1u << 29;
inline constexpr uint32_t kBifPlantCheatRandomCatalysts = 1u << 30;

// entityAvatarPinataBifPlantParams_s: the plant's own parameters, guest +0x268 to +0x2E8. Nothing reads them by name.
struct entityAvatarPinataBifPlantParams_s {
  uint8_t unknown_268[0x80];
};

// A plant's own part of an avatar and of its parameters.
inline entityAvatarPinataBifPlantInst_s* BifPlantOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataBifPlantInst_s>(avatar);
}

inline const entityAvatarPinataBifPlantInst_s* BifPlantOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataBifPlantInst_s>(avatar);
}

// stats::statsAvatarBifPlant_s.flags.
inline constexpr uint32_t kBifPlantStatsFlowers = 0x1;
inline constexpr uint32_t kBifPlantStatsWaterFlower = 0x2;
inline constexpr uint32_t kBifPlantStatsWeed = 0x4;       // a weed with seeds, poisoned weeds do not take poison
inline constexpr uint32_t kBifPlantStatsVegetable = 0x8;

// The stats of a plant (its juice's stats unit), null without a unit.
inline const stats::statsAvatarBifPlant_s* BifPlantStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarBifPlant_s>(unit->common.get()) : nullptr;
}

// A plant's stats record's bases: its bif common part and its common part.
inline const stats::statsAvatarBifCommon_s* AsBifStats(const stats::statsAvatarBifPlant_s* stats) {
  return &stats->bifcommon;
}

inline const stats::statsCommon_s* AsCommonStats(const stats::statsAvatarBifPlant_s* stats) {
  return &stats->bifcommon.avatarCommon.common;
}
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataBifTreeVibration_s) == 32 && sizeof(entityAvatarPinataBifPlantCatalyst_s) == 16);
static_assert(sizeof(entityAvatarPinataBifPlantGrowthStage_s) == sizeof(bif::bifSpecInstCollaborationEntry_s));
static_assert(sizeof(entityAvatarPinataBifPlantInst_s) == 5872 - 0xEC0 && sizeof(entityAvatarPinataBifPlantParams_s) == 744 - 0x268);
static_assert(offsetof(entityAvatarPinataBifPlantInst_s, mode) == 3820 - 0xEC0 && offsetof(entityAvatarPinataBifPlantInst_s, soilFx) == 3856 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifPlantInst_s, animCounter) == 3988 - 0xEC0 && offsetof(entityAvatarPinataBifPlantInst_s, watermeter) == 4000 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifPlantInst_s, lifespan) == 4084 - 0xEC0 && offsetof(entityAvatarPinataBifPlantInst_s, colourDisp) == 4136 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifPlantInst_s, volume) == 4204 - 0xEC0 && offsetof(entityAvatarPinataBifPlantInst_s, partGrowthStages) == 4228 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifPlantInst_s, catalystsWaitingToBeAddedList) == 4236 - 0xEC0 && offsetof(entityAvatarPinataBifPlantInst_s, maturity) == 4248 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifPlantInst_s, foodSource) == 4268 - 0xEC0 && offsetof(entityAvatarPinataBifPlantInst_s, eatData) == 4272 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifPlantInst_s, shouldStartTimer) == 4308 - 0xEC0 && offsetof(entityAvatarPinataBifPlantInst_s, vegRipenAnim) == 4324 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifPlantInst_s, jointRef) == 4374 - 0xEC0 && offsetof(entityAvatarPinataBifPlantInst_s, moveData) == 4388 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifPlantInst_s, specialAbility) == 4400 - 0xEC0 && offsetof(entityAvatarPinataBifPlantInst_s, lookAt) == 4420 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifPlantInst_s, prevSurface) == 4432 - 0xEC0 && offsetof(entityAvatarPinataBifPlantInst_s, diggableSurfaceRadius) == 4448 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBifPlantInst_s, loadUnits) == 4456 - 0xEC0);
#endif

}  // namespace detip::native::entity

namespace detip::native::entity::plant {

// The colour displacement's target set to `reason` unless it is already (bifColourDispSetTargetReason, inlined): the old
// target becomes the origin and the blend timer takes the reason's blend time.
inline void SetColourTarget(bif::bifColourDisp_s* disp, uint32_t reason) {
  const uint32_t current = disp->targetReason;
  if (current == reason) {
    return;
  }
  disp->originReason = current;
  disp->targetReason = reason;
  disp->blendTimer = disp->spec.reasons[reason].blendTime;
}

}  // namespace detip::native::entity::plant
