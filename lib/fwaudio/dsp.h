#pragma once

// dsp, native: fwaudio's DSP group (dsp_types.h), the functions each marked with its guest symbol where it is defined,
// and the adapter that runs fwaudio's XAudio effects on the mixer's buses.
//
// Volumes and gains are linear unless named in decibels, frequencies Hz, times seconds, angles degrees. A voice an
// effect is set on is the submix voice's bus (XAudio's IXAudioSubmixVoice).

#include <cstdint>
#include <memory>
#include <vector>

#include "lib/fwaudio/dsp_types.h"

namespace detip::native::fwaudio {

// audiooverdrivefilter.cpp: the overdrive, and the functions the XAudio effects share.
int32_t Xui__MemoryResourceFileReader__GetBuffer(AudioEffect_s* self, const void** context);
int32_t AudioOverdriveFilter_c__GetInfo(AudioEffect_s* self, AudioEffectInfo_s* info);
int32_t AudioOverdriveFilter_c__GetParam(AudioEffect_s* self, uint8_t index, platform::audio::EffectParam* value);
uint32_t AudioOverdriveFilter_c__Release(AudioEffect_s* self);
int32_t QuerySizeOverdriveEffect(const void* init, uint32_t* bytes);
int32_t AudioOverdriveFilter_c__Process(AudioEffect_s* self, const platform::audio::EffectFrame* frame);
AudioOverdriveFilter_c* AudioOverdriveFilter_c__AudioOverdriveFilter_c(AudioOverdriveFilter_c* self, const void* owner);
int32_t CreateOverdriveEffect(const AudioEffectInit_s* init, platform::audio::EffectAllocator* allocator, AudioEffect_s** effect);
int32_t AudioOverdriveFilter_c__SetParam(AudioEffect_s* self, uint8_t index, const platform::audio::EffectParam* value);
uint32_t AudioFwEffect_s__AddRef(AudioEffect_s* self);
const AudioEffectFuncs_s* AudioOverdriveFilterFuncs();

// audiostatevariablefilter.cpp: the state variable filter.
int32_t AudioStateVariableFilter_c__GetInfo(AudioEffect_s* self, AudioEffectInfo_s* info);
int32_t AudioStateVariableFilter_c__GetParam(AudioEffect_s* self, uint8_t index, platform::audio::EffectParam* value);
int32_t QuerySizeStateVariableFilterEffect(const void* init, uint32_t* bytes);
int32_t AudioStateVariableFilter_c__Process(AudioEffect_s* self, const platform::audio::EffectFrame* frame);
int32_t AudioStateVariableFilter_c__SetParam(AudioEffect_s* self, uint8_t index, const platform::audio::EffectParam* value);
AudioStateVariableFilter_c* AudioStateVariableFilter_c__AudioStateVariableFilter_c(AudioStateVariableFilter_c* self, const void* owner);
int32_t CreateStateVariableFilterEffect(const AudioEffectInit_s* init, platform::audio::EffectAllocator* allocator, AudioEffect_s** effect);
const AudioEffectFuncs_s* AudioStateVariableFilterFuncs();

// audiopeakmetereffect.cpp: the peak meter.
int32_t CPeakMeterEffect__GetParam(AudioEffect_s* self, uint8_t index, platform::audio::EffectParam* value);
int32_t CPeakMeterEffect__SetParam(AudioEffect_s* self, uint8_t index, const platform::audio::EffectParam* value);
uint32_t CPeakMeterEffect__Release(AudioEffect_s* self);
int32_t CPeakMeterEffect__Initialize(AudioEffect_s* self, const AudioPeakMeterInit_s* init, platform::audio::EffectAllocator* allocator);
int32_t CPeakMeterEffect__Process(AudioEffect_s* self, const platform::audio::EffectFrame* frame);
int32_t CreatePeakMeterEffect(const AudioPeakMeterInit_s* init, platform::audio::EffectAllocator* allocator, AudioEffect_s** effect);
int32_t QuerySizePeakMeterEffect(const void* init, uint32_t* bytes);
const AudioEffectFuncs_s* CPeakMeterEffectFuncs();

// audiodspeffects.cpp: the DSP manager, its effects and their parameters.
void std__vector_int___Tidy(AudioDSPEffectIdVector_s* vector);
AudioDSPManager_c* AudioDSPManager_c__GetManager(uint32_t id);
void AudioDSPManager_c__GetStaticEffectTable(const AudioEffectTableEntry_s** table, uint32_t* count);
const AudioEffectChain_s* AudioDSPManager_c__GetMasteringVoiceChain();
const AudioEffectChain_s* AudioDSPManager_c__GetReverbChain();
const AudioReverbSettings_s* AudioDSPManager_c__GetReverbSettings(AudioDSPManager_c* self, int32_t type);
const char* AudioDSPManager_c__GetReverbName(AudioDSPManager_c* self, int32_t type);
void AudioDSPManager_c__SetReverbParameters(AudioDSPManager_c* self, const AudioReverbSettings_s* settings);
void AudioDSPManager_c__GetReverbParameters(AudioDSPManager_c* self, AudioReverbSettings_s* settings);
void AudioDSPManager_c__ResetReverbParams(AudioDSPManager_c* self);
void AudioDSPEffect_c__SetRegistered(AudioDSPEffect_c* self, bool registered);
float AudioDSPEffectLPF_c__CalculateFreqLPF(AudioDSPEffect_c* self, float value);
void AudioDSPEffect_c__UpdateParamDefaultAll(AudioDSPEffect_c* self, platform::audio::BusId voice);
bool AudioDSPEffect_c__IsEnabled(AudioDSPEffect_c* self, platform::audio::BusId voice);
void AudioDSPEffect_c__SetEnabled(AudioDSPEffect_c* self, platform::audio::BusId voice, bool enabled);
AudioDSPEffectParam_c* AudioDSPEffectParam_c__scalar_deleting_dtor(AudioDSPEffectParam_c* self, uint32_t flags);
void AudioDSPEffectParam_c__Update(AudioDSPEffectParam_c* self, platform::audio::BusId voice, uint32_t effect, uint32_t index, float value);
void AudioDSPEffectParam_c__UpdateDefault(AudioDSPEffectParam_c* self, platform::audio::BusId voice, uint32_t effect, uint32_t index);
void AudioDSPManager_c__UpdateEffect(AudioDSPManager_c* self, uint32_t effect, int32_t index, platform::audio::BusId voice, bool useDefault, float value);
void AudioDSPEffect_c__UpdateParam(AudioDSPEffect_c* self, platform::audio::BusId voice, int32_t index, float value);
void AudioDSPEffect_c__UpdateParamDefault(AudioDSPEffect_c* self, platform::audio::BusId voice, int32_t index);
void AudioDSPEffectLPF_c__UpdateParam(AudioDSPEffect_c* self, platform::audio::BusId voice, int32_t index, float value);
const AudioEffectChain_s* AudioDSPManager_c__GetEffectChain(AudioDSPManager_c* self, int32_t id);
AudioSubmixVoiceReverb_c* AudioDSPManager_c__GetOwnedReverbVoice(AudioDSPManager_c* self, int32_t owner);
AudioSubmixVoiceReverb_c* AudioDSPManager_c__GetReverbVoicePtr(AudioDSPManager_c* self, int32_t owner);
void AudioDSPManager_c__UpdateReverbVoice(AudioDSPManager_c* self, int32_t owner, uint32_t type, float wetDryMix);
void AudioDSPManager_c__Update(AudioDSPManager_c* self);
AudioSubmixVoiceReverb_c* AudioDSPManager_c__GetReverbVoicePtrEx(AudioDSPManager_c* self, int32_t type);
void AudioDSPManager_c__RefreshReverbVoicesWithType(AudioDSPManager_c* self, int32_t type);
void AudioDSPManager_c__RefreshReverbVoices(AudioDSPManager_c* self);
void AudioDSPManager_c__AssignReverbVoiceToOwner(AudioDSPManager_c* self, int32_t owner);
void AudioDSPManager_c__RemoveOwner(AudioDSPManager_c* self, int32_t owner);
AudioDSPManager_c* AudioDSPManager_c__vector_deleting_dtor(AudioDSPManager_c* self, uint32_t flags);
AudioDSPEffect_c* AudioDSPEffect_c__vector_deleting_dtor(AudioDSPEffect_c* self, uint32_t flags);
AudioDSPEffect_c* AudioDSPEffectLPF_c__vector_deleting_dtor(AudioDSPEffect_c* self, uint32_t flags);
AudioDSPEffect_c* AudioDSPEffect_c__AudioDSPEffect_c(AudioDSPEffect_c* self, uint32_t index, platform::audio::EffectSizeFunc size, platform::audio::EffectCreateFunc create);
void AudioDSPEffect_c__AddParameter(AudioDSPEffect_c* self, float min, float max, float fallback);
AudioDSPManager_c* AudioDSPManager_c__AudioDSPManager_c(AudioDSPManager_c* self, AudioWorkspace_c* workspace);
void AudioDSPManager_c__Init(AudioDSPManager_c* self, uint32_t flags);
uint32_t AudioDSPManager_c__CreateDSPChain(AudioDSPManager_c* self, const AudioDSPEffectIdVector_s* effects);
void AudioDSPManager_c__dtor(AudioDSPManager_c* self);
void AudioDSPEffect_c__dtor(AudioDSPEffect_c* self);
void AudioDSPManager_c__DisplayDebugInfo(AudioDSPManager_c* self, char* out, uint32_t size);
const AudioDSPEffectFuncs_s* AudioDSPEffectFuncs();
uint32_t AudioDSPManager_c__SizeOf();
const AudioDSPEffectFuncs_s* AudioDSPEffectLPFFuncs();

// audiospecialeffect.cpp, audiospecialeffectlinepass.cpp, audiospecialeffectusespeaker.cpp: the speaker effects.
AudioSpecialEffect_c* AudioSpecialEffect_c__AudioSpecialEffect_c(AudioSpecialEffect_c* self, const AudioSpecialEffectDesc_s* desc);
void AudioSpecialEffect_c__dtor(AudioSpecialEffect_c* self);
AudioSpecialEffect_c* AudioSpecialEffect_c__scalar_deleting_dtor(AudioSpecialEffect_c* self, uint32_t flags);
const AudioSpecialEffectFuncs_s* AudioSpecialEffectFuncs();
AudioSpecialEffectLinePass_c* AudioSpecialEffectLinePass_c__AudioSpecialEffectLinePass_c(AudioSpecialEffectLinePass_c* self, const AudioSpecialEffectDesc_s* desc);
void AudioSpecialEffectLinePass_c__PrepareChannelMapData(AudioSpecialEffect_c* self);
void AudioSpecialEffectLinePass_c__GetChannelMapData(AudioSpecialEffect_c* self, AudioChannelMapEntry_s* map);
void AudioSpecialEffectLinePass_c__Update(AudioSpecialEffect_c* self, AudioChannelMapEntry_s* map);
AudioSpecialEffect_c* AudioSpecialEffectLinePass_c__scalar_deleting_dtor(AudioSpecialEffect_c* self, uint32_t flags);
const AudioSpecialEffectFuncs_s* AudioSpecialEffectLinePassFuncs();
AudioSpecialEffectUseSpeaker_c* AudioSpecialEffectUseSpeaker_c__AudioSpecialEffectUseSpeaker_c(AudioSpecialEffectUseSpeaker_c* self, const AudioSpecialEffectDesc_s* desc);
void AudioSpecialEffectUseSpeaker_c__GetChannelMapData(AudioSpecialEffect_c* self, AudioChannelMapEntry_s* map);
AudioSpecialEffect_c* AudioSpecialEffectUseSpeaker_c__scalar_deleting_dtor(AudioSpecialEffect_c* self, uint32_t flags);
const AudioSpecialEffectFuncs_s* AudioSpecialEffectUseSpeakerFuncs();

// audiocuemarker.cpp: the markers.
void AudioCueMarker_c__Update(AudioCueMarker_c* self);
void AudioCueMarker_c__dtor(AudioCueMarker_c* self);
AudioCueMarker_c* AudioCueMarker_c__scalar_deleting_dtor(AudioCueMarker_c* self, uint32_t flags);
AudioCueMarker_c* AudioCueMarker_c__AudioCueMarker_c(AudioCueMarker_c* self, uint32_t ticks, uint32_t frame, uint32_t value, const msstd::msString_s* name);

// ---------------------------------------------------------------------------------------------------------------------
// The mixer's side (not stage 1 functions)

// One of fwaudio's XAudio effects on a mixer bus. The mixer hands a bus effect blocks of any length, each frame's
// channels together; XAudio handed its effects frames of kEffectFrameLength samples, each channel's samples together.
// The adapter gathers the mixer's samples into such a frame and, once it is full, runs the effect's own Process on it
// and gives the processed frame back over the next blocks: the effect hears exactly what it heard on XAudio, one frame
// (5.3 ms at 48 kHz) later. Channels past kEffectMaxChannels pass through untouched. Parameter calls go to the effect's
// GetParam and SetParam, which take the mixer's lock themselves. The effect is released (its vtable's Release) when the
// adapter goes; its memory is the bus allocator's.
class AudioEffectAdapter final : public platform::audio::ParamBusEffect {
 public:
  explicit AudioEffectAdapter(AudioEffect_s* effect);
  ~AudioEffectAdapter() override;

  AudioEffectAdapter(const AudioEffectAdapter&) = delete;
  AudioEffectAdapter& operator=(const AudioEffectAdapter&) = delete;

  void Process(float* samples, uint32_t frames, uint32_t channels) override;
  int32_t GetParam(uint8_t index, platform::audio::EffectParam* value) override;
  int32_t SetParam(uint8_t index, const platform::audio::EffectParam& value) override;

  AudioEffect_s* Effect() const { return effect_; }

 private:
  void Restart(uint32_t channels);

  AudioEffect_s* effect_;
  uint32_t channels_ = 0;
  uint32_t filled_ = 0;              // samples of each channel gathered into input_
  std::vector<float> input_;         // the frame being gathered, each channel's samples together
  std::vector<float> output_;        // the last processed frame, given back as input_ fills
};

// The effect types fwaudio registers with the mixer: each makes its effect (CreateOverdriveEffect and the others) in the
// bus's allocator and wraps it in an AudioEffectAdapter. These are what AudioDSPEffect_c's create field and the static
// effect table hold natively, where the guest held the Create functions themselves.
int32_t CreateOverdriveBusEffect(const void* init, platform::audio::EffectAllocator* allocator, std::shared_ptr<platform::audio::BusEffect>* effect);
int32_t CreateStateVariableFilterBusEffect(const void* init, platform::audio::EffectAllocator* allocator, std::shared_ptr<platform::audio::BusEffect>* effect);
int32_t CreatePeakMeterBusEffect(const void* init, platform::audio::EffectAllocator* allocator, std::shared_ptr<platform::audio::BusEffect>* effect);

// dsp_presets.cpp: the reverb presets of the XEX: their settings and names (type 0 to 38).
const AudioReverbSettings_s* AudioReverbPresetSettings();
const char* AudioReverbPresetName(uint32_t type);

}  // namespace detip::native::fwaudio
