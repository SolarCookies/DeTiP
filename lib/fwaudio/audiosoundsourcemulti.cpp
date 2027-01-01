// audiosoundsourcemulti, native (stage 1 lib/fwaudio/audiosoundsourcemulti.cpp): AudioSoundSourceMulti_c, a sound
// source for multichannel sounds (stereo, quad, six channel), which play through the submix voice of their channel
// count instead of a 3D cluster. It only plays cues made for its channel count. Its SetProperties and Update are with
// the centre source (audiosoundsourcecentre.cpp), as the guest's linker placed them.
//
// The file's twelve OVERDRIVEFX initializers are in fwaudio_overdrive_limits.cpp.

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/listener_pending.h"
#include "lib/fwaudio/source.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kNoVolume = -1.0f;  // 0x8209B1C4: the volume of a cue that keeps its own

constexpr const char* kCtorFormat = "AudioSoundSourceMulti_c::AudioSoundSourceMulti_c (0x%x) : Created multi-channel sound source.";  // 0x8209B208
constexpr const char* kWrongChannelsText = "AudioSoundSourceMulti_c::CreateSound - Trying to play a sound with %d channels on a sound source with %d channels.";  // 0x8209B300
constexpr const char* kNullCueText = "AudioSoundSourceMulti_c::PrepareSound - Cue pointer is NULL.";  // 0x8209B374

}  // namespace

// AudioSoundSourceMulti_c::SetFlags(self, flags), vtable slot 0x60 (the centre source's too): 8 keeps the source from
// being released.
void AudioSoundSourceMulti_c__SetFlags(AudioSoundSource_c* self, uint32_t flags) {
  self->releasable = (flags & kSourceFlagNotReleasable) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82A68AC0, AudioSoundSourceMulti_c__SetFlags);

// AudioSoundSourceMulti_c::AudioSoundSourceMulti_c(self, workspace, channels): a source of the channel count. Returns
// self.
AudioSoundSourceMulti_c* AudioSoundSourceMulti_c__AudioSoundSourceMulti_c(AudioSoundSourceMulti_c* self, AudioWorkspace_c* workspace, int32_t channels) {
  AudioSoundSource_c__AudioSoundSource_c(self, workspace);
  self->channels = channels;
  self->vtable = AudioSoundSourceMultiFuncs();
  if (AudioDebugShowSourceInfo()) {
    AudioSystem_c__PrintInfo(self->system, kCtorFormat, AddressText(self));
  }
  return self;
}
DETIP_NATIVE(sub_82A68CA8, AudioSoundSourceMulti_c__AudioSoundSourceMulti_c);

// The do nothing function many sources' slots share (it takes a format and arguments and prints nothing); source.h's
// NothingSlot puts it in slots of any type.
void AudioSoundSourceMulti_c__Nothing() {}
DETIP_NATIVE(sub_82A68D18, AudioSoundSourceMulti_c__Nothing);

// AudioSoundSourceMulti_c::CreateSound(self, cue, flags, startOffset, positional, registered, delay), vtable slot
// 0x90: the sound, when the cue has the source's channel count (else a warning). Its handle, or -1.
uint32_t AudioSoundSourceMulti_c__CreateSound(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool positional, bool* registered, float delay) {
  AudioCueInfo_c* info = AudioSystem_c__GetCueInfo(self->system, cue);
  if (info == nullptr) {
    return kNoSoundHandle;
  }
  const int32_t channels = AudioCueInfo_c__Channels(info);
  if (self->channels != channels) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kWrongChannelsText, channels, self->channels);
    return kNoSoundHandle;
  }
  return AudioSoundSource_c__CreateSoundFromInfo(self, info, flags, startOffset, positional, registered, delay);
}
DETIP_NATIVE(sub_82A68D20, AudioSoundSourceMulti_c__CreateSound);

// AudioSoundSourceMulti_c::PrepareSound(self, cue, flags, startOffset, registered, volume), vtable slot 0x1C: the sound
// made through the source's CreateSound, not positional (a volume of -1 becomes 0), its cue given a main submix voice
// on the source's listener. The sound's handle.
uint32_t AudioSoundSourceMulti_c__PrepareSound(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool* registered, float volume) {
  if (volume == kNoVolume) {
    volume = 0.0f;
  }
  const uint32_t handle = self->vtable->createSound(self, cue, flags, startOffset, false, registered, volume);
  if (AudioCueInstance_c* instance = AudioSoundSource_c__GetSoundCue(self, handle)) {
    AudioCueInstance_c__CreateMainSubmixVoice(instance, self->listener, self->effectChain, self->connectionInfo);
  } else {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNullCueText);
  }
  return handle;
}
DETIP_NATIVE(sub_82A68DB8, AudioSoundSourceMulti_c__PrepareSound);

// AudioSoundSourceMulti_c's vector deleting destructor(self, flags), vtable slot 0x8C: freed through fwaudio's operator
// delete when flags bit 0 is set. Returns self.
AudioSoundSource_c* AudioSoundSourceMulti_c__vector_deleting_dtor(AudioSoundSource_c* self, uint32_t flags) {
  self->vtable = AudioSoundSourceMultiFuncs();
  AudioSoundSource_c__dtor(self);
  if ((flags & 1) != 0) {
    AudioSpecialEffect_c__operator_delete(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A68E60, AudioSoundSourceMulti_c__vector_deleting_dtor);

// AudioSoundSourceMulti_c::AttachCue(self, handle, cue), vtable slot 0x74: a cue moved to this source, given a main
// submix voice on its listener, resumed, and put in the cue map under its handle.
void AudioSoundSourceMulti_c__AttachCue(AudioSoundSource_c* self, uint32_t handle, AudioCueInstance_c* cue) {
  if (cue == nullptr) {
    return;
  }
  AudioCueInstance_c__CreateMainSubmixVoice(cue, self->listener, self->effectChain, self->connectionInfo);
  AudioCueInstance_c__Pause(cue, false);
  *std__map_IXACTCuePtr_AudioCueInstance_cPtr__operator_index(&self->cues, &handle) = cue;
}
DETIP_NATIVE(sub_82A68EB8, AudioSoundSourceMulti_c__AttachCue);

// AudioSoundSourceMulti_c's vtable (0x8209B268), built on first use: the centre source's, with its own PrepareSound,
// AttachCue, destructor and CreateSound.
const AudioSoundSourceFuncs_s* AudioSoundSourceMultiFuncs() {
  static const AudioSoundSourceFuncs_s* const funcs = [] {
    AudioSoundSourceFuncs_s* f = New<AudioSoundSourceFuncs_s>(*AudioSoundSourceCentreFuncs());
    f->prepareSound = AudioSoundSourceMulti_c__PrepareSound;
    f->attachCue = AudioSoundSourceMulti_c__AttachCue;
    f->deletingDtor = AudioSoundSourceMulti_c__vector_deleting_dtor;
    f->createSound = AudioSoundSourceMulti_c__CreateSound;
    return f;
  }();
  return funcs;
}

}  // namespace detip::native::fwaudio
