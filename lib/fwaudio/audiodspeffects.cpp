// audiodspeffects, native (stage 1 lib/fwaudio/audiodspeffects.cpp): the DSP manager of a workspace and its effects.
// The manager owns two effects (the occlusion low pass on the state variable filter, and the overdrive), each
// registered with the mixer and holding its parameters with their ranges; the effect chains voices are created with;
// the reverb submix voices (each owned by one listener at a time); and the 39 reverb settings they choose from. Also
// here: the library's static effect table and the mastering voice's and reverb voices' effect chains.
//
// XAudio's effect calls are the mixer's (dsp_pending.h): XAudioRegisterEffects and XAudioUnregisterEffects are
// RegisterEffectType and UnregisterEffectType, XAudioVoice_Get/SetEffectState and Get/SetEffectParam the bus effect
// calls. The debug library's checked reads past a vector's end (which trap, then read on) read nothing natively: the
// element is taken as null.
//
// The twelve dynamic initializers of this file's overdrive limits are in fwaudio_overdrive_limits.cpp.

#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/listener.h"

namespace detip::native::fwaudio {

namespace {

constexpr int32_t kDefaultReverbVoices = 4;
constexpr uint32_t kNoChain = 0xFFFFFFFFu;  // CreateDSPChain's answer when it made none
constexpr uint32_t kEffectParamSlots = 5;
constexpr uint32_t kMaxPointers = 0x3FFFFFFF;  // a vector of words' max_size

// The effects' parameter ranges (floats at 0x82097550 to 0x820975AC). The low pass: frequency 0 to 16000 (5000),
// resonance 0.01 to 10 (1), gain -1 to 1 (-1). The overdrive, in decibels: input gain -96 to 6 (-20), output gain -96
// to 6 (6), lower threshold -95.9 to 0 (-24), upper threshold -96 to 0 (0).
constexpr float kRangeLpfFrequencyMax = 16000.0f;    // 0x82097550
constexpr float kRangeLpfResonanceMax = 10.0f;       // 0x8209755C
constexpr float kRangeLpfGain = -1.0f;               // 0x8209756C
constexpr float kRangeGainMax = 6.0f;                // 0x82097574
constexpr float kRangeInputGainDefault = -20.0f;     // 0x82097578
constexpr float kRangeLowerThresholdMin = -95.9f;    // 0x82097588 (bits 0xC2BFCCCD)
constexpr float kRangeLowerThresholdDefault = -24.0f;  // 0x82097590
constexpr float kRangeLpfResonanceMin = 0.01f;       // 0x820975A0
constexpr float kRangeLpfFrequencyDefault = 5000.0f;  // 0x820975A8
constexpr float kRangeGainMin = -96.0f;              // 0x820975AC

// The low pass's frequency curve: the occlusion level at 0x82B9CD68 and the frequency at 0x82B9CD80, six points each,
// linearly interpolated.
constexpr uint32_t kLpfPoints = 6;
constexpr float kLpfControl[kLpfPoints] = {0.01f, 0.08f, 0.17f, 0.28f, 0.5f, 1.0f};
constexpr float kLpfFrequency[kLpfPoints] = {5000.0f, 4000.0f, 3000.0f, 2000.0f, 1000.0f, 200.0f};
constexpr float kLpfMinControl = 0.01f;     // 0x820975A0
constexpr float kLpfMinFrequency = 200.0f;  // 0x820975A4
constexpr float kLpfMaxFrequency = 5000.0f;  // 0x820975A8

// The mastering voice's chain: the peak meter on six channels with a ring of 24 frames (its init at 0x82097D64).
constexpr uint32_t kMeterChannels = 6;
constexpr uint32_t kMeterFrames = 24;

constexpr uint32_t kReverbInfoSize = 1024;

constexpr const char* kInvalidReverbName = "INVALID REVERB PARAM";                                                                             // 0x820973B0
constexpr const char* kNullEffectText = "AudioDSPManager_c::UpdateEffect - Effect pointer is NULL.";                                          // 0x82098094
constexpr const char* kWorkspaceNotFoundText = "AudioDSPManager_c::GetManager : workspace with ID %d not found!";                              // 0x82097D80
constexpr const char* kInvalidReverbText = "AudioDSPManager_c::GetReverbName - Invalid reverb ID value";                                       // 0x82097DC0
constexpr const char* kIsEnabledText = "AudioDSPEffect_c::IsEnabled - XAudio GetEffectState call failed. (0x%08x) %x";                         // 0x82097E00
constexpr const char* kSetEnabledText = "AudioDSPEffect_c::SetEnabled - XAudio SetEffectState call failed.";                                   // 0x82097E50
constexpr const char* kGetParamText = "AudioDSPEffectParam_c::Update - XAudio GetEffectParam call failed. (0x%08x) %d, %d, %.2f - %x";          // 0x82097E98
constexpr const char* kNullVoiceText = "AudioDSPEffectParam_c::Update - The submix voice pointer is NULL.";                                     // 0x82097EF8
constexpr const char* kUninitialisedText = "AudioDSPEffectParam_c::Update - Trying to update an uninitialised parameter.";                      // 0x82097F40
constexpr const char* kDefaultGetParamText = "AudioDSPEffectParam_c::UpdateDefault - XAudio GetEffectParam call failed. (0x%08x) %d, %d - %x";  // 0x82097F90
constexpr const char* kDefaultNullVoiceText = "AudioDSPEffectParam_c::UpdateDefault - The submix voice pointer is NULL.";                       // 0x82097FF0
constexpr const char* kDefaultUninitialisedText = "AudioDSPEffectParam_c::UpdateDefault - Trying to update an uninitialised parameter.";        // 0x82098040
constexpr const char* kUpdateParamIndexText = "AudioDSPEffect_c::UpdateParam - Effect parameter index is out of bounds.";                      // 0x820980D0
constexpr const char* kUpdateParamNullText = "AudioDSPEffect_c::UpdateParam - Retrieved NULL pointer from the effect parameters vector.";      // 0x82098120
constexpr const char* kDefaultParamIndexText = "AudioDSPEffect_c::UpdateParamDefault - Effect parameter index is out of bounds.";              // 0x82098180
constexpr const char* kDefaultParamNullText = "AudioDSPEffect_c::UpdateParamDefault - Retrieved NULL pointer from the effect parameters vector.";  // 0x820981D0
constexpr const char* kChainNotFoundText = "AudioDSPManager_c::GetEffectChain - Could not find the DSP chain with the given ID.";               // 0x82098238
constexpr const char* kChainNullText = "AudioDSPManager_c::GetEffectChain - Retrieved NULL pointer for chain info structure.";                  // 0x82098290
constexpr const char* kOwnedNullText = "AudioDSPManager_c::GetOwnedReverbVoice - Retrieved NULL pointer from the reverb voices vector.";        // 0x820982E8
constexpr const char* kNoReverbVoiceText = "AudioDSPManager_c::UpdateReverbVoice - Error: Reverb voice pointer is NULL.";                       // 0x82098348
constexpr const char* kUpdateNullText = "AudioDSPManager_c::Update - Retrieved NULL pointer from the reverb voices vector.";                    // 0x820983B0
constexpr const char* kNoFreeVoiceText = "AudioDSPManager_c::GetReverbVoicePtrEx - Could not find a free or compatible reverb voice.";          // 0x82098408
constexpr const char* kExNullText = "AudioDSPManager_c::GetReverbVoicePtrEx - Retrieved NULL pointer from the reverb voices vector.";           // 0x82098468
constexpr const char* kRefreshTypeNullText = "AudioDSPManager_c::RefreshReverbVoicesWithType - Retrieved NULL pointer from the reverb voices vector.";  // 0x820984C8
constexpr const char* kRefreshNullText = "AudioDSPManager_c::RefreshReverbVoices - Retrieved NULL pointer from the reverb voices vector.";       // 0x82098530
constexpr const char* kAssignNotFoundText = "AudioDSPManager_c::AssignReverbVoiceToOwner - Error: Could not find a reverb voice that was not owned.";  // 0x82098590
constexpr const char* kAssignNullText = "AudioDSPManager_c::AssignReverbVoiceToOwner - Error: Retrieved NULL pointer from the reverb voices vector.";  // 0x820985F8
constexpr const char* kRemoveNullText = "AudioDSPManager_c::RemoveOwner - Error: Retrieved NULL pointer from the reverb voices vector.";         // 0x82098668
constexpr const char* kInitFailedText = "AudioDSPManager_c::Init - Error creating the reverb submix voice.";                                     // 0x82098740
constexpr const char* kChainInvalidText = "AudioDSPManager_c::CreateDSPChain - Invalid pointer from the effect vector";                          // 0x82098788
constexpr const char* kReverbHeaderText = "Reverb details:\n";                                                                                  // 0x82098710
constexpr const char* kReverbLineFormat = "%s (%d) - %f\n";                                                                                     // 0x82098700
constexpr const char* kSimpleText = "Simple";                                                                                                   // 0x820986F8
constexpr const char* kComplexText = "Complex";                                                                                                 // 0x820986F0
constexpr const char* kReverbSummaryFormat = "Reverb model: %s\nActive reverbs: %d\n";                                                          // 0x820986C8
constexpr const char* kStringFormat = "%s";                                                                                                     // 0x8212E204

bool ValidReverbType(int32_t type) {
  return type >= 0 && type < static_cast<int32_t>(kReverbTypes);
}

// AudioSystemError on the manager's audio system, or on the instance, for a message without arguments.
void SystemError(AudioDSPManager_c* self, uint32_t level, const char* text) {
  AudioSystem_c__AudioSystemError(self->system, level, text);
}

void InstanceError(uint32_t level, const char* text) {
  AudioSystem_c__AudioSystemError(AudioSystem_c__Instance(), level, text);
}

// The element at index of a vector of pointers (operator[]), null past its end.
template <typename Vector>
auto ElementAt(const Vector* vector, uint32_t index) -> decltype(vector->first.get()->get()) {
  if (index >= msstd::vector::Size(vector)) {
    msstd::IteratorTrap();
    return nullptr;
  }
  return vector->first[index];
}

// The parameter of an effect by index, or the error the UpdateParam functions report for a bad index or a null one.
AudioDSPEffectParam_c* EffectParam(AudioDSPEffect_c* self, int32_t index, const char* indexText, const char* nullText) {
  if (index >= 0 && index < static_cast<int32_t>(msstd::vector::Size(self->params.get()))) {
    if (AudioDSPEffectParam_c* param = self->params->first[index]) {
      return param;
    }
    InstanceError(kWarningLevel, nullText);
    return nullptr;
  }
  InstanceError(kWarningLevel, indexText);
  return nullptr;
}

// A number set on the voice's effect, then read back into param (the guest's check that it took). The read's status.
int32_t SetAndCheckParam(platform::audio::BusId voice, uint32_t effect, uint32_t index, float number) {
  platform::audio::EffectParam param;
  param.bytes = 0;
  param.number = number;
  platform::audio::SetBusEffectParam(voice, static_cast<uint8_t>(effect), static_cast<uint8_t>(index), param);
  return platform::audio::GetBusEffectParam(voice, static_cast<uint8_t>(effect), static_cast<uint8_t>(index), &param);
}

// The library's effect chains (built on first use, in the arena): the inits they point at and the chains.
struct StaticChains_s {
  AudioPeakMeterInit_s meterInit;            // 0x82097D64
  AudioEffectInit_s reverbInit;              // 0x82097D54
  Ptr<const AudioEffectInit_s> masterInits[1];  // 0x82B9CE54
  Ptr<const AudioEffectInit_s> reverbInits[1];  // 0x82B9CE50
  AudioEffectChain_s master;                 // 0x82097D74
  AudioEffectChain_s reverb;                 // 0x82097D5C
};

const StaticChains_s* StaticChains() {
  static const StaticChains_s* const chains = [] {
    StaticChains_s* made = New<StaticChains_s>();
    made->meterInit.base.id = kPeakMeterEffectId;
    made->meterInit.channels = kMeterChannels;
    made->meterInit.frames = kMeterFrames;
    made->reverbInit.id = kReverbEffectId;
    made->masterInits[0] = &made->meterInit.base;
    made->reverbInits[0] = &made->reverbInit;
    made->master.count = 1;
    made->master.inits = made->masterInits;
    made->reverb.count = 1;
    made->reverb.inits = made->reverbInits;
    return made;
  }();
  return chains;
}

}  // namespace

// std::vector<int>::_Tidy(vector): the storage freed and the vector emptied.
void std__vector_int___Tidy(AudioDSPEffectIdVector_s* vector) {
  msstd::vector::Tidy(vector);
}
DETIP_NATIVE(sub_82A59CE8, std__vector_int___Tidy);

// AudioDSPManager_c::GetManager(id): the DSP manager of workspace id, or of workspace 0 (with a warning) when there is
// none.
AudioDSPManager_c* AudioDSPManager_c__GetManager(uint32_t id) {
  AudioWorkspace_c* workspace = AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c__Instance(), id);
  if (workspace == nullptr) {
    AudioSystem_c__AudioSystemError(AudioSystem_c__Instance(), kWarningLevel, kWorkspaceNotFoundText, id);
    workspace = AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c__Instance(), 0);
  }
  return workspace->dsp;
}
DETIP_NATIVE(sub_82A5C198, AudioDSPManager_c__GetManager);

// AudioDSPManager_c::GetStaticEffectTable(table, count): the seven effect types the library starts the mixer with
// (0x82097D00): the mixer's own four, then the overdrive, the state variable filter and the peak meter.
void AudioDSPManager_c__GetStaticEffectTable(const AudioEffectTableEntry_s** table, uint32_t* count) {
  static const AudioEffectTableEntry_s* const entries = [] {
    AudioEffectTableEntry_s* made = NewArray<AudioEffectTableEntry_s>(kStaticEffectCount);
    const platform::audio::BuiltinEffect builtins[] = {platform::audio::BuiltinEffect::kSource, platform::audio::BuiltinEffect::kRouter, platform::audio::BuiltinEffect::kOutput, platform::audio::BuiltinEffect::kReverb};
    for (uint8_t id = 0; id <= kReverbEffectId; ++id) {
      const platform::audio::EffectType type = platform::audio::BuiltinEffectType(builtins[id]);
      made[id] = {id, {}, type.size, type.create};
    }
    made[kOverdriveEffectId] = {kOverdriveEffectId, {}, QuerySizeOverdriveEffect, CreateOverdriveBusEffect};
    made[kStateVariableFilterEffectId] = {kStateVariableFilterEffectId, {}, QuerySizeStateVariableFilterEffect, CreateStateVariableFilterBusEffect};
    made[kPeakMeterEffectId] = {kPeakMeterEffectId, {}, QuerySizePeakMeterEffect, CreatePeakMeterBusEffect};
    return made;
  }();
  *table = entries;
  *count = kStaticEffectCount;
}
DETIP_NATIVE(sub_82A5C208, AudioDSPManager_c__GetStaticEffectTable);

// AudioDSPManager_c::GetMasteringVoiceChain(): the mastering voice's effect chain, the peak meter.
const AudioEffectChain_s* AudioDSPManager_c__GetMasteringVoiceChain() {
  return &StaticChains()->master;
}
DETIP_NATIVE(sub_82A5C220, AudioDSPManager_c__GetMasteringVoiceChain);

// AudioDSPManager_c::GetReverbChain(): the reverb voices' effect chain, the mixer's reverb.
const AudioEffectChain_s* AudioDSPManager_c__GetReverbChain() {
  return &StaticChains()->reverb;
}
DETIP_NATIVE(sub_82A5C230, AudioDSPManager_c__GetReverbChain);

// AudioDSPManager_c::GetReverbSettings(self, type): the settings of a reverb type (the first type's for a bad one).
const AudioReverbSettings_s* AudioDSPManager_c__GetReverbSettings(AudioDSPManager_c* self, int32_t type) {
  if (ValidReverbType(type)) {
    return self->reverbSettings + type;
  }
  return self->reverbSettings;
}
DETIP_NATIVE(sub_82A5C240, AudioDSPManager_c__GetReverbSettings);

// AudioDSPManager_c::GetReverbName(self, type): the reverb type's name; a warning and "INVALID REVERB PARAM" for a bad
// one.
const char* AudioDSPManager_c__GetReverbName(AudioDSPManager_c* self, int32_t type) {
  if (ValidReverbType(type)) {
    return AudioReverbPresetName(static_cast<uint32_t>(type));
  }
  SystemError(self, kWarningLevel, kInvalidReverbText);
  return kInvalidReverbName;
}
DETIP_NATIVE(sub_82A5C278, AudioDSPManager_c__GetReverbName);

// AudioDSPManager_c::SetReverbParameters(self, settings): the game's 39 settings copied in and used from now on.
void AudioDSPManager_c__SetReverbParameters(AudioDSPManager_c* self, const AudioReverbSettings_s* settings) {
  if (settings == nullptr) {
    return;
  }
  for (uint32_t type = 0; type < kReverbTypes; ++type) {
    std::memcpy(&self->reverbCopy[type], &settings[type], sizeof(AudioReverbSettings_s));
  }
  self->reverbSettings = self->reverbCopy;
}
DETIP_NATIVE(sub_82A5C2D8, AudioDSPManager_c__SetReverbParameters);

// AudioDSPManager_c::GetReverbParameters(self, settings): the settings in use copied out.
void AudioDSPManager_c__GetReverbParameters(AudioDSPManager_c* self, AudioReverbSettings_s* settings) {
  if (settings == nullptr) {
    return;
  }
  for (uint32_t type = 0; type < kReverbTypes; ++type) {
    std::memcpy(&settings[type], self->reverbSettings + type, sizeof(AudioReverbSettings_s));
  }
}
DETIP_NATIVE(sub_82A5C330, AudioDSPManager_c__GetReverbParameters);

// AudioDSPManager_c::ResetReverbParams(self): back to the library's settings.
void AudioDSPManager_c__ResetReverbParams(AudioDSPManager_c* self) {
  self->reverbSettings = AudioReverbPresetSettings();
}
DETIP_NATIVE(sub_82A5C378, AudioDSPManager_c__ResetReverbParams);

// AudioDSPEffect_c::SetRegistered(self, registered): the effect's type registered with the mixer (which gives it its
// id) or unregistered.
void AudioDSPEffect_c__SetRegistered(AudioDSPEffect_c* self, bool registered) {
  const uint8_t wanted = registered ? 1 : 0;
  if (self->registered == wanted) {
    return;
  }
  if (wanted != 0) {
    platform::audio::EffectType type;
    type.size = self->size;
    type.create = self->create;
    self->xaudioId = platform::audio::RegisterEffectType(type);
  } else {
    platform::audio::UnregisterEffectType(self->xaudioId);
  }
  self->registered = wanted;
}
DETIP_NATIVE(sub_82A5C388, AudioDSPEffect_c__SetRegistered);

// AudioDSPEffectLPF_c::CalculateFreqLPF(self, value): the filter frequency of an occlusion level on the curve, 200 past
// its last point.
float AudioDSPEffectLPF_c__CalculateFreqLPF(AudioDSPEffect_c* self, float value) {
  (void)self;
  for (uint32_t point = 1; point < kLpfPoints; ++point) {
    const float control = kLpfControl[point];
    if (value < control) {
      const float previous = kLpfControl[point - 1];
      const float along = value - previous;
      const float span = control - previous;
      const float low = kLpfFrequency[point - 1];
      const float rise = kLpfFrequency[point] - low;
      return low + along / span * rise;
    }
  }
  return kLpfMinFrequency;
}
DETIP_NATIVE(sub_82A5C440, AudioDSPEffectLPF_c__CalculateFreqLPF);

// AudioDSPEffect_c::UpdateParamDefaultAll(self, voice): every parameter at its default, through the vtable.
void AudioDSPEffect_c__UpdateParamDefaultAll(AudioDSPEffect_c* self, platform::audio::BusId voice) {
  for (int32_t index = 0; index < static_cast<int32_t>(msstd::vector::Size(self->params.get())); ++index) {
    self->vtable->updateParamDefault(self, voice, index);
  }
}
DETIP_NATIVE(sub_82A5C4B8, AudioDSPEffect_c__UpdateParamDefaultAll);

// AudioDSPEffect_c::IsEnabled(self, voice): whether the effect runs on the voice (false, with a warning, when the
// mixer cannot say).
bool AudioDSPEffect_c__IsEnabled(AudioDSPEffect_c* self, platform::audio::BusId voice) {
  bool state = false;
  const int32_t result = platform::audio::GetBusEffectEnabled(voice, static_cast<uint8_t>(self->index), &state);
  if (result < 0) {
    AudioSystem_c__AudioSystemError(AudioSystem_c__Instance(), kWarningLevel, kIsEnabledText, voice.index, result);
    return false;
  }
  return state;
}
DETIP_NATIVE(sub_82A5C528, AudioDSPEffect_c__IsEnabled);

// AudioDSPEffect_c::SetEnabled(self, voice, enabled): the effect switched on or off on the voice.
void AudioDSPEffect_c__SetEnabled(AudioDSPEffect_c* self, platform::audio::BusId voice, bool enabled) {
  if (platform::audio::SetBusEffectEnabled(voice, static_cast<uint8_t>(self->index), enabled) < 0) {
    InstanceError(kWarningLevel, kSetEnabledText);
  }
}
DETIP_NATIVE(sub_82A5C5A0, AudioDSPEffect_c__SetEnabled);

// AudioDSPEffectParam_c's scalar deleting destructor(self, flags): freed when flags bit 0 is set. Returns self.
AudioDSPEffectParam_c* AudioDSPEffectParam_c__scalar_deleting_dtor(AudioDSPEffectParam_c* self, uint32_t flags) {
  self->vtable = nullptr;
  if ((flags & 1) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A5C608, AudioDSPEffectParam_c__scalar_deleting_dtor);

// AudioDSPEffectParam_c::Update(self, voice, effect, index, value): the value clamped to the parameter's range and set
// on the voice's effect, then read back to check it took (a warning when the read fails).
void AudioDSPEffectParam_c__Update(AudioDSPEffectParam_c* self, platform::audio::BusId voice, uint32_t effect, uint32_t index, float value) {
  if (self->initialised == 0) {
    InstanceError(kWarningLevel, kUninitialisedText);
    return;
  }
  if (!voice) {
    InstanceError(kWarningLevel, kNullVoiceText);
    return;
  }
  if (value < self->min) {
    value = self->min;
  } else if (value > self->max) {
    value = self->max;
  }
  const int32_t result = SetAndCheckParam(voice, effect, index, value);
  if (result < 0) {
    AudioSystem_c__AudioSystemError(AudioSystem_c__Instance(), kWarningLevel, kGetParamText, voice.index, effect, index, static_cast<double>(value), result);
  }
}
DETIP_NATIVE(sub_82A5C650, AudioDSPEffectParam_c__Update);

// AudioDSPEffectParam_c::UpdateDefault(self, voice, effect, index): the parameter's default set and checked.
void AudioDSPEffectParam_c__UpdateDefault(AudioDSPEffectParam_c* self, platform::audio::BusId voice, uint32_t effect, uint32_t index) {
  if (self->initialised == 0) {
    InstanceError(kWarningLevel, kDefaultUninitialisedText);
    return;
  }
  if (!voice) {
    InstanceError(kWarningLevel, kDefaultNullVoiceText);
    return;
  }
  const int32_t result = SetAndCheckParam(voice, effect, index, self->fallback);
  if (result < 0) {
    AudioSystem_c__AudioSystemError(AudioSystem_c__Instance(), kWarningLevel, kDefaultGetParamText, voice.index, effect, index, result);
  }
}
DETIP_NATIVE(sub_82A5C758, AudioDSPEffectParam_c__UpdateDefault);

// AudioDSPManager_c::UpdateEffect(self, effect, index, unused, voice, useDefault, value): one parameter of one of the
// manager's effects set on a voice, through the effect's vtable, or all of them at their defaults. (The unused argument
// is dropped natively.)
void AudioDSPManager_c__UpdateEffect(AudioDSPManager_c* self, uint32_t effect, int32_t index, platform::audio::BusId voice, bool useDefault, float value) {
  AudioDSPEffect_c* object = ElementAt(&self->effects, effect);
  if (object == nullptr) {
    SystemError(self, kWarningLevel, kNullEffectText);
    return;
  }
  if (useDefault) {
    AudioDSPEffect_c__UpdateParamDefaultAll(object, voice);
    return;
  }
  object->vtable->updateParam(object, voice, index, value);
}
DETIP_NATIVE(sub_82A5C830, AudioDSPManager_c__UpdateEffect);

// AudioDSPEffect_c::UpdateParam(self, voice, index, value): the parameter of the index set on the voice.
void AudioDSPEffect_c__UpdateParam(AudioDSPEffect_c* self, platform::audio::BusId voice, int32_t index, float value) {
  if (AudioDSPEffectParam_c* param = EffectParam(self, index, kUpdateParamIndexText, kUpdateParamNullText)) {
    AudioDSPEffectParam_c__Update(param, voice, self->index, static_cast<uint32_t>(index), value);
  }
}
DETIP_NATIVE(sub_82A5C8A0, AudioDSPEffect_c__UpdateParam);

// AudioDSPEffect_c::UpdateParamDefault(self, voice, index): the parameter of the index set to its default on the voice.
void AudioDSPEffect_c__UpdateParamDefault(AudioDSPEffect_c* self, platform::audio::BusId voice, int32_t index) {
  if (AudioDSPEffectParam_c* param = EffectParam(self, index, kDefaultParamIndexText, kDefaultParamNullText)) {
    AudioDSPEffectParam_c__UpdateDefault(param, voice, self->index, static_cast<uint32_t>(index));
  }
}
DETIP_NATIVE(sub_82A5C960, AudioDSPEffect_c__UpdateParamDefault);

// AudioDSPEffectLPF_c::UpdateParam(self, voice, index, value): parameter 0 is the occlusion level, 0.01 to 1. Below that
// the filter is switched off; otherwise it is switched on and the level turned into a frequency of 200 to 5000. Other
// parameters go through as they are.
void AudioDSPEffectLPF_c__UpdateParam(AudioDSPEffect_c* self, platform::audio::BusId voice, int32_t index, float value) {
  if (index == 0) {
    if (value < kLpfMinControl) {
      value = 0.0f;
    } else if (value > 1.0f) {
      value = 1.0f;
    }
    bool on = false;
    const bool enabled = AudioDSPEffect_c__IsEnabled(self, voice);
    if (value != 0.0f) {
      if (!enabled) {
        AudioDSPEffect_c__SetEnabled(self, voice, true);
      }
      on = true;
    } else if (enabled) {
      AudioDSPEffect_c__SetEnabled(self, voice, false);
    }
    if (on) {
      value = AudioDSPEffectLPF_c__CalculateFreqLPF(self, value);
      if (value < kLpfMinFrequency) {
        value = kLpfMinFrequency;
      } else if (value > kLpfMaxFrequency) {
        value = kLpfMaxFrequency;
      }
    }
  }
  AudioDSPEffect_c__UpdateParam(self, voice, index, value);
}
DETIP_NATIVE(sub_82A5CA20, AudioDSPEffectLPF_c__UpdateParam);

// AudioDSPManager_c::GetEffectChain(self, id): the effect chain voices are created with, or null for id -1 or an
// unknown one (with a warning). The chain is looked for at its index first, then over all of them.
const AudioEffectChain_s* AudioDSPManager_c__GetEffectChain(AudioDSPManager_c* self, int32_t id) {
  if (id == -1) {
    return nullptr;
  }
  AudioDSPChain_s* indexed = ElementAt(&self->chains, static_cast<uint32_t>(id));
  if (indexed != nullptr && indexed->id == id) {
    return &indexed->chain;
  }
  const AudioEffectChain_s* found = nullptr;
  for (Ptr<AudioDSPChain_s>* it = self->chains.first; it != self->chains.last.get(); ++it) {
    AudioDSPChain_s* chain = *it;
    if (chain == nullptr) {
      SystemError(self, kErrorLevel, kChainNullText);
      continue;
    }
    if (chain->id == id) {
      found = &chain->chain;
      break;
    }
  }
  if (found == nullptr) {
    SystemError(self, kWarningLevel, kChainNotFoundText);
  }
  return found;
}
DETIP_NATIVE(sub_82A5CB28, AudioDSPManager_c__GetEffectChain);

// AudioDSPManager_c::GetOwnedReverbVoice(self, owner): the reverb voice owner holds, or null.
AudioSubmixVoiceReverb_c* AudioDSPManager_c__GetOwnedReverbVoice(AudioDSPManager_c* self, int32_t owner) {
  for (Ptr<AudioSubmixVoiceReverb_c>* it = self->reverbs.first; it != self->reverbs.last.get(); ++it) {
    AudioSubmixVoiceReverb_c* voice = *it;
    if (voice == nullptr) {
      SystemError(self, kWarningLevel, kOwnedNullText);
      continue;
    }
    if (AudioSubmixVoiceReverb_c__IsOwned(voice) && AudioSubmixVoiceReverb_c__Owner(voice) == owner) {
      return voice;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82A5CC50, AudioDSPManager_c__GetOwnedReverbVoice);

// AudioDSPManager_c::GetReverbVoicePtr(self, owner): GetOwnedReverbVoice.
AudioSubmixVoiceReverb_c* AudioDSPManager_c__GetReverbVoicePtr(AudioDSPManager_c* self, int32_t owner) {
  return AudioDSPManager_c__GetOwnedReverbVoice(self, owner);
}
DETIP_NATIVE(sub_82A5CD30, AudioDSPManager_c__GetReverbVoicePtr);

// AudioDSPManager_c::UpdateReverbVoice(self, owner, type, wetDryMix): the owner's reverb voice set to a reverb type and
// mix (a warning when it holds none).
void AudioDSPManager_c__UpdateReverbVoice(AudioDSPManager_c* self, int32_t owner, uint32_t type, float wetDryMix) {
  AudioSubmixVoiceReverb_c* voice = AudioDSPManager_c__GetOwnedReverbVoice(self, owner);
  if (voice == nullptr) {
    SystemError(self, kWarningLevel, kNoReverbVoiceText);
    return;
  }
  AudioSubmixVoiceReverb_c__SetReverbType(voice, type);
  AudioSubmixVoiceReverb_c__SetWetDryMix(voice, wetDryMix);
}
DETIP_NATIVE(sub_82A5CD38, AudioDSPManager_c__UpdateReverbVoice);

// AudioDSPManager_c::Update(self): every reverb voice updated.
void AudioDSPManager_c__Update(AudioDSPManager_c* self) {
  for (Ptr<AudioSubmixVoiceReverb_c>* it = self->reverbs.first; it != self->reverbs.last.get(); ++it) {
    if (AudioSubmixVoiceReverb_c* voice = *it) {
      AudioSubmixVoiceReverb_c__Update(voice);
    } else {
      SystemError(self, kWarningLevel, kUpdateNullText);
    }
  }
}
DETIP_NATIVE(sub_82A5D0A0, AudioDSPManager_c__Update);

// AudioDSPManager_c::GetReverbVoicePtrEx(self, type): a reverb voice of that type, else the first one nothing uses,
// switched to the type. Null (with a warning) when there is neither.
AudioSubmixVoiceReverb_c* AudioDSPManager_c__GetReverbVoicePtrEx(AudioDSPManager_c* self, int32_t type) {
  AudioSubmixVoiceReverb_c* unused = nullptr;
  for (Ptr<AudioSubmixVoiceReverb_c>* it = self->reverbs.first; it != self->reverbs.last.get(); ++it) {
    AudioSubmixVoiceReverb_c* voice = *it;
    if (voice == nullptr) {
      SystemError(self, kWarningLevel, kExNullText);
      continue;
    }
    if (static_cast<int32_t>(AudioSubmixVoiceReverb_c__GetReverbType(voice)) == type) {
      return voice;
    }
    if (unused == nullptr && AudioSubmixVoiceReverb_c__RefCount(voice) == 0) {
      unused = voice;
    }
  }
  if (unused == nullptr) {
    SystemError(self, kWarningLevel, kNoFreeVoiceText);
    return nullptr;
  }
  AudioSubmixVoiceReverb_c__SetReverbType(unused, static_cast<uint32_t>(type));
  return unused;
}
DETIP_NATIVE(sub_82A5D158, AudioDSPManager_c__GetReverbVoicePtrEx);

// AudioDSPManager_c::RefreshReverbVoicesWithType(self, type): the voices of a type send their settings again.
void AudioDSPManager_c__RefreshReverbVoicesWithType(AudioDSPManager_c* self, int32_t type) {
  for (Ptr<AudioSubmixVoiceReverb_c>* it = self->reverbs.first; it != self->reverbs.last.get(); ++it) {
    AudioSubmixVoiceReverb_c* voice = *it;
    if (voice == nullptr) {
      SystemError(self, kWarningLevel, kRefreshTypeNullText);
    } else if (static_cast<int32_t>(AudioSubmixVoiceReverb_c__GetReverbType(voice)) == type) {
      AudioSubmixVoiceReverb_c__Refresh(voice);
    }
  }
}
DETIP_NATIVE(sub_82A5D288, AudioDSPManager_c__RefreshReverbVoicesWithType);

// AudioDSPManager_c::RefreshReverbVoices(self): every reverb voice sends its settings again.
void AudioDSPManager_c__RefreshReverbVoices(AudioDSPManager_c* self) {
  for (Ptr<AudioSubmixVoiceReverb_c>* it = self->reverbs.first; it != self->reverbs.last.get(); ++it) {
    if (AudioSubmixVoiceReverb_c* voice = *it) {
      AudioSubmixVoiceReverb_c__Refresh(voice);
    } else {
      SystemError(self, kWarningLevel, kRefreshNullText);
    }
  }
}
DETIP_NATIVE(sub_82A5D358, AudioDSPManager_c__RefreshReverbVoices);

// AudioDSPManager_c::AssignReverbVoiceToOwner(self, owner): the first unowned reverb voice given to owner, unless it
// already holds one (a warning when none is free).
void AudioDSPManager_c__AssignReverbVoiceToOwner(AudioDSPManager_c* self, int32_t owner) {
  AudioSubmixVoiceReverb_c* free = nullptr;
  for (Ptr<AudioSubmixVoiceReverb_c>* it = self->reverbs.first; it != self->reverbs.last.get(); ++it) {
    AudioSubmixVoiceReverb_c* voice = *it;
    if (voice == nullptr) {
      SystemError(self, kWarningLevel, kAssignNullText);
      continue;
    }
    if (!AudioSubmixVoiceReverb_c__IsOwned(voice)) {
      if (free == nullptr) {
        free = voice;
      }
      continue;
    }
    if (AudioSubmixVoiceReverb_c__Owner(voice) == owner) {
      return;
    }
  }
  if (free == nullptr) {
    SystemError(self, kWarningLevel, kAssignNotFoundText);
    return;
  }
  AudioSubmixVoiceReverb_c__SetOwner(free, owner, true);
}
DETIP_NATIVE(sub_82A5D408, AudioDSPManager_c__AssignReverbVoiceToOwner);

// AudioDSPManager_c::RemoveOwner(self, owner): every reverb voice owner holds given back.
void AudioDSPManager_c__RemoveOwner(AudioDSPManager_c* self, int32_t owner) {
  for (Ptr<AudioSubmixVoiceReverb_c>* it = self->reverbs.first; it != self->reverbs.last.get(); ++it) {
    AudioSubmixVoiceReverb_c* voice = *it;
    if (voice == nullptr) {
      SystemError(self, kWarningLevel, kRemoveNullText);
    } else if (AudioSubmixVoiceReverb_c__IsOwned(voice) && AudioSubmixVoiceReverb_c__Owner(voice) == owner) {
      AudioSubmixVoiceReverb_c__SetOwner(voice, -1, false);
    }
  }
}
DETIP_NATIVE(sub_82A5D520, AudioDSPManager_c__RemoveOwner);

// AudioDSPManager_c's vector deleting destructor(self, flags): freed when flags bit 0 is set. Returns self.
AudioDSPManager_c* AudioDSPManager_c__vector_deleting_dtor(AudioDSPManager_c* self, uint32_t flags) {
  AudioDSPManager_c__dtor(self);
  if ((flags & 1) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A5D8B8, AudioDSPManager_c__vector_deleting_dtor);

// AudioDSPEffect_c's vector deleting destructor(self, flags): freed when flags bit 0 is set. Returns self.
AudioDSPEffect_c* AudioDSPEffect_c__vector_deleting_dtor(AudioDSPEffect_c* self, uint32_t flags) {
  AudioDSPEffect_c__dtor(self);
  if ((flags & 1) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A5DA28, AudioDSPEffect_c__vector_deleting_dtor);

// AudioDSPEffectLPF_c's vector deleting destructor(self, flags): freed when flags bit 0 is set. Returns self.
AudioDSPEffect_c* AudioDSPEffectLPF_c__vector_deleting_dtor(AudioDSPEffect_c* self, uint32_t flags) {
  self->vtable = AudioDSPEffectLPFFuncs();
  AudioDSPEffect_c__dtor(self);
  if ((flags & 1) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A5DA78, AudioDSPEffectLPF_c__vector_deleting_dtor);

// AudioDSPEffect_c::AudioDSPEffect_c(self, index, size, create): an effect at place index of its voices' chains, with
// room for five parameters, its type registered with the mixer. Retail reserves through the parameter vector even when
// it could not be allocated (after the out of memory report); natively that reserve is skipped. Returns self.
AudioDSPEffect_c* AudioDSPEffect_c__AudioDSPEffect_c(AudioDSPEffect_c* self, uint32_t index, platform::audio::EffectSizeFunc size, platform::audio::EffectCreateFunc create) {
  self->index = index;
  self->size = size;
  self->create = create;
  self->params = nullptr;
  self->vtable = AudioDSPEffectFuncs();
  self->registered = 0;
  self->xaudioId = 0;
  AudioDSPEffectParamVector_s* params = static_cast<AudioDSPEffectParamVector_s*>(Allocate(sizeof(AudioDSPEffectParamVector_s)));
  if (params != nullptr) {
    params->first = nullptr;
    params->last = nullptr;
    params->end = nullptr;
  }
  self->params = params;
  if (params == nullptr) {
    AudioSystem_c__OutOfMemory(AudioSystem_c__Instance(), 0);
  } else {
    msstd::vector::Reserve(params, kEffectParamSlots, kMaxPointers);
  }
  AudioDSPEffect_c__SetRegistered(self, true);
  return self;
}
DETIP_NATIVE(sub_82A5DAD0, AudioDSPEffect_c__AudioDSPEffect_c);

// AudioDSPEffect_c::AddParameter(self, min, max, default): one more parameter with its range and default.
void AudioDSPEffect_c__AddParameter(AudioDSPEffect_c* self, float min, float max, float fallback) {
  AudioDSPEffectParam_c* param = static_cast<AudioDSPEffectParam_c*>(Allocate(sizeof(AudioDSPEffectParam_c)));
  if (param != nullptr) {
    param->initialised = 0;
    param->vtable = nullptr;
    param->min = 0.0f;
    param->max = 0.0f;
    param->fallback = 0.0f;
  }
  if (param == nullptr) {
    AudioSystem_c__OutOfMemory(AudioSystem_c__Instance(), 0);
    return;
  }
  param->min = min;
  param->max = max;
  param->fallback = fallback;
  param->initialised = 1;
  msstd::vector::PushBack(self->params.get(), Ptr<AudioDSPEffectParam_c>(param), kMaxPointers);
}
DETIP_NATIVE(sub_82A5DB88, AudioDSPEffect_c__AddParameter);

// AudioDSPManager_c::AudioDSPManager_c(self, workspace): the two effects (the low pass with its three parameters, the
// overdrive with its four) and four reverb voices to come, on the library's reverb settings. Returns self.
AudioDSPManager_c* AudioDSPManager_c__AudioDSPManager_c(AudioDSPManager_c* self, AudioWorkspace_c* workspace) {
  self->vtable = nullptr;
  self->system = AudioSystem_c__Instance();
  self->workspace = workspace;
  self->chainCount = 0;
  self->effects.first = nullptr;
  self->effects.last = nullptr;
  self->effects.end = nullptr;
  self->chains.first = nullptr;
  self->chains.last = nullptr;
  self->chains.end = nullptr;
  self->reverbs.first = nullptr;
  self->reverbs.last = nullptr;
  self->reverbs.end = nullptr;
  self->reverbSettings = AudioReverbPresetSettings();
  self->reverbCount = kDefaultReverbVoices;
  std::memset(self->unknown_798, 0, sizeof(self->unknown_798));
  std::memset(self->unknown_7E8, 0, sizeof(self->unknown_7E8));

  AudioDSPEffect_c* lpf = static_cast<AudioDSPEffect_c*>(Allocate(sizeof(AudioDSPEffectLPF_c)));
  if (lpf != nullptr) {
    AudioDSPEffect_c__AudioDSPEffect_c(lpf, 0, QuerySizeStateVariableFilterEffect, CreateStateVariableFilterBusEffect);
    lpf->vtable = AudioDSPEffectLPFFuncs();
  }
  if (lpf != nullptr) {
    AudioDSPEffect_c__AddParameter(lpf, 0.0f, kRangeLpfFrequencyMax, kRangeLpfFrequencyDefault);
    AudioDSPEffect_c__AddParameter(lpf, kRangeLpfResonanceMin, kRangeLpfResonanceMax, 1.0f);
    AudioDSPEffect_c__AddParameter(lpf, kRangeLpfGain, 1.0f, kRangeLpfGain);
    msstd::vector::PushBack(&self->effects, Ptr<AudioDSPEffect_c>(lpf), kMaxPointers);
  } else {
    AudioSystem_c__OutOfMemory(self->system, 0);
  }

  AudioDSPEffect_c* overdrive = static_cast<AudioDSPEffect_c*>(Allocate(sizeof(AudioDSPEffect_c)));
  if (overdrive != nullptr) {
    overdrive = AudioDSPEffect_c__AudioDSPEffect_c(overdrive, 1, QuerySizeOverdriveEffect, CreateOverdriveBusEffect);
  }
  if (overdrive != nullptr) {
    AudioDSPEffect_c__AddParameter(overdrive, kRangeGainMin, kRangeGainMax, kRangeInputGainDefault);
    AudioDSPEffect_c__AddParameter(overdrive, kRangeGainMin, kRangeGainMax, kRangeGainMax);
    AudioDSPEffect_c__AddParameter(overdrive, kRangeLowerThresholdMin, 0.0f, kRangeLowerThresholdDefault);
    AudioDSPEffect_c__AddParameter(overdrive, kRangeGainMin, 0.0f, 0.0f);
    msstd::vector::PushBack(&self->effects, Ptr<AudioDSPEffect_c>(overdrive), kMaxPointers);
  } else {
    AudioSystem_c__OutOfMemory(self->system, 0);
  }
  return self;
}
DETIP_NATIVE(sub_82A5DC58, AudioDSPManager_c__AudioDSPManager_c);

// AudioDSPManager_c::Init(self, flags): the reverb voices made, each sending to the mastering voice (a null send), on
// reverb type 0; an error for a voice that could not be created.
void AudioDSPManager_c__Init(AudioDSPManager_c* self, uint32_t flags) {
  if (self->reverbCount <= 0) {
    return;
  }
  msstd::vector::Reserve(&self->reverbs, static_cast<uint32_t>(self->reverbCount), kMaxPointers);
  for (int32_t i = 0; i < self->reverbCount; ++i) {
    void* memory = AudioWavebank_c__operator_new(AudioSubmixVoiceReverb_c__Bytes());
    AudioSubmixVoiceReverb_c* voice = nullptr;
    if (memory != nullptr) {
      voice = AudioSubmixVoiceReverb_c__AudioSubmixVoiceReverb_c(static_cast<AudioSubmixVoiceReverb_c*>(memory), self->workspace);
    }
    if (voice == nullptr) {
      AudioSystem_c__OutOfMemory(self->system, 0);
      continue;
    }
    AudioSubmixVoicePtrVector_s sends{};
    msstd::vector::PushBack(&sends, Ptr<AudioSubmixVoice_c>(nullptr), kMaxPointers);
    if (!AudioSubmixVoiceReverb_c__Create(voice, &sends, flags)) {
      SystemError(self, kErrorLevel, kInitFailedText);
    }
    AudioSubmixVoiceReverb_c__SetReverbType(voice, 0);
    msstd::vector::PushBack(&self->reverbs, Ptr<AudioSubmixVoiceReverb_c>(voice), kMaxPointers);
    msstd::vector::Tidy(&sends);
  }
}
DETIP_NATIVE(sub_82A5DE48, AudioDSPManager_c__Init);

// AudioDSPManager_c::CreateDSPChain(self, effects): an effect chain of the manager's effects by index (each its
// registered type, no context), for voices to be created with. Its id, or 0xFFFFFFFF when the list is empty or the
// chain could not be allocated. An index with no effect is an error and left out.
uint32_t AudioDSPManager_c__CreateDSPChain(AudioDSPManager_c* self, const AudioDSPEffectIdVector_s* effects) {
  uint32_t id = kNoChain;
  if (!effects->first) {
    return id;
  }
  const uint32_t count = msstd::vector::Size(effects);
  if (count == 0) {
    return id;
  }
  AudioDSPChain_s* chain = static_cast<AudioDSPChain_s*>(Allocate(sizeof(AudioDSPChain_s)));
  if (chain == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return id;
  }
  id = static_cast<uint32_t>(self->chainCount);
  self->chainCount = static_cast<int32_t>(id + 1);
  chain->id = static_cast<int32_t>(id);
  chain->chain.count = static_cast<uint8_t>(count);
  chain->inits = NewArray<AudioEffectInit_s>(count);
  if (!chain->inits) {
    AudioSystem_c__OutOfMemory(self->system, 0);
  }
  chain->initPointers = NewArray<Ptr<const AudioEffectInit_s>>(count);
  if (!chain->initPointers) {
    AudioSystem_c__OutOfMemory(self->system, 0);
  }
  if (chain->inits && chain->initPointers) {
    uint32_t made = 0;
    for (const uint32_t* it = effects->first; it != effects->last.get(); ++it) {
      AudioDSPEffect_c* effect = ElementAt(&self->effects, *it);
      if (effect == nullptr) {
        SystemError(self, kErrorLevel, kChainInvalidText);
        continue;
      }
      AudioEffectInit_s* init = chain->inits + made;
      init->id = effect->xaudioId;
      init->context = nullptr;
      chain->initPointers[made] = init;
      ++made;
    }
    chain->chain.inits = chain->initPointers;
  }
  msstd::vector::PushBack(&self->chains, Ptr<AudioDSPChain_s>(chain), kMaxPointers);
  return id;
}
DETIP_NATIVE(sub_82A5DF68, AudioDSPManager_c__CreateDSPChain);

// AudioDSPManager_c::~AudioDSPManager_c(self): the reverb voices and the effects deleted, the effect chains freed (their
// init arrays, then the chain), each vector emptied from the front, then the three vectors freed.
void AudioDSPManager_c__dtor(AudioDSPManager_c* self) {
  self->vtable = nullptr;
  while (self->reverbs.first.get() != self->reverbs.last.get()) {
    if (AudioSubmixVoiceReverb_c* voice = self->reverbs.first[0]) {
      AudioSubmixVoiceReverb_c__vector_deleting_dtor(voice, 1);
    }
    msstd::vector::Erase(&self->reverbs, self->reverbs.first.get());
  }
  while (self->effects.first.get() != self->effects.last.get()) {
    if (AudioDSPEffect_c* effect = self->effects.first[0]) {
      effect->vtable->deletingDtor(effect, 1);
    }
    msstd::vector::Erase(&self->effects, self->effects.first.get());
  }
  while (self->chains.first.get() != self->chains.last.get()) {
    AudioDSPChain_s* chain = self->chains.first[0];
    DeleteArray(chain->inits.get());
    DeleteArray(chain->initPointers.get());
    Free(chain);
    msstd::vector::Erase(&self->chains, self->chains.first.get());
  }
  msstd::vector::Tidy(&self->reverbs);
  msstd::vector::Tidy(&self->chains);
  msstd::vector::Tidy(&self->effects);
  self->vtable = nullptr;
}
DETIP_NATIVE(sub_82A5CE18, AudioDSPManager_c__dtor);

// AudioDSPEffect_c::~AudioDSPEffect_c(self): every parameter deleted and erased, then the parameter vector freed.
void AudioDSPEffect_c__dtor(AudioDSPEffect_c* self) {
  self->vtable = AudioDSPEffectFuncs();
  AudioDSPEffectParamVector_s* params = self->params;
  if (params == nullptr) {
    return;
  }
  while (params->first.get() != params->last.get()) {
    if (AudioDSPEffectParam_c* param = params->first[0]) {
      AudioDSPEffectParam_c__scalar_deleting_dtor(param, 1);
    }
    msstd::vector::Erase(params, params->first.get());
  }
  msstd::vector::Tidy(params);
  Free(params);
  self->params = nullptr;
}
DETIP_NATIVE(sub_82A5D908, AudioDSPEffect_c__dtor);

// AudioDSPManager_c::DisplayDebugInfo(self, out, size): with the reverb info switch on, a line for each reverb voice in
// use (owned by a listener in the simple model, referenced in the complex one): its reverb's name, type and mix; then
// the model and the count, followed by the lines when there are any.
void AudioDSPManager_c__DisplayDebugInfo(AudioDSPManager_c* self, char* out, uint32_t size) {
  if (!AudioDebugShowReverbInfo()) {
    return;
  }
  char lines[kReverbInfoSize];
  std::snprintf(lines, kReverbInfoSize, kReverbHeaderText);
  const bool simple = self->system->simpleReverb != 0;
  int32_t active = 0;
  for (Ptr<AudioSubmixVoiceReverb_c>* it = self->reverbs.first; it != self->reverbs.last.get(); ++it) {
    AudioSubmixVoiceReverb_c* voice = *it;
    const bool inUse = voice != nullptr && (simple ? AudioSubmixVoiceReverb_c__IsOwned(voice) : AudioSubmixVoiceReverb_c__RefCount(voice) != 0);
    if (!inUse) {
      continue;
    }
    ++active;
    const uint32_t used = static_cast<uint32_t>(std::strlen(lines));
    const float mix = AudioSubmixVoiceReverb_c__GetWetDryMix(voice);
    const int32_t type = static_cast<int32_t>(AudioSubmixVoiceReverb_c__GetReverbType(voice));
    const char* name = AudioDSPManager_c__GetReverbName(self, static_cast<int32_t>(AudioSubmixVoiceReverb_c__GetReverbType(voice)));
    std::snprintf(lines + used, kReverbInfoSize - used, kReverbLineFormat, name, type, static_cast<double>(mix));
  }
  std::snprintf(out, size, kReverbSummaryFormat, simple ? kSimpleText : kComplexText, active);
  if (active != 0) {
    const uint32_t used = static_cast<uint32_t>(std::strlen(out));
    std::snprintf(out + used, size - used, kStringFormat, lines);
  }
}
DETIP_NATIVE(sub_82A5D608, AudioDSPManager_c__DisplayDebugInfo);

// AudioDSPEffect_c's vtable (0x82098724), built on first use.
const AudioDSPEffectFuncs_s* AudioDSPEffectFuncs() {
  static const AudioDSPEffectFuncs_s* const funcs = New<AudioDSPEffectFuncs_s>(AudioDSPEffectFuncs_s{AudioDSPEffect_c__UpdateParam, AudioDSPEffect_c__UpdateParamDefault, AudioDSPEffect_c__vector_deleting_dtor});
  return funcs;
}

// The DSP manager's size, for the workspace to allocate one (2048 bytes on the guest).
uint32_t AudioDSPManager_c__SizeOf() {
  return static_cast<uint32_t>(sizeof(AudioDSPManager_c));
}

// AudioDSPEffectLPF_c's vtable (0x82098730), built on first use.
const AudioDSPEffectFuncs_s* AudioDSPEffectLPFFuncs() {
  static const AudioDSPEffectFuncs_s* const funcs = New<AudioDSPEffectFuncs_s>(AudioDSPEffectFuncs_s{AudioDSPEffectLPF_c__UpdateParam, AudioDSPEffect_c__UpdateParamDefault, AudioDSPEffectLPF_c__vector_deleting_dtor});
  return funcs;
}

}  // namespace detip::native::fwaudio
