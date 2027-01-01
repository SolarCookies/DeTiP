// audiocategory, native (stage 1 lib/fwaudio/audiocategory.cpp): AudioCategoryEntry_c, one XACT sound category as
// fwaudio drives it: a volume fading from a start to a target over a time, and a list of ducks, each lowering the
// category toward its own volume over its own time, that end once faded back up. Each tick the volume is the fade
// times the lowest duck, handed to the cue engine when it changed. The duck vector's library functions are here too.
//
// XACT's IXACTEngine::GetCategory, SetVolume and Pause are the cue engine's FindCategory, SetCategoryVolume and
// PauseCategory (docs/native_audio.md 4.3).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/audiocategory.h"
#include "lib/fwaudio/fwaudio_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kFull = 1.0f;               // 0x8209C2E8
constexpr float kSilenceDecibels = -96.0f;  // 0x82161934
constexpr double kDecibelScale = 20.0;      // 0x82062678
constexpr uint32_t kTextBytes = 1024;

constexpr const char* kNoIndexMessage = "AudioCategoryEntry_c::SetVolumeImmediate: couldn't get index of category \"%s\"";             // 0x8209C2F0
constexpr const char* kNoVolumeMessage = "AudioCategoryEntry_c::SetVolumeImmediate: could not set volume of category \"%s\" %x";     // 0x8209C340
constexpr const char* kNoPauseIndexMessage = "AudioCategoryEntry_c::SetPauseImmediate: couldn't get index of category \"%s\"";       // 0x8209C398
constexpr const char* kNoPauseMessage = "AudioCategoryEntry_c::SetPauseImmediate: could not %spause category \"%s\" %x";           // 0x8209C3E8
constexpr const char* kShowFormat = "%s: %.2fdB, %.2f (%.2f) - %d ducks\n";                                                        // 0x8209C438

cue::Engine* Engine() {
  return AudioSystemGlobal()->engine;
}

const char* NameText(const AudioCategoryEntry_c* self) {
  return msstd::StringData(&self->name);
}

// A fade's progress, elapsed / time clamped to 0 to 1 (1 without a time, 0 for a NaN).
float FadeRatio(float elapsed, float time) {
  if (time <= 0.0f) {
    return kFull;
  }
  const float ratio = elapsed / time;
  if (!(ratio >= 0.0f)) {
    return 0.0f;
  }
  return std::min(kFull, ratio);
}

// The duck of an id, null when none.
audioCategoryDuck_s* FindDuck(AudioCategoryEntry_c* self, uint32_t id) {
  for (audioCategoryDuck_s* duck = self->ducks.first; duck != self->ducks.last.get(); ++duck) {
    if (duck->id == id) {
      return duck;
    }
  }
  return nullptr;
}

}  // namespace

// AudioCategoryEntry_c::SetVolumeImmediate(self, volume): the category's volume set in the cue engine now. True when
// it took it; false without an engine or on failure (with a warning).
bool AudioCategoryEntry_c__SetVolumeImmediate(AudioCategoryEntry_c* self, float volume) {
  if (!AudioSystemGlobal()->engine) {
    return false;
  }
  const std::optional<uint16_t> index = Engine()->FindCategory(NameText(self));
  if (!index) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kNoIndexMessage, NameText(self));
    return false;
  }
  const cue::Result result = Engine()->SetCategoryVolume(*index, volume);
  if (result == cue::Result::kOk) {
    return true;
  }
  AudioSystem_c__PrintWarning(AudioSystemGlobal(), kNoVolumeMessage, NameText(self), static_cast<int32_t>(result));
  return false;
}
DETIP_NATIVE(sub_82A6B7C8, AudioCategoryEntry_c__SetVolumeImmediate);

// AudioCategoryEntry_c::SetPauseImmediate(self, pause): the category paused or resumed in the cue engine now, a
// warning when it fails.
void AudioCategoryEntry_c__SetPauseImmediate(AudioCategoryEntry_c* self, bool pause) {
  self->paused = pause ? 1 : 0;
  if (!AudioSystemGlobal()->engine) {
    return;
  }
  const std::optional<uint16_t> index = Engine()->FindCategory(NameText(self));
  if (!index) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kNoPauseIndexMessage, NameText(self));
    return;
  }
  const cue::Result result = Engine()->PauseCategory(*index, pause);
  if (result == cue::Result::kOk) {
    return;
  }
  AudioSystem_c__PrintWarning(AudioSystemGlobal(), kNoPauseMessage, pause ? "" : "un", NameText(self), static_cast<int32_t>(result));
}
DETIP_NATIVE(sub_82A6B8C8, AudioCategoryEntry_c__SetPauseImmediate);

// AudioCategoryEntry_c::Show(self): the category's line of the debug display (its name, volume in decibels, volume,
// target and duck count) handed to the audio system's text callback, in white.
void AudioCategoryEntry_c__Show(AudioCategoryEntry_c* self) {
  char text[kTextBytes] = {};
  AudioSystemTextLine_s line{};
  line.colour[0] = 0;
  line.colour[3] = 255;
  line.colour[1] = 255;
  line.colour[2] = 255;
  line.text = text;
  const int32_t ducks = static_cast<int32_t>(msstd::vector::Size(&self->ducks));
  const float volume = self->volume;
  AudioSystem_c__Instance();
  const float decibels = volume == 0.0f ? kSilenceDecibels : static_cast<float>(std::log10(static_cast<double>(volume)) * kDecibelScale);
  std::snprintf(text, kTextBytes, kShowFormat, NameText(self), static_cast<double>(decibels), static_cast<double>(self->volume), static_cast<double>(self->target), ducks);
  if (AudioSystemTextFunc show = AudioSystem_c__Instance()->showText) {
    show(&line);
  }
}
DETIP_NATIVE(sub_82A6B9D8, AudioCategoryEntry_c__Show);

// stdext::unchecked_copy(first, last, dest) of ducks: each copied. The end of the destination.
audioCategoryDuck_s* stdext__unchecked_copy_audioCategoryDuckPtr(const audioCategoryDuck_s* first, const audioCategoryDuck_s* last, audioCategoryDuck_s* dest) {
  for (; first != last; ++first, ++dest) {
    std::memcpy(dest, first, sizeof(audioCategoryDuck_s));
  }
  return dest;
}
DETIP_NATIVE(sub_82A6BB08, stdext__unchecked_copy_audioCategoryDuckPtr);

// std::vector<audioCategoryDuck>::_Ufill(self, where, count, value): count copies of the duck from where. Their end.
audioCategoryDuck_s* std__vector_audioCategoryDuck___Ufill(audioCategoryDuckVector_s* self, audioCategoryDuck_s* where, uint32_t count, const audioCategoryDuck_s* value) {
  (void)self;
  for (uint32_t i = 0; i < count; ++i) {
    where[i] = *value;
  }
  return where + count;
}
DETIP_NATIVE(sub_82A6BB68, std__vector_audioCategoryDuck___Ufill);

// stdext::_Unchecked_move_backward(first, last, dest) of ducks: copied from the back. The start of the destination.
audioCategoryDuck_s* stdext___Unchecked_move_backward_audioCategoryDuckPtr(const audioCategoryDuck_s* first, const audioCategoryDuck_s* last, audioCategoryDuck_s* dest) {
  while (last != first) {
    --last;
    --dest;
    std::memcpy(dest, last, sizeof(audioCategoryDuck_s));
  }
  return dest;
}
DETIP_NATIVE(sub_82A6BBC8, stdext___Unchecked_move_backward_audioCategoryDuckPtr);

// AudioCategoryEntry_c::ChangeDuckVolume(self, id, volume): the target of the duck of the id. Whether it exists.
bool AudioCategoryEntry_c__ChangeDuckVolume(AudioCategoryEntry_c* self, uint32_t id, float volume) {
  audioCategoryDuck_s* duck = FindDuck(self, id);
  if (duck == nullptr) {
    return false;
  }
  duck->target = volume;
  return true;
}
DETIP_NATIVE(sub_82A6BC28, AudioCategoryEntry_c__ChangeDuckVolume);

// AudioCategoryEntry_c::UnDuck(self, id, time): the duck of the id fades back to full from the category's volume over
// time, and then ends. Whether it exists.
bool AudioCategoryEntry_c__UnDuck(AudioCategoryEntry_c* self, uint32_t id, float time) {
  audioCategoryDuck_s* duck = FindDuck(self, id);
  if (duck == nullptr) {
    return false;
  }
  duck->start = self->volume;
  duck->target = kFull;
  duck->faded = 0.0f;
  duck->time = time;
  duck->pauses = 0;
  return true;
}
DETIP_NATIVE(sub_82A6BCE8, AudioCategoryEntry_c__UnDuck);

// AudioCategoryEntry_c::Tick(self, seconds): the fade and every duck moved on, the volume (the fade's volume times the
// lowest duck) and the pause (a duck that pauses, once fully ducked) handed to the cue engine when they changed; ducks
// back at full end. False once the category is at full volume with no ducks (it can be dropped), or when the engine
// refused a new volume; else true.
bool AudioCategoryEntry_c__Tick(AudioCategoryEntry_c* self, float seconds) {
  const float elapsed = seconds + self->faded;
  self->faded = elapsed;
  const float ratio = FadeRatio(elapsed, self->fadeTime);
  const float start = self->start;
  const float fade = start + (self->target - start) * ratio;
  float lowest = kFull;
  bool pause = false;
  audioCategoryDuck_s* duck = self->ducks.first;
  while (duck != self->ducks.last.get()) {
    duck->faded += seconds;
    const float duckRatio = FadeRatio(duck->faded, duck->time);
    const float duckStart = duck->start;
    const float level = duckStart + (duck->target - duckStart) * duckRatio;
    lowest = std::min(level, lowest);
    if (duck->pauses != 0 && !(duckRatio < kFull)) {
      pause = true;
    }
    if (level == kFull) {
      stdext__unchecked_copy_audioCategoryDuckPtr(duck + 1, self->ducks.last, duck);
      --self->ducks.last;
      continue;
    }
    ++duck;
  }
  const float volume = lowest * fade;
  if ((pause ? 1 : 0) != self->paused) {
    AudioCategoryEntry_c__SetPauseImmediate(self, pause);
  }
  const float current = self->volume;
  if (!(current == volume)) {
    self->volume = volume;
    return AudioCategoryEntry_c__SetVolumeImmediate(self, volume);
  }
  if (!(current == kFull)) {
    return true;
  }
  return msstd::vector::Size(&self->ducks) != 0;
}
DETIP_NATIVE(sub_82A6BE10, AudioCategoryEntry_c__Tick);

// std::vector<audioCategoryDuck>::insert(result, self, where, value): one duck inserted before where. The result is the
// iterator to it. Returns result.
msstd::msVectorIterator_s<audioCategoryDuckVector_s>* std__vector_audioCategoryDuck__insert(msstd::msVectorIterator_s<audioCategoryDuckVector_s>* result, audioCategoryDuckVector_s* self, audioCategoryDuck_s* where, const audioCategoryDuck_s* value) {
  const uint32_t offset = msstd::vector::Size(self) != 0 ? static_cast<uint32_t>(where - self->first.get()) : 0;
  std__vector_audioCategoryDuck___Insert_n(self, where, 1, value);
  *result = {self, self->first.get() + offset};
  return result;
}
DETIP_NATIVE(sub_82A6C3B8, std__vector_audioCategoryDuck__insert);

// std::vector<audioCategoryDuck>::push_back(self, value): the duck appended, through insert at the end when the storage
// is full.
void std__vector_audioCategoryDuck__push_back(audioCategoryDuckVector_s* self, const audioCategoryDuck_s* value) {
  if (self->first && msstd::vector::Size(self) < msstd::vector::Capacity(self)) {
    *self->last = *value;
    ++self->last;
    return;
  }
  msstd::msVectorIterator_s<audioCategoryDuckVector_s> inserted;
  std__vector_audioCategoryDuck__insert(&inserted, self, self->last, value);
}
DETIP_NATIVE(sub_82A6C498, std__vector_audioCategoryDuck__push_back);

// AudioCategoryEntry_c::DuckVolume(self, unused, pauses, unused, id, volume, time): a duck of the id toward volume over
// time (from full), appended to the ducks. The id. (The two unused arguments are dropped natively.)
uint32_t AudioCategoryEntry_c__DuckVolume(AudioCategoryEntry_c* self, bool pauses, uint32_t id, float volume, float time) {
  audioCategoryDuck_s duck{};
  duck.target = volume;
  duck.time = time;
  duck.pauses = pauses ? 1 : 0;
  duck.id = id;
  duck.start = kFull;
  duck.faded = 0.0f;
  std__vector_audioCategoryDuck__push_back(&self->ducks, &duck);
  return id;
}
DETIP_NATIVE(sub_82A6C558, AudioCategoryEntry_c__DuckVolume);

// std::vector<audioCategoryDuck>::_Insert_n(self, where, count, value): count copies of the duck inserted before where.
void std__vector_audioCategoryDuck___Insert_n(audioCategoryDuckVector_s* self, audioCategoryDuck_s* where, uint32_t count, const audioCategoryDuck_s* value) {
  msstd::vector::InsertN(self, where, count, *value, kMaxCategoryDucks);
}
DETIP_NATIVE(sub_82A6C078, std__vector_audioCategoryDuck___Insert_n);

}  // namespace detip::native::fwaudio
