// audiosubmixvoice3d, native (stage 1 lib/fwaudio/audiosubmixvoice3d.cpp): AudioSubmixVoice3d_c, a submix voice placed
// in 3D, the base of the clusters. Each update it fills an X3DAudio emitter and has the cue engine's Calculate3D (in
// place of X3DAudioCalculate, docs/native_audio.md 1.8) work out the matrix from its channels to the six speakers for
// its listener, mixed with every other listener's when the audio system asks for that. Its three volume maps then go on
// its sends: the matrix toward the mastering voice, unity toward a plain voice and the reverb volume times the reverb
// level toward a reverb voice. AudioListenerManager_c::GetListenerIDAtIndex, which the linker placed here, is here too.

#include <algorithm>
#include <bit>
#include <vector>

#include "core/native.h"
#include "core/native_alloc.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/submix.h"
#include "lib/fwaudio/submix_pending.h"
#include "ml/ml_fpu.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kFullTurn = std::bit_cast<float>(0x40C90FDBu);  // 0x82161148: 2 pi

// A new voice's reverb volume (0x82B9D050, a float of the data section nothing writes).
constexpr float kDefaultReverbVolume = 1.0f;

constexpr int32_t kMaxSends = 3;

// The emitter's volume curve (0x8209D7D8, its points at 0x8209D7C0): full volume up to 0.9999 of the maximum distance,
// then nothing. X3DAudio only pans and cuts off; the fall off is fwaudio's own.
constexpr uint32_t kVolumeCurvePoints = 3;
constexpr cue::X3DDistanceCurvePoint kVolumeCurve[kVolumeCurvePoints] = {{0.0f, 1.0f}, {std::bit_cast<float>(0x3F7FF972u), 1.0f}, {1.0f, 0.0f}};

// What Update asks X3DAudio for: the matrix, both low pass levels, the reverb level and the emitter's angle (61).
constexpr uint32_t kCalculateFlags = cue::kCalculateMatrix | cue::kCalculateLpfDirect | cue::kCalculateLpfReverb | cue::kCalculateReverb | cue::kCalculateDoppler;

constexpr const char* kRecreateText = "AudioSubmixVoice3d_c::Create - Trying to recreate an existing submix voice";  // 0x8209D8C8
constexpr const char* kTooManyText = "AudioSubmixVoice3d_c::Create - Trying to connect to too many voices";          // 0x8209D880
constexpr const char* kCreateFailedText = "XAudioCreateSubmixVoice failed to create the main submix voice";          // 0x8209CFC4
constexpr const char* kNullVoiceText = "AudioSubmixVoice3d_c::Update - The submix pointer cannot be NULL";           // 0x8209D838
constexpr const char* kSetVolumeText = "IXAudioSubmixVoice::SetVoiceOutputVolume() failed";                          // 0x8209CF28

// The volume curve in native memory, built on first use.
const cue::X3DDistanceCurve* VolumeCurve() {
  static const cue::X3DDistanceCurve* const curve = [] {
    cue::X3DDistanceCurvePoint* points = NewArray<cue::X3DDistanceCurvePoint>(kVolumeCurvePoints);
    for (uint32_t i = 0; i < kVolumeCurvePoints; ++i) {
      points[i] = kVolumeCurve[i];
    }
    return New<cue::X3DDistanceCurve>(cue::X3DDistanceCurve{points, kVolumeCurvePoints});
  }();
  return curve;
}

// A vector of the emitter from `from`, or the fallback without it.
void SetVector(ml::mlVec* to, const ml::mlVec* from, float x, float y, float z) {
  if (from != nullptr) {
    *to = *from;
  } else {
    *to = {x, y, z};
  }
}

// X3DAudio's own all round cone: full volume, low pass and reverb everywhere.
cue::X3DCone AllRoundCone() {
  return {0.0f, kFullTurn, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
}

// The 3D voice's slot 0x0C, its maximum distance: the guest's function is AudioSubmixVoiceReverb_c::GetWetDryMix
// (0x82A6DFD0), folded with it since both read the float at +0x640.
float GetMaxDistance(const AudioSubmixVoice_c* self) {
  return static_cast<const AudioSubmixVoice3d_c*>(self)->maxDistance;
}

// The 3D voice's slot 0x2C: its Create, which takes no speaker table or effect.
bool Create(AudioSubmixVoice_c* self, const AudioSubmixVoicePtrVector_s* sends, int32_t channels, uint32_t flags, int32_t effectChain, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect) {
  return AudioSubmixVoice3d_c__Create(static_cast<AudioSubmixVoice3d_c*>(self), sends, channels, flags, effectChain);
}

}  // namespace

// AudioSubmixVoice3d_c::AudioSubmixVoice3d_c(self, workspace). Returns self.
AudioSubmixVoice3d_c* AudioSubmixVoice3d_c__AudioSubmixVoice3d_c(AudioSubmixVoice3d_c* self, AudioWorkspace_c* workspace) {
  AudioSubmixVoice_c__AudioSubmixVoice_c(self, workspace);
  self->reverbType = 0;
  self->maxDistance = 0.0f;
  self->vtable = AudioSubmixVoice3dFuncs();
  self->emitterRadius = 0.0f;
  self->lpfDirect = 0.0f;
  self->lpfReverb = 0.0f;
  self->reverbLevel = 0.0f;
  self->reverbVolume = kDefaultReverbVolume;
  return self;
}
DETIP_NATIVE(sub_82A72BE0, AudioSubmixVoice3d_c__AudioSubmixVoice3d_c);

// AudioSubmixVoice3d_c::~AudioSubmixVoice3d_c(self).
void AudioSubmixVoice3d_c__dtor(AudioSubmixVoice3d_c* self) {
  self->vtable = AudioSubmixVoice3dFuncs();
  AudioSubmixVoice_c__dtor(self);
}
DETIP_NATIVE(sub_82A72C50, AudioSubmixVoice3d_c__dtor);

// AudioSubmixVoice3d_c::CreateChannelMap(self): the master map from every input channel to all six speakers at volume
// 0 (Update's matrix sets the volumes), and the voice map from each channel to itself at volume 1.
void AudioSubmixVoice3d_c__CreateChannelMap(AudioSubmixVoice3d_c* self) {
  const int32_t channels = self->channels;
  AudioChannelMapEntry_s* entry = self->masterEntries;
  for (int32_t input = 0; input < channels; ++input) {
    for (int32_t output = 0; output < static_cast<int32_t>(kSubmixSpeakers); ++output) {
      entry->volume = 0.0f;
      entry->input = static_cast<uint8_t>(input);
      entry->output = static_cast<uint8_t>(output);
      ++entry;
    }
  }
  for (int32_t channel = 0; channel < channels; ++channel) {
    AudioChannelMapEntry_s& identity = self->voiceEntries[channel];
    identity.volume = 1.0f;
    identity.input = static_cast<uint8_t>(channel);
    identity.output = static_cast<uint8_t>(channel);
  }
  self->masterMap.entries = self->masterEntries;
  self->voiceMap.count = static_cast<uint8_t>(channels);
  self->masterMap.count = static_cast<uint8_t>(channels * static_cast<int32_t>(kSubmixSpeakers));
  self->voiceMap.entries = self->voiceEntries;
}
DETIP_NATIVE(sub_82A72C60, AudioSubmixVoice3d_c__CreateChannelMap);

// AudioSubmixVoice3d_c::CalcChannelVolumes(self, dsp), vtable slot 0x54: the volume map toward the mastering voice from
// X3DAudio's matrix (for each input channel, its coefficient to each speaker), unity toward a plain voice, and the
// reverb volume times the reverb level toward a reverb voice. Retail quirk: each input channel's six entries name
// entries 0 to 5 of the master map, so with more than one channel the last channel's coefficients are the ones set.
void AudioSubmixVoice3d_c__CalcChannelVolumes(AudioSubmixVoice3d_c* self, const cue::X3DDspSettings* dsp) {
  const int32_t channels = self->channels;
  self->toMaster.map.entries = self->toMaster.entries;
  self->toMaster.map.count = static_cast<uint8_t>(channels * static_cast<int32_t>(kSubmixSpeakers));
  AudioChannelMapEntry_s* entry = self->toMaster.entries;
  for (int32_t column = 0; column < channels; ++column) {
    const float* coefficient = dsp->matrix + column;
    for (int32_t output = 0; output < static_cast<int32_t>(kSubmixSpeakers); ++output) {
      entry->input = static_cast<uint8_t>(output);
      entry->volume = *coefficient;
      coefficient += channels;
      ++entry;
    }
  }
  self->toVoice.map.count = static_cast<uint8_t>(channels);
  self->toVoice.map.entries = self->toVoice.entries;
  for (int32_t channel = 0; channel < channels; ++channel) {
    self->toVoice.entries[channel].volume = 1.0f;
    self->toVoice.entries[channel].input = static_cast<uint8_t>(channel);
  }
  self->toReverb.map.count = static_cast<uint8_t>(channels);
  self->toReverb.map.entries = self->toReverb.entries;
  for (int32_t channel = 0; channel < channels; ++channel) {
    self->toReverb.entries[channel].input = static_cast<uint8_t>(channel);
    self->toReverb.entries[channel].volume = self->reverbVolume * dsp->reverbLevel;
  }
}
DETIP_NATIVE(sub_82A72D08, AudioSubmixVoice3d_c__CalcChannelVolumes);

// AudioSubmixVoice3d_c::SetReverbVolume(self, volume), vtable slot 0x48: clamped to 0 to 1 (a NaN gives 0).
void AudioSubmixVoice3d_c__SetReverbVolume(AudioSubmixVoice3d_c* self, float volume) {
  float clamped = 1.0f;
  if (!(volume > 1.0f)) {
    clamped = std::max(0.0f, volume);
  }
  self->reverbVolume = clamped;
}
DETIP_NATIVE(sub_82A72E10, AudioSubmixVoice3d_c__SetReverbVolume);

// AudioSubmixVoice3d_c's scalar deleting destructor(self, flags), vtable slot 0x4C: the base destroyed, the voice freed
// with fwaudio's operator delete when flags bit 0 is set. Returns self.
AudioSubmixVoice3d_c* AudioSubmixVoice3d_c__scalar_deleting_dtor(AudioSubmixVoice3d_c* self, uint32_t flags) {
  self->vtable = AudioSubmixVoice3dFuncs();
  AudioSubmixVoice_c__dtor(self);
  if ((flags & 1) != 0) {
    AudioSpecialEffect_c__operator_delete(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A72E38, AudioSubmixVoice3d_c__scalar_deleting_dtor);

// AudioListenerManager_c::GetListenerIDAtIndex(self, index): the id of the index'th listener of the map, in order.
int32_t AudioListenerManager_c__GetListenerIDAtIndex(AudioListenerManager_c* self, uint32_t index) {
  audioListenerNode_s* node = self->listeners.head->left;
  for (uint32_t remaining = index; remaining != 0; --remaining) {
    node = msstd::tree::Next(node);
  }
  return node->key;
}
DETIP_NATIVE(sub_82A72E90, AudioListenerManager_c__GetListenerIDAtIndex);

// AudioSubmixVoice3d_c::Create(self, sends, channels, flags, effectChain), vtable slot 0x2C: the voice's bus with the
// workspace's effect chain of the id, sending to up to two other submix voices (the mastering voice for a null one).
// The create flags have no mixer counterpart. False when it exists already, sends to three or more, or is not made.
bool AudioSubmixVoice3d_c__Create(AudioSubmixVoice3d_c* self, const AudioSubmixVoicePtrVector_s* sends, int32_t channels, uint32_t flags, int32_t effectChain) {
  if (self->voice) {
    AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kRecreateText);
    return false;
  }
  int32_t sendCount = 0;
  if (sends->first) {
    sendCount = static_cast<int32_t>(msstd::vector::Size(sends));
    if (sendCount >= kMaxSends) {
      AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kTooManyText);
      return false;
    }
  }
  AudioSubmixVoice_c__SetChannelNum(self, channels);
  self->vtable->createChannelMap(self);
  AudioSubmixVoice_c__ConnectSends(self, sends, sendCount);
  const AudioEffectChain_s* chain = AudioDSPManager_c__GetEffectChain(self->dsp, effectChain);
  return AudioSubmixVoice_c__CreateBus(self, chain, kCreateFailedText);
}
DETIP_NATIVE(sub_82A734D0, AudioSubmixVoice3d_c__Create);

// AudioSubmixVoice3d_c::Update(self, position, velocity, front, top, cone, scaler), vtable slot 0x00: the voice's
// emitter set up (for each part not given: the origin, no velocity, facing +z with +y up, an all round cone) and its
// matrix calculated for its listener; when the audio system mixes every listener (its byte +0x43), each other
// listener's matrix is calculated too and the loudest of each coefficient kept. The low pass and reverb levels are kept,
// the volume maps set (slot 0x54) and each send given its map: toward a reverb voice (a send whose slot 0x24 answers
// yes), toward a plain voice, or toward the mastering voice for a null send. Nothing for a voice whose maximum distance
// is not positive or whose radius is negative or NaN (the XEX tests radius >= 0; stage 1 tests radius < 0). scaler
// stands in for a maximum distance that is not positive, which the return before never lets through.
void AudioSubmixVoice3d_c__Update(AudioSubmixVoice3d_c* self, const ml::mlVec* position, const ml::mlVec* velocity, const ml::mlVec* front, const ml::mlVec* top, const cue::X3DCone* cone, float scaler) {
  if (!self->voice) {
    AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kNullVoiceText);
    return;
  }
  const float distanceScaler = self->maxDistance;
  if (!(distanceScaler > 0.0f)) {
    return;
  }
  const float radius = self->emitterRadius;
  if (!(radius >= 0.0f)) {
    return;
  }
  const int32_t channels = self->channels;
  cue::X3DEmitter emitter{};
  SetVector(&emitter.front, front, 0.0f, 0.0f, 1.0f);
  SetVector(&emitter.top, top, 0.0f, 1.0f, 0.0f);
  SetVector(&emitter.position, position, 0.0f, 0.0f, 0.0f);
  SetVector(&emitter.velocity, velocity, 0.0f, 0.0f, 0.0f);
  const cue::X3DCone emitterCone = cone != nullptr ? *cone : AllRoundCone();
  emitter.channelCount = static_cast<uint32_t>(channels);
  emitter.cone = &emitterCone;
  emitter.volumeCurve = VolumeCurve();
  emitter.channelRadius = radius;
  emitter.curveDistanceScaler = distanceScaler;
  if (!(distanceScaler > 0.0f)) {
    emitter.curveDistanceScaler = scaler;
  }
  emitter.channelAzimuths = self->channelAzimuths;
  emitter.innerRadiusAngle = 0.0f;
  emitter.innerRadius = 0.0f;
  emitter.dopplerScaler = 1.0f;

  float matrix[kSubmixMapEntries] = {};
  cue::X3DDspSettings dsp{};
  dsp.sourceChannels = static_cast<uint32_t>(channels);
  dsp.destinationChannels = kSubmixSpeakers;
  dsp.matrix = matrix;
  const AudioX3DListener_s* listener = AudioListenerManager_c__GetListenerInfo(self->listeners, static_cast<uint32_t>(self->listenerId));
  cue::Calculate3D(&self->system->x3dAudio, listener, &emitter, kCalculateFlags, &dsp);

  if (AudioSystemGlobal()->mixAllListeners != 0) {
    float otherMatrix[kSubmixMapEntries] = {};
    cue::X3DDspSettings other{};
    other.matrix = otherMatrix;
    other.destinationChannels = dsp.destinationChannels;
    other.sourceChannels = dsp.sourceChannels;
    for (uint32_t index = 0; index < self->listeners->listeners.size; ++index) {
      const int32_t id = AudioListenerManager_c__GetListenerIDAtIndex(self->listeners, index);
      if (id == self->listenerId) {
        continue;
      }
      const AudioX3DListener_s* info = AudioListenerManager_c__GetListenerInfo(self->listeners, static_cast<uint32_t>(id));
      cue::Calculate3D(&self->system->x3dAudio, info, &emitter, kCalculateFlags, &other);
      for (uint32_t source = 0; source < dsp.sourceChannels; ++source) {
        for (uint32_t output = 0; output < dsp.destinationChannels; ++output) {
          // Retail quirk: the row is the source times the source count, not the output count.
          const uint32_t offset = static_cast<uint32_t>(static_cast<int32_t>(source) * static_cast<int32_t>(dsp.sourceChannels)) + output;
          float loudest = other.matrix[offset];
          const float current = dsp.matrix[offset];
          loudest = std::max(loudest, current);
          dsp.matrix[offset] = loudest;
        }
      }
    }
  }

  self->lpfReverb = dsp.lpfReverb;
  self->lpfDirect = dsp.lpfDirect;
  self->reverbLevel = dsp.reverbLevel;
  self->vtable->calcChannelVolumes(self, &dsp);

  const int32_t count = self->sends.first ? static_cast<int32_t>(msstd::vector::Size(&self->sends)) : 0;
  std::vector<AudioOutputVolume_s> outputs(static_cast<size_t>(count));
  for (int32_t index = 0; index < count; ++index) {
    AudioSubmixVoice_c* send = self->sends.first[index];
    const AudioChannelMap_s* map = &self->toMaster.map;
    if (send != nullptr) {
      map = send->vtable->isReverb(send) ? &self->toReverb.map : &self->toVoice.map;
    }
    outputs[static_cast<size_t>(index)].output = static_cast<uint8_t>(index);
    outputs[static_cast<size_t>(index)].volumes = map;
  }
  if (!AudioSubmixVoice_c__SetOutputVolumes(self, outputs)) {
    AudioSystem_c__PrintLastAudioError(self->system, kSetVolumeText);
  }
}
DETIP_NATIVE(sub_82A72F10, AudioSubmixVoice3d_c__Update);

// The 3D voice's vtable (0x8209D7E0), built on first use.
const AudioSubmixVoiceFuncs_s* AudioSubmixVoice3dFuncs() {
  static const AudioSubmixVoiceFuncs_s* const funcs = [] {
    AudioSubmixVoiceFuncs_s table{};
    table.update3d = Slot<&AudioSubmixVoice3d_c__Update>::Call;
    table.update = SlotNothing<AudioSubmixVoice_c*>;
    table.getWetDryMix = Slot<&AudioSubmixVoice3d_c__GetWetDryMix>::Call;
    table.getMaxDistance = GetMaxDistance;
    table.getMultiChannelEmitterRadius = Slot<&AudioSubmixVoice3d_c__GetMultiChannelEmitterRadius>::Call;
    table.getListenerId = AudioSubmixVoiceVolume_c__GetListenerID;
    table.setChannelVolumes = SlotNothing<AudioSubmixVoice_c*>;
    table.updateVolume = SlotNothing<AudioSubmixVoice_c*>;
    table.getReverbType = Slot<&AudioSubmixVoice3d_c__GetReverbType>::Call;
    table.isReverb = SlotZero<bool, const AudioSubmixVoice_c*>;
    table.createReverb = SlotZero<bool, AudioSubmixVoice_c*, const AudioSubmixVoicePtrVector_s*, uint32_t>;
    table.create = Create;
    table.setReverbType = Slot<&AudioSubmixVoice3d_c__SetReverbType>::Call;
    table.setWetDryMix = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setMaxDistance = Slot<&AudioSubmixVoice3d_c__SetMaxDistance>::Call;
    table.setMultiChannelEmitterRadius = Slot<&AudioSubmixVoice3d_c__SetMultiChannelEmitterRadius>::Call;
    table.setListenerId = AudioSubmixVoiceVolume_c__SetListenerID;
    table.setVolume = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setReverbVolume = Slot<&AudioSubmixVoice3d_c__SetReverbVolume>::Call;
    table.deletingDtor = Slot<&AudioSubmixVoice3d_c__scalar_deleting_dtor>::Call;
    table.createChannelMap = Slot<&AudioSubmixVoice3d_c__CreateChannelMap>::Call;
    table.calcChannelVolumes = Slot<&AudioSubmixVoice3d_c__CalcChannelVolumes>::Call;
    return New<AudioSubmixVoiceFuncs_s>(table);
  }();
  return funcs;
}

}  // namespace detip::native::fwaudio
