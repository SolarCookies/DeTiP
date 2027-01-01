// entity_scenecontrol_pinata_weathercontroller, native: the pinata weather controller: the garden's weather drawn from
// four states of four settings by their probabilities six times a day, a weather forced for a while, the rainbow after
// rain, the old style lights that follow the weather, and the weather changes and light levels the host sends.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_statusbar.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_weathercontroller.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/serialise/serialise.h"
#include "game/weather/weather.h"
#include "game/weather/weather_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_interp.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataWeatherControllerInst_s;
using Params = entitySceneControlPinataWeatherControllerParams_s;
using State = entitySceneControlPinataWeatherControllerState_s;
using Setting = entitySceneControlPinataWeatherControllerSetting_s;
using Blend = ml::mlFloatBlend_s;

#if DETIP_NATIVE_POINTER_BITS == 32
// The weather's fields the controller reaches, at the scene's offsets less the weather's +17116.
static_assert(offsetof(weather::weatherObject_s, precipitationLevel) == 44 && offsetof(weather::weatherObject_s, windSpeed) == 172 && offsetof(weather::weatherObject_s, windDirection) == 204);
static_assert(offsetof(weather::weatherObject_s, lengthOfDayInRealtimeSecs) == 248 && offsetof(weather::weatherObject_s, dailyTimeFrac) == 256 && offsetof(weather::weatherObject_s, componentListSize) == 272);
static_assert(offsetof(weather::weatherObject_s, componentList) == 340 && offsetof(weather::weatherObject_s, setInstantly) == 1256);
static_assert(offsetof(weather::weatherObject_s, isMistOverrideActive) == 1348 && offsetof(weather::weatherObject_s, mistOverrideChanged) == 1352);
#endif

constexpr float kRandomRange = 10000.0f;                              // 0x82161140
constexpr float kPerSecond = std::bit_cast<float>(0x37422E45u);       // 0x82161198: 1 / 86400
constexpr float kHours = 24.0f;                                       // 0x821611D8
constexpr float kFadeLead = std::bit_cast<float>(0x3DCCCCCDu);        // 0x8215C720: 0.1

// The weather component type of the fog, whose components light the fog themselves.
constexpr uint32_t kComponentFog = 8;

// The weather a host keeps sending, and the light level message.
constexpr uint32_t kMsgLightLevels = 81;

// A message the controller handles: a live message (its message, size and live id at +16), the time of day, the
// rainbow gone.
struct MsgLive {
  obj::objMsg_s header;
  Ptr<live::liveMsg_s> msg;
  uint32_t size;
  const void* sender;  // the address of the box that sent it
  uint16_t liveId;
};

struct MsgTime {
  obj::objMsg_s header;
  float time;
};

struct MsgRainbow {
  obj::objMsg_s header;
  Ptr<fx::effectPinataRainbow> rainbow;
};

// A random number from 0 to 9999, as the original draws it for the probabilities.
int32_t RandomProbability() {
  const float unit = ml::RandomUnit();
  return static_cast<int32_t>(unit * kRandomRange);
}

// A random count of periods between a state's or a setting's minimum and maximum.
int32_t RandomPeriods(uint8_t minimum, uint8_t maximum) {
  const float unit = ml::RandomUnit();
  const float low = static_cast<float>(minimum);
  const float span = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(maximum) - minimum));
  return ml::fpu::ConvertToInt32TowardZero(low + span * unit);
}

// The garden clock of a scene.
pinata::pinataClockState_s* SceneClock(const app::appScene_s* scene) {
  return garden::gardenMainGetClockState(SceneGarden(scene));
}

// The rainbow faded by the time of day of its scene's garden: hour / 86400 * 24 - 0.1.
void FadeRainbowByTime(fx::effectPinataRainbow* rainbow) {
  const pinata::pinataClockState_s* const clock = SceneClock(rainbow->base.scene);
  const float day = pinata::pinataClockStateGetSecondsOfDay(clock) * kPerSecond;
  rainbow->endHour = day * kHours - kFadeLead;
}

// The share of a day from `from` to `to`, wrapped into 0 and up (a NaN steps once).
float DayShare(float to, float from) {
  float share = to - from;
  if (!(share >= 0.0f)) {
    do {
      share += 1.0f;
    } while (share < 0.0f);
  }
  return share;
}

// A blend sent towards `value` (kept in its range) over `seconds`; with no time to take (0 or less) it jumps there.
void BlendTowards(Blend* blend, float value, float seconds) {
  const float target = ml::mlInterpKeepInRange(blend, value);
  const float from = blend->value;
  if (seconds > 0.0f) {
    blend->blendTime = seconds;
  } else {
    blend->blendTime = 0.0f;
    blend->value = target;
  }
  blend->elapsedTime = 0.0f;
  blend->from = from;
  blend->to = target;
}

// A blend sent towards `value` over a fixed time, starting from where it is.
void BlendOver(Blend* blend, float value, float seconds) {
  const float target = ml::mlInterpKeepInRange(blend, value);
  const float from = blend->value;
  blend->to = target;
  blend->from = from;
  blend->blendTime = seconds;
  blend->elapsedTime = 0.0f;
}

// A blend set to `value` at once.
void BlendJump(Blend* blend, float value) {
  const float target = ml::mlInterpKeepInRange(blend, value);
  const float from = blend->value;
  blend->to = target;
  blend->from = from;
  blend->blendTime = 0.0f;
  blend->elapsedTime = 0.0f;
  blend->value = target;
}

// A blend set at `value` at once and then sent towards `target` over `seconds` (at once too with no time to take).
void SetBlend(Blend* blend, const entitySceneControlPinataWeatherBlend_s& received) {
  BlendTowards(blend, received.value, 0.0f);
  BlendTowards(blend, received.target, received.timeLeft);
}

// Whether the controller is this box's own (objIdIsLocal answers -1).
bool IsLocal(const Inst* inst) {
  const obj::gameIdComplete_s& id = inst->base.objInstance._id.complete;
  return static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1;
}

// The weather of the controller's scene.
weather::weatherObject_s* SceneWeather(const Inst* inst) {
  return app::appSceneGetWeather(inst->base.scene);
}

// The weather sent to the other boxes (meSendChange(inst, forced, rainbow, a, 0, 0)).
void SendWeather(Inst* inst, uint32_t forced, uint32_t rainbow, uint32_t a) {
  entitySceneControlPinataWeatherControllerNetSync_meSendChange(inst, forced, rainbow, a, 0, 0.0f);
}

// A probability as its share of 10000 of `total`, as the original's divw does it, with the trap the compiler put
// before the divide on a zero total (the program stops there, as on the guest). The INT_MIN / -1 trap after it is
// never reached: the probabilities are 16 bit sums.
int32_t ShareOfTenThousand(uint32_t value, uint32_t total) {
  if (total == 0) {
    __builtin_trap();
  }
  const int32_t dividend = static_cast<int32_t>(value * 10000u);
  const int32_t divisor = static_cast<int32_t>(total);
  return dividend / divisor;
}

void meChooseRandomPredefinedWeather(Inst* inst, int32_t current);
void meApplyPredefinedWeather(Inst* inst, uint32_t immediate);
void meTickOldLighting(Inst* inst, float time);

// meGetSize(sizeInfo): an instance and its parameters (944 and 864 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, Params>(sizeInfo);
}
DETIP_NATIVE(sub_82413508, meGetSize);

// meSetSpecificPredefinedWeather(inst, state): the state becomes the current one, kept for a random count of periods
// between its minimum and maximum.
void meSetSpecificPredefinedWeather(Inst* inst, uint32_t state) {
  inst->currentState = static_cast<int32_t>(state);
  const State& chosen = inst->state[state];
  inst->periodsToKeepSameState = RandomPeriods(chosen.minDuration, chosen.maxDuration);
}
DETIP_NATIVE(sub_824145E8, meSetSpecificPredefinedWeather);

// meChooseRandomPredefinedWeather(inst, current): a state drawn by the states' probabilities (out of 10000); with a
// current state its probability is added first, so the draw leans away from it.
void meChooseRandomPredefinedWeather(Inst* inst, int32_t current) {
  constexpr int32_t kProbabilityTotal = 10000;
  int32_t draw = RandomProbability();
  if (current < 4) {
    draw += static_cast<int32_t>(inst->state[current].probability);
    if (!(draw < kProbabilityTotal)) {
      draw -= kProbabilityTotal;
    }
  }
  uint32_t state = 0;
  for (const State* entry = inst->state;; ++entry) {
    draw -= static_cast<int32_t>(entry->probability);
    if (draw < 0) {
      break;
    }
    ++state;
    if (!(static_cast<int32_t>(state) < 3)) {
      break;
    }
  }
  meSetSpecificPredefinedWeather(inst, state);
}
DETIP_NATIVE(sub_824144F8, meChooseRandomPredefinedWeather);

// meApplyPredefinedWeather(inst, -, immediate): a setting of the current state drawn by the settings' probabilities,
// kept for a random count of periods, and set: its cloud coverage and precipitation, a wind speed between its minimum
// and maximum, and a wind direction of its main direction varied by up to half its variation either way. The unused
// second argument of the original is left out.
void meApplyPredefinedWeather(Inst* inst, uint32_t immediate) {
  weather::weatherObject_s* const weather = SceneWeather(inst);
  int32_t draw = RandomProbability();
  State& state = inst->state[inst->currentState];
  uint32_t setting = 0;
  for (const Setting* entry = state.setting;; ++entry) {
    draw -= static_cast<int32_t>(entry->probability);
    if (draw < 0) {
      break;
    }
    ++setting;
    if (!(static_cast<int32_t>(setting) < 3)) {
      break;
    }
  }
  inst->currentSetting = static_cast<int32_t>(setting);
  const Setting& base = state.setting[setting];
  inst->periodsToKeepSameSetting = RandomPeriods(base.minDuration, base.maxDuration);
  const float speedUnit = ml::RandomUnit();
  const float directionUnit = ml::RandomUnit();
  const float speed = base.minWindSpeed + (base.maxWindSpeed - base.minWindSpeed) * speedUnit;
  const float direction = base.mainWindDirection + (directionUnit - 0.5f) * base.varyWindDirection;
  entitySceneControlPinataWeatherController_meSetWeather(inst, weather, inst->periodsToKeepSameSetting, 0, base.cloudCoverage, base.precipitationLevel, speed, direction, immediate);
}
DETIP_NATIVE(sub_824146C0, meApplyPredefinedWeather);

// meTickNaturalWeatherChanges(inst, weather, workspace): the weather changes six times a day. The share of the day
// since the last check is walked change by change (each one sixth of a day on from the last): a state whose periods
// ran out is drawn anew, a setting whose periods ran out is applied. Retail quirk: each change's gap is measured from
// the last check, not from the change before it.
void meTickNaturalWeatherChanges(Inst* inst, const weather::weatherObject_s* weather, Inst* workspace) {
  constexpr float kSixthOfDay = std::bit_cast<float>(0x3E2AAAABu);  // 0x821611DC
  const float now = weather->dailyTimeFrac;
  const float last = workspace->lastCheckTime;
  float remaining = DayShare(now, last);
  workspace->lastCheckTime = now;
  if (remaining <= 0.0f) {
    return;
  }
  do {
    const float gap = DayShare(workspace->nextChangeTime, last);
    if (remaining < gap) {
      return;
    }
    --workspace->periodsToKeepSameState;
    if (workspace->periodsToKeepSameState < 1) {
      meChooseRandomPredefinedWeather(inst, kNoForcedWeather);
    }
    --workspace->periodsToKeepSameSetting;
    if (workspace->periodsToKeepSameSetting < 1) {
      meApplyPredefinedWeather(inst, 0);
    }
    remaining -= gap;
    float next = workspace->nextChangeTime + kSixthOfDay;
    if (!(next < 1.0f)) {
      next -= 1.0f;
    }
    workspace->nextChangeTime = next;
  } while (remaining > 0.0f);
}
DETIP_NATIVE(sub_824148C8, meTickNaturalWeatherChanges);

}  // namespace

// meTickForcedWeather(inst, current): a forced weather given up: the timer off, the rainbow faded by the time of day,
// the weather told nothing is forced (sent to the other boxes unless this box hosts a running session), and a natural
// weather drawn and applied at once.
void meTickForcedWeather(entitySceneControlPinataWeatherControllerInst_s* inst, int32_t current) {
  fx::effectPinataRainbow* const rainbow = inst->rainbow;
  weather::weatherObject_s* const weather = SceneWeather(inst);
  inst->forcedWeatherTimer = -1.0f;
  if (rainbow != nullptr) {
    FadeRainbowByTime(rainbow);
    inst->isForcedRainbow = 0;
  }
  weather->isMistOverrideActive = 0;
  weather->mistOverrideChanged = 1;
  live::liveSessionInst_s* const session = live::liveSessionsGetGameSession();
  if (session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0) {
    SendWeather(inst, 0, 0, 0);
  }
  meChooseRandomPredefinedWeather(inst, current);
  meApplyPredefinedWeather(inst, 1);
  inst->forcedWeather = kNoForcedWeather;
}
DETIP_NATIVE(sub_82414BC8, meTickForcedWeather);

namespace {

// meTickOldLighting(inst, time): the scene's old style lights from the weather: the ambient colour (twice) and the
// directional colour below the clouds, the light direction at the time of day, and while the weather has no fog
// components the fog's colour and opacity interpolated over the day from a table of seven rows.
void meTickOldLighting(Inst* inst, float time) {
  static constexpr float k03 = std::bit_cast<float>(0x3E99999Au);
  static constexpr float k018 = std::bit_cast<float>(0x3E3851ECu);
  static constexpr ml::mlInterpKey4_s kTable[7] = {
      {0.0f, {k03, k03, 0.5f, k03}},
      {std::bit_cast<float>(0x3E4CCCCDu), {k03, k03, 0.5f, k03}},
      {0.25f, {0.5f, 0.5f, 0.5f, std::bit_cast<float>(0x3F19999Au)}},
      {k03, {1.0f, 1.0f, 1.0f, k018}},
      {std::bit_cast<float>(0x3F333333u), {1.0f, 1.0f, 1.0f, k018}},
      {std::bit_cast<float>(0x3F4CCCCDu), {k03, k03, 0.5f, k03}},
      {1.0f, {k03, k03, 0.5f, k03}},
  };
  app::appScene_s* const scene = inst->base.scene;
  weather::weatherObject_s* const weather = app::appSceneGetWeather(scene);
  scene::sceneLightWorkspace_s* const light = app::appSceneGetLight(scene);
  ml::mlFloatColour_s colour;
  ml::mlVec direction;
  weather::weatherGetBrightestAmbientLightColour(weather, &colour);
  const ml::mlVec4 ambient = {colour.r, colour.g, colour.b, colour.a};
  light->ambient.colour = ambient;
  light->modelAmbient.colour = ambient;
  weather::weatherGetBlendedDirectionalLightColourBelowClouds(weather, &colour);
  light->directional.colour = ml::mlVec4{colour.r, colour.g, colour.b, colour.a};
  weather::weatherGetBlendedLightDirection(weather, &direction, time);
  light->directional.dir = direction;
  if (weather->componentListSize[kComponentFog] > 0) {
    return;
  }
  float fog[4];
  ml::mlInterpTable4(time, kTable, 4, 7, 1, fog);
  light->fog.colour.w = fog[3];
  light->fog.opacity = light->fog.colour.w;
  light->fog.colour.y = fog[1];
  light->fog.colour.z = fog[2];
  light->fog.colour.x = fog[0];
}
DETIP_NATIVE(sub_82413658, meTickOldLighting);

// meInstTick(inst): the weather of the garden each frame. A box that just joined gets the weather sent; the weather
// ticks at the time of day. With the tutorial's clear weather stat (9032) the weather is held clear. Otherwise a forced
// rainbow is made (or kept) between 8:00 and 19:12, a forced weather runs out on its timer, and the natural weather
// changes (a client only outside the garden). The old style lights follow.
void meInstTick(Inst* inst) {
  constexpr float kRainbowFrom = 28800.0f;                              // 0x82161C94: 8:00
  constexpr float kRainbowUntil = 69120.0f;                             // 0x82161C90: 19:12
  constexpr float kRainbowFadeHour = std::bit_cast<float>(0x4199999Au);  // 0x821611D4: 19.2
  constexpr uint32_t kStatClearWeather = 9032;
  app::appScene_s* const scene = inst->base.scene;
  const uint32_t joined = inst->sendState;
  weather::weatherObject_s* const weather = app::appSceneGetWeather(scene);
  const pinata::pinataClockState_s* const clock = SceneClock(scene);
  const uint32_t lit = pinata::pinataClockStateGetLit(clock);
  const float dayTime = pinata::pinataClockStateGetSecondsOfDay(clock) * kPerSecond;
  if (joined != 0) {
    inst->sendState = 0;
    entitySceneControlPinataWeatherControllerNetSync_meSendState(inst);
  }
  if (lit != 0) {
    weather::weatherTick(weather, dayTime);
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatClearWeather, player::playerInstGetCurrentPlayer()) != 0 && player::playerInstGetTutorialFlag() != 0) {
    if (!IsClient()) {
      inst->currentState = 0;
      entitySceneControlPinataWeatherController_meSetWeather(inst, weather, inst->periodsToKeepSameSetting, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0);
    }
  } else {
    const bool forced = inst->forcedWeather < kNoForcedWeather;
    if (inst->isForcedRainbow != 0) {
      const float seconds = pinata::pinataClockStateGetSecondsOfDay(SceneClock(inst->base.scene));
      if (!(seconds < kRainbowFrom) && !(seconds >= kRainbowUntil)) {
        fx::effectPinataRainbow* const rainbow = inst->rainbow;
        if (rainbow == nullptr) {
          const float fade = kRainbowFadeHour - seconds * kPerSecond * kHours;
          entitySceneControlPinataWeatherController_meCreateRainbow(inst, fade);
        } else {
          fx::effectPinataRainbowSetFadeHour(rainbow);
        }
      }
    }
    if (forced) {
      const float timer = inst->forcedWeatherTimer;
      if (timer != -1.0f) {
        const float step = SceneStepWhileRunning(inst->base.scene);
        const float left = timer - pinata::pinataClockStateGetDayLength(clock) * step;
        inst->forcedWeatherTimer = left;
        if (!(left > 0.0f)) {
          meTickForcedWeather(inst, inst->forcedWeather);
        }
      }
    } else {
      bool natural = true;
      if (IsClient()) {
        natural = scene != app::appSceneGetSceneById(1);
      }
      if (natural) {
        meTickNaturalWeatherChanges(inst, weather, inst);
      }
    }
  }
  if (lit != 0) {
    meTickOldLighting(inst, dayTime);
  }
}
DETIP_NATIVE(sub_82413F10, meInstTick);

// entitySceneControlPinataWeatherController_meInstConstruct(inst, params, isSerialising): a new controller copies its
// four weather states (each with four settings) from the parameters and turns their probabilities into shares of
// 10000 (stopping on a zero total, as the original's divides trap), with its rainbow texture and nothing forced; every
// controller starts with no rainbow to show and the received weather cleared. 0 when it is a client's copy of the
// active scene's controller that the host makes (it comes over the net), else 1.
int32_t entitySceneControlPinataWeatherController_meInstConstruct(Inst* inst, const Params* params, int32_t isSerialising) {
  if (isSerialising == 0) {
    uint32_t total = 0;
    for (uint32_t s = 0; s < kWeatherStates; ++s) {
      State& dst = inst->state[s];
      const State& src = params->state[s];
      const uint16_t probability = src.probability;
      total += probability;
      dst.probability = probability;
      dst.minDuration = src.minDuration;
      dst.maxDuration = src.maxDuration;
      uint32_t settingTotal = 0;
      for (uint32_t k = 0; k < kWeatherSettings; ++k) {
        Setting& to = dst.setting[k];
        const Setting& from = src.setting[k];
        const uint16_t chance = from.probability;
        settingTotal += chance;
        to = from;
      }
      for (uint32_t k = 0; k < kWeatherSettings; ++k) {
        Setting& to = dst.setting[k];
        to.probability = static_cast<uint16_t>(ShareOfTenThousand(to.probability, settingTotal));
      }
    }
    for (uint32_t s = 0; s < kWeatherStates; ++s) {
      inst->state[s].probability = static_cast<uint16_t>(ShareOfTenThousand(inst->state[s].probability, total));
    }
    CopyName(inst->rainbowTextureAid, params->rainbowTextureAid);
    inst->forcedWeatherTimer = -1.0f;
    inst->createdGnats = 0;
    inst->rainbow = nullptr;
    inst->forcedWeather = kNoForcedWeather;
    inst->isForcedRainbow = 0;
  }
  inst->rainbowShowAt = -1.0f;
  inst->sendState = 0;
  for (entitySceneControlPinataWeatherBlend_s* blend : {&inst->cloud, &inst->rain, &inst->windSpeed, &inst->windDirection}) {
    blend->value = 0.0f;
    blend->target = 0.0f;
    blend->timeLeft = 0.0f;
  }
  live::liveSessionInst_s* const session = live::liveSessionsGetGameSession();
  if (session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetWord492(session) == 0 || live::liveSessionInstGetIsHost(session) != 0) {
    return 1;
  }
  if (!IsLocal(inst)) {
    return 1;
  }
  return params->base.__objParameters.scene.get() == app::appSceneGetSceneById(1) ? 0 : 1;
}
DETIP_NATIVE(sub_82413850, entitySceneControlPinataWeatherController_meInstConstruct);

// entitySceneControlPinataWeatherController_meInstMessage(inst, msg): 163 the scene begins: the day's clock and the
// next change set up (the weather's day length from the clock's, its start now), and a controller from the net takes
// the received weather (each blend set and sent on, the rainbow and the forced weather); then the old lighting ticks.
// 124 a live message (256 the weather state, 257 a change; neither goes on to the scene controller's handler). 173
// every weather component forced to its current state. 656 the time of day set. 657 the rainbow gone. Then the scene
// controller's own handler.
void entitySceneControlPinataWeatherController_meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kMsgLive = 124;
  constexpr uint32_t kMsgSceneBegin = 163;
  constexpr uint32_t kMsgWeatherRestart = 173;
  constexpr uint32_t kMsgSetTime = 656;
  constexpr uint32_t kMsgRainbowGone = 657;
  constexpr uint16_t kLiveWeatherState = 256;
  constexpr uint16_t kLiveWeatherChange = 257;
  constexpr float kSecondsPerDay = 86400.0f;                            // 0x821611B0
  constexpr float kFirstChange = std::bit_cast<float>(0x3DAAAAABu);     // 0x8216171C: 1 / 12
  const uint32_t id = msg->id;
  if (id == kMsgSceneBegin) {
    app::appScene_s* const scene = inst->base.scene;
    weather::weatherObject_s* const weather = app::appSceneGetWeather(scene);
    const pinata::pinataClockState_s* const clock = SceneClock(scene);
    const double tiny = std::bit_cast<double>(0x3E45798EE2000000ull);  // 0x82161210
    inst->nextChangeTime = kFirstChange;
    const float now = pinata::pinataClockStateGetSecondsOfDay(clock) * kPerSecond;
    inst->lastCheckTime = weather->dailyTimeFrac;
    inst->currentState = 0;
    inst->periodsToKeepSameState = 0;
    inst->currentSetting = 0;
    inst->periodsToKeepSameSetting = 0;
    weather->lengthOfDayInRealtimeSecs = kSecondsPerDay / pinata::pinataClockStateGetDayLength(clock);
    weather->lengthOfYearInGametimeDays = 1.0f;
    weather->active = 1;
    weather->dailyTimeFrac = now;
    weather->annualTimeDays = static_cast<float>(ml::fpu::ConvertToInt64(tiny));
    weather->annualTimeFrac = 0.0f;
    weather->dailyTimeDelta = 0.0f;
    inst->lastCheckTime = now;
    if (!IsLocal(inst)) {
      SetBlend(&weather->cloudCover, inst->cloud);
      SetBlend(&weather->precipitationLevel, inst->rain);
      SetBlend(&weather->windSpeed, inst->windSpeed);
      SetBlend(&weather->windDirection, inst->windDirection);
      if (inst->hasRainbow == 0) {
        inst->rainbowShowAt = -1.0f;
      }
      inst->isForcedRainbow = inst->forcedRainbow;
      weather->isMistOverrideActive = inst->sceneWeather;
      weather->mistOverrideChanged = 1;
      if (inst->hasRainbow != 0 && inst->forcedRainbow == 0) {
        entitySceneControlPinataWeatherController_meCreateRainbow(inst, kFadeLead);
        fx::effectPinataRainbow* const rainbow = inst->rainbow;
        if (rainbow != nullptr) {
          rainbow->endHour = inst->rainbowFade;
        }
      }
    }
    weather->mistOverrideChanged = 1;
    meTickOldLighting(inst, now);
  } else if (id == kMsgLive) {
    const MsgLive* const received = AsMsg<MsgLive>(msg);
    if (received->liveId == kLiveWeatherState) {
      entitySceneControlPinataWeatherControllerNetSync_meHandleState(inst, received->msg, received->size);
      return;
    }
    if (received->liveId == kLiveWeatherChange) {
      entitySceneControlPinataWeatherController_meHandleChange(inst, received->msg, received->size);
      return;
    }
  } else if (id == kMsgWeatherRestart) {
    weather::weatherObject_s* const weather = SceneWeather(inst);
    for (uint32_t i = 0; i < 17; ++i) {
      for (weather::weatherComponentBaseInstance_s* component = weather->componentList[i]; component != nullptr; component = component->next) {
        const weather::weatherForceToCurrentFunc forceToCurrent = component->functions->forceToCurrent;
        if (forceToCurrent != nullptr) {
          forceToCurrent(component);
        }
      }
    }
    weather->mistOverrideChanged = 1;
  } else if (id == kMsgSetTime) {
    const float time = AsMsg<MsgTime>(msg)->time;
    inst->lastCheckTime = time;
    SceneWeather(inst)->dailyTimeFrac = time;
  } else if (id == kMsgRainbowGone) {
    if (AsMsg<MsgRainbow>(msg)->rainbow.get() == inst->rainbow.get()) {
      inst->rainbow = nullptr;
    }
  }
  scene::j__sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_82413AC0, entitySceneControlPinataWeatherController_meInstMessage);

}  // namespace

// entitySceneControlPinataWeatherControllerClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own, its create net sync among them. Its create params size is the store's
// getter (0x824077E8, 120 bytes), which the guest shares; both parameter blocks are 120 bytes there.
obj::objFunc_s* entitySceneControlPinataWeatherControllerClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<entitySceneControlPinataWeatherController_meInstConstruct>;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.tick = TickSlot<meInstTick>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataWeatherController_meInstMessage>;
    obj::objNetSyncFunctionSet_s& create = funcs.__objFunc.netsync[obj::kSetCreate];
    create.netSyncPackGeneric = entitySceneControlPinataWeatherControllerNetSyncPackCreate;
    create.netSyncUnpackGeneric = entitySceneControlPinataWeatherControllerNetSyncUnpackCreate;
    create.netSyncGetGenericSize = entitySceneControlPinataWeatherControllerNetSyncGetCreateSize;
    create.netSyncGetGenericParamsSize = entitySceneControlPinataStoreNetSyncGetCreateParamsSize;
    create.netSyncGenericExecute = entitySceneControlPinataWeatherControllerNetSyncCreateExecute;
  });
}
DETIP_NATIVE(sub_82413520, entitySceneControlPinataWeatherControllerClassFuncGet);

// meSetWeatherField(inst, field, value): a weather field (5 to 9) forced for `value`: its kind (5 and 8 are 0, 6 is
// 2, 7 and 9 are 1, any other 4), with a rainbow for field 8 and the weather's forced flag for field 7.
void entitySceneControlPinataWeatherController_meSetWeatherField(Inst* inst, uint32_t field, float value) {
  int32_t kind = 4;
  switch (field) {
    case 5:
    case 8:
      kind = 0;
      break;
    case 6:
      kind = 2;
      break;
    case 7:
    case 9:
      kind = 1;
      break;
    default:
      break;
  }
  entitySceneControlPinataWeatherController_meForceWeather(inst, kind, field == 8 ? 1u : 0u, field == 7 ? 1u : 0u, value);
}
DETIP_NATIVE(sub_824135E8, entitySceneControlPinataWeatherController_meSetWeatherField);

// entitySceneControlPinataWeatherControllerInst_Serialise(stream, inst): the instance (944 bytes on the guest):
// nextChangeTime, lastCheckTime, currentState, periodsToKeepSameState, currentSetting, periodsToKeepSameSetting,
// state (four, as a loop), rainbowTextureAid, createdGnats, forcedWeather (its result not kept), forcedWeatherTimer,
// isForcedRainbow.
int32_t entitySceneControlPinataWeatherControllerInst_Serialise(serialise::serialiseStream_s* stream, Inst* inst) {
  constexpr uint32_t kNodeState = 0xFFFF8AA2u;  // -30046
  constexpr uint32_t kNodeText = 1001;
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  serialise::RWFloat(stream, &inst->nextChangeTime, "nextChangeTime");
  serialise::RWFloat(stream, &inst->lastCheckTime, "lastCheckTime");
  serialise::RWInt(stream, &inst->currentState, "currentState");
  serialise::RWInt(stream, &inst->periodsToKeepSameState, "periodsToKeepSameState");
  serialise::RWInt(stream, &inst->currentSetting, "currentSetting");
  serialise::RWInt(stream, &inst->periodsToKeepSameSetting, "periodsToKeepSameSetting");
  stream->isSerialisingLoop = 1;
  for (State& state : inst->state) {
    serialise::RWStructure(stream, &state, "state", kNodeState, 1, entitySceneControlPinataWeatherControllerState_Serialise);
  }
  stream->isSerialisingLoop = 0;
  serialise::RWStructure(stream, reinterpret_cast<entityScenePinataPhrase_s*>(inst->rainbowTextureAid), "rainbowTextureAid", kNodeText, 1, entityScenePinataPhrase_Serialise);
  serialise::RWBool(stream, &inst->createdGnats, "createdGnats");
  serialise::RWIntLeaveSuccess(stream, &inst->forcedWeather, "forcedWeather");
  serialise::RWFloat(stream, &inst->forcedWeatherTimer, "forcedWeatherTimer");
  serialise::RWBool(stream, &inst->isForcedRainbow, "isForcedRainbow");
  return 1;
}
DETIP_NATIVE(sub_82414CD8, entitySceneControlPinataWeatherControllerInst_Serialise);

// entitySceneControlPinataWeatherControllerState_Serialise(stream, state): the state (132 bytes): probability,
// minDuration, maxDuration, setting (four, as a loop).
int32_t entitySceneControlPinataWeatherControllerState_Serialise(serialise::serialiseStream_s* stream, State* state) {
  constexpr uint32_t kNodeSetting = 0xFFFF8AA1u;  // -30047
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(State));
  serialise::RWShort(stream, &state->probability, "probability");
  serialise::RWByte(stream, &state->minDuration, "minDuration");
  serialise::RWByte(stream, &state->maxDuration, "maxDuration");
  stream->isSerialisingLoop = 1;
  for (Setting& setting : state->setting) {
    serialise::RWStructure(stream, &setting, "setting", kNodeSetting, 1, entitySceneControlPinataWeatherControllerSetting_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_82415150, entitySceneControlPinataWeatherControllerState_Serialise);

// entitySceneControlPinataWeatherControllerSetting_Serialise(stream, setting): the setting (32 bytes): probability,
// minDuration, maxDuration, cloudCoverage, precipitationLevel, fogginess, minWindSpeed, maxWindSpeed,
// mainWindDirection, varyWindDirection.
int32_t entitySceneControlPinataWeatherControllerSetting_Serialise(serialise::serialiseStream_s* stream, Setting* setting) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Setting));
  serialise::RWShort(stream, &setting->probability, "probability");
  serialise::RWByte(stream, &setting->minDuration, "minDuration");
  serialise::RWByte(stream, &setting->maxDuration, "maxDuration");
  serialise::RWFloat(stream, &setting->cloudCoverage, "cloudCoverage");
  serialise::RWFloat(stream, &setting->precipitationLevel, "precipitationLevel");
  serialise::RWFloat(stream, &setting->fogginess, "fogginess");
  serialise::RWFloat(stream, &setting->minWindSpeed, "minWindSpeed");
  serialise::RWFloat(stream, &setting->maxWindSpeed, "maxWindSpeed");
  serialise::RWFloat(stream, &setting->mainWindDirection, "mainWindDirection");
  serialise::RWFloat(stream, &setting->varyWindDirection, "varyWindDirection");
  return 1;
}
DETIP_NATIVE(sub_82415308, entitySceneControlPinataWeatherControllerSetting_Serialise);

// meForceWeather(inst, weather, rainbow, sceneWeather, timer): a weather forced on the garden for `timer`. Unless the
// same is forced already, the weather is told, the rainbow is faded by the time of day when none is forced, the
// predefined weather of `weather` set and applied at once, and a host sends it to the other boxes.
void entitySceneControlPinataWeatherController_meForceWeather(Inst* inst, int32_t weather, uint32_t rainbow, uint32_t sceneWeather, float timer) {
  const int32_t forced = inst->forcedWeather;
  inst->forcedWeatherTimer = timer;
  weather::weatherObject_s* const sceneWeatherObject = SceneWeather(inst);
  if (forced != kNoForcedWeather && forced == weather && rainbow == inst->isForcedRainbow && sceneWeather == sceneWeatherObject->isMistOverrideActive) {
    return;
  }
  sceneWeatherObject->isMistOverrideActive = sceneWeather;
  sceneWeatherObject->mistOverrideChanged = 1;
  uint32_t forcedRainbow = 1;
  if (rainbow == 0) {
    fx::effectPinataRainbow* const effect = inst->rainbow;
    if (effect != nullptr) {
      FadeRainbowByTime(effect);
    }
    forcedRainbow = 0;
  }
  inst->isForcedRainbow = forcedRainbow;
  meSetSpecificPredefinedWeather(inst, static_cast<uint32_t>(weather));
  meApplyPredefinedWeather(inst, 1);
  inst->forcedWeather = weather;
  if (live::liveSessionInstIsHosting(0) == 0) {
    return;
  }
  SendWeather(inst, 1, rainbow, sceneWeather);
}
DETIP_NATIVE(sub_82414AC0, entitySceneControlPinataWeatherController_meForceWeather);

// meCreateRainbow(inst, fade): the rainbow effect made on the scene with the rainbow texture, shown for `fade` hours
// (the original also hands its constructor a speed of 0.08, which it does not read). On a client in the garden a
// rainbow waiting to be shown is shown at once.
void entitySceneControlPinataWeatherController_meCreateRainbow(Inst* inst, float fade) {
  app::appScene_s* const scene = inst->base.scene;
  void* const memory = Allocate(sizeof(fx::effectPinataRainbow));
  fx::effectPinataRainbow* rainbow = nullptr;
  if (memory != nullptr) {
    rainbow = fx::effectPinataRainbow__effectPinataRainbow(static_cast<fx::effectPinataRainbow*>(memory), app::appSceneGetWeather(scene)->scene, inst->rainbowTextureAid, reinterpret_cast<obj::objInst_s*>(&inst->base), fade);
  }
  inst->rainbow = rainbow;
  if (!IsClient()) {
    return;
  }
  if (scene != app::appSceneGetSceneById(1)) {
    return;
  }
  const float showAt = inst->rainbowShowAt;
  if (showAt < 0.0f) {
    return;
  }
  fx::effectPinataRainbowShowAt(rainbow, showAt);
  inst->rainbowShowAt = -1.0f;
}
DETIP_NATIVE(sub_824149E0, entitySceneControlPinataWeatherController_meCreateRainbow);

// meSetWeather(inst, weather, periods, instant, cloud, rain, windSpeed, windDirection, quick): a weather setting
// applied. On a dry, mostly clear morning to evening (8:00 to 18:00) after rain a rainbow may appear (made with a fade
// of 0.4 to 1.2 and sent to the other boxes; a client only outside its own garden). The box owning the controller
// keeps the setting to send. The weather's blends then move to it: at once when `instant`, else the cloud cover over
// a 24th of the periods' length (0.2 when quick), the rain over half of that, and the wind over a 12th of a second.
// The original's unused r6 to r9 are left out; quick is its ninth argument, on the caller's stack.
void entitySceneControlPinataWeatherController_meSetWeather(Inst* inst, weather::weatherObject_s* weather, int32_t periods, uint32_t instant, float cloud, float rain, float windSpeed, float windDirection, uint32_t quick) {
  constexpr float kQuickLength = std::bit_cast<float>(0x3E4CCCCDu);     // 0x820C92DC: 0.2
  constexpr float kPeriodLength = 2.0f;                                 // 0x820E6F80
  constexpr float kHourFrom = 8.0f;                                     // 0x82152408
  constexpr float kHourUntil = 18.0f;                                   // 0x8212B3E0
  constexpr float kRainbowCloud = std::bit_cast<float>(0x3ECCCCCDu);    // 0x820C9F6C: 0.4
  constexpr float kRainbowFadeSpan = std::bit_cast<float>(0x3F4CCCCEu);  // 0x82161C54: 0.8
  constexpr float kCloudShare = std::bit_cast<float>(0x3D2AAAABu);      // 0x821612BC: 1 / 24
  constexpr float kRainShare = 0.5f;                                    // 0x820CC70C
  constexpr float kWindSeconds = std::bit_cast<float>(0x3DAAAAABu);     // 0x8216171C: 1 / 12
  float length;
  if (quick != 0) {
    length = kQuickLength;
  } else {
    length = static_cast<float>(periods) * kPeriodLength;
  }
  app::appScene_s* const scene = weather->scene;
  fx::effectPinataRainbow* const rainbow = inst->rainbow;
  garden::gardenMain_s* const garden = SceneGarden(scene);
  if (rainbow == nullptr) {
    if (support::supportPinataTimeIsBetweenHours(garden::gardenMainGetClockState(garden), kHourFrom, kHourUntil) != 0 && !(IsClient() && garden::gardenMainGetGarden() == garden)) {
      const ml::mlFloatBlend_s* const wet = &weather->precipitationLevel;
      if (!(wet->value <= 0.0f) && !(rain > 0.0f) && !(cloud >= kRainbowCloud)) {
        const float unit = ml::RandomUnit();
        entitySceneControlPinataWeatherController_meCreateRainbow(inst, unit * kRainbowFadeSpan + kRainbowCloud);
        entitySceneControlPinataWeatherControllerNetSync_meSendChange(inst, 1, 1, 0, 1, inst->rainbow->endHour);
      }
    }
  }
  if (IsLocal(inst)) {
    inst->cloud.target = cloud;
    inst->rain.target = rain;
    inst->instant = instant;
    inst->windSpeed.target = windSpeed;
    inst->quick = quick;
    inst->windDirection.target = windDirection;
    inst->sendState = 1;
  }
  if (instant == 0) {
    BlendTowards(&weather->cloudCover, cloud, length * kCloudShare);
    BlendTowards(&weather->precipitationLevel, rain, length * kCloudShare * kRainShare);
    BlendOver(&weather->windSpeed, windSpeed, kWindSeconds);
    BlendOver(&weather->windDirection, windDirection, kWindSeconds);
    return;
  }
  BlendJump(&weather->cloudCover, cloud);
  BlendJump(&weather->precipitationLevel, rain);
  BlendJump(&weather->windSpeed, windSpeed);
  BlendJump(&weather->windDirection, windDirection);
  weather->setInstantly = 0;
}
DETIP_NATIVE(sub_82414190, entitySceneControlPinataWeatherController_meSetWeather);

// The weather change from the host (message 257): whether it is forced, then the rainbow, the weather's forced flag
// and whether it is timed (and the timer in units of 0.0941 seconds). A forced rainbow is made (faded in) or kept up and
// given the timer's fade; the forced flag is set and the weather marked changed. Not forced, the rainbow fades by the
// time of day and nothing is forced.
void entitySceneControlPinataWeatherController_meHandleChange(Inst* inst, live::liveMsg_s* msg, uint32_t size) {
  constexpr float kTimerUnit = std::bit_cast<float>(0x3DC0C0C1u);  // 0x82161C58: 0.0941
  app::appScene_s* const scene = inst->base.scene;
  float fade = 0.0f;
  if (scene == nullptr) {
    return;
  }
  weather::weatherObject_s* const weather = app::appSceneGetWeather(scene);
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0, size);
  uint32_t flag = 0;
  uint32_t rainbowAt = 0;
  uint32_t forcedAt = 0;
  uint32_t bit = net::netPackInstGetSizeInBits(net::liveMsgsGetGameIdPack());
  bit += net::netPackPinataCompressBoolFrom(buffer, &flag, bit);
  if (flag != 0) {
    bit += net::netPackPinataCompressBoolFrom(buffer, &rainbowAt, bit);
    bit += net::netPackPinataCompressBoolFrom(buffer, &forcedAt, bit);
    bit += net::netPackPinataCompressBoolFrom(buffer, &flag, bit);
    const uint32_t timed = flag;
    if (timed != 0) {
      net::netPackInstCompressFrom(net::netPackPinataGetPack(net::kPinataPackByte), buffer, &flag, 0, bit);
      const float units = static_cast<float>(flag);
      fade = units * kTimerUnit;
    }
    weather->mistOverrideChanged = 1;
    weather->isMistOverrideActive = forcedAt;
    const uint32_t rainbow = rainbowAt;
    if (rainbow != 0) {
      if (timed != 0) {
        if (inst->rainbow == nullptr) {
          entitySceneControlPinataWeatherController_meCreateRainbow(inst, kFadeLead);
        } else {
          fx::effectPinataRainbowSetFadeHour(inst->rainbow);
        }
        inst->rainbow->endHour = fade;
      } else {
        inst->isForcedRainbow = rainbow;
      }
    }
  } else {
    fx::effectPinataRainbow* const rainbow = inst->rainbow;
    if (rainbow != nullptr) {
      FadeRainbowByTime(rainbow);
      inst->isForcedRainbow = 0;
    }
    weather->isMistOverrideActive = 0;
    weather->mistOverrideChanged = 1;
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82412EB8, entitySceneControlPinataWeatherController_meHandleChange);

namespace {

// A light level (0 to 1) as the byte sent: times 255, whole, kept in 0 to 255.
uint32_t LevelByte(float level, float scale) {
  const int32_t value = ml::fpu::ConvertToInt32TowardZero(level * scale);
  if (value < 0) {
    return 0;
  }
  return value > 255 ? 255u : static_cast<uint32_t>(value);
}

}  // namespace

// The weather's light levels sent to every connected box (message 81): the two levels as bytes and a flag.
void entitySceneControlPinataWeatherController_meSendLightLevels(float first, float second, uint32_t flag) {
  constexpr float kByteScale = 255.0f;  // 0x82161110
  net::netPackInst_s* const bytePack = net::netPackPinataGetPack(net::kPinataPackByte);
  net::netPackInst_s* const boolPack = net::netPackPinataGetPack(net::kPinataPackBool);
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  uint32_t value = LevelByte(first, kByteScale);
  net::netPackInstCompressTo(bytePack, buffer, &value, 0, 0);
  uint32_t bit = net::netPackInstGetSizeInBits(bytePack);
  value = LevelByte(second, kByteScale);
  net::netPackInstCompressTo(bytePack, buffer, &value, 0, bit);
  bit += net::netPackInstGetSizeInBits(bytePack);
  value = flag != 0 ? 1u : 0u;
  net::netPackInstCompressTo(boolPack, buffer, &value, 0, bit);
  bit += net::netPackInstGetFirstEntryBits(boolPack);
  SendToSessionMembers(kMsgLightLevels, buffer, bit);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824130C0, entitySceneControlPinataWeatherController_meSendLightLevels);

// The light levels from the host (message 81) for the active scene's weather: with the flag the cloud and the rain go
// to full over 0.00208 and 0.00104 of a day; else to the two levels (of 255) over 0.0104 and 0.0052.
void entitySceneControlPinataWeatherController_meHandleLightLevels(live::liveMsg_s* msg, uint32_t size) {
  constexpr float kByteUnit = std::bit_cast<float>(0x3B808081u);  // 0x82161114: 1 / 255
  app::appScene_s* const scene = app::appSceneGetSceneById(1);
  if (scene == nullptr) {
    return;
  }
  weather::weatherObject_s* const weather = app::appSceneGetWeather(scene);
  net::netPackInst_s* const bytePack = net::netPackPinataGetPack(net::kPinataPackByte);
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0, size);
  uint32_t cloudLevel = 0;
  uint32_t rainLevel = 0;
  uint32_t flag = 0;
  net::netPackInstCompressFrom(bytePack, buffer, &cloudLevel, 0, 0);
  const uint32_t bit = net::netPackInstGetSizeInBits(bytePack);
  net::netPackInstCompressFrom(bytePack, buffer, &rainLevel, 0, bit);
  net::netPackPinataCompressBoolFrom(buffer, &flag, net::netPackInstGetSizeInBits(bytePack) + bit);
  const float rain = static_cast<float>(rainLevel) * kByteUnit;
  const float cloud = static_cast<float>(cloudLevel) * kByteUnit;
  if (flag != 0) {
    BlendOver(&weather->cloudCover, 1.0f, std::bit_cast<float>(0x3B088889u));
    BlendOver(&weather->precipitationLevel, 1.0f, std::bit_cast<float>(0x3A888889u));
  } else {
    BlendOver(&weather->cloudCover, cloud, std::bit_cast<float>(0x3C2AAAABu));
    BlendOver(&weather->precipitationLevel, rain, std::bit_cast<float>(0x3BAAAAABu));
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824132F8, entitySceneControlPinataWeatherController_meHandleLightLevels);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataWeatherControllerInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataWeatherController, entitySceneControlPinataWeatherControllerClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataWeatherController), serialise::SerialiseFuncOf<Inst, entitySceneControlPinataWeatherControllerInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
