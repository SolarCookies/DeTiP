#pragma once

// entity_scenecontrol_fx, native: the fx scene controller's instance (576 bytes on the guest, its getSize) and
// parameters (304 bytes): up to eight points around a position, each cycling a pair of effects on and off.

#include <cstddef>
#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

// The points an fx controller has room for.
inline constexpr uint32_t kFxUnits = 8;
inline constexpr uint32_t kFxUnitEffects = 2;

// entitySceneControlFxUnit_s: one point that cycles its effects on and off (40 bytes).
struct entitySceneControlFxUnit_s {
  ml::mlVec pos;
  ml::mlRot_s pyr;
  uint32_t isOn;                     // +0x18 nonzero while its effects run
  float timer;                       // +0x1C seconds until it switches
  int32_t handles[kFxUnitEffects];   // +0x20 the scene emitters, -1 for none
};

// entitySceneControlFxInst_s: the fx controller after the scene controller.
struct entitySceneControlFxInst_s {
  scene::sceneControlObjInst_s base;
  float scale;                                // +0xA0
  uint8_t unknown_A4[4];
  uint8_t aidOn[obj::kAidSize];               // +0xA8 assetId_s, the first effect
  uint8_t aidOff[obj::kAidSize];              // +0xB0 assetId_s, the second effect
  float radius;                               // +0xB8 points start this far around pos, at random
  int32_t points;                             // +0xBC how many units are used
  ml::mlVec offset;                           // +0xC0 added to the second effect's position
  float onCycleMin;                           // +0xCC seconds
  float onCycleMax;
  float offCycleMin;
  float offCycleMax;
  float releaseRateMin;                       // +0xDC
  float releaseRateMax;
  float preTickTime;                          // +0xE4
  entitySceneControlFxUnit_s units[kFxUnits];  // +0xE8
  ml::mlVec pos;                              // +0x228
  ml::mlRot_s pyr;                            // +0x234
};

// entitySceneControlFxParams_s: the scene controller's parameters and the fx settings.
struct entitySceneControlFxParams_s {
  scene::sceneControlObjParams_s base;
  ml::mlVec pos;                   // +0xD0
  ml::mlRot_s pyr;                 // +0xDC
  float scale;                     // +0xE8
  float radius;                    // +0xEC
  int32_t points;                  // +0xF0
  uint8_t unknown_F4[4];
  uint8_t aidOn[obj::kAidSize];    // +0xF8
  uint8_t aidOff[obj::kAidSize];   // +0x100
  ml::mlVec offset;                // +0x108
  float onCycleMin;                // +0x114
  float onCycleMax;
  float offCycleMin;
  float offCycleMax;
  float releaseRateMin;            // +0x124
  float releaseRateMax;
  float preTickTime;               // +0x12C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlFxUnit_s) == 40 && offsetof(entitySceneControlFxUnit_s, handles) == 0x20);
static_assert(sizeof(entitySceneControlFxInst_s) == 0x240 && offsetof(entitySceneControlFxInst_s, units) == 0xE8 && offsetof(entitySceneControlFxInst_s, pos) == 0x228);
static_assert(sizeof(entitySceneControlFxParams_s) == 304 && offsetof(entitySceneControlFxParams_s, aidOn) == 0xF8 && offsetof(entitySceneControlFxParams_s, preTickTime) == 0x12C);
#endif

}  // namespace detip::native::entity::scenecontrol
