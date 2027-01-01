#pragma once

// entity_scenecontrol_pinata_introvideo, native: the pinata intro video scene controller's instance (840 bytes on the
// guest, its getSize) and parameters (608 bytes): the intro played as a cutscene or a video before the scene after it.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cam/cam_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::cutscene {

struct cutsceneStackNode_s;     // a playing cutscene (stage 1 game/cutscene)
struct cutsceneMainWorkspace_s;  // a scene's cutscenes (+3144 of the scene)

}  // namespace detip::native::cutscene

namespace detip::native::movie {

struct moviePlayerWmv_s;  // a video player (stage 1 game/movie)

}  // namespace detip::native::movie

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::entity::scenecontrol {

// The bytes of an aid string the intro keeps.
inline constexpr uint32_t kIntroVideoAidSize = 128;

// entitySceneControlPinataIntroVideoInst_s: the intro after the scene controller.
struct entitySceneControlPinataIntroVideoInst_s {
  scene::sceneControlObjInst_s base;
  int32_t isCutscene;                                  // +0xA0 the intro is a cutscene, not a video
  int32_t started;                                     // +0xA4
  char script[kIntroVideoAidSize];                     // +0xA8 the script the parameters name
  uint8_t unknown_128[128];
  Ptr<movie::moviePlayerWmv_s> player;                 // +0x1A8 the video player
  int32_t loadingNext;                                 // +0x1AC the next script is on its way
  Ptr<pad::padInfo_s> pad;                             // +0x1B0
  int32_t frameReady;                                  // +0x1B4
  char aid[kIntroVideoAidSize];                        // +0x1B8 the video or cutscene's asset id
  Ptr<cutscene::cutsceneStackNode_s> cutscene;         // +0x238
  Ptr<cutscene::cutsceneMainWorkspace_s> cutsceneData;  // +0x23C
  cam::camVirt_s cam;                                  // +0x240 "Orson Intro-Video-Cam"
  uint8_t unknown_2B8[4];
  int32_t skipScene;                                   // +0x2BC the app scene id a skip goes to
  uint8_t unknown_2C0[128];
  int32_t nextScene;                                   // +0x340 the app scene id after the intro
  uint8_t unknown_344[4];
};

// entitySceneControlPinataIntroVideoParams_s: the scene controller's parameters and the intro's settings.
struct entitySceneControlPinataIntroVideoParams_s {
  scene::sceneControlObjParams_s base;
  int32_t isCutscene;                   // +0xD0
  char videos[kIntroVideoAidSize];      // +0xD4 the pattern of the videos to pick from
  char pushAid[kIntroVideoAidSize];     // +0x154 an app scene to push
  int32_t pushNextScene;                // +0x1D4 its next scene
  char script[kIntroVideoAidSize];      // +0x1D8 the script, also an app scene to push
  int32_t nextScene;                    // +0x258
  int32_t skipScene;                    // +0x25C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataIntroVideoInst_s) == 840 && offsetof(entitySceneControlPinataIntroVideoInst_s, player) == 424 && offsetof(entitySceneControlPinataIntroVideoInst_s, aid) == 440);
static_assert(offsetof(entitySceneControlPinataIntroVideoInst_s, cam) == 576 && offsetof(entitySceneControlPinataIntroVideoInst_s, skipScene) == 700 && offsetof(entitySceneControlPinataIntroVideoInst_s, nextScene) == 832);
static_assert(sizeof(entitySceneControlPinataIntroVideoParams_s) == 608 && offsetof(entitySceneControlPinataIntroVideoParams_s, pushNextScene) == 468 && offsetof(entitySceneControlPinataIntroVideoParams_s, skipScene) == 604);
#endif

}  // namespace detip::native::entity::scenecontrol
