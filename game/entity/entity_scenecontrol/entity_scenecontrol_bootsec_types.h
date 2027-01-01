#pragma once

// entity_scenecontrol_bootsec, native: the boot sector scene controller's instance (816 bytes on the guest, as its
// serialiser gives it) and parameters (848 bytes): the secret button combination that opens a menu of four boot scenes.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cam/cam_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::entity::scenecontrol {

// The boot scenes and the bytes of each one's aid string.
inline constexpr uint32_t kBootSecScenes = 4;
inline constexpr uint32_t kBootSecSceneSize = 128;

// A boot scene's aid string, saved as a member structure of node 1001 holding one string ("text").
struct entitySceneControlBootSecScene_s {
  char text[kBootSecSceneSize];
};

// entitySceneControlBootSecInst_s.mode.
inline constexpr int32_t kBootSecModeWait = 0;      // the player has until the timer runs out to start the combination
inline constexpr int32_t kBootSecModeCombo = 1;     // entering the combination
inline constexpr int32_t kBootSecModeSelect = 2;    // picking one of the 4 boot scenes with the pad
inline constexpr int32_t kBootSecModeFailed = 3;
inline constexpr int32_t kBootSecModeTimedOut = 4;
inline constexpr int32_t kBootSecModeLoad = 5;

// entitySceneControlBootSecInst_s: the boot sector after the scene controller.
struct entitySceneControlBootSecInst_s {
  scene::sceneControlObjInst_s base;
  float waitTimer;                                                   // +0xA0 seconds left to start the combination
  int32_t arrayIndex;                                                // +0xA4 how far into the combination the player is
  Ptr<pad::padInfo_s> pad;                                           // +0xA8
  cam::camVirt_s camera;                                             // +0xAC
  int32_t mode;                                                      // +0x124
  int32_t selected;                                                  // +0x128 the boot scene picked, -1 for none
  entitySceneControlBootSecScene_s bootToScene[kBootSecScenes];      // +0x12C
  Ptr<void> logoTexture;                                             // +0x32C the logo texture's asset data, or null
};

// entitySceneControlBootSecParams_s: the scene controller's parameters, the boot scenes and the logo texture.
struct entitySceneControlBootSecParams_s {
  scene::sceneControlObjParams_s base;
  char bootToScene[kBootSecScenes][kBootSecSceneSize];  // +0xD0
  char logoTexture[128];                                // +0x2D0 an aid string
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlBootSecInst_s) == 816 && offsetof(entitySceneControlBootSecInst_s, camera) == 0xAC && offsetof(entitySceneControlBootSecInst_s, mode) == 0x124);
static_assert(offsetof(entitySceneControlBootSecInst_s, bootToScene) == 0x12C && offsetof(entitySceneControlBootSecInst_s, logoTexture) == 0x32C);
static_assert(sizeof(entitySceneControlBootSecParams_s) == 848 && offsetof(entitySceneControlBootSecParams_s, logoTexture) == 0x2D0);
#endif

}  // namespace detip::native::entity::scenecontrol
