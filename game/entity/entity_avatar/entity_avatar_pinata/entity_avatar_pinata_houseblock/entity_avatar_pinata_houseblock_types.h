#pragma once

// entity_avatar_pinata_houseblock, native (stage 2): the house block's structures (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock.cpp, which reaches them by offset). A
// house block is 4504 bytes on the guest (entityAvatarPinataHouseBlock_meGetSize, 82349A98), its parameters 744: a
// pinata avatar, then the block's own part (entityAvatarPinataHouseBlockInst_s, guest +0xEC0 on), found with
// HouseBlockOf.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments, unknown_NN padding for what is not pinned yet; the names are the ones entityAvatarPinataHouseBlockInst_Serialise
// saves the fields under. The sizes and offsets are checked against the guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_garden_types.h"

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl, glModelTexOverrideAlloc)

}  // namespace detip::native::gl

namespace detip::native::entity {

// The bytes of the explosion fx's asset id text (an assetId_s name, "aid_..." when set).
inline constexpr uint32_t kHouseBlockAidTextSize = 128;

// houseBlockMode_e: the block's modes (entityAvatarPinataHouseBlockSetMode). 6 is never set.
enum houseBlockMode_e : int32_t {
  kHouseBlockModeInit = 0,
  kHouseBlockModeInitRotate = 1,
  kHouseBlockModeWaitingForBuilder = 2,
  kHouseBlockModeOpenDoor = 3,
  kHouseBlockModeCloseDoor = 4,
  kHouseBlockModeBuilding = 5,
  kHouseBlockModeFinished = 7,
  kHouseBlockModeWaitingForBundle = 8,
  kHouseBlockModeWaitingForExplode = 9,
  kHouseBlockModeGone = 10,
};

// entityAvatarPinataHouseBlockInst_s: the block's own fields, guest +0xEC0 to +0x1198.
struct entityAvatarPinataHouseBlockInst_s {
  float buildCompleteTimer;                            // +0xEC0 the build seconds left
  float animationTimer;                                // +0xEC4 until the next building animation
  uint32_t onBuildFloor;                               // +0xEC8 not saved: the juice's owner lets it be built
  uint32_t canBePlaced;                                // +0xECC
  uint32_t doorOpen;                                   // +0xED0
  uint32_t completed;                                  // +0xED4
  uint32_t explode;                                    // +0xED8
  uint32_t occupied;                                   // +0xEDC
  uint32_t approved;                                   // +0xEE0
  uint32_t sceneEnding;                                // +0xEE4
  uint32_t waitingForHouseBundleLoaded;                // +0xEE8
  int32_t mode;                                        // +0xEEC houseBlockMode_e
  float angle;                                         // +0xEF0 the yaw it turns to
  float overrideAutoCloseTimer;                        // +0xEF4 the door closes itself when it runs out
  char fxExplodeAid[kHouseBlockAidTextSize];           // +0xEF8 from the parameters
  Ptr<avatar::avatarInst_s> dummyHouse;                // +0xF78 the house shown while it builds
  Ptr<void> counter;                                   // +0xF7C the build counter's XUI object
  Ptr<gl::glModelTexOverride_s> counterOverride;       // +0xF80 the counter's texture on the model
  uint8_t unknown_F84[4];                              // +0xF84
  pinataavatar::pinataavatarLoadUnit_u loadUnit;       // +0xF88 the house's bundles
  support::supportPinataEntrance_s entrance;           // +0x1160 the block, the targets in use and the path object
  ds::dsList2_s queue;                                 // +0x117C supportPinataQueue_s, supportPinataQueueEntry_s blocks
  uint32_t animStarted;                                // +0x1190 the building animations run
  uint32_t cameraRaised;                               // +0x1194 the cursor camera was raised over the block
};

// entityAvatarPinataHouseBlockParams_s: the block's own parameters, guest +0x268 to +0x2E8.
struct entityAvatarPinataHouseBlockParams_s {
  char fxExplodeAid[kHouseBlockAidTextSize];  // +0x268
};

// A house block's own part of an avatar and of its parameters.
inline entityAvatarPinataHouseBlockInst_s* HouseBlockOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataHouseBlockInst_s>(avatar);
}

inline const entityAvatarPinataHouseBlockInst_s* HouseBlockOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataHouseBlockInst_s>(avatar);
}

inline const entityAvatarPinataHouseBlockParams_s* HouseBlockParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataHouseBlockParams_s>(params);
}

// The stats of a house block (its own juice's stats unit), null without a unit.
inline const stats::statsAvatarHouseBlock_s* HouseBlockStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarHouseBlock_s>(unit->common.get()) : nullptr;
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataHouseBlockInst_s) == 4504 - 0xEC0 && sizeof(entityAvatarPinataHouseBlockParams_s) == 744 - 0x268);
static_assert(offsetof(entityAvatarPinataHouseBlockInst_s, mode) == 3820 - 0xEC0 && offsetof(entityAvatarPinataHouseBlockInst_s, fxExplodeAid) == 3832 - 0xEC0);
static_assert(offsetof(entityAvatarPinataHouseBlockInst_s, dummyHouse) == 3960 - 0xEC0 && offsetof(entityAvatarPinataHouseBlockInst_s, loadUnit) == 3976 - 0xEC0);
static_assert(offsetof(entityAvatarPinataHouseBlockInst_s, entrance) == 4448 - 0xEC0 && offsetof(entityAvatarPinataHouseBlockInst_s, queue) == 4476 - 0xEC0);
static_assert(offsetof(entityAvatarPinataHouseBlockInst_s, animStarted) == 4496 - 0xEC0);
#endif

}  // namespace detip::native::entity
