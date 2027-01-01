// desc_execute_audiovolumes, native: executing the audio category volumes component: the three category volumes and
// the gamma.

#include <algorithm>

#include "core/native.h"
#include "game/desc/desc.h"
#include "game/desc/desc_pending.h"
#include "game/desc/desc_support.h"
#include "game/net/net_pending.h"
#include "lib/fwaudio/audiosystemwrapper.h"

namespace detip::native::desc {

namespace {

constexpr uint32_t kSkipExecute = 0x10000;
constexpr uint32_t kGammaCustom = 4;

// The component's data: the sound effect, speech and music volumes, a fourth word, then the gamma's TV type, its
// brightness and its contrast.
constexpr uint32_t kSfx = 68;
constexpr uint32_t kSpeech = 72;
constexpr uint32_t kMusic = 76;
constexpr uint32_t kTvType = 84;
constexpr uint32_t kBrightness = 88;
constexpr uint32_t kContrast = 92;

// A volume held to [0, 1] (a NaN stays a NaN, as the original's compares let it).
float ClampVolume(float volume) {
  if (volume < 0.0f) {
    return 0.0f;
  }
  return std::min(volume, 1.0f);
}

}  // namespace

// The saved category volumes (0x82BF73EC), full until a profile's component sets them, as the guest's data starts.
float* descAudioVolumesGet() {
  static float volumes[4] = {1.0f, 1.0f, 1.0f, 1.0f};
  return volumes;
}

// descExecuteAudioCategoryVolumes(garden, desc, flags): unless the flags skip it, the sound effect, music and speech
// volumes saved and set (clamped to [0, 1]), and the gamma set to the component's TV type, then to its brightness as a
// custom type, and its contrast, each update made only on a change.
uint32_t descExecuteAudioCategoryVolumes([[maybe_unused]] void* garden, uint8_t* desc, uint32_t flags) {
  if ((flags & kSkipExecute) != 0) {
    return 0;
  }
  float* volumes = descAudioVolumesGet();
  const float sfx = ClampVolume(At<float>(desc, kSfx));
  volumes[0] = sfx;
  audio::audioCategorySetVolume("Sfx", sfx, 0.0f);
  const float music = ClampVolume(At<float>(desc, kMusic));
  volumes[2] = music;
  audio::audioCategorySetVolume("Music", music, 0.0f);
  const float speech = ClampVolume(At<float>(desc, kSpeech));
  volumes[1] = speech;
  audio::audioCategorySetVolume("Speech", speech, 0.0f);

  uint32_t* tvType = draw::drawGammaTvType();
  float* brightness = draw::drawGammaBrightness();
  const uint32_t preset = At<uint32_t>(desc, kTvType);
  const float presetBrightness = draw::drawGammaTvBrightness()[preset];
  if (*tvType != preset || *brightness != presetBrightness) {
    *tvType = preset;
    *brightness = presetBrightness;
    draw::meUpdate();
  }
  const float value = At<float>(desc, kBrightness);
  if (*brightness != value) {
    *brightness = value;
    *tvType = kGammaCustom;
    draw::meUpdate();
  }
  float* contrast = draw::drawGammaContrast();
  const float wanted = At<float>(desc, kContrast);
  if (*contrast != wanted) {
    *contrast = wanted;
    draw::meUpdate();
  }
  return 0;
}
DETIP_NATIVE(sub_822EF170, descExecuteAudioCategoryVolumes);

}  // namespace detip::native::desc

namespace detip::native::audio {

// The movies' volume: the fourth of the saved volumes (0x82BF73F8), which the movie player reads for every movie it
// starts; the audio volumes component sets only the first three, so it stays full.
float audioSettingsGetMovieVolume() {
  return desc::descAudioVolumesGet()[3];
}

}  // namespace detip::native::audio
