#pragma once

// entity_scenecontrol_pinata_generator2, native: the pinata generator scene controller's instance (168 bytes on the
// guest, as its serialiser gives it) and parameters (920 bytes): the garden's visitor generator and the settings it is
// made from.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/generator2/generator2_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataGenerator2Inst_s: the generator after the scene controller.
struct entitySceneControlPinataGenerator2Inst_s {
  scene::sceneControlObjInst_s base;
  Ptr<generator2::generator2Generator_s> generator;  // +0xA0
  float unlockTimer;                                 // +0xA4 seconds to the next look at the unlocks
};

// entitySceneControlPinataGenerator2Params_s: the scene controller's parameters and what generator2GeneratorCreate
// builds the generator from.
struct entitySceneControlPinataGenerator2Params_s {
  scene::sceneControlObjParams_s base;
  generator2::generator2GeneratorSettings_s settings;     // +0xD0
  generator2::generator2SlotSettings_s slotSettings;      // +0xF8
  generator2::generator2Peek_s peekSettings;              // +0x240
  generator2::generator2HistorySettings_s historySettings;  // +0x26C
  generator2::generator2VisitSettings_s visitSettings;    // +0x280
  uint8_t unknown_298[256];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataGenerator2Inst_s) == 168);
static_assert(sizeof(entitySceneControlPinataGenerator2Params_s) == 920 && offsetof(entitySceneControlPinataGenerator2Params_s, slotSettings) == 248 && offsetof(entitySceneControlPinataGenerator2Params_s, peekSettings) == 576);
static_assert(offsetof(entitySceneControlPinataGenerator2Params_s, historySettings) == 620 && offsetof(entitySceneControlPinataGenerator2Params_s, visitSettings) == 640);
#endif

}  // namespace detip::native::entity::scenecontrol
