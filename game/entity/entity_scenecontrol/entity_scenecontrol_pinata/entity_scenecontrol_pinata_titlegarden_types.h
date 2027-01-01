#pragma once

// entity_scenecontrol_pinata_titlegarden, native: the title screen's garden controller (2304 bytes on the guest, its
// parameters 280). A main pinata stands in it, and four slots bring random unlocked pinatas in and out. Field names
// are proposed from what stage 1's offsets do.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/entity/entity_load_unit_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity::scenecontrol {

// The bundles' load unit a controller holds in place in the guest's 472 bytes (game/entity/entity_load_unit_types.h).
using entitySceneControlPinataLoadUnit_u = entityLoadUnit_u;

// A slot's states.
inline constexpr uint32_t kTitleSlotEmpty = 0;
inline constexpr uint32_t kTitleSlotLoading = 1;
inline constexpr uint32_t kTitleSlotMade = 2;          // made and hidden, until message 253 shows it
inline constexpr uint32_t kTitleSlotShowing = 3;
inline constexpr uint32_t kTitleSlotIdle = 4;
inline constexpr uint32_t kTitleSlotWandering = 5;
inline constexpr uint32_t kTitleSlotPerching = 6;
inline constexpr uint32_t kTitleSlotWaving = 7;
inline constexpr uint32_t kTitleSlotGoingToCursor = 8;
inline constexpr uint32_t kTitleSlotCheering = 9;
inline constexpr uint32_t kTitleSlotClimbing = 10;
inline constexpr uint32_t kTitleSlotLeaving = 11;

// One of the title garden's four animal slots (512 bytes on the guest).
struct entitySceneControlPinataTitleGardenSlot_s {
  uint32_t state;                               // +0x000 kTitleSlot*
  Ptr<avatar::avatarInst_s> animal;             // +0x004
  float leaveTime;                              // +0x008
  float waveTime;                               // +0x00C
  float climbTime;                              // +0x010
  float perchTime;                              // +0x014
  float cursorTime;                             // +0x018
  int32_t tag;                                  // +0x01C
  entitySceneControlPinataLoadUnit_u loadUnit;  // +0x020 the load unit of its bundles
  uint32_t leaveNow;                            // +0x1F8 nonzero: leave at the next idle tick (the frontend sets it)
  uint8_t unknown_1FC[4];                       // +0x1FC
};

// A range of whole seconds (low, high).
struct entitySceneControlPinataTitleGardenRange_s {
  float low;
  float high;
};

// The title garden's tuning, copied from its parameters (14 floats).
struct entitySceneControlPinataTitleGardenTuning_s {
  entitySceneControlPinataTitleGardenRange_s leave;   // +0x00
  entitySceneControlPinataTitleGardenRange_s cursor;  // +0x08
  float cursorDelay;                                  // +0x10 how long the cursor must rest on an avatar
  entitySceneControlPinataTitleGardenRange_s wave;    // +0x14
  entitySceneControlPinataTitleGardenRange_s climb;   // +0x1C
  entitySceneControlPinataTitleGardenRange_s perch;   // +0x24
  ml::mlVec spawnPos;                                 // +0x2C the main pinata's position
};

// entitySceneControlPinataTitleGardenParams_s: what the title garden is made from (280 bytes on the guest).
struct entitySceneControlPinataTitleGardenParams_s {
  scene::sceneControlObjParams_s base;                  // +0x000
  entitySceneControlPinataTitleGardenTuning_s tuning;   // +0x0D0
  float spawnAnglesDegrees[3];                          // +0x108 the main pinata's angles, in degrees
  float spawnScale;                                     // +0x114
};

inline constexpr uint32_t kTitleGardenSlots = 4;

// entitySceneControlPinataTitleGardenInst_s: the title garden controller.
struct entitySceneControlPinataTitleGardenInst_s {
  scene::sceneControlObjInst_s base;                                    // +0x000
  Ptr<avatar::avatarInst_s> mainAvatar;                                 // +0x0A0 the title garden's main pinata
  uint8_t unknown_0A4[4];                                               // +0x0A4
  entitySceneControlPinataTitleGardenSlot_s slots[kTitleGardenSlots];  // +0x0A8
  float startDelay;                                                     // +0x8A8 seconds before the slots start
  Ptr<avatar::avatarInst_s> cursorTarget;                               // +0x8AC the avatar the cursor points at
  float cursorTimer;                                                    // +0x8B0 how long it must point there still
  uint32_t cursorHold;                                                  // +0x8B4 nonzero: the animals leave the cursor alone
  entitySceneControlPinataTitleGardenTuning_s tuning;                   // +0x8B8
  float spawnScale;                                                     // +0x8F0
  float spawnAngles[3];                                                 // +0x8F4 radians
};

// The messages the title garden reads with an avatar: 160 (an avatar removed) and 253 (an animal to show).
struct entitySceneControlPinataTitleGardenMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataTitleGardenSlot_s) == 512 && offsetof(entitySceneControlPinataTitleGardenSlot_s, loadUnit) == 0x20 && offsetof(entitySceneControlPinataTitleGardenSlot_s, leaveNow) == 0x1F8);
static_assert(sizeof(entitySceneControlPinataTitleGardenParams_s) == 280 && offsetof(entitySceneControlPinataTitleGardenParams_s, tuning) == 208 && offsetof(entitySceneControlPinataTitleGardenParams_s, spawnScale) == 276);
static_assert(sizeof(entitySceneControlPinataTitleGardenInst_s) == 2304 && offsetof(entitySceneControlPinataTitleGardenInst_s, slots) == 168 && offsetof(entitySceneControlPinataTitleGardenInst_s, startDelay) == 2216);
static_assert(offsetof(entitySceneControlPinataTitleGardenInst_s, cursorHold) == 2228 && offsetof(entitySceneControlPinataTitleGardenInst_s, tuning) == 2232 && offsetof(entitySceneControlPinataTitleGardenInst_s, spawnScale) == 2288);
#endif
static_assert(sizeof(entitySceneControlPinataTitleGardenTuning_s) == 56);

}  // namespace detip::native::entity::scenecontrol
