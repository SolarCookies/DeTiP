#pragma once

// support, native: the structures of the pinata avatar support files (stage 1 game/support/support_pinata/
// support_pinata_avatar.cpp and its folder, the sweets aside): what an avatar being eaten, exploded and reformed,
// harvested, moved, wobbled, squashed or producing keeps, and the launch data of a seed. Same conventions as the other
// native types headers: the stage 1 names (their serialisers' field names), fields in guest order, Ptr and Fn for
// addresses, guest offsets in the comments, and the guest sizes checked in 32 bit pointer mode.
//
// supportAvatarExplode_s belongs to stage 1 support_avatar_explode.cpp (the core support group): support_core_types.h
// holds its one definition, which the reform here holds in place.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"  // pinataavatar::pinataavatarLoadUnit_u
#include "game/obj/obj_types.h"
#include "game/support/support_core_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbLocatorUnit_s;  // one locator of a model (game/db)

}  // namespace detip::native::db

namespace detip::native::game {

struct gameIdPatchupTask_s;  // a wait for the object of a game id (stage 1 game/game)

}  // namespace detip::native::game

namespace detip::native::support {

// supportPinataAvatarEatFoodBit_s (16 bytes): one bit of an eaten avatar on its way to the eater's mouth.
struct supportPinataAvatarEatFoodBit_s {
  ml::mlVec pos;            // +0x00
  uint32_t finishedMoving;  // +0x0C set once it reached the mouth
};

// supportPinataAvatarEatFoodBits_s (16 bytes): the bits (one per scene graph bit of the explosion, or a single one for
// an avatar eaten whole) and the eater's mouth locator.
struct supportPinataAvatarEatFoodBits_s {
  Ptr<supportPinataAvatarEatFoodBit_s> bits;     // +0x00 numBits of them, glMemAlloc'd
  int32_t numBits;                               // +0x04
  Ptr<const db::dbLocatorUnit_s> mouthLocator;   // +0x08 null when the eater has none
  uint32_t unknown_0C;                           // +0x0C
};

// What an eat data's eaten callback is told: the eaten avatar and the one that ate it.
using supportPinataAvatarEatenFunc = void (*)(avatar::avatarInst_s* eaten, avatar::avatarInst_s* eater);

// supportPinataAvatarEatData_s (36 bytes, supportPinataAvatarEatData_Serialise): an avatar being eaten: the explosion
// avatar of its bits, the bits, the eat mode, its timer, the health (saved, not used here) and the eaten callback.
struct supportPinataAvatarEatData_s {
  Ptr<avatar::avatarInst_s> explodeAvatar;         // +0x00
  supportPinataAvatarEatFoodBits_s foodBits;       // +0x04
  int32_t mode;                                    // +0x14 kEatMode*
  float timer;                                     // +0x18
  float health;                                    // +0x1C
  Fn<supportPinataAvatarEatenFunc> variable;       // +0x20 the eaten callback
};

// The eat modes.
inline constexpr int32_t kEatModeExplode = 1;
inline constexpr int32_t kEatModeEating = 2;
inline constexpr int32_t kEatModeRemove = 3;
inline constexpr int32_t kEatModeWait = 4;
inline constexpr int32_t kEatModeDone = 5;

// supportPinataAvatarExplodeSpinBitData_s (36 bytes): one bit of a reforming avatar: its delay, yaw about the centre,
// distance from it, height, whether it reached the reform height, its bob, the height it bobs about, its rise speed and
// whether it is close enough to pull into place.
struct supportPinataAvatarExplodeSpinBitData_s {
  float delayTimer;        // +0x00
  float yaw;               // +0x04
  float distance;          // +0x08
  float height;            // +0x0C
  uint32_t reachedHeight;  // +0x10
  float floatSin;          // +0x14
  float moveHeight;        // +0x18
  float riseSpeed;         // +0x1C
  uint32_t inReformRange;  // +0x20
};

// supportPinataAvatarExplodeReform_s (112 bytes, supportPinataAvatarExplodeReform_Serialise): an avatar that explodes
// into spinning bits and reforms: the explosion, the spin bits, the mode (kReformMode*), the centre the bits spin
// around, the reform height, the alpha and the progress of the spin and the fall.
struct supportPinataAvatarExplodeReform_s {
  supportAvatarExplode_s explode;                            // +0x00 its avatar at +0x08
  int32_t numBits;                                           // +0x38
  Ptr<supportPinataAvatarExplodeSpinBitData_s> spinBitData;  // +0x3C numBits of them
  int32_t reformMode;                                        // +0x40
  ml::mlVec spinCentre;                                      // +0x44
  float targetHeight;                                        // +0x50
  float alpha;                                               // +0x54
  uint32_t allPiecesMoving;                                  // +0x58
  float accumulatedRiseHeight;                               // +0x5C
  uint32_t startMove;                                        // +0x60
  uint32_t arrived;                                          // +0x64
  float reformSpeedScale;                                    // +0x68
  float safetyTimeout;                                       // +0x6C
};

// The reform modes.
inline constexpr int32_t kReformModeExplode = 0;
inline constexpr int32_t kReformModeSpin = 1;
inline constexpr int32_t kReformModeFall = 2;
inline constexpr int32_t kReformModeVanish = 3;

// supportPinataAvatarPosWobble_s (188 bytes, its asset's record and supportPinataAvatarPosWobble_Serialise): a wobble
// that shakes an avatar about its position: 40 spline points, its duration, the spline's scale, the rise per unit of
// the time passed, its timer and the position it started from. The whole record is copied from its asset.
inline constexpr uint32_t kWobblePointCount = 40;

struct supportPinataAvatarPosWobble_s {
  float points[kWobblePointCount];  // +0x00
  float duration;                   // +0xA0
  float scale;                      // +0xA4
  float rise;                       // +0xA8
  float wobbleTimer;                // +0xAC
  ml::mlVec originalWp;             // +0xB0
};

// supportPinataAvatarPosMove_s (32 bytes, supportPinataAvatarPosMove_Serialise): a move that scales an avatar as it
// travels to its target.
struct supportPinataAvatarPosMove_s {
  ml::mlVec targetWp;   // +0x00
  ml::mlVec dir;        // +0x0C
  float originalDist;   // +0x18
  float originalScale;  // +0x1C
};

// supportPinataAvatarHarvest_s (356 bytes, supportPinataAvatarHarvest_Serialise): an avatar being harvested: the wobble
// (copied from the asset named after it), the move off the plant, the mode (kHarvestMode*) and the time before it goes.
inline constexpr uint32_t kHarvestWobbleAssetSize = 128;

struct supportPinataAvatarHarvest_s {
  supportPinataAvatarPosWobble_s wobbleData;           // +0x000
  char wobbleAsset[kHarvestWobbleAssetSize];           // +0x0BC the wobble's asset name
  supportPinataAvatarPosMove_s moveData;               // +0x13C
  int32_t mode;                                        // +0x15C
  float failTimer;                                     // +0x160
};

// The harvest modes.
inline constexpr int32_t kHarvestModeShaking = 1;
inline constexpr int32_t kHarvestModeMoving = 2;
inline constexpr int32_t kHarvestModeLanded = 3;

// supportPinataAvatarProducePt_s (12 bytes, supportPinataAvatarProducePt_Serialise): one locator of a produce point:
// the item on it, the patch up task waiting for a restored item, and the locator.
struct supportPinataAvatarProducePt_s {
  Ptr<avatar::avatarInst_s> avatar;            // +0x00 the item, null for an empty slot
  Ptr<game::gameIdPatchupTask_s> task;         // +0x04
  Ptr<const db::dbLocatorUnit_s> locator;      // +0x08
};

// supportPinataAvatarProducePoint_s (520 bytes and 12 a locator, supportPinataAvatarProducePointAlloc): the produce
// points of a producer: the locators its produce grows at, the delay between items, pausing, and the bundles of the
// produce. The points follow the struct, locatorCount of them.
struct supportPinataAvatarProducePoint_s {
  Ptr<avatar::avatarInst_s> avatar;                     // +0x000 the producer
  float growthDuration;                                 // +0x004
  float delayDuration;                                  // +0x008 the delay between two items
  int32_t tag;                                          // +0x00C supportPinataTag_e of the produce
  uint32_t selfProduce;                                 // +0x010 the point makes items on its own
  uint32_t shouldFinish;                                // +0x014
  int32_t activeCount;                                  // +0x018 the items on the point
  int32_t locatorCount;                                 // +0x01C
  float delayTimer;                                     // +0x020
  int32_t pausedRefCount;                               // +0x024
  uint32_t useAvatarAttach;                             // +0x028 items attach to the producer's locator
  int32_t uid;                                          // +0x02C
  pinataavatar::pinataavatarLoadUnit_u bundles;         // +0x030 the produce's bundles
  supportPinataAvatarProducePt_s points[1];             // +0x208 locatorCount of them
};

// The bytes a produce point of `count` locators takes.
inline uint32_t ProducePointSize(int32_t count) {
  return static_cast<uint32_t>(offsetof(supportPinataAvatarProducePoint_s, points) + static_cast<uint32_t>(count) * sizeof(supportPinataAvatarProducePt_s));
}

// One item of a produce point state: its game id and its slot (10 bytes).
struct supportPinataAvatarProducePointStateItem_s {
  obj::gameIdComplete_s id;  // +0x00
  uint8_t slot;              // +0x06
  uint8_t unknown_07[3];     // +0x07
};

// supportPinataAvatarProducePointState_s: a produce point as supportPinataAvatarProducePointStateDump saves it: the
// producer's id, its timers and counts, and the item of each locator.
struct supportPinataAvatarProducePointState_s {
  obj::gameIdComplete_s gameId;                          // +0x00
  uint8_t unknown_06[2];                                 // +0x06
  float delayDuration;                                   // +0x08
  int32_t tag;                                           // +0x0C
  uint32_t selfProduce;                                  // +0x10
  int32_t activeCount;                                   // +0x14
  float delayTimer;                                      // +0x18
  int32_t pausedRefCount;                                // +0x1C
  supportPinataAvatarProducePointStateItem_s items[1];   // +0x20 a locator each
};

// support_pinata_avatar_path.cpp: the can be placed message (479, 40 bytes) as supportPinataAvatarPathHandleCanBePlacedMsg
// reads it. Its last words are the list the avatars blocking the guard volumes are added to and the list of avatars to
// ignore (the same layout as support_pinata_msg_types.h's supportPinataMsgCanBePlaced_s).
struct supportPinataAvatarCanBePlacedMsg_s {
  obj::objMsg_s head;                // +0x00
  uint32_t refused;                  // +0x04 set to 1 when the avatar cannot be placed
  uint32_t placeable;                // +0x08
  uint32_t first;                    // +0x0C
  uint32_t second;                   // +0x10
  Ptr<void> item;                    // +0x14
  uint32_t a;                        // +0x18
  Ptr<ds::dsList2_s> blockers;       // +0x1C
  Ptr<const ds::dsList2_s> ignore;   // +0x20 a list of avatars, or null
  uint32_t d;                        // +0x24
};

// supportPinataAvatarSeedLaunchData_s (36 bytes, supportPinataAvatarSeedLaunchData_Serialise): how a seed is launched.
struct supportPinataAvatarSeedLaunchData_s {
  float seedMaxLaunchYaw;       // +0x00
  float seedExclusionRadius;    // +0x04
  float parentExclusionRadius;  // +0x08
  ml::mlVec parentWp;           // +0x0C
  ml::mlVec dir;                // +0x18
};

// supportPinataAvatarSquashCore_s (12 bytes): the scale a squash phase's spline is multiplied by and its duration.
struct supportPinataAvatarSquashCore_s {
  float scale;       // +0x00
  float duration;    // +0x04
  float unknown_08;  // +0x08
};

// The control points of the squash phases.
inline constexpr uint32_t kSquashIntoCorePoints = 4;
inline constexpr uint32_t kSquashLoopCorePoints = 1;
inline constexpr uint32_t kSquashOutOfCorePoints = 60;
inline constexpr uint32_t kSquashFxNameSize = 128;

// The squash effect's asset record (424 bytes, copied into supportPinataAvatarSquashScaleEffect_s): the three phases'
// control points and cores, and the effect the squash starts with. A native loader fills it from the installed asset.
struct supportPinataAvatarSquashAsset_s {
  float intoCorePoints[kSquashIntoCorePoints];       // +0x000
  supportPinataAvatarSquashCore_s intoCore;          // +0x010
  float loopCorePoints[kSquashLoopCorePoints];       // +0x01C
  supportPinataAvatarSquashCore_s loopCore;          // +0x020
  float outOfCorePoints[kSquashOutOfCorePoints];     // +0x02C
  supportPinataAvatarSquashCore_s outOfCore;         // +0x11C
  char fxName[kSquashFxNameSize];                    // +0x128 the effect played as the squash starts
};

// supportPinataAvatarSquashScaleEffect_s (484 bytes, supportPinataAvatarSquashScaleEffect_Serialise): the squash of an
// avatar something heavy lands on: its asset, the avatar on it, the current phase (its spline and core), the mode
// (kSquashMode*), the phase timer, the original and squashed scales and the callouts of the loop and out of core
// phases.
struct supportPinataAvatarSquashScaleEffect_s {
  supportPinataAvatarSquashAsset_s asset;            // +0x000
  Ptr<avatar::avatarInst_s> squashingAvatar;         // +0x1A8
  Ptr<const float> scaleYControlPoints;              // +0x1AC
  int32_t numScaleYControlPoints;                    // +0x1B0
  Ptr<const supportPinataAvatarSquashCore_s> core;   // +0x1B4
  int32_t mode;                                      // +0x1B8
  float timer;                                       // +0x1BC
  ml::mlVec originalScaleVec;                        // +0x1C0
  ml::mlVec squashedScaleVec;                        // +0x1CC
  int32_t loopCallout;                               // +0x1D8
  int32_t outCallout;                                // +0x1DC
  Ptr<game::gameIdPatchupTask_s> patchupTask;       // +0x1E0 the owner's wait for an object, cancelled as it goes; cleared as the squash starts
};

// The squash modes.
inline constexpr int32_t kSquashModeStart = 1;
inline constexpr int32_t kSquashModeIntoCore = 2;
inline constexpr int32_t kSquashModeLoopCore = 3;
inline constexpr int32_t kSquashModeOutOfCore = 4;
inline constexpr int32_t kSquashModeDone = 5;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataAvatarEatData_s) == 36 && offsetof(supportPinataAvatarEatData_s, timer) == 24);
static_assert(sizeof(supportPinataAvatarExplodeSpinBitData_s) == 36);
static_assert(sizeof(supportPinataAvatarExplodeReform_s) == 112 && offsetof(supportPinataAvatarExplodeReform_s, spinCentre) == 68);
static_assert(sizeof(supportPinataAvatarPosWobble_s) == 188 && sizeof(supportPinataAvatarPosMove_s) == 32);
static_assert(sizeof(supportPinataAvatarHarvest_s) == 356 && offsetof(supportPinataAvatarHarvest_s, moveData) == 316);
static_assert(sizeof(supportPinataAvatarProducePt_s) == 12 && offsetof(supportPinataAvatarProducePoint_s, points) == 520);
static_assert(sizeof(supportPinataAvatarProducePointStateItem_s) == 10 && offsetof(supportPinataAvatarProducePointState_s, items) == 32);
static_assert(sizeof(supportPinataAvatarCanBePlacedMsg_s) == 40 && offsetof(supportPinataAvatarCanBePlacedMsg_s, blockers) == 28);
static_assert(sizeof(supportPinataAvatarSeedLaunchData_s) == 36);
static_assert(sizeof(supportPinataAvatarSquashAsset_s) == 424 && sizeof(supportPinataAvatarSquashScaleEffect_s) == 484);
#endif

}  // namespace detip::native::support
