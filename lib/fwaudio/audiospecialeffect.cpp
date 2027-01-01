// audiospecialeffect, native (stage 1 lib/fwaudio/audiospecialeffect.cpp): AudioSpecialEffect_c, the base of fwaudio's
// speaker effects (the line pass and the use speaker effect). It keeps the audio system, the effect's description,
// and the speaker angles of the audio system's speaker layout, with 360 degrees closing the circle. Its vtable's first
// three slots are pure; the speaker effects have their own.

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/fwaudio_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kFullCircle = 360.0f;  // 0x82161460

// The speaker layout's angles the audio system keeps (AudioSystem_c +0x14C, five floats).
constexpr uint32_t kSpeakerCount = 5;

}  // namespace

// AudioSpecialEffect_c::AudioSpecialEffect_c(self, desc): an effect of the description, not started. Returns self.
AudioSpecialEffect_c* AudioSpecialEffect_c__AudioSpecialEffect_c(AudioSpecialEffect_c* self, const AudioSpecialEffectDesc_s* desc) {
  self->vtable = AudioSpecialEffectFuncs();
  AudioSystem_c* system = AudioSystem_c__Instance();
  self->system = system;
  self->desc = *desc;
  self->started = 0;
  self->finished = 0;
  self->elapsed = 0.0f;
  for (uint32_t i = 0; i < kSpeakerCount; ++i) {
    self->speakerAngles[i] = system->speakerLayoutAngles[i];
  }
  self->speakerAngles[kSpeakerCount] = kFullCircle;
  return self;
}
DETIP_NATIVE(sub_82A72AB8, AudioSpecialEffect_c__AudioSpecialEffect_c);

// AudioSpecialEffect_c::~AudioSpecialEffect_c(self).
void AudioSpecialEffect_c__dtor(AudioSpecialEffect_c* self) {
  self->vtable = AudioSpecialEffectFuncs();
}
DETIP_NATIVE(sub_82A72B78, AudioSpecialEffect_c__dtor);

// AudioSpecialEffect_c's scalar deleting destructor(self, flags): freed through the audio system's free callback when
// flags bit 0 is set. Returns self.
AudioSpecialEffect_c* AudioSpecialEffect_c__scalar_deleting_dtor(AudioSpecialEffect_c* self, uint32_t flags) {
  self->vtable = AudioSpecialEffectFuncs();
  if ((flags & 1) != 0) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A72B88, AudioSpecialEffect_c__scalar_deleting_dtor);

// The base's vtable (0x8209D774), built on first use: the three pure slots (_purecall on the guest) are null.
const AudioSpecialEffectFuncs_s* AudioSpecialEffectFuncs() {
  static const AudioSpecialEffectFuncs_s* const funcs = New<AudioSpecialEffectFuncs_s>(AudioSpecialEffectFuncs_s{nullptr, nullptr, nullptr, AudioSpecialEffect_c__scalar_deleting_dtor});
  return funcs;
}

}  // namespace detip::native::fwaudio
