#pragma once

// entity_avatar_pinata_biftree_create, native: what the tree's create messages share (stage 1
// entity_avatar_pinata_biftree_create.h). The two digital object versions carry the same fields in the same layout
// (version 2 adds five cheat flag bits at entry 14); the live create message (entity_avatar_pinata_biftree_netsync.cpp)
// shares the tree's part of the params and its colour display reset. The fields are packed with the plant's shared
// PackCreate (entity_avatar_pinata_bifplant_create.h), whose entries the tree's first thirteen match.
//
// The create params are the guest's unpacked bytes: the pinata avatar's part has no native layout yet, so its bytes
// keep the guest's count, and the bif part's blocks (the net module's) are walked by the size each records. This is a
// net side header (it brings in entity_avatar_pending.h through the plant's create header).

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_net.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_pending.h"
#include "game/pinatajuice/pinatajuice.h"

namespace detip::native::entity {

// The tree's part of its create messages' params (88 bytes), after the pinata avatar's part (304 bytes live, 272
// version 1, 200 version 2). The pack entries are the live message's, then the digital object versions'.
struct entityAvatarPinataBifTreeCreatePart_s {
  int32_t mode;                         // +0x00 entry 0, 0
  int32_t wantedMode;                   // +0x04 entry 1, 1
  int32_t prevMode;                     // +0x08 entry 2, 2
  uint32_t bifBits;                     // +0x0C entry 7, 9: the bits the bif part took
  uint8_t unknown_10[4];                // +0x10
  uint32_t isPastGrowthSpurt;           // +0x14 entry 3, 3
  uint32_t isPermanentlyHappy;          // +0x18 a flag ahead of the live message, entry 4
  uint32_t receivedBoostFertiliser;     // +0x1C a flag ahead of the live message, entry 5
  int32_t numCatalystsAdded;            // +0x20 entry 5, 7
  int32_t curGrowthStage;               // +0x24 entry 4, 6
  uint32_t hasLevel;                    // +0x28 entry 6, 8: the water level follows
  float level;                          // +0x2C
  uint32_t lifespanValid;               // +0x30 set once the lifespan is read
  plant::plantLifespanSync_s lifespan;  // +0x34
  uint32_t isHappy;                     // +0x4C entry 8, 11
  int32_t maturity;                     // +0x50 entry 9, 12: 4 or more, the juice's meter display is closed (version 2)
  int32_t value;                        // +0x54 entry 10, 13: the juice's basic value
};

static_assert(sizeof(entityAvatarPinataBifTreeCreatePart_s) == 88 && offsetof(entityAvatarPinataBifTreeCreatePart_s, lifespan) == 52);

// The pinata avatar's part of the live create params (_pinataavatarNetSyncGetCreateParamsSize, 82515310): the scene
// state at +28 of it, whether the tree's part was sent at +180. Every version's execute passes bit 8 of the word at +24
// on to the bif part's execute.
inline constexpr uint32_t kBifTreePinataAvatarParamsSize = 304;
inline constexpr uint32_t kBifTreeParamsSceneState = 28;
inline constexpr uint32_t kBifTreeParamsHasBif = 180;
inline constexpr uint32_t kBifTreeParamsBifFlags = 24;

// The live create params: the pinata avatar's, the tree's part, whether its first growth stage has grown (entry 11),
// the two climb abilities the host has, then the bif part's (+404 on the guest).
struct entityAvatarPinataBifTreeCreateParams_s {
  uint8_t pinataavatar[kBifTreePinataAvatarParamsSize];  // +0x000
  entityAvatarPinataBifTreeCreatePart_s part;            // +0x130
  uint32_t firstStageGrown;                              // +0x188 entry 11: past the growth spurt at growth stage 0
  uint32_t climb;                                        // +0x18C ability 3
  uint32_t climbAbility9;                                // +0x190 ability 9
  plant::plantBifParams_s bif;                           // +0x194
};

// Version 1's (the bif part at +360 on the guest).
struct entityAvatarPinataBifTreeDOV1CreateParams_s {
  uint8_t pinataavatar[plant::kPinataAvatarDOV1ParamsSize];  // +0x000
  entityAvatarPinataBifTreeCreatePart_s part;                // +0x110
  plant::plantBifParams_s bif;                               // +0x168
};

// Version 2's (its five cheat flag bits at +288, the bif part at +292 on the guest).
struct entityAvatarPinataBifTreeDOV2CreateParams_s {
  uint8_t pinataavatar[plant::kPinataAvatarDOV2ParamsSize];  // +0x000
  entityAvatarPinataBifTreeCreatePart_s part;                // +0x0C8
  uint32_t cheatFlags;                                       // +0x120 entry 14
  plant::plantBifParams_s bif;                               // +0x124
};

static_assert(offsetof(entityAvatarPinataBifTreeCreateParams_s, bif) == 404 && offsetof(entityAvatarPinataBifTreeDOV1CreateParams_s, bif) == 360);
static_assert(offsetof(entityAvatarPinataBifTreeDOV2CreateParams_s, cheatFlags) == 288 && offsetof(entityAvatarPinataBifTreeDOV2CreateParams_s, bif) == 292);

}  // namespace detip::native::entity

namespace detip::native::entity::tree {

// A word of the pinata avatar's part of a create params (its bytes, as unpacked).
inline int32_t PinataAvatarParamsWord(const uint8_t* pinataavatar, uint32_t offset) {
  int32_t value;
  std::memcpy(&value, pinataavatar + offset, sizeof(value));
  return value;
}

// The bit the bif part's execute is given: bit 8 of the word at +24 of the pinata avatar's part.
inline int32_t BifExecuteFlag(const uint8_t* pinataavatar) {
  return (PinataAvatarParamsWord(pinataavatar, kBifTreeParamsBifFlags) >> 8) & 1;
}

// The create message unpacked into the params part: the class's fields, the bif part (into bif), the water level when
// sent, the lifespan (marked valid). `extra(from)` unpacks the version's own entries after entry 13.
template <typename Extra>
void UnpackCreate(const plant::CreateVersion& version, obj::objInst_s* obj, entityAvatarPinataBifTreeCreatePart_s* part, plant::plantBifParams_s* bif, const uint8_t* buffer, uint32_t* offset, Extra extra) {
  auto from = [&](void* data, uint32_t index) { platform::online::netPackInstCompressFrom(version.pack, buffer, data, index, *offset); };
  from(&part->mode, 0);
  from(&part->wantedMode, 1);
  from(&part->prevMode, 2);
  from(&part->isPastGrowthSpurt, 3);
  from(&part->isPermanentlyHappy, 4);
  from(&part->receivedBoostFertiliser, 5);
  from(&part->curGrowthStage, 6);
  from(&part->numCatalystsAdded, 7);
  from(&part->hasLevel, 8);
  from(&part->bifBits, 9);
  from(&part->isHappy, 11);
  from(&part->maturity, 12);
  from(&part->value, 13);
  extra(from);
  *offset += plant::PackBits(version.pack);
  version.bifUnpack(obj, bif, buffer, offset);
  if (part->hasLevel != 0) {
    platform::online::netPackInstCompressFrom(version.levelPack, buffer, &part->level, 0, *offset);
    *offset += plant::PackBits(version.levelPack);
  }
  part->lifespanValid = 1;
  version.lifespanFrom(&part->lifespan, buffer, offset);
}

// The created tree takes its surfaces and the class's fields from the params part, and its juice the basic value.
inline void ExecuteFields(avatar::avatarInst_s* avatar, const entityAvatarPinataBifTreeCreatePart_s* part) {
  entityAvatarPinataBifTreeInstSetPreferredSurfaces(avatar);
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(avatar);
  tree->mode = part->mode;
  tree->wantedMode = part->wantedMode;
  tree->prevMode = part->prevMode;
  tree->isPastGrowthSpurt = part->isPastGrowthSpurt;
  tree->isPermanentlyHappy = part->isPermanentlyHappy;
  tree->receivedBoostFertiliser = part->receivedBoostFertiliser;
  tree->curGrowthStage = part->curGrowthStage;
  tree->numCatalystsAdded = part->numCatalystsAdded;
  tree->isHappy = part->isHappy;
  tree->maturity = part->maturity;
  tree->value = part->value;
  pinatajuice::pinatajuiceSetBasicValue(bifplant::JuiceOf(avatar), part->value);
}

// Then the water level (retail quirk: set even when the message carried none, from the params' unset level) and the
// lifespan.
inline void ExecuteLevelAndLifespan(avatar::avatarInst_s* avatar, const entityAvatarPinataBifTreeCreatePart_s* part) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(avatar);
  bif::bifWatermeterSetLevel(&tree->watermeter, part->level);
  plant::CopyLifespan(&tree->lifespan, &part->lifespan);
}

// The mode the colour display goes by: a tree tolerating an excluded surface by its wanted mode, one marked for sale or
// packing by its previous one.
inline int32_t ColourMode(const entityAvatarPinataBifTreeInst_s* tree) {
  const int32_t mode = tree->mode;
  if (mode == kBifTreeModeTolerateExcludedSurface) {
    return tree->wantedMode;
  }
  if (mode > kBifTreeModeTolerateExcludedSurface && mode <= kBifTreeModeMarkedForPacking) {
    return tree->prevMode;
  }
  return mode;
}

// The colour reason a tree starts in by that mode: reason 4 for modes 4 and 5, reason 2 for mode 6, others unchanged.
// Returns the display, or null for a mode without a colour reason.
inline bif::bifColourDisp_s* EnterColourState(entityAvatarPinataBifTreeInst_s* tree) {
  const int32_t mode = ColourMode(tree);
  if (mode < kBifTreeModeWaitForOldAge || mode > kBifTreeModeDying) {
    return nullptr;
  }
  bif::bifColourDisp_s* disp = &tree->colourDisp;
  plant::SetColourTarget(disp, mode == kBifTreeModeDying ? 2u : 4u);
  return disp;
}

// The digital object versions' colour reset: the blend timer then set to the reason's -x + x (0, or NaN for no number).
inline void ResetColour(entityAvatarPinataBifTreeInst_s* tree) {
  bif::bifColourDisp_s* disp = EnterColourState(tree);
  if (disp == nullptr) {
    return;
  }
  const float x = disp->spec.reasons[disp->targetReason].blendTime;
  const float negated = -x;
  disp->blendTimer = negated + x;
}

// Version 2's five cheat flag bits: flag bits 31 to 28 are sent as bits 0 to 3, flag bit 26 as bit 4 (bit 27 is not
// sent), as the original's bit field shifts give it.
inline uint32_t PackFlags(uint32_t flags) {
  return ((flags >> 31) & 1u) | ((flags >> 29) & 2u) | ((flags >> 27) & 4u) | ((flags >> 25) & 8u) | ((flags >> 22) & 0x10u);
}

// And back: sent bits 0 to 3 into flag bits 31 to 28, bit 4 into flag bit 26.
inline uint32_t UnpackFlags(uint32_t flags, uint32_t sent) {
  return (flags & ~0xF4000000u) | ((sent & 1u) << 31) | ((sent & 2u) << 29) | ((sent & 4u) << 27) | ((sent & 8u) << 25) | ((sent & 0x10u) << 22);
}

}  // namespace detip::native::entity::tree
