#pragma once

// dsp_types, native: fwaudio's DSP group (stage 1 lib/fwaudio/audiodspeffects.cpp, audiooverdrivefilter.cpp,
// audiostatevariablefilter.cpp, audiopeakmetereffect.cpp, audiospecialeffect.cpp, audiospecialeffectlinepass.cpp,
// audiospecialeffectusespeaker.cpp and audiocuemarker.cpp).
//
// * The XAudio effects fwaudio brings: the overdrive, the state variable filter (the clusters' occlusion low pass) and
//   the peak meter (the mastering voice's, for the debug meters). Each is an IXAudioEffect: a vtable of AddRef, Release,
//   GetInfo, GetParam, SetParam, GetContext and Process (and Initialize for the meter), its parameters as floats, and
//   a Process that works on XAudio's frames of 256 samples a channel. Natively they run on the mixer's buses through
//   AudioEffectAdapter (dsp.h).
// * The DSP manager of a workspace: its two effects (AudioDSPEffect_c, the low pass and the overdrive, each registered
//   with the mixer and holding its parameters' ranges), the effect chains voices are created with, its reverb submix
//   voices (each owned by one listener at a time) and the 39 reverb settings they choose from.
// * The speaker special effects a submix voice may carry (a sound passing along a line, a sound from one speaker), and
//   the markers a cue reached.

#include <cstdint>

#include "core/native_ptr.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/listener_types.h"

namespace detip::native::fwaudio {

struct AudioSubmixVoiceReverb_c;

// ---------------------------------------------------------------------------------------------------------------------
// The XAudio effects

// GetInfo's answer (XAUDIOFXINFO): the effect's inputs and its flags.
struct AudioEffectInfo_s {
  uint8_t inputs;
  uint8_t pad_01;
  uint16_t flags;  // +0x02
};

// An effect's init, the entry of an effect chain (XAUDIOFXINIT, 8): the effect type's id and the context the effect
// keeps (its owner).
struct AudioEffectInit_s {
  uint8_t id;
  uint8_t pad_01[3];
  Ptr<const void> context;  // +0x04
};

// The peak meter's init (16): the measured channels and the frames its ring buffers hold.
struct AudioPeakMeterInit_s {
  AudioEffectInit_s base;
  uint32_t channels;  // +0x08
  uint32_t frames;    // +0x0C
};

// An effect chain as a voice is created with it (XAUDIOVOICEFXCHAIN, 8): the effects' inits.
struct AudioEffectChain_s {
  uint8_t count;
  uint8_t pad_01[3];
  Ptr<Ptr<const AudioEffectInit_s>> inits;  // +0x04
};

struct AudioEffect_s;
struct CPeakMeterEffect;

// The functions of an effect's vtable (0x8209C828 the overdrive's, 0x8209C7C4 the filter's, 0x8209C77C the meter's).
using AudioEffectAddRefFunc = uint32_t (*)(AudioEffect_s* self);
using AudioEffectReleaseFunc = uint32_t (*)(AudioEffect_s* self);
using AudioEffectGetInfoFunc = int32_t (*)(AudioEffect_s* self, AudioEffectInfo_s* info);
using AudioEffectGetParamFunc = int32_t (*)(AudioEffect_s* self, uint8_t index, platform::audio::EffectParam* value);
using AudioEffectSetParamFunc = int32_t (*)(AudioEffect_s* self, uint8_t index, const platform::audio::EffectParam* value);
using AudioEffectGetContextFunc = int32_t (*)(AudioEffect_s* self, const void** context);
using AudioEffectProcessFunc = int32_t (*)(AudioEffect_s* self, const platform::audio::EffectFrame* frame);
using AudioEffectInitializeFunc = int32_t (*)(AudioEffect_s* self, const AudioPeakMeterInit_s* init, platform::audio::EffectAllocator* allocator);

struct AudioEffectFuncs_s {
  Fn<AudioEffectAddRefFunc> addRef;
  Fn<AudioEffectReleaseFunc> release;
  Fn<AudioEffectGetInfoFunc> getInfo;
  Fn<AudioEffectGetParamFunc> getParam;
  Fn<AudioEffectSetParamFunc> setParam;
  Fn<AudioEffectGetContextFunc> getContext;
  Fn<AudioEffectProcessFunc> process;
  Fn<AudioEffectInitializeFunc> initialize;  // the peak meter's only
};

// What every XAudio effect starts with.
struct AudioEffect_s {
  Ptr<const AudioEffectFuncs_s> vtable;
};

// fwaudio's own effects' head (the overdrive's and the filter's): the context they were made with, and their
// references.
struct AudioFwEffect_s : AudioEffect_s {
  Ptr<const void> owner;  // +0x04
  uint32_t refCount;      // +0x08
};

// The overdrive's eight parameters: the four levels in decibels, then the amplitudes they stand for.
enum AudioOverdriveParam : uint32_t {
  kOverdriveInputDb,
  kOverdriveOutputDb,
  kOverdriveLowerDb,
  kOverdriveUpperDb,
  kOverdriveInputGain,
  kOverdriveOutputGain,
  kOverdriveLowerThreshold,
  kOverdriveUpperThreshold,
  kOverdriveParamCount,
};

// AudioOverdriveFilter_c (56).
struct AudioOverdriveFilter_c : AudioFwEffect_s {
  float params[kOverdriveParamCount];  // +0x0C
  float level;                         // +0x2C: the last sample's level, scratch
  float range;                         // +0x30: the upper threshold less the lower
  float ratio;                         // +0x34: the upper threshold over the lower
};

// The state variable filter's channels of state.
inline constexpr uint32_t kFilterChannels = 6;

// AudioStateVariableFilter_c (84).
struct AudioStateVariableFilter_c : AudioFwEffect_s {
  float cutoff;                  // +0x0C: parameter 0, Hz
  float resonance;               // +0x10: parameter 1, Q
  int32_t type;                  // +0x14: parameter 2: -1 low pass, 0 band pass, 1 high pass
  uint8_t reset;                 // +0x18: set, each frame starts from a silent state
  uint8_t pad_19[3];
  float damping;                 // +0x1C: 1 / Q
  float low[kFilterChannels];    // +0x20
  float band[kFilterChannels];   // +0x38
  float coefficient;             // +0x50: 2 sin(pi cutoff / 48000)
};

// CPeakMeterEffect (48): per channel, each frame's level (RMS), peak and clip count in three ring buffers of
// init.frames frames.
struct CPeakMeterEffect : AudioEffect_s {
  uint32_t refCount;                               // +0x04
  AudioPeakMeterInit_s init;                       // +0x08
  uint32_t frame;                                  // +0x18: frames processed
  Ptr<float> clips;                                // +0x1C
  Ptr<float> peaks;                                // +0x20
  Ptr<float> levels;                               // +0x24
  uint8_t unknown_28;
  uint8_t filled;                                  // +0x29
  uint8_t pad_2A[2];
  Ptr<platform::audio::EffectAllocator> allocator;  // +0x2C
};

// The levels the peak meter's parameter 0 fills (the block its buffer points at): per channel the average clip count
// a sample, the highest peak and the highest level over the ring buffers.
struct AudioPeakMeterLevels_s {
  uint8_t filled;
  uint8_t pad_01[3];
  uint32_t frame;                          // +0x04
  float clips[platform::audio::kEffectMaxChannels];   // +0x08
  float peaks[platform::audio::kEffectMaxChannels];   // +0x20
  float levels[platform::audio::kEffectMaxChannels];  // +0x38
};

// The status E_FAIL fwaudio's effects answer an unknown parameter or a value out of range with.
inline constexpr int32_t kEffectFail = platform::audio::kEffectFailed;

// One entry of an effect type table (XAUDIOFXTABLEENTRY, 12): its id, and how one effect is sized and made.
struct AudioEffectTableEntry_s {
  uint8_t id;
  uint8_t pad_01[3];
  Fn<platform::audio::EffectSizeFunc> size;      // +0x04
  Fn<platform::audio::EffectCreateFunc> create;  // +0x08
};

// The ids of the library's static effect table: XAudio's four, then fwaudio's three.
inline constexpr uint8_t kReverbEffectId = 3;
inline constexpr uint8_t kOverdriveEffectId = 4;
inline constexpr uint8_t kStateVariableFilterEffectId = 5;
inline constexpr uint8_t kPeakMeterEffectId = 6;
inline constexpr uint32_t kStaticEffectCount = 7;

// ---------------------------------------------------------------------------------------------------------------------
// The DSP manager

struct AudioDSPEffect_c;

// AudioDSPEffectParam_c (20): a parameter's range and default. One class, so its vtable (0x82097DFC, the scalar
// deleting destructor only) is a direct call natively.
struct AudioDSPEffectParam_c {
  Ptr<const void> vtable;
  float min;           // +0x04
  float max;           // +0x08
  float fallback;      // +0x0C: the default
  uint8_t initialised;  // +0x10
  uint8_t pad_11[3];
};

using AudioDSPEffectParamVector_s = msstd::msVector_s<Ptr<AudioDSPEffectParam_c>, FwAllocator>;

// The functions of an AudioDSPEffect_c's vtable (0x82098724; the low pass's at 0x82098730 has its own UpdateParam and
// destructor).
using AudioDSPEffectUpdateParamFunc = void (*)(AudioDSPEffect_c* self, platform::audio::BusId voice, int32_t index, float value);
using AudioDSPEffectUpdateParamDefaultFunc = void (*)(AudioDSPEffect_c* self, platform::audio::BusId voice, int32_t index);
using AudioDSPEffectDeletingDtorFunc = AudioDSPEffect_c* (*)(AudioDSPEffect_c* self, uint32_t flags);

struct AudioDSPEffectFuncs_s {
  Fn<AudioDSPEffectUpdateParamFunc> updateParam;
  Fn<AudioDSPEffectUpdateParamDefaultFunc> updateParamDefault;
  Fn<AudioDSPEffectDeletingDtorFunc> deletingDtor;
};

// AudioDSPEffect_c (24): one of the manager's effects, at place `index` in the chains of the voices that have it, its
// type registered with the mixer under xaudioId. size and create are what it registered (the guest's QuerySize and
// Create functions; natively the adapters of dsp.h that wrap the effect for the mixer).
struct AudioDSPEffect_c {
  Ptr<const AudioDSPEffectFuncs_s> vtable;
  uint32_t index;                                 // +0x04
  Ptr<AudioDSPEffectParamVector_s> params;        // +0x08
  uint8_t registered;                             // +0x0C
  uint8_t xaudioId;                               // +0x0D
  uint8_t pad_0E[2];
  Fn<platform::audio::EffectSizeFunc> size;       // +0x10
  Fn<platform::audio::EffectCreateFunc> create;   // +0x14
};

// AudioDSPEffectLPF_c (24): the occlusion low pass, the state variable filter driven by an occlusion level.
struct AudioDSPEffectLPF_c : AudioDSPEffect_c {};

// An effect chain the manager made (20): its id, the inits of its effects, the pointers to them, and the chain voices
// are created with (which points at those pointers).
struct AudioDSPChain_s {
  int32_t id;
  Ptr<AudioEffectInit_s> inits;              // +0x04
  Ptr<Ptr<const AudioEffectInit_s>> initPointers;  // +0x08
  AudioEffectChain_s chain;                  // +0x0C
};

// XAudio's reverb settings (XAUDIOFXREVERB_PARAMETERS, 48): twelve I3DL2 style parameters, 0, 1, 5 and 7 integers (the
// reflections and reverb delays, the rear delay and the position), the rest floats.
struct AudioReverbSettings_s {
  uint32_t words[12];
};

inline constexpr uint32_t kReverbTypes = 39;

using AudioDSPEffectVector_s = msstd::msVector_s<Ptr<AudioDSPEffect_c>, FwAllocator>;
using AudioDSPChainVector_s = msstd::msVector_s<Ptr<AudioDSPChain_s>, FwAllocator>;
using AudioReverbVoiceVector_s = msstd::msVector_s<Ptr<AudioSubmixVoiceReverb_c>, FwAllocator>;

// AudioDSPManager_c (2048): a workspace's DSP manager. Its vtable (0x82098394: ResetReverbParams, RefreshReverbVoices,
// CreateDSPChain, SetReverbParameters, GetReverbParameters, RefreshReverbVoicesWithType, the deleting destructor) is
// direct calls natively.
struct AudioDSPManager_c {
  Ptr<const void> vtable;
  Ptr<AudioSystem_c> system;                         // +0x04
  Ptr<AudioWorkspace_c> workspace;                   // +0x08: what the reverb voices are made with
  int32_t chainCount;                                // +0x0C: the id the next chain gets
  AudioDSPEffectVector_s effects;                    // +0x10
  AudioDSPChainVector_s chains;                      // +0x20
  AudioReverbVoiceVector_s reverbs;                  // +0x30
  int32_t reverbCount;                               // +0x40: the reverb voices Init makes
  Ptr<const AudioReverbSettings_s> reverbSettings;   // +0x44: the 39 settings in use
  AudioReverbSettings_s reverbCopy[kReverbTypes];    // +0x48: the game's own, once it sets them
  uint8_t unknown_798[80];
  uint8_t unknown_7E8[24];
};

// ---------------------------------------------------------------------------------------------------------------------
// The speaker special effects

// The description a special effect is made from (five words of the cue's special effect record): its kind (0 and 1 a
// line pass, 3 use a speaker), the line pass's entry angle in degrees and duration in seconds, and the speaker to use
// (0 for one at random).
struct AudioSpecialEffectDesc_s {
  int32_t kind;
  int32_t angle;        // +0x04
  uint32_t unknown_08;
  float duration;       // +0x0C
  uint32_t speaker;     // +0x10
};

// A line pass's speaker record: a speaker and its start, end and current volume.
struct AudioSpecialEffectRecord_s {
  int32_t speaker;
  float start;    // +0x04
  float end;      // +0x08
  float current;  // +0x0C
};

// One entry of a channel map (XAUDIOCHANNELMAPENTRY, 8): an input channel, an output channel and the volume between
// them.
struct AudioChannelMapEntry_s {
  uint8_t input;
  uint8_t output;
  uint8_t pad_02[2];
  float volume;  // +0x04
};

inline constexpr uint32_t kChannelMapEntries = 6;
inline constexpr uint32_t kSpeakerAngleCount = 6;  // five speakers, then 360 closing the circle

struct AudioSpecialEffect_c;

// The functions of a special effect's vtable (0x8209D774 the base's, whose first three are pure; 0x8209D598 the line
// pass's; 0x8209D75C the use speaker's).
using AudioSpecialEffectPrepareFunc = void (*)(AudioSpecialEffect_c* self);
using AudioSpecialEffectUpdateFunc = void (*)(AudioSpecialEffect_c* self, AudioChannelMapEntry_s* map);
using AudioSpecialEffectGetChannelMapFunc = void (*)(AudioSpecialEffect_c* self, AudioChannelMapEntry_s* map);
using AudioSpecialEffectDeletingDtorFunc = AudioSpecialEffect_c* (*)(AudioSpecialEffect_c* self, uint32_t flags);

struct AudioSpecialEffectFuncs_s {
  Fn<AudioSpecialEffectPrepareFunc> prepareChannelMapData;
  Fn<AudioSpecialEffectUpdateFunc> update;
  Fn<AudioSpecialEffectGetChannelMapFunc> getChannelMapData;
  Fn<AudioSpecialEffectDeletingDtorFunc> deletingDtor;
};

// AudioSpecialEffect_c (124): the base of the speaker effects. The four records are the line pass's.
struct AudioSpecialEffect_c {
  Ptr<const AudioSpecialEffectFuncs_s> vtable;
  Ptr<AudioSystem_c> system;                         // +0x04
  AudioSpecialEffectDesc_s desc;                     // +0x08
  float elapsed;                                     // +0x1C: seconds since the effect started
  uint8_t started;                                   // +0x20
  uint8_t finished;                                  // +0x21
  uint8_t pad_22[2];
  AudioSpecialEffectRecord_s records[4];             // +0x24: the entry speakers fading out, the exit ones fading in
  float speakerAngles[kSpeakerAngleCount];           // +0x64: the speaker layout's angles in degrees, then 360
};

// AudioSpecialEffectLinePass_c (124).
struct AudioSpecialEffectLinePass_c : AudioSpecialEffect_c {};

// AudioSpecialEffectUseSpeaker_c (128).
struct AudioSpecialEffectUseSpeaker_c : AudioSpecialEffect_c {
  int32_t xactSpeaker;  // +0x7C: the channel the sound plays from
};

// ---------------------------------------------------------------------------------------------------------------------
// Cue markers

// AudioCueMarker_c (48): a marker a cue reached, kept until the game reads it. One class, so its vtable (0x8209D0A8,
// the scalar deleting destructor) is a direct call natively.
struct AudioCueMarker_c {
  Ptr<const void> vtable;
  uint32_t ticks;           // +0x04: the tick count when it was hit
  uint32_t frame;           // +0x08: the frame it was hit on
  int32_t framesLeft;       // +0x0C
  uint32_t value;           // +0x10: the marker's value
  msstd::msString_s name;   // +0x14: the cue's name
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(AudioEffectInfo_s) == 4 && sizeof(AudioEffectInit_s) == 8 && sizeof(AudioPeakMeterInit_s) == 16 && sizeof(AudioEffectChain_s) == 8);
static_assert(sizeof(AudioFwEffect_s) == 12 && sizeof(AudioOverdriveFilter_c) == 56 && sizeof(AudioStateVariableFilter_c) == 84 && sizeof(CPeakMeterEffect) == 48);
static_assert(sizeof(AudioPeakMeterLevels_s) == 80 && sizeof(AudioEffectTableEntry_s) == 12);
static_assert(sizeof(AudioDSPEffectParam_c) == 20 && sizeof(AudioDSPEffect_c) == 24 && sizeof(AudioDSPEffectLPF_c) == 24 && sizeof(AudioDSPChain_s) == 20);
static_assert(sizeof(AudioReverbSettings_s) == 48 && sizeof(AudioDSPManager_c) == 2048);
static_assert(sizeof(AudioSpecialEffectDesc_s) == 20 && sizeof(AudioChannelMapEntry_s) == 8 && sizeof(AudioSpecialEffect_c) == 124);
static_assert(sizeof(AudioSpecialEffectLinePass_c) == 124 && sizeof(AudioSpecialEffectUseSpeaker_c) == 128 && sizeof(AudioCueMarker_c) == 48);
#endif

}  // namespace detip::native::fwaudio
