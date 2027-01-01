#pragma once

// entity_scenecontrol_pinata_statusbar, native: the pinata status bar scene controller's instance (480 bytes on the
// guest) and parameters (464 bytes), and the create message parameters of the store's net sync, whose functions stage
// 1 keeps in the status bar's file.

#include <cstddef>
#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_pending.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

// The bytes of the status bar's text.
inline constexpr uint32_t kStatusBarTextSize = 256;

// entitySceneControlPinataStatusBarInst_s: the box's title address, the text shown and how it shows.
struct entitySceneControlPinataStatusBarInst_s {
  scene::sceneControlObjInst_s base;
  platform::online::XnAddr_s titleAddress;  // +0xA0
  char visibleString[kStatusBarTextSize];   // +0xC4
  int32_t mode;                             // +0x1C4
  float fadeIn;                             // +0x1C8
  float wait;                               // +0x1CC
  float fadeOut;                            // +0x1D0
  ml::mlColour_s colour;                    // +0x1D4
  ml::mlColour_s dropShadowColour;          // +0x1D8
  uint8_t unknown_1DC[4];
};

// entitySceneControlPinataStatusBarParams_s: the text a new bar shows.
struct entitySceneControlPinataStatusBarParams_s {
  scene::sceneControlObjParams_s base;
  char text[kStatusBarTextSize];  // +0xD0
};

// The store's create message parameters (120 bytes, entitySceneControlPinataStoreNetSyncGetCreateParamsSize): the
// scene controller's, then the tags of the store's items and their count.
inline constexpr uint32_t kStoreNetSyncTags = 16;
struct entitySceneControlPinataStoreNetSyncCreateParams_s {
  scene::sceneControlNetSyncCreateParams_s base;
  uint32_t tags[kStoreNetSyncTags];  // +0x30
  uint32_t count;                    // +0x70
  uint8_t unknown_74[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataStatusBarInst_s) == 480 && offsetof(entitySceneControlPinataStatusBarInst_s, visibleString) == 0xC4 && offsetof(entitySceneControlPinataStatusBarInst_s, colour) == 0x1D4);
static_assert(sizeof(entitySceneControlPinataStatusBarParams_s) == 464);
static_assert(sizeof(entitySceneControlPinataStoreNetSyncCreateParams_s) == 120 && offsetof(entitySceneControlPinataStoreNetSyncCreateParams_s, count) == 112);
#endif

}  // namespace detip::native::entity::scenecontrol
