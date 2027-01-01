#pragma once

// ui_xui_ingame_remotecamera, native: the remote camera scenes (stage 1 ui_xui_ingame_remotecamera.cpp and
// ui_xui_ingame_remotecamera/): the base every remote view derives from (IngameRemoteCamera) and the animal, cutscene,
// fight and mate views. The base's table adds seven slots to the scene table for the views' auto and manual cameras.
// Offsets in the comments are the guest's; sizes are asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cam/cam_types.h"
#include "game/entity/entity_body_types.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_game_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::cutscene {
struct cutsceneStackNode_s;       // a playing cutscene (stage 1 game/cutscene)
struct cutsceneMainWorkspace_s;  // a scene's cutscenes (+3144 of the scene)
}  // namespace detip::native::cutscene

namespace detip::native::scene {
struct sceneSfxUnit_s;
}  // namespace detip::native::scene

namespace detip::native::ui {

struct uiIngameRemoteCamera_s;

// ---------------------------------------------------------------------------------------------------------------------
// IngameRemoteCamera (vtbl_IngameRemoteCamera 0x82157E90, 508 bytes)
// ---------------------------------------------------------------------------------------------------------------------

// The slots the base adds after the scene table's (+0x9C to +0xB4): the back press handler (non zero when the view goes
// on by itself; the base's answers 0), a spare slot, the manual view's destroy, and the auto view's init (told whether it
// is the view's first), destroy and update, then the manual view's update. The base fills them with do nothing
// functions; the views set the ones they use.
using uiIngameRemoteCameraAnswerFunc = uint32_t (*)(uiIngameRemoteCamera_s* self);
using uiIngameRemoteCameraVoidFunc = void (*)(uiIngameRemoteCamera_s* self);
using uiIngameRemoteCameraInitViewFunc = void (*)(uiIngameRemoteCamera_s* self, uint32_t first);
using uiIngameRemoteCameraUpdateViewFunc = void (*)(uiIngameRemoteCamera_s* self, float seconds);
struct uiIngameRemoteCameraFuncs_s {
  uiXuiSceneFuncs_s scene;                                        // +0x00
  Fn<uiIngameRemoteCameraAnswerFunc> handleBackPress;             // +0x9C
  Fn<uiIngameRemoteCameraVoidFunc> slotA0;                        // +0xA0
  Fn<uiIngameRemoteCameraVoidFunc> destroyManualCameraView;       // +0xA4
  Fn<uiIngameRemoteCameraInitViewFunc> initAutoCameraView;        // +0xA8
  Fn<uiIngameRemoteCameraVoidFunc> destroyAutoCameraView;         // +0xAC
  Fn<uiIngameRemoteCameraUpdateViewFunc> updateAutoCameraView;    // +0xB0
  Fn<uiIngameRemoteCameraUpdateViewFunc> updateManualCameraView;  // +0xB4
};

// The callback a view tells its caller with as it hides: its context, the result (3 when the view was accepted, else
// 1) and -1. The ui game's init blocks type it as a one argument done function (ui_game_types.h).
using uiIngameRemoteCameraCallback = void (*)(void* context, uint32_t result, uint32_t a);

// The base's init data is uiGameRemoteCameraInit_s (ui_game_types.h): the callback and its context, whether the view
// may be left (the back ability) and whether it may also be accepted (with canLeave, the accept ability).
struct uiIngameRemoteCamera_s {
  uiXuiScenePinata_s scene;
  Fn<uiIngameRemoteCameraCallback> callback;  // +472 told once, as the view hides
  Ptr<void> callbackContext;                  // +476
  uint32_t autoView;                          // +480 the auto view runs, else the manual one
  uint32_t closes;                            // +484 the init data's +20
  uint32_t cleanedUp;                         // +488
  uint32_t accepted;                          // +492 the view ended by the accept button
  uint32_t canLeave;                          // +496 the init data's +16
  uint32_t counted;                           // +500 the view counts in the player's counted views
  Ptr<app::appScene_s> viewScene;             // +504 the views' scene (the garden watched, the mate view's active
                                              // scene); cleared by OnInit
};

// ---------------------------------------------------------------------------------------------------------------------
// IngameRemoteCameraAnimal (vtbl_IngameRemoteCameraAnimal 0x82157B00, scene 32, 524 bytes)
// ---------------------------------------------------------------------------------------------------------------------

// The animal view's init data: the base's, then the animal and whether the camera faces its way when the view ends.
struct uiIngameRemoteCameraAnimalInit_s {
  uiGameRemoteCameraInit_s camera;    // +0x00
  Ptr<avatar::avatarInst_s> animal;   // +0x18
  uint32_t faceOnExit;                // +0x1C
};

struct uiIngameRemoteCameraAnimal_s {
  uiIngameRemoteCamera_s base;        // its viewScene is the animal's garden scene
  Ptr<avatar::avatarInst_s> animal;   // +508
  uint32_t faceOnExit;                // +512
  uint32_t unknown_204;               // +516
  float abilityDelay;                 // +520 seconds before the back and accept abilities come back
};

// ---------------------------------------------------------------------------------------------------------------------
// IngameRemoteCameraCutscene (vtbl_IngameRemoteCameraCutscene 0x82157C20, scene 33, 1480 bytes)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kRemoteCutsceneCast = 5;
inline constexpr uint32_t kRemoteCutsceneCueChars = 128;

// Its init data is uiGameCutsceneCameraInit_s (ui_game_types.h).
struct uiIngameRemoteCameraCutscene_s {
  uiIngameRemoteCamera_s base;
  uint32_t unknown_1FC;                                                 // +508
  uint8_t aid[8];                                                       // +512 the cutscene's asset id
  Ptr<cutscene::cutsceneStackNode_s> inst;                                   // +520 null until the view starts
  Ptr<cutscene::cutsceneMainWorkspace_s> manager;                           // +524 the cutscenes of the scene it plays in
  cam::camVirt_s camera;                                                // +528 the view's own camera
  Ptr<scene::sceneSfxUnit_s> sfxUnit;                                   // +648 the cue's sound unit
  char cue[kRemoteCutsceneCueChars];                                    // +652 an XACT cue name, empty for none
  float cueVolume;                                                      // +780
  uint32_t tagKind;                                                     // +784 the pinata tag held, 1 for none
  int32_t castTag;                                                      // +788 the animals cast in, 1 for none
  entity::entityBodyPinataAnimalDragonTexture_s cast[kRemoteCutsceneCast];  // +792 their texture variants
  uint32_t castCount;                                                   // +1472
  uint32_t marker;                                                      // +1476 the marker of the avatar held, 0 for none
};

// ---------------------------------------------------------------------------------------------------------------------
// IngameRemoteCameraFight (vtbl_IngameRemoteCameraFight 0x82157D20, scene 34, 516 bytes)
// ---------------------------------------------------------------------------------------------------------------------

// Its init data is uiGameFightCameraInit_s (ui_game_types.h).
struct uiIngameRemoteCameraFight_s {
  uiIngameRemoteCamera_s base;           // its viewScene is the fighters' garden scene
  Ptr<avatar::avatarInst_s> fighterA;    // +508 the one followed once there is a winner
  Ptr<avatar::avatarInst_s> fighterB;    // +512
};

// ---------------------------------------------------------------------------------------------------------------------
// IngameRemoteCameraMate (vtbl_IngameRemoteCameraMate 0x82157DD8, scene 35, 620 bytes)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kRemoteMateTransitionChars = 32;

// Its init data is uiGameMateCameraInit_s (ui_game_types.h), whose +0x28 holds the six byte mate id.
struct uiIngameRemoteCameraMate_s {
  uiIngameRemoteCamera_s base;                          // its viewScene is the active scene as the view opened
  Ptr<avatar::avatarInst_s> mateA;                      // +508
  Ptr<avatar::avatarInst_s> mateB;                      // +512
  int32_t tag;                                          // +516
  uint32_t viewing;                                     // +520 the interior is only viewed
  uint32_t alone;                                       // +524
  Ptr<avatar::avatarInst_s> house;                      // +528
  obj::gameIdComplete_s mateId;                         // +532 six bytes
  uint8_t unknown_21A[2];                               // +538
  uint32_t dancing;                                     // +540 the dance runs, its appear transition still to play
  uint32_t startDance;                                  // +544 the loop transition began: the dance is to start
  uint32_t holdsFrontBuffer;                            // +548
  char16_t transition[kRemoteMateTransitionChars];      // +552 the transition playing
  uint32_t loadingCue;                                  // +616 the loading screen music
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiIngameRemoteCameraFuncs_s) == 0xB8);
static_assert(sizeof(uiIngameRemoteCamera_s) == 508 && sizeof(uiIngameRemoteCameraAnimalInit_s) == 32 && sizeof(uiIngameRemoteCameraAnimal_s) == 524);
static_assert(sizeof(uiIngameRemoteCameraCutscene_s) == 1480 && offsetof(uiIngameRemoteCameraCutscene_s, camera) == 528 && offsetof(uiIngameRemoteCameraCutscene_s, cast) == 792);
static_assert(sizeof(uiIngameRemoteCameraFight_s) == 516);
static_assert(sizeof(uiIngameRemoteCameraMate_s) == 620 && offsetof(uiIngameRemoteCameraMate_s, mateId) == 532 && offsetof(uiIngameRemoteCameraMate_s, transition) == 552);
#endif

}  // namespace detip::native::ui
