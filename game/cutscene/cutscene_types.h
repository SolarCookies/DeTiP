#pragma once

// cutscene, native: the cutscene player's structures (stage 1 game/cutscene/cutscene_types.h) on host data: a scene's
// cutscene workspace and its stack of playing cutscenes, their objects, and the events a cutscene's lists hold. Names
// follow the beta PDB; offsets are the retail build's.
//
// The event records come from the cutscene event assets (aid_cutsceneevents_*, the installer's
// content/cutsceneevents/<name>.json, docs/native_install.md 10.4): the cutsceneevents loader gives a list as its
// records (cutsceneEvent_s) in one block, the end event last, and a list steps from one record to the next.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cam/cam_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbCutscene_s;

}  // namespace detip::native::db

namespace detip::native::gl {

struct glModelTexOverride_s;

}  // namespace detip::native::gl

namespace detip::native::cutscene {

// cutsceneEvent_Common_Structure_s: what every event starts with (12 bytes).
struct cutsceneEvent_Common_Structure_s {
  float startSeconds;  // +0x00
  float endSeconds;    // +0x04 0 for an event that happens at an instant
  uint16_t eventId;    // +0x08 0 ends a list
  uint8_t pad_0A[2];   // +0x0A
};

// cutsceneEventsNode_s: the sounds a cutscene's events keep playing (meAllocInst, cutsceneEventsFlush; 20 bytes).
struct cutsceneEventsNode_s {
  uint32_t loopSfx[3];     // +0x00 the cue of each looping channel
  uint32_t streamLooping;  // +0x0C
  uint32_t streamOneShot;  // +0x10
};

// cutsceneObj_s: one object a cutscene plays (0x78 bytes).
struct cutsceneObj_s {
  Ptr<avatar::avatarInst_s> avInst;                // +0x00
  Ptr<cutsceneEvent_Common_Structure_s> eventUnit;  // +0x04 its own event list
  uint32_t isActive;                               // +0x08
  uint32_t animOverride;                           // +0x0C its animation is not the cutscene's
  uint32_t isInScene;                              // +0x10 the avatar stays in the scene's avatar list
  uint32_t draw;                                   // +0x14
  ml::mlVec pos;                                   // +0x18 where the animation put the avatar at the start
  uint32_t avatarOverride;                         // +0x24 the object is the avatar the cutscene was started for
  ml::mlVec initWp;                                // +0x28
  ml::mlVec initScale;                             // +0x34
  ml::mlRot_s initPyr;                             // +0x40
  ml::mlVec initOffset;                            // +0x4C the override avatar's offset from where it stood
  uint32_t hasAnimData;                            // +0x58 animData: what a save keeps of the object's animation
  float cyclePos;                                  // +0x5C
  float tweenDuration;                             // +0x60
  int32_t pauseCount;                              // +0x64
  float lastCycle;                                 // +0x68
  float tweenTime;                                 // +0x6C
  float updateSecs;                                // +0x70
  uint32_t updateCount;                            // +0x74
};

struct cutsceneMainWorkspace_s;
struct cutsceneStackNode_s;

// The callback a paused cutscene runs once nothing holds the pause (cutInst, data, 0).
using cutscenePauseCallback = void (*)(cutsceneStackNode_s* cutInst, void* data, uint32_t unused);

// The callback the callback event (20) runs (cutInst, data, the event's value). Nothing sets one.
using cutsceneEventCallback = void (*)(cutsceneStackNode_s* cutInst, void* data, uint32_t value);

// cutsceneStackNode_s: a playing cutscene (0xC0 bytes; meAllocInst allocates and fills it).
struct cutsceneStackNode_s {
  Ptr<cutsceneMainWorkspace_s> ws;                        // +0x00
  ml::mlVec wp;                                           // +0x04
  ml::mlVec scale;                                        // +0x10 all three the cutscene's scale
  ml::mlRot_s pyr;                                        // +0x1C
  Ptr<cutsceneEvent_Common_Structure_s> cameraEventList;  // +0x28 the cutscene's own event list
  int32_t activeCamera;                                   // +0x2C
  float localTimer;                                       // +0x30
  float localTimerPrevious;                               // +0x34
  float duration;                                         // +0x38
  float updateTime;                                       // +0x3C the last tick's time step
  Ptr<db::dbCutscene_s> cutscene;                         // +0x40 the cutscene asset
  int32_t numObjects;                                     // +0x44
  Ptr<cutsceneObj_s> objects;                             // +0x48 [numObjects]
  Ptr<avatar::avatarInst_s> backgroundObject;             // +0x4C
  int32_t backgroundIndex;                                // +0x50 the object the background plays
  cutsceneEventsNode_s eventsNode;                        // +0x54
  Fn<cutsceneEventCallback> eventCallback;                // +0x68 the callback event's
  Ptr<void> eventCallbackData;                           // +0x6C
  uint8_t cutsceneAid[8];                                 // +0x70 assetId_s
  int32_t paused;                                         // +0x78 a count of pauses
  uint32_t pauseHold;                                     // +0x7C while set, a paused cutscene resumes by itself
  Fn<cutscenePauseCallback> pauseCallback;                // +0x80 once nothing holds the pause
  Ptr<void> pauseCallbackData;                            // +0x84
  uint32_t flags;                                         // +0x88
  float tweenTime;                                        // +0x8C the camera's blend from where it was, counting down
  float tweenDuration;                                    // +0x90
  ml::mlVec tweenFromPos;                                 // +0x94
  ml::mlQuat tweenFromQuat;                               // +0xA0
  Ptr<gl::glModelTexOverride_s> texOverride;              // +0xB0
  uint32_t isFakeCutscene;                                // +0xB4
  uint32_t useLastTime;                                   // +0xB8 the camera follows localTimerPrevious
  uint8_t unknown_BC[4];                                  // +0xBC
};

// cutsceneMainWorkspace_s: a scene's cutscene player, its stack of playing cutscenes (cutsceneMainKill,
// sceneCutscenePush, sceneCutsceneTick).
inline constexpr int kCutsceneStack = 4;
inline constexpr uint32_t kCutsceneTagSize = 128;
struct cutsceneMainWorkspace_s {
  Ptr<app::appScene_s> scene;                     // +0x000
  char pushTag[kCutsceneTagSize];                 // +0x004 a cutscene to start again each tick ("aid_..."), empty for none
  int32_t pushOption;                             // +0x084 sceneCutscenePush's option for it
  cam::camVirt_s camera;                          // +0x088 the cutscene camera
  uint32_t cameraConnected;                       // +0x100
  float pushedTime;                               // +0x104 the length of the cutscenes started again so far
  float time;                                     // +0x108
  float timePrevious;                             // +0x10C
  int32_t activeScene;                            // +0x110 the top of stack, -1 for none
  Ptr<cutsceneStackNode_s> stack[kCutsceneStack];  // +0x114
  uint32_t killRequest;                           // +0x124 the next tick kills every cutscene
  float cameraOverlayValue;                       // +0x128 the overlay's time
  Ptr<db::dbCutscene_s> cameraOverlay;           // +0x12C the overlay asset: a cutscene, its length and first camera read
  uint32_t lockedPause;                           // +0x130 holds one count of the app's pause disables
};

// The startEndFlag an event handler is called with (meTrue).
inline constexpr int32_t kEventStart = 0;
inline constexpr int32_t kEventEnd = 1;
inline constexpr int32_t kEventDuring = 2;
inline constexpr int32_t kEventStartAndEnd = 3;

// The events the handlers read, by their beta names (proposed where noted). Only the fields the retail handlers touch
// are named; every other byte of the retail lists is zero.

// PlaySfx (1): a one shot sound with no position. pitch (name proposed, after PlaySfx3D's) is not read.
struct cutsceneEvent_PlaySfx_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint32_t cue;                             // +0x0C the cue's hash, 0 for none
  float volume;                             // +0x10
  float pitch;                              // +0x14
};

// SetDepthOfField (38, name proposed): the scene's four depth of field distances at the event's start, named after the
// level script's Set_DepthOfField (sceneDepthOfFieldWorkspace_s params 0, 2, 1 and 3).
struct cutsceneEvent_SetDepthOfField_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  float nearBoundDistance;                  // +0x0C
  float nearFocusDistance;                  // +0x10
  float farBoundDistance;                   // +0x14
  float farFocusDistance;                   // +0x18
  uint8_t pad_1C[4];
};

struct cutsceneEvent_ActivateObject_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint16_t tag;                             // +0x0C read as a short, its low byte used
  uint8_t pad_0E[2];
};

struct cutsceneEvent_OverlayCamera_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t unknown_0C[4];                    // +0x0C
  uint8_t overlayAid[8];                    // +0x10 assetId_s
};

struct cutsceneEvent_SetGrayscaleRemapping_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t tag;                              // +0x0C
  uint8_t pad_0D[3];
  float startValue;                         // +0x10
  float endValue;                           // +0x14
};

struct cutsceneEvent_SetSwitch_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t tag;                              // +0x0C
  uint8_t id;                               // +0x0D
  uint8_t state;                            // +0x0E
  uint8_t pad_0F;
};

struct cutsceneEvent_SetBackgroundSwitch_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t id;                               // +0x0C
  uint8_t state;                            // +0x0D
  uint8_t pad_0E[2];
};

struct cutsceneEvent_Explode_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t tag;                              // +0x0C
  uint8_t pad_0D[3];
  float preStopTimeToFade;                  // +0x10
  float timeFromTopToFade;                  // +0x14
  uint32_t waitUntilLandedToFade;           // +0x18
  ml::mlVec explodeOrigin;                  // +0x1C
};

struct cutsceneEvent_SetDesaturation_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  float initialDesaturateScalar;            // +0x0C
  float initialGainScalar;                  // +0x10
  uint8_t initialRgb[3];                    // +0x14
  uint8_t pad_17;
  float finalDesaturateScalar;              // +0x18
  float finalGainScalar;                    // +0x1C
  uint8_t finalRgb[3];                      // +0x20
  uint8_t pad_23;
  uint32_t fadeOut;                         // +0x24 there and back again, peaking halfway
};

// The retail rumble names its asset by an 8 byte assetId_s at +0x10.
struct cutsceneEvent_InsertRumble_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t tag;                              // +0x0C
  uint8_t pad_0D[3];
  uint8_t rumbleAid[8];                     // +0x10 assetId_s
};

struct cutsceneEvent_InsertCameraShake_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t tag;                              // +0x0C
  uint8_t pad_0D[3];
  uint32_t dir;                             // +0x10
  float power;                              // +0x14
  float decay;                              // +0x18
  uint32_t setSource;                       // +0x1C
  float radiusInner;                        // +0x20
  float radiusOuter;                        // +0x24
  uint32_t adjustForModelScale;             // +0x28
  uint8_t pad_2C[4];
};

struct cutsceneEvent_InsertCameraShakeEnvelope_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t tag;                              // +0x0C
  uint8_t pad_0D[3];
  uint32_t dir;                             // +0x10
  float power;                              // +0x14
  ml::mlEnvelope_s envelope[8];             // +0x18
  uint32_t setSource;                       // +0x58
  float radiusInner;                        // +0x5C
  float radiusOuter;                        // +0x60
  uint32_t adjustForModelScale;             // +0x64
};

struct cutsceneEvent_InsertMotionBlur_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t tag;                              // +0x0C
  uint8_t pad_0D[3];
  float fadeTime;                           // +0x10
  uint32_t switchEnabled;                   // +0x14 whether the model switch below is set while it blurs
  uint8_t switchId;                         // +0x18
  uint8_t switchState;                      // +0x19
  uint8_t pad_1A[6];
};

struct cutsceneEvent_LightDirectional_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t colour[3];                        // +0x0C r g b
  uint8_t pad_0F;
  ml::mlRot_s rotation;                     // +0x10
  uint8_t pad_1C[4];
};

// The ambient light events (5, the models' ambient, and 7, the scene's): the colour.
struct cutsceneEvent_LightColour_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t colour[3];                        // +0x0C r g b
  uint8_t pad_0F;
};

// The scene emitter event (4): an emitter asset run in the scene's effects, on no avatar.
struct cutsceneEvent_SceneEmitter_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t pad_0C[4];
  uint8_t emitterAid[8];                    // +0x10 assetId_s
};

// The one shot stream events (10 sets it, 11 clears it): the stream's cue.
struct cutsceneEvent_StreamOneShot_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint32_t cue;                             // +0x0C
};

struct cutsceneEvent_SetColourDisplacement_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t tag;                              // +0x0C
  uint8_t pad_0D[3];
  uint32_t targetState;                     // +0x10
  float blend;                              // +0x14
  uint32_t enable;                          // +0x18
  uint32_t previousTargetState;             // +0x1C
  uint32_t previousFrameTargetState;        // +0x20
  uint8_t pad_24[4];
};

// The three emitter events share their layout but for the kind of their locator.
struct cutsceneEvent_CreateEmitter_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t tag;                              // +0x0C
  uint8_t pad_0D[3];
  uint8_t emitterAid[8];                    // +0x10 assetId_s
  uint32_t locator;                         // +0x18 a locator id (its first short), a volume mask or a joint id
  uint32_t timed;                           // +0x1C the emitter lives for the event's length, else for good
  float scale;                              // +0x20 times the avatar's scale
  float probability;                        // +0x24 the chance it fires
  uint32_t sfx;                             // +0x28 the avatar's sound channel
  uint32_t sfxCue;                          // +0x2C the sound it plays, 0 for none
};

struct cutsceneEvent_LoopSfx_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  int32_t channel;                          // +0x0C
  uint32_t cue;                             // +0x10
  float volume;                             // +0x14
  float pitch;                              // +0x18
  int32_t tag;                              // +0x1C -1 for a sound that is not placed
};

struct cutsceneEvent_PlaySfx3D_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint32_t cue;                             // +0x0C
  float volume;                             // +0x10
  float pitch;                              // +0x14
  int32_t tag;                              // +0x18 -1 for none
  uint8_t pad_1C[4];
};

struct cutsceneEvent_PlaySfxMultiChannel_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint8_t unknown_0C[4];                    // +0x0C
  uint64_t cues[5];                         // +0x10 each set one is a cue
  uint8_t pad_38[8];
};

struct cutsceneEvent_PlaySfxFootDown_Structure_s {
  cutsceneEvent_Common_Structure_s common;  // +0x00
  uint32_t foot;                            // +0x0C the foot's name, by index
};

// cutsceneEvent_s: one event record: its common part, and its id's structure (the member its eventId names). The records
// of a list follow each other in one block, the end event (eventId 0) last.
struct cutsceneEvent_s {
  union {
    cutsceneEvent_Common_Structure_s common;
    cutsceneEvent_PlaySfx_Structure_s playSfx;
    cutsceneEvent_PlaySfx3D_Structure_s playSfx3D;
    cutsceneEvent_LoopSfx_Structure_s loopSfx;
    cutsceneEvent_CreateEmitter_Structure_s createEmitter;
    cutsceneEvent_InsertRumble_Structure_s insertRumble;
    cutsceneEvent_InsertCameraShake_Structure_s insertCameraShake;
    cutsceneEvent_SetGrayscaleRemapping_Structure_s setGrayscaleRemapping;
    cutsceneEvent_SetColourDisplacement_Structure_s setColourDisplacement;
    cutsceneEvent_InsertCameraShakeEnvelope_Structure_s insertCameraShakeEnvelope;
    cutsceneEvent_SetDepthOfField_Structure_s setDepthOfField;
    cutsceneEvent_SetSwitch_Structure_s setSwitch;
    cutsceneEvent_SetDesaturation_Structure_s setDesaturation;
    cutsceneEvent_SetBackgroundSwitch_Structure_s setBackgroundSwitch;
  };
};

static_assert(sizeof(cutsceneEvent_Common_Structure_s) == 0xC && sizeof(cutsceneEventsNode_s) == 0x14);
static_assert(sizeof(cutsceneEvent_PlaySfx_Structure_s) == 24 && sizeof(cutsceneEvent_SetDepthOfField_Structure_s) == 32);
static_assert(sizeof(cutsceneEvent_SetDesaturation_Structure_s) == 40 && sizeof(cutsceneEvent_InsertRumble_Structure_s) == 24 && sizeof(cutsceneEvent_InsertCameraShake_Structure_s) == 48);
static_assert(sizeof(cutsceneEvent_InsertCameraShakeEnvelope_Structure_s) == 104 && sizeof(cutsceneEvent_InsertMotionBlur_Structure_s) == 32 && sizeof(cutsceneEvent_SetColourDisplacement_Structure_s) == 40);
static_assert(sizeof(cutsceneEvent_CreateEmitter_Structure_s) == 48 && sizeof(cutsceneEvent_LoopSfx_Structure_s) == 32 && sizeof(cutsceneEvent_PlaySfx3D_Structure_s) == 32);
static_assert(sizeof(cutsceneEvent_PlaySfxMultiChannel_Structure_s) == 64 && sizeof(cutsceneEvent_LightDirectional_Structure_s) == 32);

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/cutscene/cutscene_types.h).
static_assert(sizeof(cutsceneObj_s) == 0x78 && sizeof(cutsceneStackNode_s) == 0xC0 && offsetof(cutsceneStackNode_s, eventsNode) == 0x54);
static_assert(offsetof(cutsceneStackNode_s, flags) == 0x88 && offsetof(cutsceneStackNode_s, texOverride) == 0xB0);
static_assert(offsetof(cutsceneMainWorkspace_s, camera) == 0x88 && offsetof(cutsceneMainWorkspace_s, activeScene) == 0x110 && offsetof(cutsceneMainWorkspace_s, lockedPause) == 0x130);
#endif

}  // namespace detip::native::cutscene
