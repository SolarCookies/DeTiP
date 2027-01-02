// pinataactor_speechphrase_inst, native: a phrase a pinata speaks: its audio (on the talker in 3D, or a scene sound
// unit of its own), its speech events, and the mouth movement that follows the audio's progress.

#include <algorithm>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_accessory_pending.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_sfx.h"
#include "ml/ml_fpu.h"
#include "platform/platform_log.h"

namespace detip::native::pinataactor {

namespace {

// The cue playing statuses the mouth follows.
constexpr int32_t kCueStatusPlaying = 5;
constexpr int32_t kCueStatusPlayingLooped = 6;
constexpr int32_t kCueStatusTakenOver = 1;  // a unit's cue another owner holds

// The scene units' state of the scene a phrase of its own plays in.
constexpr int32_t kSceneStateLoading = 2;

// The phrase's cue: the talker's sound unit's in 3D, else its own unit's, 0 for none. `has` is false when the
// phrase has no unit at all.
uint32_t PhraseCue(const pinataactorSpeechPhrase_s* phrase, bool* has) {
  *has = true;
  if (phrase->is3D != 0) {
    return avatar::avatarInstGetSfxUnit(phrase->talker)->sfxRef;
  }
  const scene::sceneSfxUnit_s* unit = phrase->unit;
  if (unit == nullptr) {
    *has = false;
    return 0;
  }
  return unit->sfxRef;
}

// What a phrase without an asset holds: no text and no sound. The original reads the same from address 0, where
// everything is zero.
const pinataactorSpeechPhraseAsset_s& EmptyPhrase() {
  static const pinataactorSpeechPhraseAsset_s empty;
  return empty;
}

const support::supportPinataSpeechPhrase_s* AsSpeaker(const pinataactorSpeechPhrase_s* phrase) {
  return reinterpret_cast<const support::supportPinataSpeechPhrase_s*>(phrase);
}

}  // namespace

// pinataactorSpeechPhraseInit(aid): a new phrase of the asset, silent, with no duration yet. An aid no asset has gives
// the empty phrase, so a phrase always has data.
pinataactorSpeechPhrase_s* pinataactorSpeechPhraseInit(const char* aid) {
  pinataactorSpeechPhrase_s* phrase = static_cast<pinataactorSpeechPhrase_s*>(gl::glMemAlloc(sizeof(pinataactorSpeechPhrase_s)));
  const pinataactorSpeechPhraseAsset_s* data = static_cast<const pinataactorSpeechPhraseAsset_s*>(asset::assetManOpen(aid));
  if (data == nullptr) {
    platform::LogWarn("speech: no phrase asset \"{}\", an empty phrase is used", aid);
    data = &EmptyPhrase();
  }
  phrase->data = data;
  phrase->talker = nullptr;
  phrase->unit = nullptr;
  phrase->scene = nullptr;
  phrase->duration = -1.0f;
  phrase->eventsStarted = 0;
  phrase->timer = 0.0f;
  phrase->is3D = 0;
  phrase->speaking = 0;
  phrase->flags = 0;
  return phrase;
}
DETIP_NATIVE(sub_82510D90, pinataactorSpeechPhraseInit);

// pinataactorSpeechPhraseRelease(phrase): the asset closed, the cue's callbacks cleared, the sound released (and its
// own unit freed), the speech events stopped, and the phrase freed.
void pinataactorSpeechPhraseRelease(pinataactorSpeechPhrase_s* phrase) {
  if (phrase->data.get() != &EmptyPhrase()) {
    asset::assetManCloseData(phrase->data.get());
  }
  phrase->data = nullptr;
  bool has = false;
  const uint32_t cue = PhraseCue(phrase, &has);
  if (cue != 0) {
    audio::audioCueSetPreparedCallback(cue, nullptr, nullptr);
    audio::audioCueSetStoppedCallback(cue, nullptr, nullptr);
  }
  avatar::avatarInst_s* talker = phrase->talker;
  if (phrase->is3D != 0 && talker != nullptr) {
    scene::sceneSfxUnitRelease(app::appSceneGetSfx(avatar::avatarInstGetScene(talker)), avatar::avatarInstGetSfxUnit(talker));
  } else if (phrase->unit != nullptr) {
    scene::sceneSfxUnitRelease(app::appSceneGetSfx(phrase->scene), phrase->unit);
    gl::glMemFree(phrase->unit);
    phrase->unit = nullptr;
    phrase->scene = nullptr;
  }
  if (phrase->eventsStarted != 0) {
    pinatajuice::pinatajuiceSpeechEventsStop(avatar::avatarInstGetJuice(phrase->talker));
    phrase->eventsStarted = 0;
  }
  phrase->talker = nullptr;
  phrase->speaking = 0;
  phrase->flags = 0;
  gl::glMemFree(phrase);
}
DETIP_NATIVE(sub_82510E20, pinataactorSpeechPhraseRelease);

// pinataactorSpeechPhraseStartSpeaking(phrase, talker, is3D): the phrase spoken by talker: its sound played (when it
// has one) with the talker's speech events, the duration unknown until the cue is prepared.
void pinataactorSpeechPhraseStartSpeaking(pinataactorSpeechPhrase_s* phrase, avatar::avatarInst_s* talker, uint32_t is3D) {
  const pinataactorSpeechPhraseAsset_s* data = phrase->data;
  phrase->is3D = is3D;
  phrase->talker = talker;
  const char* name = data->soundName.c_str();
  if (name != nullptr && static_cast<int8_t>(name[0]) != 0) {
    MePlayAudio(phrase);
    avatar::avatarInst_s* speaker = phrase->talker;
    if (speaker != nullptr && avatar::avatarInstGetJuice(speaker) != nullptr) {
      pinatajuice::pinatajuiceSpeechEventsStart(avatar::avatarInstGetJuice(speaker), AsSpeaker(phrase));
      phrase->eventsStarted = 1;
    }
  }
  phrase->speaking = 1;
  phrase->duration = -1.0f;
  phrase->timer = 0.0f;
}
DETIP_NATIVE(sub_82510F28, pinataactorSpeechPhraseStartSpeaking);

// pinataactorSpeechPhraseTick(phrase, secs): the cue's callbacks set once; while the audio plays, the duration taken
// when the cue is prepared (returning 1 that tick) and the talker's mouth set to the progress (0 to 1, fsel clamped,
// into the juice's speech events time); once it stopped, the speech events stopped. Returns 1 on the tick the cue was
// prepared.
uint32_t pinataactorSpeechPhraseTick(pinataactorSpeechPhrase_s* phrase, float secs) {
  uint32_t prepared = 0;
  if (phrase->speaking != 0 && (phrase->flags & kSpeechPhraseCallbacksSet) == 0) {
    bool has = false;
    const uint32_t cue = PhraseCue(phrase, &has);
    if (cue != 0) {
      audio::audioCueSetPreparedCallback(cue, MeSpeechCuePreparedCallback, phrase);
      audio::audioCueSetStoppedCallback(cue, MeSpeechCueStoppedCallback, phrase);
      phrase->flags = static_cast<uint8_t>(phrase->flags | kSpeechPhraseCallbacksSet);
    }
  }
  if (pinataactorSpeechPhraseIsAudioActive(phrase) == 0) {
    if (phrase->eventsStarted != 0 && (phrase->flags & kSpeechPhraseStopped) != 0) {
      phrase->flags = static_cast<uint8_t>(phrase->flags & ~kSpeechPhraseStopped);
      pinatajuice::pinatajuiceSpeechEventsStop(avatar::avatarInstGetJuice(phrase->talker));
      phrase->eventsStarted = prepared;
    }
    return prepared;
  }
  const uint8_t flags = phrase->flags;
  if ((flags & kSpeechPhrasePrepared) != 0) {
    phrase->flags = static_cast<uint8_t>(flags & ~kSpeechPhrasePrepared);
    bool has = false;
    const uint32_t cue = PhraseCue(phrase, &has);
    if (cue != 0) {
      phrase->duration = audio::audioCueGetDuration(cue);
    }
    prepared = 1;
  }
  bool has = false;
  const uint32_t cue = PhraseCue(phrase, &has);
  if (!has || cue == 0) {
    return prepared;
  }
  const int32_t status = audio::audioCueGetPlayingStatus(cue);
  if (status != kCueStatusPlaying && status != kCueStatusPlayingLooped) {
    return prepared;
  }
  if (static_cast<uint8_t>(audio::audioCueIsPaused(cue)) != 0) {
    return prepared;
  }
  const float duration = phrase->duration;
  if (!(duration > 0.0f)) {
    return prepared;
  }
  phrase->timer += secs;
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(phrase->talker);
  const float progress = phrase->timer / duration;
  juice->speechevents.time = std::min(std::max(0.0f, progress), 1.0f);
  return prepared;
}
DETIP_NATIVE(sub_82510FD8, pinataactorSpeechPhraseTick);

// pinataactorSpeechPhraseIsAudioActive(phrase): nonzero while the phrase's sound plays: the talker's unit in 3D, else
// its own unit, unless that unit is queued on one of the scene sound player's channels while its cue reports status 1
// (another owner took it over).
uint32_t pinataactorSpeechPhraseIsAudioActive(pinataactorSpeechPhrase_s* phrase) {
  if (phrase->speaking == 0) {
    return 0;
  }
  avatar::avatarInst_s* talker = phrase->talker;
  if (talker == nullptr) {
    return 0;
  }
  if (phrase->is3D != 0) {
    return static_cast<uint32_t>(scene::sceneSfxUnitIsActive(app::appSceneGetSfx(avatar::avatarInstGetScene(talker)), avatar::avatarInstGetSfxUnit(talker)));
  }
  if (phrase->unit == nullptr) {
    return 0;
  }
  const uint32_t active = static_cast<uint32_t>(scene::sceneSfxUnitIsActive(app::appSceneGetSfx(phrase->scene), phrase->unit));
  scene::sceneSfx_s* sfx = app::appSceneGetSfx(phrase->scene);
  scene::sceneSfxUnit_s* unit = phrase->unit;
  thread::threadSpinLockNested_s* lock = scene::sceneSfxGetLock(sfx);
  thread::threadSpinLockNestedLock(lock);
  const bool owned = scene::sceneSfxUnitIsOnActiveList(sfx, unit);
  thread::threadSpinLockNestedUnlock(lock);
  if (!owned) {
    return active;
  }
  return audio::audioCueGetPlayingStatus(unit->sfxRef) == kCueStatusTakenOver ? 0u : active;
}
DETIP_NATIVE(sub_825111D8, pinataactorSpeechPhraseIsAudioActive);

// MePlayAudio(phrase): the phrase's sound played: on the talker in 3D, else on a new scene sound unit in the scene of
// the first unit in state 2 (or the talker's scene).
void MePlayAudio(pinataactorSpeechPhrase_s* phrase) {
  if (phrase->is3D != 0) {
    avatar::avatarSfxRequestExecDefault(phrase->talker, 1u, phrase->data->soundName.c_str(), 0u, 0u, 0u, 1.0f);
    return;
  }
  scene::sceneSfxUnit_s* unit = static_cast<scene::sceneSfxUnit_s*>(gl::glMemAlloc(sizeof(scene::sceneSfxUnit_s)));
  phrase->unit = unit;
  scene::sceneSfxUnitInit(unit);
  app::appScene_s* scene = appSceneGetSceneInState(kSceneStateLoading);
  phrase->scene = scene;
  if (scene == nullptr) {
    phrase->scene = avatar::avatarInstGetScene(phrase->talker);
  }
  scene::sceneSfxUnitRequestPlay(app::appSceneGetSfx(phrase->scene), phrase->unit, 0u, nullptr, phrase->data->soundName.c_str(), 0u, nullptr, 1.0f);
}
DETIP_NATIVE(sub_82511318, MePlayAudio);

// MeSpeechCuePreparedCallback(token, handle, phrase): the phrase's cue is prepared.
void MeSpeechCuePreparedCallback([[maybe_unused]] uint32_t token, [[maybe_unused]] uint32_t handle, void* data) {
  pinataactorSpeechPhrase_s* phrase = static_cast<pinataactorSpeechPhrase_s*>(data);
  phrase->flags = static_cast<uint8_t>(phrase->flags | kSpeechPhrasePrepared);
}
DETIP_NATIVE(sub_82511420, MeSpeechCuePreparedCallback);

// MeSpeechCueStoppedCallback(token, handle, phrase): the phrase's cue stopped.
void MeSpeechCueStoppedCallback([[maybe_unused]] uint32_t token, [[maybe_unused]] uint32_t handle, void* data) {
  pinataactorSpeechPhrase_s* phrase = static_cast<pinataactorSpeechPhrase_s*>(data);
  phrase->flags = static_cast<uint8_t>(phrase->flags | kSpeechPhraseStopped);
}
DETIP_NATIVE(sub_82511430, MeSpeechCueStoppedCallback);

}  // namespace detip::native::pinataactor

namespace detip::native::support {

const char* supportPinataSpeechPhraseGetEventsTag(const supportPinataSpeechPhrase_s* phrase) {
  return reinterpret_cast<const pinataactor::pinataactorSpeechPhrase_s*>(phrase)->data->eventsTag.c_str();
}

}  // namespace detip::native::support
