#pragma once

// entity_scenecontrol_pinata_competition_sounds, native: the looping sounds of the competition controllers (the race
// keeps 3, the show 8). Both inline the same code over their own table, so it lives here once.
//
// A looping sound (100 bytes on the guest) is the sound's token, its sfx unit (whose cue, runTimeVolumeScale and rpc
// the fade drives), the fade's length, the fade left and the sound's own volume.

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar_types.h"  // scene::sceneSfxUnit_s (scene_sfx_types.h has it too, but clashes with avatar_types.h)
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competition_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "ml/ml_spline.h"

namespace detip::native::entity::scenecontrol {

// competitionLoopingSound_s (name proposed): one looping sound of a competition controller.
struct competitionLoopingSound_s {
  uint32_t token;             // +0x00 the sound's cue hash, handed to the request as its token
  scene::sceneSfxUnit_s unit;  // +0x04 its cue (+0x0C), its volume now (+0x40), its rpc value (+0x54)
  float fadeLength;           // +0x58
  float fadeLeft;             // +0x5C
  float volume;               // +0x60
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(competitionLoopingSound_s) == 100 && offsetof(competitionLoopingSound_s, fadeLength) == 88 && offsetof(competitionLoopingSound_s, volume) == 96);
#endif

namespace competition {

// The fade's 6 spline keys (0x821302A0) and the longest fade a sound keeps when another starts (0x8212BF74).
inline constexpr float kFadeCurve[6] = {1.0f, 1.0f, 1.0f, 0.95f, 0.7f, 0.0f};
inline constexpr float kFadeMax = 0.75f;

// A looping sound's sfx unit released.
inline void ReleaseSound(app::appScene_s* scene, competitionLoopingSound_s* sound) {
  scene::sceneSfxUnitRelease(app::appSceneGetSfx(scene), &sound->unit);
}

inline bool IsPlaying(const competitionLoopingSound_s* sound) {
  return audio::audioCueGetPlayingStatus(sound->unit.sfxRef) != 0;
}

// Each playing sound of the table whose fade ran out (0 or less) is released; one with more than 0.75 seconds of fade
// left is cut to 0.75.
inline void EndOrShortenFades(app::appScene_s* scene, competitionLoopingSound_s* sounds, uint32_t count) {
  for (uint32_t i = 0; i < count; ++i) {
    competitionLoopingSound_s* const sound = &sounds[i];
    if (!IsPlaying(sound)) {
      continue;
    }
    const float left = sound->fadeLeft;
    if (!(left > 0.0f)) {
      ReleaseSound(scene, sound);
      sound->fadeLeft = 0.0f;
    } else if (!(left <= kFadeMax)) {
      sound->fadeLeft = kFadeMax;
    }
  }
}

// Looping sound `index` of the table starts again: a playing one is released first, the others' fades end or are
// shortened, then the sound is requested at its volume and its fade starts over.
inline void PlaySound(app::appScene_s* scene, competitionLoopingSound_s* sounds, uint32_t count, uint32_t index) {
  competitionLoopingSound_s* const sound = &sounds[index];
  if (IsPlaying(sound)) {
    ReleaseSound(scene, sound);
    sound->fadeLeft = 0.0f;
  }
  EndOrShortenFades(scene, sounds, count);
  scene::sceneSfxUnitRequestHash(app::appSceneGetSfx(scene), &sound->unit, 0, nullptr, &sound->token, 4, nullptr, 0, sound->volume);
  sound->fadeLeft = sound->fadeLength;
}

// Each playing sound's fade runs down by the scene's step (none while its time stands still or is NaN); a sound whose
// fade ran out is released, the others take the fade curve's volume times their own, at most 1.
inline void TickSounds(app::appScene_s* scene, competitionLoopingSound_s* sounds, uint32_t count) {
  const float step = SceneStepWhileRunning(scene);
  for (uint32_t i = 0; i < count; ++i) {
    competitionLoopingSound_s* const sound = &sounds[i];
    if (!IsPlaying(sound)) {
      continue;
    }
    const float left = sound->fadeLeft - step;
    sound->fadeLeft = left;
    if (!(left > 0.0f)) {
      if (IsPlaying(sound)) {
        ReleaseSound(scene, sound);
        sound->fadeLeft = 0.0f;
      }
      continue;
    }
    const float curve = ml::mlSplineCatmullRom(6, 1.0f - left / sound->fadeLength, kFadeCurve, 0);
    float volume = curve * sound->volume;
    volume = std::min(1.0f, volume);
    sound->unit.runTimeVolumeScale = volume;
  }
}

}  // namespace competition

}  // namespace detip::native::entity::scenecontrol
