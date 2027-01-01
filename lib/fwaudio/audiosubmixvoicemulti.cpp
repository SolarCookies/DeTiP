// audiosubmixvoicemulti, native (stage 1 lib/fwaudio/audiosubmixvoicemulti.cpp): AudioSubmixVoiceMulti_c, a submix
// voice that can carry a speaker special effect (a line pass, or one that uses a speaker) moving its sound between the
// speakers while it plays. Without an effect it maps its channels to the speakers of its speaker table. The small
// AudioSubmixVoiceVolume_c accessors the linker placed here come first; they read the base's fields, so every class's
// vtable shares them.
//
// Its maps: the master map lists its own speakers (the effect's six, or the speaker table's), the voice map sends each
// channel to itself; while the effect runs, the volume map toward the mastering voice is the effect's six speakers and
// the two others are one entry at full volume.

#include <vector>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/submix.h"
#include "lib/fwaudio/submix_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr int32_t kMaxSends = 3;

constexpr const char* kRecreateText = "- Trying to recreate an existing submix voice";                       // 0x8209D218
constexpr const char* kTooManyText = "- Trying to connect to too many voices";                               // 0x8209D1D0
constexpr const char* kSetVolumeText = "IXAudioSubmixVoice::SetVoiceOutputVolume() failed";                  // 0x8209CF28
constexpr const char* kCreateFailedText = "XAudioCreateSubmixVoice failed to create the main submix voice";  // 0x8209CFC4

}  // namespace

// AudioSubmixVoiceVolume_c::GetListenerID(self), vtable slot 0x14.
int32_t AudioSubmixVoiceVolume_c__GetListenerID(const AudioSubmixVoice_c* self) {
  return self->listenerId;
}
DETIP_NATIVE(sub_82A6F228, AudioSubmixVoiceVolume_c__GetListenerID);

// AudioSubmixVoiceVolume_c::SetListenerID(self, id), vtable slot 0x40.
void AudioSubmixVoiceVolume_c__SetListenerID(AudioSubmixVoice_c* self, int32_t id) {
  self->listenerId = id;
}
DETIP_NATIVE(sub_82A6F230, AudioSubmixVoiceVolume_c__SetListenerID);

// AudioSubmixVoiceVolume_c::GetWetDryMix(self), vtable slot 0x08: always 1.
float AudioSubmixVoiceVolume_c__GetWetDryMix(const AudioSubmixVoice_c* self) {
  return 1.0f;
}
DETIP_NATIVE(sub_82A6F578, AudioSubmixVoiceVolume_c__GetWetDryMix);

// AudioSubmixVoiceMulti_c::AudioSubmixVoiceMulti_c(self, workspace). Returns self.
AudioSubmixVoiceMulti_c* AudioSubmixVoiceMulti_c__AudioSubmixVoiceMulti_c(AudioSubmixVoiceMulti_c* self, AudioWorkspace_c* workspace) {
  AudioSubmixVoice_c__AudioSubmixVoice_c(self, workspace);
  self->vtable = AudioSubmixVoiceMultiFuncs();
  return self;
}
DETIP_NATIVE(sub_82A6FCA8, AudioSubmixVoiceMulti_c__AudioSubmixVoiceMulti_c);

// AudioSubmixVoiceMulti_c::CreateChannelMap(self), vtable slot 0x50: with an effect, the master map is the effect's six
// speakers (its GetChannelMapData) and the voice map one entry at full volume; without, the master map lists the
// speakers of the speaker table that play a channel, at their volumes, and the voice map sends each channel to itself.
void AudioSubmixVoiceMulti_c__CreateChannelMap(AudioSubmixVoiceMulti_c* self) {
  if (AudioSpecialEffect_c* effect = self->effect) {
    effect->vtable->getChannelMapData(effect, self->masterEntries);
    self->masterMap.entries = self->masterEntries;
    self->voiceMap.entries = self->voiceEntries;
    self->masterMap.count = static_cast<uint8_t>(kSubmixSpeakers);
    self->voiceEntries[0].input = 0;
    self->voiceMap.count = 1;
    self->voiceEntries[0].output = 0;
    self->voiceEntries[0].volume = 1.0f;
    return;
  }
  uint32_t used = 0;
  for (uint32_t speaker = 0; speaker < kSubmixSpeakers; ++speaker) {
    const int32_t channel = self->speakers[speaker].channel;
    const float volume = self->speakers[speaker].volume;
    if (channel != -1) {
      AudioChannelMapEntry_s& entry = self->masterEntries[used];
      entry.volume = volume;
      entry.input = static_cast<uint8_t>(channel);
      entry.output = static_cast<uint8_t>(speaker);
      ++used;
    }
  }
  const int32_t channels = self->channels;
  for (int32_t channel = 0; channel < channels; ++channel) {
    AudioChannelMapEntry_s& entry = self->voiceEntries[channel];
    entry.volume = 1.0f;
    entry.input = static_cast<uint8_t>(channel);
    entry.output = static_cast<uint8_t>(channel);
  }
  self->masterMap.count = static_cast<uint8_t>(used);
  self->voiceMap.count = static_cast<uint8_t>(channels);
  self->masterMap.entries = self->masterEntries;
  self->voiceMap.entries = self->voiceEntries;
}
DETIP_NATIVE(sub_82A6FCE8, AudioSubmixVoiceMulti_c__CreateChannelMap);

// AudioSubmixVoiceMulti_c::SetChannelVolumes(self), vtable slot 0x18: the effect moved on a frame, filling the volume map
// toward the mastering voice (its six speakers); the two others are one entry at full volume. Only called with an
// effect.
void AudioSubmixVoiceMulti_c__SetChannelVolumes(AudioSubmixVoiceMulti_c* self) {
  AudioSpecialEffect_c* effect = self->effect;
  effect->vtable->update(effect, self->toMaster.entries);
  self->toMaster.map.entries = self->toMaster.entries;
  self->toVoice.map.count = 1;
  self->toReverb.map.count = 1;
  self->toVoice.entries[0].volume = 1.0f;
  self->toMaster.map.count = static_cast<uint8_t>(kSubmixSpeakers);
  self->toReverb.entries[0].volume = 1.0f;
  self->toVoice.map.entries = self->toVoice.entries;
  self->toReverb.map.entries = self->toReverb.entries;
  self->toVoice.entries[0].input = 0;
  self->toReverb.entries[0].input = 0;
}
DETIP_NATIVE(sub_82A6FE10, AudioSubmixVoiceMulti_c__SetChannelVolumes);

// AudioSubmixVoiceMulti_c's scalar deleting destructor(self, flags), vtable slot 0x4C: the base destroyed, the voice
// freed with fwaudio's operator delete when flags bit 0 is set. Returns self.
AudioSubmixVoiceMulti_c* AudioSubmixVoiceMulti_c__scalar_deleting_dtor(AudioSubmixVoiceMulti_c* self, uint32_t flags) {
  self->vtable = AudioSubmixVoiceMultiFuncs();
  AudioSubmixVoice_c__dtor(self);
  if ((flags & 1) != 0) {
    AudioSpecialEffect_c__operator_delete(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A6FEA0, AudioSubmixVoiceMulti_c__scalar_deleting_dtor);

// AudioSubmixVoiceMulti_c::Update(self), vtable slot 0x04: while the speaker effect runs (started and not finished), the
// volume maps set (slot 0x18) and each send given its map: toward a reverb voice (a send whose slot 0x24 answers yes),
// toward a plain voice, or the effect's six speakers toward the mastering voice for a null send.
void AudioSubmixVoiceMulti_c__Update(AudioSubmixVoiceMulti_c* self) {
  const AudioSpecialEffect_c* effect = self->effect;
  if (effect == nullptr || effect->started == 0 || effect->finished != 0) {
    return;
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
}
DETIP_NATIVE(sub_82A6FEF8, AudioSubmixVoiceMulti_c__Update);

// AudioSubmixVoiceMulti_c::Create(self, sends, channels, flags, effectChain, levels, percents, effect), vtable slot
// 0x2C: the speaker table or the special effect prepared, then the voice's bus with the workspace's effect chain of the
// id, sending to up to two other submix voices (the mastering voice for a null one). The create flags have no mixer
// counterpart. False when it exists already, sends to three or more, or is not made.
bool AudioSubmixVoiceMulti_c__Create(AudioSubmixVoiceMulti_c* self, const AudioSubmixVoicePtrVector_s* sends, int32_t channels, uint32_t flags, int32_t effectChain, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect) {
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
  const int32_t voiceChannels = AudioSubmixVoice_c__SetChannelNum(self, channels);
  AudioSubmixVoice_c__PrepareChannelMapData(self, voiceChannels, levels, percents, effect);
  self->vtable->createChannelMap(self);
  AudioSubmixVoice_c__ConnectSends(self, sends, count);
  const AudioEffectChain_s* chain = AudioDSPManager_c__GetEffectChain(self->dsp, effectChain);
  return AudioSubmixVoice_c__CreateBus(self, chain, kCreateFailedText);
}
DETIP_NATIVE(sub_82A70040, AudioSubmixVoiceMulti_c__Create);

// The multi voice's vtable (0x8209D158), built on first use. Slots 0x0C and 0x10 answer 0 (the guest's 0x82A6F588,
// IDA's AudioSubmixVoiceMulti_c::GetMultiChannelEmitterRadius, a function of no stage 1 file).
const AudioSubmixVoiceFuncs_s* AudioSubmixVoiceMultiFuncs() {
  static const AudioSubmixVoiceFuncs_s* const funcs = [] {
    AudioSubmixVoiceFuncs_s table{};
    table.update3d = SlotNothing<AudioSubmixVoice_c*, const ml::mlVec*, const ml::mlVec*, const ml::mlVec*, const ml::mlVec*, const cue::X3DCone*, float>;
    table.update = Slot<&AudioSubmixVoiceMulti_c__Update>::Call;
    table.getWetDryMix = AudioSubmixVoiceVolume_c__GetWetDryMix;
    table.getMaxDistance = SlotZero<float, const AudioSubmixVoice_c*>;
    table.getMultiChannelEmitterRadius = SlotZero<float, const AudioSubmixVoice_c*>;
    table.getListenerId = AudioSubmixVoiceVolume_c__GetListenerID;
    table.setChannelVolumes = Slot<&AudioSubmixVoiceMulti_c__SetChannelVolumes>::Call;
    table.updateVolume = SlotNothing<AudioSubmixVoice_c*>;
    table.getReverbType = SlotZero<uint32_t, const AudioSubmixVoice_c*>;
    table.isReverb = SlotZero<bool, const AudioSubmixVoice_c*>;
    table.createReverb = SlotZero<bool, AudioSubmixVoice_c*, const AudioSubmixVoicePtrVector_s*, uint32_t>;
    table.create = Slot<&AudioSubmixVoiceMulti_c__Create>::Call;
    table.setReverbType = SlotNothing<AudioSubmixVoice_c*, uint32_t>;
    table.setWetDryMix = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setMaxDistance = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setMultiChannelEmitterRadius = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setListenerId = AudioSubmixVoiceVolume_c__SetListenerID;
    table.setVolume = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setReverbVolume = SlotNothing<AudioSubmixVoice_c*, float>;
    table.deletingDtor = Slot<&AudioSubmixVoiceMulti_c__scalar_deleting_dtor>::Call;
    table.createChannelMap = Slot<&AudioSubmixVoiceMulti_c__CreateChannelMap>::Call;
    table.calcChannelVolumes = SlotNothing<AudioSubmixVoice_c*, const cue::X3DDspSettings*>;
    return New<AudioSubmixVoiceFuncs_s>(table);
  }();
  return funcs;
}

}  // namespace detip::native::fwaudio
