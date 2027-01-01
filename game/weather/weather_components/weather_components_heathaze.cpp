// weather_components_heathaze, native: the heat haze (type 9), a scrolling noise the post process distorts the screen
// with on clear hot days. It fades in after the sky has been clear for long enough within its hours, fades out when
// clouds come or the hours end, and its noise scrolls with time and with the camera's turning.

#include <bit>
#include <cmath>

#include "game/cam/cam.h"
#include "game/weather/weather_support.h"
#include "math/math_vec.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_quat_b2.h"
#include "core/native.h"

namespace detip::native::weather {

namespace {

namespace fpu = ml::fpu;

constexpr float kDaysPerSecond = std::bit_cast<float>(0x37422E45u);         // 1 / 86400, 0x82161198
constexpr float kCloudyCover = std::bit_cast<float>(0x3D4CCCCDu);           // 0.05, 0x820CC434
constexpr float kFadeOutDays = std::bit_cast<float>(0x3CAAAAABu);           // 1 / 48, 0x82161828
constexpr float kDaysPerHour = std::bit_cast<float>(0x3D2AAAABu);           // 1 / 24, 0x821612BC
constexpr float kFadeInLeadHours = 2.0f;                                     // 0x820E6F80
constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ull);     // 0x821612B0
constexpr double kPitchScroll = std::bit_cast<double>(0x3FE428F5C28F5C29ull);  // 0.63, 0x82161820
constexpr float kYawScroll = 0.5f;                                           // 0x820CC70C
constexpr float kAmountScale = std::bit_cast<float>(0x3A83126Fu);           // 0.001, 0x8204A4A0

// A turn in radians brought into -pi to pi through the turns it makes, rounded to the nearest whole one in double.
float WrapTurn(float turns) {
  const float whole = static_cast<float>(fpu::ConvertToInt64(turns));
  return static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPi);
}

}  // namespace

// heatHaze_GetFunctions(): the heat haze component's function table (0x82BDB034).
weatherComponentFunctions_s* heatHaze_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({heatHaze_SizeOf, meHeatHazeConstructor, meDesaturationDestructor, meHeatHazeReInitialise, meHeatHazeTick, nullptr, nullptr, nullptr});
  return table;
}
DETIP_NATIVE(sub_8229CCF0, heatHaze_GetFunctions);

// heatHaze_SizeOf(): the bytes of a heatHazeInstance_s.
uint32_t heatHaze_SizeOf() {
  return sizeof(heatHazeInstance_s);
}
DETIP_NATIVE(sub_8229CD00, heatHaze_SizeOf);

// meHeatHazeConstructor(instance, definition, weather, listHead): the base linked in and the settings copied. Returns 1
// on failure.
int32_t meHeatHazeConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, heatHaze_GetFunctions(), weather, listHead, [&] { return meHeatHazeReInitialise(instance, definition); });
}
DETIP_NATIVE(sub_8229CD08, meHeatHazeConstructor);

// meHeatHazeReInitialise(instance, definition): the running state cleared and the eight settings copied from the
// definition (the noise tiling and scroll speeds, the strength, then the pinata parameters: the clear time it takes and
// its hours). Returns 1 without an instance or a definition.
int32_t meHeatHazeReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  heatHazeInstance_s* haze = As<heatHazeInstance_s>(instance);
  const heatHazeDefinition_s* source = DefinitionAs<heatHazeDefinition_s>(definition);
  haze->amount = 0.0f;
  haze->scrollX = 0.0f;
  haze->scrollY = 0.0f;
  haze->lastCamPitch = 0.0f;
  haze->lastCamYaw = 0.0f;
  haze->clearTime = 0.0f;
  haze->noiseTileX = source->noiseTileX;
  haze->noiseTileY = source->noiseTileY;
  haze->scrollXPerSec = source->scrollXPerSec;
  haze->scrollYPerSec = source->scrollYPerSec;
  haze->maxAmount = source->maxAmount;
  haze->minClearTime = source->minClearTime;
  haze->startTime = source->startTime;
  haze->endTime = source->endTime;
  return 0;
}
DETIP_NATIVE(sub_8229CD78, meHeatHazeReInitialise);

// meHeatHazeTick(instance): the haze's fade and scroll for this frame, handed to the post process.
void meHeatHazeTick(weatherComponentBaseInstance_s* instance) {
  heatHazeInstance_s* haze = As<heatHazeInstance_s>(instance);
  const weatherObject_s* weather = instance->parent;
  const app::appScene_s* scene = weather->scene;
  const float dt = SceneDeltaSeconds(scene);
  const pinata::pinataClockState_s* clockState = app::appSceneGetClockState(weather->scene);
  const float dtDays = pinata::pinataClockStateGetSecondsDelta(clockState) * kDaysPerSecond;
  const bool cloudy = weather->cloudCover.value > kCloudyCover;
  mlFloatBlend_s* fade = &haze->fadeBlend;

  if (haze->active != 0) {
    if (cloudy || support::supportPinataTimeIsBetweenHours(clockState, haze->startTime, haze->endTime) == 0) {
      // Fade out over half an hour.
      const float to = ml::mlInterpKeepInRange(fade, 0.0f);
      fade->from = fade->value;
      fade->to = to;
      fade->elapsedTime = 0.0f;
      fade->blendTime = kFadeOutDays;
      if (cloudy) {
        haze->clearTime = 0.0f;
      }
    }
    ml::mlInterpUpdate(fade, dtDays);
    const float amount = fade->value;
    haze->amount = amount;
    if (!(amount > 0.0f)) {
      haze->active = 0;
    }
  } else {
    if (!cloudy) {
      haze->clearTime += dtDays;
    } else {
      haze->clearTime = 0.0f;
    }
    if (haze->clearTime > haze->minClearTime * kDaysPerHour) {
      if (support::supportPinataTimeIsBetweenHours(clockState, haze->startTime, haze->endTime - kFadeInLeadHours) != 0) {
        // Fade in over an hour, up to the full strength. The original tests the blend's address mlInterpInit leaves
        // in r3, which is never 0.
        ml::mlInterpInit(fade, 0.0f, 0.0f, haze->maxAmount, 0);
        const float to = ml::mlInterpKeepInRange(fade, haze->maxAmount);
        const float from = fade->value;
        fade->to = to;
        fade->from = from;
        fade->blendTime = kDaysPerHour;
        fade->elapsedTime = 0.0f;
        haze->active = 1;
      }
    }
    haze->amount = 0.0f;
  }

  // The noise scrolls with time, and with the camera's turning since the last frame.
  const ml::mlQuat orientation = cam::camMainGetWorkspace()->virtCam->quat;
  ml::mlQuat normalised;
  ml::mlRot_s pyr;
  math::mathQuatNormalize(&orientation, &normalised);
  ml::mlQuatGetRotPYR(&normalised, &pyr);
  const float pitch = pyr.p;
  const float pitchTurns = (haze->lastCamPitch - pitch) * ml::kInverseTwoPi;
  const float yawTurns = (haze->lastCamYaw - pyr.y) * ml::kInverseTwoPi;
  haze->lastCamPitch = pitch;
  haze->lastCamYaw = pyr.y;

  const float noiseTileX = haze->noiseTileX;
  const float noiseTileY = haze->noiseTileY;
  const float scrollXStep = haze->scrollXPerSec * dt;
  const float pitchScroll = WrapTurn(pitchTurns) * noiseTileY;
  const float yawScroll = WrapTurn(yawTurns) * noiseTileX;
  const float scrollY = static_cast<float>(haze->scrollY + pitchScroll * kPitchScroll);
  haze->scrollX = yawScroll * kYawScroll + scrollXStep + haze->scrollX;
  haze->scrollY = scrollY + haze->scrollYPerSec * dt;
  while (haze->scrollX > 1.0f) {
    haze->scrollX -= 1.0f;
  }
  while (haze->scrollY > 1.0f) {
    haze->scrollY -= 1.0f;
  }

  weatherPostHeatHaze_s* params = post::postGetHeatHazeParams();
  params->noiseTileX = noiseTileX;
  params->amount = haze->amount * kAmountScale;
  params->noiseTileY = noiseTileY;
  params->scrollX = haze->scrollX;
  params->scrollY = haze->scrollY;
}
DETIP_NATIVE(sub_8229CE00, meHeatHazeTick);

}  // namespace detip::native::weather
