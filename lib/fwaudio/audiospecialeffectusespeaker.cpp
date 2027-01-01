// audiospecialeffectusespeaker, native (stage 1 lib/fwaudio/audiospecialeffectusespeaker.cpp):
// AudioSpecialEffectUseSpeaker_c, the special effect that plays a sound from one speaker only, the one its description
// names or, when it names none, one of the five picked at random.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"

namespace detip::native::fwaudio {

namespace {

// The XACT channel of each speaker index (0x8209D674); index 0 is "random" and never read.
constexpr int32_t kSpeakerChannels[] = {-1, 0, 2, 1, 4, 5};
constexpr int32_t kFirstSpeaker = 1;
constexpr int32_t kLastSpeaker = 5;

constexpr const char* kRandomSpeakerFormat = "@@@@@@@@@@@@@@ Use speaker special effect\nRandom speaker index: %d\nXACT speaker index: %d";  // 0x8209D700
constexpr const char* kCtorFormat = "AudioSpecialEffectUseSpeaker_c::AudioSpecialEffectUseSpeaker_c(0x%x) Creating AudioSpecialEffectUseSpeaker_c";  // 0x8209D690

AudioSpecialEffectUseSpeaker_c* UseSpeaker(AudioSpecialEffect_c* self) {
  return static_cast<AudioSpecialEffectUseSpeaker_c*>(self);
}

// The use speaker effect's PrepareChannelMapData and Update slots: nothing to do (the guest's slots point at an empty
// function, 0x82A68D18, AudioSoundSourceMulti_c::Nothing).
void NothingToPrepare(AudioSpecialEffect_c* self) {
  (void)self;
}

void NothingToUpdate(AudioSpecialEffect_c* self, AudioChannelMapEntry_s* map) {
  (void)self;
  (void)map;
}

}  // namespace

// AudioSpecialEffectUseSpeaker_c::AudioSpecialEffectUseSpeaker_c(self, desc): the channel of the description's speaker,
// or of one picked at random from the five (announced when the special effect switch is on); the effect announced when
// the submix switch is on. Returns self.
AudioSpecialEffectUseSpeaker_c* AudioSpecialEffectUseSpeaker_c__AudioSpecialEffectUseSpeaker_c(AudioSpecialEffectUseSpeaker_c* self, const AudioSpecialEffectDesc_s* desc) {
  AudioSpecialEffect_c__AudioSpecialEffect_c(self, desc);
  const uint32_t speaker = self->desc.speaker;
  self->vtable = AudioSpecialEffectUseSpeakerFuncs();
  if (speaker != 0) {
    self->xactSpeaker = kSpeakerChannels[speaker];
  } else {
    const int32_t random = maths::mathRandInRange(kFirstSpeaker, kLastSpeaker);
    const int32_t channel = kSpeakerChannels[random];
    self->xactSpeaker = channel;
    if (AudioDebugShowSpecialEffectInfo()) {
      AudioSystem_c__PrintInfo(self->system, kRandomSpeakerFormat, random, channel);
    }
  }
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(self->system, kCtorFormat, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self)));
  }
  return self;
}
DETIP_NATIVE(sub_82A72948, AudioSpecialEffectUseSpeaker_c__AudioSpecialEffectUseSpeaker_c);

// AudioSpecialEffectUseSpeaker_c::GetChannelMapData(self, map): input 0 to each of the six outputs, at full volume to
// the chosen speaker and silent to the others.
void AudioSpecialEffectUseSpeaker_c__GetChannelMapData(AudioSpecialEffect_c* self, AudioChannelMapEntry_s* map) {
  for (uint32_t output = 0; output < kChannelMapEntries; ++output) {
    AudioChannelMapEntry_s& entry = map[output];
    const int32_t speaker = UseSpeaker(self)->xactSpeaker;
    entry.input = 0;
    entry.output = static_cast<uint8_t>(output);
    entry.volume = static_cast<int32_t>(output) == speaker ? 1.0f : 0.0f;
  }
}
DETIP_NATIVE(sub_82A72A10, AudioSpecialEffectUseSpeaker_c__GetChannelMapData);

// AudioSpecialEffectUseSpeaker_c's scalar deleting destructor(self, flags): the base destroyed, and the effect freed
// when flags bit 0 is set. Returns self.
AudioSpecialEffect_c* AudioSpecialEffectUseSpeaker_c__scalar_deleting_dtor(AudioSpecialEffect_c* self, uint32_t flags) {
  self->vtable = AudioSpecialEffectUseSpeakerFuncs();
  AudioSpecialEffect_c__dtor(self);
  if ((flags & 1) != 0) {
    AudioSpecialEffect_c__operator_delete(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A72A60, AudioSpecialEffectUseSpeaker_c__scalar_deleting_dtor);

// The use speaker effect's vtable (0x8209D75C), built on first use.
const AudioSpecialEffectFuncs_s* AudioSpecialEffectUseSpeakerFuncs() {
  static const AudioSpecialEffectFuncs_s* const funcs = New<AudioSpecialEffectFuncs_s>(AudioSpecialEffectFuncs_s{NothingToPrepare, NothingToUpdate, AudioSpecialEffectUseSpeaker_c__GetChannelMapData, AudioSpecialEffectUseSpeaker_c__scalar_deleting_dtor});
  return funcs;
}

}  // namespace detip::native::fwaudio
