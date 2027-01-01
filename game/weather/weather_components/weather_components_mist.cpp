// weather_components_mist, native: morning mist (type 10). After a wet night the mist effect rises in its hours and
// fades out at a random time; a script override can bring it in and out at any time.

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/fx/fx.h"
#include "game/weather/weather_support.h"
#include "core/native.h"

namespace detip::native::weather {

namespace {

constexpr float kEndTimeOffset = std::bit_cast<float>(0x3E99999Au);  // 0.3 hours, 0x8210AA10
constexpr float kDaysPerSecond = std::bit_cast<float>(0x37422E45u);                       // 1 / 86400, 0x82161198
constexpr float kHoursPerDay = 24.0f;                                                       // 0x821611D8
constexpr double kOverrideFadePerSecond = std::bit_cast<double>(0x3FB999999999999Aull);   // 0.1, 0x82161C70
constexpr float kDayStart = 6.0f;                                                           // 0x821319B0
constexpr float kDayEnd = 18.0f;                                                            // 0x8212B3E0
constexpr double kFadeOutHours = std::bit_cast<double>(0x3FF4CCCCCCCCCCCDull);            // 1.3, 0x82161C68
constexpr float kNaturalFadePerSecond = std::bit_cast<float>(0x3CE978D5u);                // 0.0285, 0x82161C60

// A new effectPinataMist in the scene with the mist's texture (operator new, then its constructor), or null when the
// allocation fails.
fx::effectPinataMist* NewMistEffect(mistInstance_s* mist, app::appScene_s* scene) {
  void* memory = Allocate(sizeof(fx::effectPinataMist));
  if (memory == nullptr) {
    return nullptr;
  }
  return fx::effectPinataMist__effectPinataMist(memory, scene, mist->textureAid);
}

}  // namespace

// mist_GetFunctions(): the mist component's function table (0x82BDAFD4).
weatherComponentFunctions_s* mist_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({mist_SizeOf, meMistConstructor, meDesaturationDestructor, meMistReInitialise, meMistTick, nullptr, nullptr, nullptr});
  return table;
}
DETIP_NATIVE(sub_8229EA60, mist_GetFunctions);

// mist_SizeOf(): the bytes of a mistInstance_s.
uint32_t mist_SizeOf() {
  return sizeof(mistInstance_s);
}
DETIP_NATIVE(sub_8229EA70, mist_SizeOf);

// meMistConstructor(instance, definition, weather, listHead): the base linked in and the settings copied. Returns 1 on
// failure.
int32_t meMistConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, mist_GetFunctions(), weather, listHead, [&] { return meMistReInitialise(instance, definition); });
}
DETIP_NATIVE(sub_8229EA78, meMistConstructor);

// meDesaturationDestructor(instance): the instance unlinked. The destructor of every component with nothing of its own
// to free (desaturation, fog, heat haze, mist).
void meDesaturationDestructor(weatherComponentBaseInstance_s* instance) {
  if (instance == nullptr) {
    return;
  }
  base_Destructor(instance);
}
DETIP_NATIVE(sub_8229EAE8, meDesaturationDestructor);

// meMistReInitialise(instance, definition): the texture aid and the hours copied, the end hours 0.3 later than the
// definition's, and the mist off. Returns 1 without an instance or a definition.
int32_t meMistReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  mistInstance_s* mist = As<mistInstance_s>(instance);
  const mistDefinition_s* source = DefinitionAs<mistDefinition_s>(definition);
  CopyAssetId(mist->textureAid, source->textureAid);
  mist->startTime = source->startTime;
  const float endMin = source->endMin + kEndTimeOffset;
  mist->endTimeMin = endMin;
  mist->endTimeMax = source->endMax + kEndTimeOffset;
  mist->wetNight = 0;
  mist->endTime = endMin;
  mist->state = kMistOff;
  mist->alpha = 0.0f;
  return 0;
}
DETIP_NATIVE(sub_8229EAF8, meMistReInitialise);

// meMistTick(instance): the script override applied when it changed (on: the effect made and fading in; off: fading
// out), then the state run: off follows the natural mist, fading in and out move the strength by 0.1 a second.
void meMistTick(weatherComponentBaseInstance_s* instance) {
  mistInstance_s* mist = As<mistInstance_s>(instance);
  weatherObject_s* weather = instance->parent;
  app::appScene_s* scene = weather->scene;
  const pinata::pinataClockState_s* clockState = app::appSceneGetClockState(scene);
  const float hour = pinata::pinataClockStateGetSecondsOfDay(clockState) * kDaysPerSecond * kHoursPerDay;
  const float dt = SceneDeltaSeconds(scene);

  if (weather->mistOverrideChanged != 0) {
    weather->mistOverrideChanged = 0;
    const bool overrideOn = instance->parent->isMistOverrideActive != 0;
    const uint32_t state = mist->state;
    if (overrideOn) {
      if (state == kMistOff || state == kMistFadingOut) {
        fx::effectPinataMist* effect = mist->mistEffect;
        mist->state = kMistFadingIn;
        if (effect == nullptr) {
          mist->mistEffect = NewMistEffect(mist, scene);
        }
        mist->startTime = hour;
      }
    } else if (state == kMistOn || state == kMistFadingIn) {
      mist->endTime = hour;
      mist->state = kMistFadingOut;
    }
  }

  switch (mist->state) {
    case kMistOff:
      meTickNaturalMist(instance, mist, scene, hour);
      break;
    case kMistFadingIn: {
      fx::effectPinataMist* effect = mist->mistEffect;
      const float raised = static_cast<float>(mist->alpha + dt * kOverrideFadePerSecond);
      mist->alpha = std::min(raised, 1.0f);
      effect->alpha = mist->alpha;
      if (!(mist->alpha < 1.0f)) {
        mist->state = kMistOn;
      }
      break;
    }
    case kMistOn:
      mist->mistEffect->alpha = 1.0f;
      if (instance->parent->isMistOverrideActive == 0) {
        mist->endTime = hour;
        mist->state = kMistFadingOut;
      }
      break;
    case kMistFadingOut: {
      fx::effectPinataMist* effect = mist->mistEffect;
      const float lowered = static_cast<float>(mist->alpha - dt * kOverrideFadePerSecond);
      mist->alpha = std::max(0.0f, lowered);
      effect->alpha = mist->alpha;
      if (!(mist->alpha > 0.0f)) {
        mist->state = kMistOff;
        fx::effectMainKillEffect(&mist->mistEffect->base);
        mist->mistEffect = nullptr;
      }
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_8229EBA8, meMistTick);

// meTickNaturalMist(instance, mist, scene, hour): the natural mist. A night with rain makes the next morning wet; the
// mist shows from its start hour to its end hour on a wet morning, made when it starts with an end hour drawn between
// its two, and cut short by rain. It fades in at 0.0285 a second and out over the last 1.3 hours. Outside its hours the
// effect is killed. instance and mist are the same instance; the first is only used for the weather object.
void meTickNaturalMist(const weatherComponentBaseInstance_s* instance, mistInstance_s* mist, app::appScene_s* scene, float hour) {
  const float dt = SceneDeltaSeconds(scene);
  const pinata::pinataClockState_s* clockState = app::appSceneGetClockState(scene);
  if (support::supportPinataTimeIsBetweenHours(clockState, kDayStart, kDayEnd) == 0) {
    if (instance->parent->precipitationLevel.value > 0.0f) {
      mist->wetNight = 1;
    }
  } else if (hour > mist->endTimeMin) {
    mist->wetNight = 0;
  }

  if (!(hour > mist->startTime) || hour >= mist->endTime) {
    if (mist->mistEffect != nullptr) {
      fx::effectMainKillEffect(&mist->mistEffect->base);
      mist->mistEffect = nullptr;
    }
    return;
  }

  const bool raining = instance->parent->precipitationLevel.value > 0.0f;
  if (mist->wetNight != 0) {
    if (raining) {
      mist->endTime = hour;
    } else if (mist->mistEffect == nullptr) {
      mist->mistEffect = NewMistEffect(mist, scene);
      const float random = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
      const float endMin = mist->endTimeMin;
      mist->endTime = endMin + (mist->endTimeMax - endMin) * (random - 1.0f);
    }
  } else if (raining) {
    mist->endTime = hour;
  }

  fx::effectPinataMist* effect = mist->mistEffect;
  if (effect == nullptr) {
    return;
  }
  const bool fadingOut = static_cast<double>(hour) > static_cast<double>(mist->endTime) - kFadeOutHours;
  if (hour > mist->startTime && !fadingOut) {
    const float raised = mist->alpha + dt * kNaturalFadePerSecond;
    mist->alpha = std::min(raised, 1.0f);
    effect->alpha = mist->alpha;
  } else {
    if (fadingOut) {
      const float lowered = mist->alpha - dt * kNaturalFadePerSecond;
      mist->alpha = std::max(0.0f, lowered);
    }
    effect->alpha = mist->alpha;
  }
}
DETIP_NATIVE(sub_8229EE08, meTickNaturalMist);

}  // namespace detip::native::weather
