#pragma once

// entity_scenecontrol_pinata_weathercontroller, native: the pinata weather controller's instance (944 bytes on the
// guest, as its serialiser gives it) and parameters (864 bytes): four weather states, each with four settings, drawn by
// their probabilities as the day goes on; a forced weather and the rainbow; and the weather a client received from the
// host. Its net sync's create message parameters are here too.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::fx {

struct effectPinataRainbow;  // the rainbow effect (game/fx)

}  // namespace detip::native::fx

namespace detip::native::entity::scenecontrol {

inline constexpr uint32_t kWeatherStates = 4;
inline constexpr uint32_t kWeatherSettings = 4;
inline constexpr uint32_t kWeatherTextureAidSize = 128;
inline constexpr int32_t kNoForcedWeather = 4;

// entitySceneControlPinataWeatherControllerSetting_s: a weather setting (32 bytes): its share of 10000, the least and
// most periods it is kept, and the weather it sets.
struct entitySceneControlPinataWeatherControllerSetting_s {
  uint16_t probability;
  uint8_t minDuration;
  uint8_t maxDuration;
  float cloudCoverage;
  float precipitationLevel;
  float fogginess;
  float minWindSpeed;
  float maxWindSpeed;
  float mainWindDirection;
  float varyWindDirection;
};

// entitySceneControlPinataWeatherControllerState_s: a weather state (132 bytes): its share of 10000, the least and most
// periods it is kept, and its four settings.
struct entitySceneControlPinataWeatherControllerState_s {
  uint16_t probability;
  uint8_t minDuration;
  uint8_t maxDuration;
  entitySceneControlPinataWeatherControllerSetting_s setting[kWeatherSettings];
};

// A blend of the weather a box received or keeps to send: its value, its target and the time it has left.
struct entitySceneControlPinataWeatherBlend_s {
  float value;
  float target;
  float timeLeft;
};

// entitySceneControlPinataWeatherControllerInst_s.
struct entitySceneControlPinataWeatherControllerInst_s {
  scene::sceneControlObjInst_s base;
  float nextChangeTime;                                                      // +0xA0 a share of the day
  float lastCheckTime;                                                       // +0xA4
  int32_t currentState;                                                      // +0xA8
  int32_t periodsToKeepSameState;                                            // +0xAC
  int32_t currentSetting;                                                    // +0xB0
  int32_t periodsToKeepSameSetting;                                          // +0xB4
  entitySceneControlPinataWeatherControllerState_s state[kWeatherStates];    // +0xB8
  char rainbowTextureAid[kWeatherTextureAidSize];                            // +0x2C8
  uint32_t createdGnats;                                                     // +0x348
  int32_t forcedWeather;                                                     // +0x34C 4 when nothing is forced
  float forcedWeatherTimer;                                                  // +0x350 -1 when not timed
  uint32_t isForcedRainbow;                                                  // +0x354
  Ptr<fx::effectPinataRainbow> rainbow;                                // +0x358
  entitySceneControlPinataWeatherBlend_s cloud;                              // +0x35C the weather received, or kept to send
  entitySceneControlPinataWeatherBlend_s rain;                               // +0x368
  entitySceneControlPinataWeatherBlend_s windSpeed;                          // +0x374
  entitySceneControlPinataWeatherBlend_s windDirection;                      // +0x380
  uint32_t instant;                                                          // +0x38C
  uint32_t quick;                                                            // +0x390
  uint32_t hasRainbow;                                                       // +0x394
  uint32_t sceneWeather;                                                     // +0x398 the weather's forced flag
  uint32_t sendState;                                                        // +0x39C the state is sent on the next tick
  float rainbowFade;                                                         // +0x3A0
  uint32_t forcedRainbow;                                                    // +0x3A4
  float rainbowShowAt;                                                       // +0x3A8 below 0 for none
  uint8_t unknown_3AC[4];
};

// entitySceneControlPinataWeatherControllerParams_s.
struct entitySceneControlPinataWeatherControllerParams_s {
  scene::sceneControlObjParams_s base;
  entitySceneControlPinataWeatherControllerState_s state[kWeatherStates];  // +0xD0
  char rainbowTextureAid[kWeatherTextureAidSize];                          // +0x2E0
};

// The create message's parameters: the scene controller's, then the 17 fields unpacked (the four blends, whether there
// is a rainbow, its fade, the forced rainbow, the weather's forced flag and the rainbow's angle).
struct entitySceneControlPinataWeatherControllerNetSyncCreateParams_s {
  scene::sceneControlNetSyncCreateParams_s base;
  entitySceneControlPinataWeatherBlend_s blends[4];  // +0x30
  uint32_t hasRainbow;                               // +0x60
  float rainbowFade;                                 // +0x64
  uint32_t forcedRainbow;                            // +0x68
  uint32_t sceneWeather;                             // +0x6C
  float rainbowShowAt;                               // +0x70
  uint8_t unknown_74[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataWeatherControllerSetting_s) == 32 && sizeof(entitySceneControlPinataWeatherControllerState_s) == 132);
static_assert(sizeof(entitySceneControlPinataWeatherControllerInst_s) == 944 && offsetof(entitySceneControlPinataWeatherControllerInst_s, state) == 0xB8 && offsetof(entitySceneControlPinataWeatherControllerInst_s, rainbowTextureAid) == 0x2C8);
static_assert(offsetof(entitySceneControlPinataWeatherControllerInst_s, rainbow) == 856 && offsetof(entitySceneControlPinataWeatherControllerInst_s, cloud) == 860 && offsetof(entitySceneControlPinataWeatherControllerInst_s, sendState) == 924 && offsetof(entitySceneControlPinataWeatherControllerInst_s, rainbowShowAt) == 936);
static_assert(sizeof(entitySceneControlPinataWeatherControllerParams_s) == 864 && offsetof(entitySceneControlPinataWeatherControllerParams_s, rainbowTextureAid) == 736);
static_assert(sizeof(entitySceneControlPinataWeatherControllerNetSyncCreateParams_s) == 120 && offsetof(entitySceneControlPinataWeatherControllerNetSyncCreateParams_s, hasRainbow) == 96 && offsetof(entitySceneControlPinataWeatherControllerNetSyncCreateParams_s, rainbowShowAt) == 112);
#endif

}  // namespace detip::native::entity::scenecontrol
