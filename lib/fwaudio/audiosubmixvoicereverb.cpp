// audiosubmixvoicereverb, native (stage 1 lib/fwaudio/audiosubmixvoicereverb.cpp): AudioSubmixVoiceReverb_c, the submix
// voice that carries the reverb effect (the DSP manager owns them, one a listener). It holds the wet/dry mix and the
// reverb type; when the type changes it moves the twelve reverb parameters to the new type's settings over two seconds,
// one step a frame. AudioSystem_c::PrintLastAudioError, which the linker placed in this object, is here too.
//
// XAudio's SetEffectParam on the reverb effect (the first of the voice's chain: parameter 1 the settings as a block,
// parameter 2 the wet/dry mix) is the mixer's SetBusEffectParam.

#include <bit>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/submix.h"
#include "lib/fwaudio/submix_pending.h"
#include "ml/ml_fpu.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kChangeSeconds = 2.0f;  // 0x8209C880

// The reverb voice's channel maps: six channels each to itself, the centre silent.
constexpr uint32_t kSixChannels = 6;
constexpr uint32_t kCentreChannel = 2;
constexpr int32_t kMaxSends = 3;

// The reverb effect's place in the chain and its parameters.
constexpr uint8_t kReverbEffect = 0;
constexpr uint8_t kParamSettings = 1;
constexpr uint8_t kParamWetDry = 2;

constexpr const char* kErrorFormat = "Error code: %d - %s";                                                                // 0x8209C884
constexpr const char* kNullVoiceText = "AudioSubmixVoiceReverb_c::Update - Reverb submix pointer cannot be NULL.";          // 0x8209C8F0
constexpr const char* kRecreateText = "AudioSubmixVoiceReverb_c::Create - Trying to recreate an existing submix voice";     // 0x8209C9C8
constexpr const char* kTooManyText = "AudioSubmixVoiceReverb_c::Create - Trying to connect to too many voices";            // 0x8209C980
constexpr const char* kCreateFailedText = "XAudioCreateSubmixVoice failed to create a reverb submix voice";                 // 0x8209C93C

// XAudio's reverb parameters 0, 1, 5 and 7 are integers (the reflections and reverb delays, the rear delay and the
// position), the rest floats.
constexpr bool IsIntegerParam(uint32_t param) {
  return param == 0 || param == 1 || param == 5 || param == 7;
}

// The reverb settings sent to the voice's reverb effect as a block (the effect only reads it). A status.
int32_t SendSettings(platform::audio::BusId voice, const AudioReverbSettings_s* settings) {
  platform::audio::EffectParam param;
  param.buffer = const_cast<AudioReverbSettings_s*>(settings);
  param.bytes = static_cast<uint32_t>(sizeof(AudioReverbSettings_s));
  return platform::audio::SetBusEffectParam(voice, kReverbEffect, kParamSettings, param);
}

// The reverb voice's slot 0x24: a send to it takes the reverb volume map. The guest's function is
// AudioSoundSource3DPoint_c::Is3D (0x82A666D0), which answers 1 as well.
bool IsReverb(const AudioSubmixVoice_c* self) {
  return true;
}

}  // namespace

// AudioSystem_c::PrintLastAudioError(self, message): the message reported as an error with the last error code.
void AudioSystem_c__PrintLastAudioError(AudioSystem_c* self, const char* message) {
  const int32_t code = static_cast<int32_t>(platform::LastError());
  AudioSystem_c__PrintError(self, kErrorFormat, code, message);
}
DETIP_NATIVE(sub_82A6DEE8, AudioSystem_c__PrintLastAudioError);

// AudioSubmixVoiceReverb_c::AudioSubmixVoiceReverb_c(self, workspace): fully wet, a move to reverb type 0 pending.
// Returns self.
AudioSubmixVoiceReverb_c* AudioSubmixVoiceReverb_c__AudioSubmixVoiceReverb_c(AudioSubmixVoiceReverb_c* self, AudioWorkspace_c* workspace) {
  AudioSubmixVoice_c__AudioSubmixVoice_c(self, workspace);
  self->reverbType = 0;
  self->vtable = AudioSubmixVoiceReverbFuncs();
  self->wetDryMix = 1.0f;
  self->sentWetDryMix = 0.0f;
  const AudioReverbSettings_s* settings = AudioDSPManager_c__GetReverbSettings(self->dsp, 0);
  self->targetSettings = settings;
  self->sourceSettings = settings;
  self->previousType = 0;
  self->changePending = 1;
  self->changing = 0;
  return self;
}
DETIP_NATIVE(sub_82A6DF38, AudioSubmixVoiceReverb_c__AudioSubmixVoiceReverb_c);

// AudioSubmixVoiceReverb_c::SetWetDryMix(self, mix), vtable slot 0x34: the old mix kept as the one sent, so the update
// sends the new one.
void AudioSubmixVoiceReverb_c__SetWetDryMix(AudioSubmixVoiceReverb_c* self, float mix) {
  self->sentWetDryMix = self->wetDryMix;
  self->wetDryMix = mix;
}
DETIP_NATIVE(sub_82A6DFC0, AudioSubmixVoiceReverb_c__SetWetDryMix);

// AudioSubmixVoiceReverb_c::GetWetDryMix(self), vtable slot 0x08.
float AudioSubmixVoiceReverb_c__GetWetDryMix(const AudioSubmixVoiceReverb_c* self) {
  return self->wetDryMix;
}
DETIP_NATIVE(sub_82A6DFD0, AudioSubmixVoiceReverb_c__GetWetDryMix);

// AudioSubmixVoiceReverb_c::GetReverbType(self), vtable slot 0x20.
uint32_t AudioSubmixVoiceReverb_c__GetReverbType(const AudioSubmixVoiceReverb_c* self) {
  return self->reverbType;
}
DETIP_NATIVE(sub_82A6DFD8, AudioSubmixVoiceReverb_c__GetReverbType);

// AudioSubmixVoiceReverb_c::GetListenerId(self), vtable slot 0x14: a reverb voice has no listener, -1.
int32_t AudioSubmixVoiceReverb_c__GetListenerId(const AudioSubmixVoiceReverb_c* self) {
  return kNoListener;
}
DETIP_NATIVE(sub_82A6DFE0, AudioSubmixVoiceReverb_c__GetListenerId);

// AudioSubmixVoiceReverb_c::CreateChannelMap(self), vtable slot 0x50: six channels, each to itself in both maps, the
// centre silent.
void AudioSubmixVoiceReverb_c__CreateChannelMap(AudioSubmixVoiceReverb_c* self) {
  for (uint32_t channel = 0; channel < kSixChannels; ++channel) {
    AudioChannelMapEntry_s& master = self->masterEntries[channel];
    AudioChannelMapEntry_s& identity = self->voiceEntries[channel];
    master.output = static_cast<uint8_t>(channel);
    master.input = static_cast<uint8_t>(channel);
    identity.input = static_cast<uint8_t>(channel);
    identity.output = static_cast<uint8_t>(channel);
    const float volume = channel == kCentreChannel ? 0.0f : 1.0f;
    master.volume = volume;
    identity.volume = volume;
  }
  self->masterMap.count = static_cast<uint8_t>(kSixChannels);
  self->masterMap.entries = self->masterEntries;
  self->voiceMap.count = static_cast<uint8_t>(kSixChannels);
  self->voiceMap.entries = self->voiceEntries;
}
DETIP_NATIVE(sub_82A6DFE8, AudioSubmixVoiceReverb_c__CreateChannelMap);

// AudioSubmixVoiceReverb_c::SetReverbType(self, type), vtable slot 0x30: a different type starts a move from the
// settings moved to so far to the new type's.
void AudioSubmixVoiceReverb_c__SetReverbType(AudioSubmixVoiceReverb_c* self, uint32_t type) {
  const uint32_t current = self->reverbType;
  if (static_cast<int32_t>(current) == static_cast<int32_t>(type)) {
    return;
  }
  const AudioReverbSettings_s* settings = self->targetSettings;
  self->previousType = current;
  self->reverbType = type;
  self->sourceSettings = settings;
  self->targetSettings = AudioDSPManager_c__GetReverbSettings(self->dsp, static_cast<int32_t>(type));
  self->changePending = 1;
}
DETIP_NATIVE(sub_82A6E070, AudioSubmixVoiceReverb_c__SetReverbType);

// AudioSubmixVoiceReverb_c's vector deleting destructor(self, flags), vtable slot 0x4C: the base destroyed, the voice
// freed with fwaudio's operator delete when flags bit 0 is set. Returns self.
AudioSubmixVoiceReverb_c* AudioSubmixVoiceReverb_c__vector_deleting_dtor(AudioSubmixVoiceReverb_c* self, uint32_t flags) {
  self->vtable = AudioSubmixVoiceReverbFuncs();
  AudioSubmixVoice_c__dtor(self);
  if ((flags & 1) != 0) {
    AudioSpecialEffect_c__operator_delete(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A6E0C8, AudioSubmixVoiceReverb_c__vector_deleting_dtor);

// AudioSubmixVoiceReverb_c::GraduallyChangeReverb(self): one step of the move (each parameter its step further, the
// integer ones truncated), sent to the reverb effect; once no steps are left the type's settings themselves are sent
// and the move ends. The status of the send.
int32_t AudioSubmixVoiceReverb_c__GraduallyChangeReverb(AudioSubmixVoiceReverb_c* self) {
  if (self->stepsLeft <= 0) {
    const int32_t result = SendSettings(self->voice, self->targetSettings);
    self->changing = 0;
    return result;
  }
  for (uint32_t param = 0; param < kReverbParamCount; ++param) {
    AudioReverbStep_s& step = self->steps[param];
    const float value = step.step + step.value;
    step.value = value;
    if (IsIntegerParam(param)) {
      self->params.words[param] = static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(value));
    } else {
      self->params.words[param] = std::bit_cast<uint32_t>(value);
    }
  }
  const int32_t result = SendSettings(self->voice, &self->params);
  --self->stepsLeft;
  return result;
}
DETIP_NATIVE(sub_82A6E120, AudioSubmixVoiceReverb_c__GraduallyChangeReverb);

// AudioSubmixVoiceReverb_c::Refresh(self): the settings of the current type sent again. The status of the send.
int32_t AudioSubmixVoiceReverb_c__Refresh(AudioSubmixVoiceReverb_c* self) {
  const AudioReverbSettings_s* settings = AudioDSPManager_c__GetReverbSettings(self->dsp, static_cast<int32_t>(self->reverbType));
  self->targetSettings = settings;
  return SendSettings(self->voice, settings);
}
DETIP_NATIVE(sub_82A6E2E0, AudioSubmixVoiceReverb_c__Refresh);

// AudioSubmixVoiceReverb_c::Update(self), vtable slot 0x04: a changed wet/dry mix sent; a new reverb type starts a two
// second move (from the source settings when no move is under way, else from the parameters last sent) in as many
// steps as frames fit, and a move under way steps on.
void AudioSubmixVoiceReverb_c__Update(AudioSubmixVoiceReverb_c* self) {
  const platform::audio::BusId voice = self->voice;
  if (!voice) {
    AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kNullVoiceText);
    return;
  }
  const float mix = self->wetDryMix;
  if (mix != self->sentWetDryMix) {
    platform::audio::EffectParam param;
    param.number = mix;
    platform::audio::SetBusEffectParam(voice, kReverbEffect, kParamWetDry, param);
    self->sentWetDryMix = self->wetDryMix;
  }
  if (self->changePending != 0) {
    if (self->changing == 0) {
      std::memcpy(&self->params, self->sourceSettings.get(), sizeof(AudioReverbSettings_s));
    }
    const float seconds = AudioSystem_c__GetFrameTimeInSecs(self->system);
    const float steps = kChangeSeconds / seconds;
    self->stepsLeft = ml::fpu::ConvertToInt32TowardZero(steps);
    const float perStep = 1.0f / steps;
    const AudioReverbSettings_s* target = self->targetSettings;
    for (uint32_t param = 0; param < kReverbParamCount; ++param) {
      AudioReverbStep_s& step = self->steps[param];
      if (IsIntegerParam(param)) {
        const int32_t start = static_cast<int32_t>(self->params.words[param]);
        const int32_t distance = static_cast<int32_t>(target->words[param] - static_cast<uint32_t>(start));
        step.value = static_cast<float>(start);
        step.step = static_cast<float>(distance) * perStep;
      } else {
        const float start = std::bit_cast<float>(self->params.words[param]);
        step.value = start;
        step.step = (std::bit_cast<float>(target->words[param]) - start) * perStep;
      }
    }
    self->changePending = 0;
    self->changing = 1;
  }
  if (self->changing != 0) {
    AudioSubmixVoiceReverb_c__GraduallyChangeReverb(self);
  }
}
DETIP_NATIVE(sub_82A6E340, AudioSubmixVoiceReverb_c__Update);

// AudioSubmixVoiceReverb_c::Create(self, sends, flags), vtable slot 0x28: a one channel bus with the reverb effect
// chain, sending to up to two other voices (the mastering voice for a null one). The create flags have no mixer
// counterpart. False when it exists already, sends to three or more, or is not made.
bool AudioSubmixVoiceReverb_c__Create(AudioSubmixVoiceReverb_c* self, const AudioSubmixVoicePtrVector_s* sends, uint32_t flags) {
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
  AudioSubmixVoice_c__SetChannelNum(self, 1);
  self->vtable->createChannelMap(self);
  AudioSubmixVoice_c__ConnectSends(self, sends, count);
  return AudioSubmixVoice_c__CreateBus(self, AudioDSPManager_c__GetReverbChain(), kCreateFailedText);
}
DETIP_NATIVE(sub_82A6E5F8, AudioSubmixVoiceReverb_c__Create);

// The reverb voice's vtable (0x8209C898), built on first use. Slots 0x0C and 0x10 answer 0 (the guest's 0x82A6F588).
const AudioSubmixVoiceFuncs_s* AudioSubmixVoiceReverbFuncs() {
  static const AudioSubmixVoiceFuncs_s* const funcs = [] {
    AudioSubmixVoiceFuncs_s table{};
    table.update3d = SlotNothing<AudioSubmixVoice_c*, const ml::mlVec*, const ml::mlVec*, const ml::mlVec*, const ml::mlVec*, const cue::X3DCone*, float>;
    table.update = Slot<&AudioSubmixVoiceReverb_c__Update>::Call;
    table.getWetDryMix = Slot<&AudioSubmixVoiceReverb_c__GetWetDryMix>::Call;
    table.getMaxDistance = SlotZero<float, const AudioSubmixVoice_c*>;
    table.getMultiChannelEmitterRadius = SlotZero<float, const AudioSubmixVoice_c*>;
    table.getListenerId = Slot<&AudioSubmixVoiceReverb_c__GetListenerId>::Call;
    table.setChannelVolumes = SlotNothing<AudioSubmixVoice_c*>;
    table.updateVolume = SlotNothing<AudioSubmixVoice_c*>;
    table.getReverbType = Slot<&AudioSubmixVoiceReverb_c__GetReverbType>::Call;
    table.isReverb = IsReverb;
    table.createReverb = Slot<&AudioSubmixVoiceReverb_c__Create>::Call;
    table.create = SlotZero<bool, AudioSubmixVoice_c*, const AudioSubmixVoicePtrVector_s*, int32_t, uint32_t, int32_t, const int32_t*, const int32_t*, const AudioSpecialEffectDesc_s*>;
    table.setReverbType = Slot<&AudioSubmixVoiceReverb_c__SetReverbType>::Call;
    table.setWetDryMix = Slot<&AudioSubmixVoiceReverb_c__SetWetDryMix>::Call;
    table.setMaxDistance = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setMultiChannelEmitterRadius = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setListenerId = SlotNothing<AudioSubmixVoice_c*, int32_t>;
    table.setVolume = SlotNothing<AudioSubmixVoice_c*, float>;
    table.setReverbVolume = SlotNothing<AudioSubmixVoice_c*, float>;
    table.deletingDtor = Slot<&AudioSubmixVoiceReverb_c__vector_deleting_dtor>::Call;
    table.createChannelMap = Slot<&AudioSubmixVoiceReverb_c__CreateChannelMap>::Call;
    table.calcChannelVolumes = SlotNothing<AudioSubmixVoice_c*, const cue::X3DDspSettings*>;
    return New<AudioSubmixVoiceFuncs_s>(table);
  }();
  return funcs;
}

// ---------------------------------------------------------------------------------------------------------------------
// What the DSP manager reads and writes on its reverb voices (dsp_pending.h; not stage 1 functions)

uint32_t AudioSubmixVoiceReverb_c__Bytes() {
  return static_cast<uint32_t>(sizeof(AudioSubmixVoiceReverb_c));
}

int32_t AudioSubmixVoiceReverb_c__RefCount(const AudioSubmixVoiceReverb_c* self) {
  return self->refCount;
}

bool AudioSubmixVoiceReverb_c__IsOwned(const AudioSubmixVoiceReverb_c* self) {
  return self->owned != 0;
}

int32_t AudioSubmixVoiceReverb_c__Owner(const AudioSubmixVoiceReverb_c* self) {
  return self->owner;
}

void AudioSubmixVoiceReverb_c__SetOwner(AudioSubmixVoiceReverb_c* self, int32_t owner, bool owned) {
  self->owner = owner;
  self->owned = owned ? 1 : 0;
}

}  // namespace detip::native::fwaudio
