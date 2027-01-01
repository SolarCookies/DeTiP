#pragma once

// entity_scenecontrol_test_pinata_actorpadcontrol, native: the test pad control scene controller's instance (184 bytes
// on the guest, its getSize) and parameters (216 bytes): an animal steered with the pad, for testing; and the debug
// settings it reads.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlTestPinataActorPadControlInst_s: the pad control after the scene controller.
struct entitySceneControlTestPinataActorPadControlInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<avatar::avatarInst_s> avatar;    // +0xA0 the animal under pad control
  Ptr<avatar::avatarInst_s> wanted;    // +0xA4 an animal to take control of on the next tick
  uint8_t unknown_A8[4];
  Ptr<avatar::avatarInst_s> released;  // +0xAC an animal to free on the next tick
  Ptr<avatar::avatarInst_s> spawned;   // +0xB0 an avatar to remove on the next tick
  uint8_t unknown_B4[4];
};

// entitySceneControlTestPinataActorPadControlParams_s: the scene controller's parameters and the animal to control.
struct entitySceneControlTestPinataActorPadControlParams_s {
  scene::sceneControlObjParams_s base;
  Ptr<avatar::avatarInst_s> animal;  // +0xD0
  uint8_t unknown_D4[4];
};

// The pad control's debug settings (the guest's block at 0x83A58F24, 36 bytes; names proposed).
struct entitySceneControlTestPinataActorPadControlSettings_s {
  int32_t unknown_00;    // 119, then 90, when a pad control is made
  uint8_t unknown_04[12];
  uint32_t noDeflection;  // +16 the debug switch that turns the animal's deflection off
  int32_t unknown_14;     // +20 1 when a pad control is made
  float speed;            // +24 the animal's speed
  int32_t unknown_1C;     // +28
  float unknown_20;       // +32
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlTestPinataActorPadControlInst_s) == 184 && offsetof(entitySceneControlTestPinataActorPadControlInst_s, released) == 172);
static_assert(sizeof(entitySceneControlTestPinataActorPadControlParams_s) == 216);
#endif
static_assert(sizeof(entitySceneControlTestPinataActorPadControlSettings_s) == 36 && offsetof(entitySceneControlTestPinataActorPadControlSettings_s, speed) == 24);

}  // namespace detip::native::entity::scenecontrol
