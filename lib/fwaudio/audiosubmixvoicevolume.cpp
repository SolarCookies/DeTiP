// audiosubmixvoicevolume, native (stage 1 lib/fwaudio/audiosubmixvoicevolume.cpp): AudioSubmixVoiceVolume_c, a submix
// voice that only scales what goes through it, for the 2D and speaker mapped sounds. It keeps a volume and a reverb
// volume, each with the value last sent, and sets its sends again only when one of them changed: the volume toward the
// mastering voice and toward a plain voice, the reverb volume toward a reverb voice.

#include <algorithm>
#include <vector>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/submix.h"
#include "lib/fwaudio/submix_pending.h"
#include "ml/ml_fpu.h"

namespace detip::native::fwaudio {

namespace {

constexpr int32_t kMaxSends = 3;

// A new voice's volume and reverb volume (0x82B9D028, a float of the data section nothing writes).
constexpr float kDefaultVolume = 1.0f;

constexpr const char* kUpdateFormat = "AudioSubmixVoiceVolume_c::Update (0x%x) - updating submix voice volume to %f, reverb volume to %f";  // 0x8209CF60
constexpr const char* kSetVolumeText = "IXAudioSubmixVoice::SetVoiceOutputVolume() failed";                                                // 0x8209CF28
constexpr const char* kRecreateText = "AudioSubmixVoiceVolume_c::Create - Trying to recreate an existing submix voice";                     // 0x8209D050
constexpr const char* kTooManyText = "AudioSubmixVoiceVolume_c::Create - Trying to connect to too many voices";                            // 0x8209D008
constexpr const char* kCreateFailedText = "XAudioCreateSubmixVoice failed to create the main submix voice";                                // 0x8209CFC4

// The clamp the volume setters share: above 1 is 1, below 0 (or a NaN) is 0.
float ClampVolume(float volume) {
  if (volume > 1.0f) {
    return 1.0f;
  }
  return std::max(0.0f, volume);
}

}  // namespace

// AudioSubmixVoiceVolume_c::AudioSubmixVoiceVolume_c(self, workspace): both volumes at the default, nothing sent yet.
// Returns self.
AudioSubmixVoiceVolume_c* AudioSubmixVoiceVolume_c__AudioSubmixVoiceVolume_c(AudioSubmixVoiceVolume_c* self, AudioWorkspace_c* workspace) {
  AudioSubmixVoice_c__AudioSubmixVoice_c(self, workspace);
  self->sentVolume = -1.0f;
  self->vtable = AudioSubmixVoiceVolumeFuncs();
  self->sentReverbVolume = -1.0f;
  self->volume = kDefaultVolume;
  self->reverbVolume = kDefaultVolume;
  return self;
}
DETIP_NATIVE(sub_82A6F518, AudioSubmixVoiceVolume_c__AudioSubmixVoiceVolume_c);

// AudioSubmixVoiceVolume_c::UpdateVolume(self), vtable slot 0x1C: SetVolume (slot 0x44) with the current volume.
void AudioSubmixVoiceVolume_c__UpdateVolume(AudioSubmixVoiceVolume_c* self) {
  const float volume = self->volume;
  self->vtable->setVolume(self, volume);
}
DETIP_NATIVE(sub_82A6F598, AudioSubmixVoiceVolume_c__UpdateVolume);

// AudioSubmixVoiceVolume_c::CreateChannelMap(self), vtable slot 0x50: the master map lists the speakers of the speaker
// table that play a channel, at their volumes, and the voice map sends each channel to itself. Retail quirk: the master
// map's count is the channel count, not the speakers listed.
void AudioSubmixVoiceVolume_c__CreateChannelMap(AudioSubmixVoiceVolume_c* self) {
  AudioChannelMapEntry_s* entry = self->masterEntries;
  for (uint32_t speaker = 0; speaker < kSubmixSpeakers; ++speaker) {
    const int32_t channel = self->speakers[speaker].channel;
    const float volume = self->speakers[speaker].volume;
    if (channel != -1) {
      entry->volume = volume;
      entry->input = static_cast<uint8_t>(channel);
      entry->output = static_cast<uint8_t>(speaker);
      ++entry;
    }
  }
  const int32_t channels = self->channels;
  for (int32_t channel = 0; channel < channels; ++channel) {
    AudioChannelMapEntry_s& identity = self->voiceEntries[channel];
    identity.volume = 1.0f;
    identity.input = static_cast<uint8_t>(channel);
    identity.output = static_cast<uint8_t>(channel);
  }
  self->masterMap.count = static_cast<uint8_t>(channels);
  self->masterMap.entries = self->masterEntries;
  self->voiceMap.count = static_cast<uint8_t>(channels);
  self->voiceMap.entries = self->voiceEntries;
}
DETIP_NATIVE(sub_82A6F5B0, AudioSubmixVoiceVolume_c__CreateChannelMap);

// AudioSubmixVoiceVolume_c::SetChannelVolumes(self), vtable slot 0x18: every channel of the volume maps toward the
// mastering voice and toward a plain voice at the volume, toward a reverb voice at the reverb volume.
void AudioSubmixVoiceVolume_c__SetChannelVolumes(AudioSubmixVoiceVolume_c* self) {
  const int32_t channels = self->channels;
  self->toMaster.map.entries = self->toMaster.entries;
  self->toVoice.map.entries = self->toVoice.entries;
  self->toMaster.map.count = static_cast<uint8_t>(channels);
  self->toVoice.map.count = static_cast<uint8_t>(channels);
  self->toReverb.map.count = static_cast<uint8_t>(channels);
  self->toReverb.map.entries = self->toReverb.entries;
  for (int32_t channel = 0; channel < channels; ++channel) {
    self->toMaster.entries[channel].input = static_cast<uint8_t>(channel);
    self->toMaster.entries[channel].volume = self->volume;
    self->toVoice.entries[channel].input = static_cast<uint8_t>(channel);
    const float volume = self->volume;
    self->toReverb.entries[channel].input = static_cast<uint8_t>(channel);
    self->toVoice.entries[channel].volume = volume;
    self->toReverb.entries[channel].volume = self->reverbVolume;
  }
}
DETIP_NATIVE(sub_82A6F648, AudioSubmixVoiceVolume_c__SetChannelVolumes);

// AudioSubmixVoiceVolume_c::SetVolume(self, volume), vtable slot 0x44: clamped to 0 to 1.
void AudioSubmixVoiceVolume_c__SetVolume(AudioSubmixVoiceVolume_c* self, float volume) {
  self->volume = ClampVolume(volume);
}
DETIP_NATIVE(sub_82A6F6C0, AudioSubmixVoiceVolume_c__SetVolume);

// AudioSubmixVoiceVolume_c::SetReverbVolume(self, volume), vtable slot 0x48: clamped to 0 to 1.
void AudioSubmixVoiceVolume_c__SetReverbVolume(AudioSubmixVoiceVolume_c* self, float volume) {
  self->reverbVolume = ClampVolume(volume);
}
DETIP_NATIVE(sub_82A6F6E8, AudioSubmixVoiceVolume_c__SetReverbVolume);

// AudioSubmixVoiceVolume_c's vector deleting destructor(self, flags), vtable slot 0x4C: the base destroyed, the voice
// freed with fwaudio's operator delete when flags bit 0 is set. Returns self.
AudioSubmixVoiceVolume_c* AudioSubmixVoiceVolume_c__vector_deleting_dtor(AudioSubmixVoiceVolume_c* self, uint32_t flags) {
  self->vtable = AudioSubmixVoiceVolumeFuncs();
  AudioSubmixVoice_c__dtor(self);
  if ((flags & 1) != 0) {
    AudioSpecialEffect_c__operator_delete(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A6F710, AudioSubmixVoiceVolume_c__vector_deleting_dtor);

// AudioSubmixVoiceVolume_c::Update(self), vtable slot 0x04: when the volume or the reverb volume changed, the volume maps
// set (slot 0x18) and each send given its map: toward a reverb voice (a send whose slot 0x24 answers yes), toward a
// plain voice, or toward the mastering voice for a null send; then both kept as sent. Retail quirk: the info line hands
// PrintInfo the two volumes in float registers it never reads, so the console printed whatever two words were left in
// its integer registers; natively it prints the volumes.
void AudioSubmixVoiceVolume_c__Update(AudioSubmixVoiceVolume_c* self) {
  const float volume = self->volume;
  if (volume == self->sentVolume && self->reverbVolume == self->sentReverbVolume) {
    return;
  }
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(self->system, kUpdateFormat, AddressText(self), static_cast<double>(volume), static_cast<double>(self->reverbVolume));
  }
  self->vtable->setChannelVolumes(self);
  const int32_t count = self->sends.first ? static_cast<int32_t>(msstd::vector::Size(&self->sends)) : 0;
  std::vector<AudioOutputVolume_s> outputs(static_cast<size_t>(count));
  for (int32_t index = 0; index < count; ++index) {
    AudioSubmixVoice_c* send = self->sends.first[index];
    const AudioChannelMap_s* map;
    if (send != nullptr) {
      map = send->vtable->isReverb(send) ? &self->toReverb.map : &self->toVoice.map;
    } else {
      map = &self->toMaster.map;
    }
    outputs[static_cast<size_t>(index)].output = static_cast<uint8_t>(index);
    outputs[static_cast<size_t>(index)].volumes = map;
  }
  if (!AudioSubmixVoice_c__SetOutputVolumes(self, outputs)) {
    AudioSystem_c__PrintLastAudioError(self->system, kSetVolumeText);
  }
  const float sentReverb = self->reverbVolume;
  self->sentVolume = self->volume;
  self->sentReverbVolume = sentReverb;
}
DETIP_NATIVE(sub_82A6F768, AudioSubmixVoiceVolume_c__Update);

// AudioSubmixVoiceVolume_c::Create(self, sends, channels, flags, effectChain, levels, percents, effect), vtable slot
// 0x2C: the speaker table (or a special effect) prepared, then the voice's bus with the workspace's effect chain of the
// id, sending to up to two other submix voices (the mastering voice for a null one). The create flags have no mixer
// counterpart. False when it exists already, sends to three or more, or is not made.
bool AudioSubmixVoiceVolume_c__Create(AudioSubmixVoiceVolume_c* self, const AudioSubmixVoicePtrVector_s* sends, int32_t channels, uint32_t flags, int32_t effectChain, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect) {
  if (self->voice) {
    AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kRecreateText);
    return false;
  }
  int32_t count = 0;
  if (sends->first) {
    count = static_cast<int32_t>(msstd::vector::Size(sends));
    if (count >= kMaxSends) {
      AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kTooManyText);
      return false;
    }
  }
  const int32_t channelCount = AudioSubmixVoice_c__SetChannelNum(self, channels);
  AudioSubmixVoice_c__PrepareChannelMapData(self, channelCount, levels, percents, effect);
  self->vtable->createChannelMap(self);
  AudioSubmixVoice_c__ConnectSends(self, sends, count);
  const AudioEffectChain_s* chain = AudioDSPManager_c__GetEffectChain(self->dsp, effectChain);
  return AudioSubmixVoice_c__CreateBus(self, chain, kCreateFailedText);
}
DETIP_NATIVE(sub_82A6F8E0, AudioSubmixVoiceVolume_c__Create);

// The volume voice's vtable (0x8209CED0), built on first use. Slots 0x0C and 0x10 answer 0 (the guest's 0x82A6F588).
const AudioSubmixVoiceFuncs_s* AudioSubmixVoiceVolumeFuncs() {
  static const AudioSubmixVoiceFuncs_s* const funcs = [] {
    AudioSubmixVoiceFuncs_s table{};
    table.update3d = SlotNothing<AudioSubmixVoice_c*, const ml::mlVec*, const ml::mlVec*, const ml::mlVec*, const ml::mlVec*, const cue::X3DCone*, float>;
    table.update = Slot<&AudioSubmixVoiceVolume_c__Update>::Call;
    table.getWetDryMix = AudioSubmixVoiceVolume_c__GetWetDryMix;
    table.getMaxDistance = SlotZero<float, const AudioSubmixVoice_c*>;
    table.getMultiChannelEmitterRadius = SlotZero<float, const AudioSubmixVoice_c*>;
    table.getListenerId = AudioSubmixVoiceVolume_c__GetListenerID;
    table.setChannelVolumes = Slot<&AudioSubmixVoiceVolume_c__SetChannelVolumes>::Call;
    table.updateVolume = Slot<&AudioSubmixVoiceVolume_c__UpdateVolume>::Call;
    table.getReverbType = SlotZero<uint32_t, const AudioSubmixVoice_c*>;
    table.isReverb = SlotZero<bool, const AudioSubmixVoice_c*>;
    table.createReverb = SlotZero<bool, AudioSubmixVoice_c*, const AudioSubmixVoicePtrVector_s*, uint32_t>;
    table.create = Slot<&AudioSubmixVoiceVolume_c__Create>::Call;
    table.setReverbType = SlotNothing<AudioSubmixVoice_c*, uint32_t>;
    table.setWetDryMix = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setMaxDistance = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setMultiChannelEmitterRadius = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setListenerId = AudioSubmixVoiceVolume_c__SetListenerID;
    table.setVolume = Slot<&AudioSubmixVoiceVolume_c__SetVolume>::Call;
    table.setReverbVolume = Slot<&AudioSubmixVoiceVolume_c__SetReverbVolume>::Call;
    table.deletingDtor = Slot<&AudioSubmixVoiceVolume_c__vector_deleting_dtor>::Call;
    table.createChannelMap = Slot<&AudioSubmixVoiceVolume_c__CreateChannelMap>::Call;
    table.calcChannelVolumes = SlotNothing<AudioSubmixVoice_c*, const cue::X3DDspSettings*>;
    return New<AudioSubmixVoiceFuncs_s>(table);
  }();
  return funcs;
}

}  // namespace detip::native::fwaudio
