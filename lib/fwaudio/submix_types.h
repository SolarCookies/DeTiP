#pragma once

// submix_types, native: fwaudio's submix voices and clusters (stage 1 lib/fwaudio/audiosubmixvoice.cpp,
// audiosubmixvoice3d.cpp, audiosubmixvoicemulti.cpp, audiosubmixvoicereverb.cpp, audiosubmixvoicevolume.cpp,
// audiosubmixvoicemanager.cpp and audiocluster.cpp).
//
// A submix voice is one of XAudio's submix voices, natively a mixer bus (platform::audio): the sounds routed through it
// are mixed into it, it runs its effect chain, and sends to up to two other submix voices or to the mastering voice
// (the master bus) through channel maps. AudioSubmixVoice_c is the base; AudioSubmixVoice3d_c places a voice in 3D with
// X3DAudio and AudioCluster_c is a 3D voice for several nearby sources at once; AudioSubmixVoiceReverb_c carries the
// reverb effect, AudioSubmixVoiceVolume_c only scales, AudioSubmixVoiceMulti_c can pan its sound with a speaker effect.
// Each workspace's AudioSubmixVoiceManager_c keeps the clusters and the other voices in two std::maps by id.
//
// Channel maps (XAudio's XAUDIOCHANNELMAP) come in two kinds. A send is made with a map of entries from an input
// channel to an output channel at a volume (the master map for a send to the mastering voice, the voice map for a send
// to another submix voice). SetVoiceOutputVolume later changes those volumes with a volume map, whose entries carry in
// their first byte the index of the entry of the send's map they change.
//
// The voices are polymorphic: their vtable (AudioSubmixVoiceFuncs_s) keeps the guest's 22 slots as Fn, read from the
// XEX's vtables (0x8209CCD8 the base's, 0x8209D7E0 the 3D voice's, 0x8209CDC0 the cluster's, 0x8209C898 the reverb's,
// 0x8209CED0 the volume voice's, 0x8209D158 the multi voice's).
//
// The XAudio voice at +0x14 is natively the voice's bus, a platform::audio::BusId of 8 bytes where the guest had a 4
// byte pointer: in 32 bit mode every class is kBusIdGrowth bytes past its guest size, its fields from +0x18 on that
// much further along than the offsets noted (which are the guest's).

#include <cstdint>

#include "core/native_ptr.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/dsp_types.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/listener_types.h"
#include "lib/fwaudio/submix_pending.h"
#include "ml/ml_types.h"
#include "platform/platform_audio.h"

namespace detip::native::fwaudio {

struct AudioSubmixVoice_c;

// The bytes the bus id adds over the guest's voice pointer.
inline constexpr uint32_t kBusIdGrowth = static_cast<uint32_t>(sizeof(platform::audio::BusId)) - 4;

// A channel map (XAUDIOCHANNELMAP, 8): its entry count and the entries (AudioChannelMapEntry_s, dsp_types.h).
struct AudioChannelMap_s {
  uint8_t count;
  uint8_t pad_01[3];
  Ptr<AudioChannelMapEntry_s> entries;  // +0x04
};

// The most entries a voice's maps hold: six input channels to six speakers.
inline constexpr uint32_t kSubmixMapEntries = 36;
// The speakers a voice maps to (the master bus's 5.1).
inline constexpr uint32_t kSubmixSpeakers = 6;

// A volume map with its entries after it (296).
struct AudioSubmixVolumeMap_s {
  AudioChannelMap_s map;
  AudioChannelMapEntry_s entries[kSubmixMapEntries];  // +0x08
};

// One send's volumes for SetVoiceOutputVolume (XAUDIOVOICEOUTPUTVOLUMEENTRY, 8): the send's index and its volume map.
struct AudioOutputVolume_s {
  uint8_t output;
  uint8_t pad_01[3];
  Ptr<const AudioChannelMap_s> volumes;  // +0x04
};

// One speaker of a voice's speaker table (8): the input channel it plays (-1 none) and its volume.
struct AudioSubmixSpeaker_s {
  int32_t channel;
  float volume;  // +0x04
};

// The submix voices a voice sends to or a cue is connected to: std::vector<AudioSubmixVoice_c*>
// (AudioSubmixVoicePtrVector_s, dsp_pending.h). The ids a cue names are a std::vector<int>, whose code the linker
// folded with std::vector<AudioDSPEffectID>: AudioDSPEffectIdVector_s (listener_types.h), each id a word (-2 is
// 0xFFFFFFFE).

// The functions of a submix voice's vtable, by slot. A slot a class has no use for is a shared empty function (the
// guest's AudioSoundSourceMulti_c::Nothing, 0x82A68D18), one answering 0 (_matherr, 0x826AFB30) or pure (_purecall).
using AudioSubmixUpdate3dFunc = void (*)(AudioSubmixVoice_c* self, const ml::mlVec* position, const ml::mlVec* velocity, const ml::mlVec* front, const ml::mlVec* top, const cue::X3DCone* cone, float scaler);
using AudioSubmixVoidFunc = void (*)(AudioSubmixVoice_c* self);
using AudioSubmixGetFloatFunc = float (*)(const AudioSubmixVoice_c* self);
using AudioSubmixGetIntFunc = int32_t (*)(const AudioSubmixVoice_c* self);
using AudioSubmixGetUintFunc = uint32_t (*)(const AudioSubmixVoice_c* self);
using AudioSubmixGetBoolFunc = bool (*)(const AudioSubmixVoice_c* self);
using AudioSubmixCreateReverbFunc = bool (*)(AudioSubmixVoice_c* self, const AudioSubmixVoicePtrVector_s* sends, uint32_t flags);
using AudioSubmixCreateFunc = bool (*)(AudioSubmixVoice_c* self, const AudioSubmixVoicePtrVector_s* sends, int32_t channels, uint32_t flags, int32_t effectChain, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect);
using AudioSubmixSetUintFunc = void (*)(AudioSubmixVoice_c* self, uint32_t value);
using AudioSubmixSetIntFunc = void (*)(AudioSubmixVoice_c* self, int32_t value);
using AudioSubmixSetFloatFunc = void (*)(AudioSubmixVoice_c* self, float value);
using AudioSubmixDeletingDtorFunc = AudioSubmixVoice_c* (*)(AudioSubmixVoice_c* self, uint32_t flags);
using AudioSubmixCalcChannelVolumesFunc = void (*)(AudioSubmixVoice_c* self, const cue::X3DDspSettings* dsp);

struct AudioSubmixVoiceFuncs_s {
  Fn<AudioSubmixUpdate3dFunc> update3d;                          // +0x00: the 3D voice's Update
  Fn<AudioSubmixVoidFunc> update;                                // +0x04
  Fn<AudioSubmixGetFloatFunc> getWetDryMix;                      // +0x08
  Fn<AudioSubmixGetFloatFunc> getMaxDistance;                    // +0x0C
  Fn<AudioSubmixGetFloatFunc> getMultiChannelEmitterRadius;      // +0x10
  Fn<AudioSubmixGetIntFunc> getListenerId;                       // +0x14
  Fn<AudioSubmixVoidFunc> setChannelVolumes;                     // +0x18
  Fn<AudioSubmixVoidFunc> updateVolume;                          // +0x1C
  Fn<AudioSubmixGetUintFunc> getReverbType;                      // +0x20
  Fn<AudioSubmixGetBoolFunc> isReverb;                           // +0x24: a send to it takes the reverb volume map
  Fn<AudioSubmixCreateReverbFunc> createReverb;                  // +0x28: the reverb voice's Create
  Fn<AudioSubmixCreateFunc> create;                              // +0x2C: the other voices' Create
  Fn<AudioSubmixSetUintFunc> setReverbType;                      // +0x30
  Fn<AudioSubmixSetFloatFunc> setWetDryMix;                      // +0x34
  Fn<AudioSubmixSetFloatFunc> setMaxDistance;                    // +0x38
  Fn<AudioSubmixSetFloatFunc> setMultiChannelEmitterRadius;      // +0x3C
  Fn<AudioSubmixSetIntFunc> setListenerId;                       // +0x40
  Fn<AudioSubmixSetFloatFunc> setVolume;                         // +0x44
  Fn<AudioSubmixSetFloatFunc> setReverbVolume;                   // +0x48
  Fn<AudioSubmixDeletingDtorFunc> deletingDtor;                  // +0x4C
  Fn<AudioSubmixVoidFunc> createChannelMap;                      // +0x50
  Fn<AudioSubmixCalcChannelVolumesFunc> calcChannelVolumes;      // +0x54: the 3D voice's volumes from X3DAudio
};

// AudioSubmixVoice_c (1600 on the guest).
struct AudioSubmixVoice_c {
  Ptr<const AudioSubmixVoiceFuncs_s> vtable;
  Ptr<AudioSystem_c> system;                         // +0x04
  Ptr<AudioWorkspace_c> workspace;                   // +0x08: the workspace the voice was made for
  Ptr<AudioDSPManager_c> dsp;                        // +0x0C: the workspace's
  Ptr<AudioListenerManager_c> listeners;             // +0x10: the workspace's
  platform::audio::BusId voice;                      // +0x14: none until created
  AudioSubmixVoicePtrVector_s sends;                 // +0x18: the voices sent to, each referenced (null the master)
  AudioChannelMapEntry_s masterEntries[kSubmixMapEntries];  // +0x28
  AudioChannelMap_s masterMap;                       // +0x148: a send to the mastering voice is made with it
  AudioChannelMapEntry_s voiceEntries[kSubmixMapEntries];   // +0x150
  AudioChannelMap_s voiceMap;                        // +0x270: a send to another submix voice is made with it
  AudioSubmixVolumeMap_s toMaster;                   // +0x278: the volumes of a send to the mastering voice
  AudioSubmixVolumeMap_s toVoice;                    // +0x3A0: of a send to a voice that is not a reverb voice
  AudioSubmixVolumeMap_s toReverb;                   // +0x4C8: of a send to a reverb voice
  Ptr<const float> channelAzimuths;                  // +0x5F0: the speaker azimuths of the channel count (AudioSystem_c +0x9C on)
  int32_t listenerId;                                // +0x5F4: -1 none
  AudioSubmixSpeaker_s speakers[kSubmixSpeakers];    // +0x5F8: the speaker table PrepareChannelMapData fills
  Ptr<AudioSpecialEffect_c> effect;                  // +0x628: deleted with the voice
  int32_t channels;                                  // +0x62C
  int32_t refCount;                                  // +0x630: the sounds and voices routed through it
  uint8_t owned;                                     // +0x634: a reverb voice a listener owns
  uint8_t pad_635[3];
  int32_t owner;                                     // +0x638: the owning listener, -1 none
  float unknown_63C;                                 // +0x63C: 2, never read
};

// AudioSubmixVoice3d_c (1628 on the guest).
struct AudioSubmixVoice3d_c : AudioSubmixVoice_c {
  float maxDistance;     // +0x640: the furthest source distance, the emitter's curve distance scaler
  float emitterRadius;   // +0x644: the multichannel emitter radius
  float lpfDirect;       // +0x648: X3DAudio's last results, kept and never read
  float lpfReverb;       // +0x64C
  float reverbLevel;     // +0x650
  float reverbVolume;    // +0x654: 0 to 1, times the reverb level on the send to a reverb voice
  uint32_t reverbType;   // +0x658
};

// AudioCluster_c (1748 on the guest).
struct AudioCluster_c : AudioSubmixVoice3d_c {
  ml::mlVec centroid;          // +0x65C: the average of the sources' positions
  ml::mlVec sumPosition;       // +0x668
  int32_t soundCount;          // +0x674: the sources summed this frame
  int32_t lastSoundCount;      // +0x678: last frame's
  float distanceSqScaled;      // +0x67C: the squared distance to the listener times 0.0064 (the radius it gathers in)
  uint32_t workspaceId;        // +0x680: whose distance scalar it uses, kNoWorkspace for the system's
  float occlusionCountdown;    // +0x684: frames until the next occlusion query
  float occlusionLevel;        // +0x688
  uint8_t obstructed;          // +0x68C
  uint8_t pad_68D[3];
  ml::mlVec velocity;          // +0x690
  ml::mlVec front;             // +0x69C
  ml::mlVec top;               // +0x6A8
  cue::X3DCone cone;           // +0x6B4
};

// One reverb parameter as it moves to a new type: its value now and its step a frame.
struct AudioReverbStep_s {
  float value;
  float step;  // +0x04
};

inline constexpr uint32_t kReverbParamCount = 12;

// AudioSubmixVoiceReverb_c (1776 on the guest).
struct AudioSubmixVoiceReverb_c : AudioSubmixVoice_c {
  float wetDryMix;                                    // +0x640
  float sentWetDryMix;                                // +0x644
  uint32_t reverbType;                                // +0x648
  Ptr<const AudioReverbSettings_s> targetSettings;    // +0x64C: the type's settings the move goes to
  uint32_t previousType;                              // +0x650
  Ptr<const AudioReverbSettings_s> sourceSettings;    // +0x654: the settings the move starts from
  AudioReverbSettings_s params;                       // +0x658: the parameters as last sent
  AudioReverbStep_s steps[kReverbParamCount];         // +0x688
  int32_t stepsLeft;                                  // +0x6E8
  uint8_t changePending;                              // +0x6EC: a new type was set
  uint8_t changing;                                   // +0x6ED: a move is under way
  uint8_t pad_6EE[2];
};

// AudioSubmixVoiceVolume_c (1616 on the guest).
struct AudioSubmixVoiceVolume_c : AudioSubmixVoice_c {
  float volume;              // +0x640: 0 to 1
  float sentVolume;          // +0x644: as last sent, -1 before
  float reverbVolume;        // +0x648
  float sentReverbVolume;    // +0x64C
};

// AudioSubmixVoiceMulti_c (1600 on the guest): no fields of its own.
struct AudioSubmixVoiceMulti_c : AudioSubmixVoice_c {};

// The manager's maps: std::map<int, AudioCluster_c*> and std::map<int, AudioSubmixVoice_c*>.
using AudioClusterMap_s = msstd::msMap_s<int32_t, Ptr<AudioCluster_c>, FwAllocator>;
using AudioSubmixVoiceMap_s = msstd::msMap_s<int32_t, Ptr<AudioSubmixVoice_c>, FwAllocator>;

// The levels and the speaker percentages a cluster's voice is made with (PrepareChannelMapData's values and settings).
inline constexpr uint32_t kSubmixLevelCount = 8;
inline constexpr uint32_t kSubmixPercentCount = 5;

// AudioSubmixVoiceManager_c (108).
struct AudioSubmixVoiceManager_c {
  Ptr<AudioSystem_c> system;
  Ptr<AudioWorkspace_c> workspace;               // +0x04
  AudioClusterMap_s clusters;                    // +0x08
  AudioSubmixVoiceMap_s voices;                  // +0x14
  int32_t nextClusterId;                         // +0x20
  int32_t levels[kSubmixLevelCount];             // +0x24: all 0
  int32_t percents[kSubmixPercentCount];         // +0x44: all 100
  AudioSpecialEffectDesc_s effect;               // +0x58: none (kind -1)
};

// The id of no cluster, and the id that sends a cue to the mastering voice.
inline constexpr int32_t kNoCluster = -1;
inline constexpr int32_t kMasterVoiceId = -2;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(AudioChannelMap_s) == 8 && sizeof(AudioSubmixVolumeMap_s) == 296 && sizeof(AudioOutputVolume_s) == 8 && sizeof(AudioSubmixSpeaker_s) == 8);
static_assert(sizeof(AudioSubmixVoiceFuncs_s) == 88 && sizeof(AudioReverbStep_s) == 8);
static_assert(sizeof(AudioSubmixVoice_c) == 1600 + kBusIdGrowth && sizeof(AudioSubmixVoice3d_c) == 1628 + kBusIdGrowth && sizeof(AudioCluster_c) == 1748 + kBusIdGrowth);
static_assert(sizeof(AudioSubmixVoiceReverb_c) == 1776 + kBusIdGrowth && sizeof(AudioSubmixVoiceVolume_c) == 1616 + kBusIdGrowth && sizeof(AudioSubmixVoiceMulti_c) == 1600 + kBusIdGrowth);
static_assert(sizeof(AudioSubmixVoiceManager_c) == 108);
#endif

}  // namespace detip::native::fwaudio
