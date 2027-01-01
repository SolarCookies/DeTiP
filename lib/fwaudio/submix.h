#pragma once

// submix, native: fwaudio's submix voices and clusters (submix_types.h), the functions each marked with its guest symbol
// where it is defined, the vtables, and the helpers the voices share in place of XAudio's submix voice calls.
//
// Volumes are linear (0 to 1), distances game units, angles radians. Submix voice and cluster ids are the manager's
// (signed, one id space shared by its two maps), listener ids the game's (-1 none).

#include <cstdint>
#include <span>
#include <type_traits>

#include "core/native.h"
#include "lib/fwaudio/submix_types.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

// audiosubmixvoice.cpp: AudioSubmixVoice_c and its vector of voices.
msstd::msVectorIterator_s<AudioSubmixVoicePtrVector_s>* std__vector_AudioSubmixVoice_cPtr__erase_it_it(msstd::msVectorIterator_s<AudioSubmixVoicePtrVector_s>* result, AudioSubmixVoicePtrVector_s* self, msstd::msVectorIterator_s<AudioSubmixVoicePtrVector_s> first, msstd::msVectorIterator_s<AudioSubmixVoicePtrVector_s> last);
void std__vector_AudioSubmixVoice_cPtr__clear(AudioSubmixVoicePtrVector_s* self);
int32_t AudioSubmixVoice_c__SetChannelNum(AudioSubmixVoice_c* self, int32_t channels);
int32_t AudioSubmixVoice_c__AddRef(AudioSubmixVoice_c* self);
int32_t AudioSubmixVoice_c__Release(AudioSubmixVoice_c* self);
bool AudioSubmixVoice_c__CanBeDeleted(AudioSubmixVoice_c* self);
void AudioSubmixVoice_c__dtor(AudioSubmixVoice_c* self);
AudioSubmixVoice_c* AudioSubmixVoice_c__scalar_deleting_dtor(AudioSubmixVoice_c* self, uint32_t flags);
AudioSubmixVoice_c* AudioSubmixVoice_c__AudioSubmixVoice_c(AudioSubmixVoice_c* self, AudioWorkspace_c* workspace);
void AudioSubmixVoice_c__PrepareChannelMapData(AudioSubmixVoice_c* self, int32_t channels, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect);
const AudioSubmixVoiceFuncs_s* AudioSubmixVoiceFuncs();

// audiosubmixvoice3d.cpp: AudioSubmixVoice3d_c, and AudioListenerManager_c::GetListenerIDAtIndex the linker placed there.
AudioSubmixVoice3d_c* AudioSubmixVoice3d_c__AudioSubmixVoice3d_c(AudioSubmixVoice3d_c* self, AudioWorkspace_c* workspace);
void AudioSubmixVoice3d_c__dtor(AudioSubmixVoice3d_c* self);
void AudioSubmixVoice3d_c__CreateChannelMap(AudioSubmixVoice3d_c* self);
void AudioSubmixVoice3d_c__CalcChannelVolumes(AudioSubmixVoice3d_c* self, const cue::X3DDspSettings* dsp);
void AudioSubmixVoice3d_c__SetReverbVolume(AudioSubmixVoice3d_c* self, float volume);
AudioSubmixVoice3d_c* AudioSubmixVoice3d_c__scalar_deleting_dtor(AudioSubmixVoice3d_c* self, uint32_t flags);
int32_t AudioListenerManager_c__GetListenerIDAtIndex(AudioListenerManager_c* self, uint32_t index);
bool AudioSubmixVoice3d_c__Create(AudioSubmixVoice3d_c* self, const AudioSubmixVoicePtrVector_s* sends, int32_t channels, uint32_t flags, int32_t effectChain);
void AudioSubmixVoice3d_c__Update(AudioSubmixVoice3d_c* self, const ml::mlVec* position, const ml::mlVec* velocity, const ml::mlVec* front, const ml::mlVec* top, const cue::X3DCone* cone, float scaler);
const AudioSubmixVoiceFuncs_s* AudioSubmixVoice3dFuncs();

// audiocluster.cpp: AudioCluster_c, and the AudioSubmixVoice3d_c accessors the linker placed there.
AudioCluster_c* AudioCluster_c__AudioCluster_c(AudioCluster_c* self, AudioWorkspace_c* workspace);
void AudioSubmixVoice3d_c__SetMaxDistance(AudioSubmixVoice3d_c* self, float distance);
void AudioSubmixVoice3d_c__SetMultiChannelEmitterRadius(AudioSubmixVoice3d_c* self, float radius);
float AudioSubmixVoice3d_c__GetMultiChannelEmitterRadius(const AudioSubmixVoice3d_c* self);
void AudioSubmixVoice3d_c__SetReverbType(AudioSubmixVoice3d_c* self, uint32_t type);
uint32_t AudioSubmixVoice3d_c__GetReverbType(const AudioSubmixVoice3d_c* self);
float AudioSubmixVoice3d_c__GetWetDryMix(const AudioSubmixVoice3d_c* self);
void AudioCluster_c__AddToSumPosition(AudioCluster_c* self, const ml::mlVec* position);
void AudioCluster_c__CalcCentroid(AudioCluster_c* self);
AudioCluster_c* AudioCluster_c__vector_deleting_dtor(AudioCluster_c* self, uint32_t flags);
void AudioCluster_c__Update(AudioCluster_c* self);
const AudioSubmixVoiceFuncs_s* AudioClusterFuncs();

// audiosubmixvoicemulti.cpp: AudioSubmixVoiceMulti_c, and the AudioSubmixVoiceVolume_c accessors the linker placed
// there (they read the base's fields, so every class's vtable shares them).
int32_t AudioSubmixVoiceVolume_c__GetListenerID(const AudioSubmixVoice_c* self);
void AudioSubmixVoiceVolume_c__SetListenerID(AudioSubmixVoice_c* self, int32_t id);
float AudioSubmixVoiceVolume_c__GetWetDryMix(const AudioSubmixVoice_c* self);
AudioSubmixVoiceMulti_c* AudioSubmixVoiceMulti_c__AudioSubmixVoiceMulti_c(AudioSubmixVoiceMulti_c* self, AudioWorkspace_c* workspace);
void AudioSubmixVoiceMulti_c__CreateChannelMap(AudioSubmixVoiceMulti_c* self);
void AudioSubmixVoiceMulti_c__SetChannelVolumes(AudioSubmixVoiceMulti_c* self);
AudioSubmixVoiceMulti_c* AudioSubmixVoiceMulti_c__scalar_deleting_dtor(AudioSubmixVoiceMulti_c* self, uint32_t flags);
void AudioSubmixVoiceMulti_c__Update(AudioSubmixVoiceMulti_c* self);
bool AudioSubmixVoiceMulti_c__Create(AudioSubmixVoiceMulti_c* self, const AudioSubmixVoicePtrVector_s* sends, int32_t channels, uint32_t flags, int32_t effectChain, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect);
const AudioSubmixVoiceFuncs_s* AudioSubmixVoiceMultiFuncs();

// audiosubmixvoicereverb.cpp: AudioSubmixVoiceReverb_c (the functions dsp_pending.h declares for the DSP manager are
// defined here with its signatures), and AudioSystem_c::PrintLastAudioError the linker placed there.
void AudioSystem_c__PrintLastAudioError(AudioSystem_c* self, const char* message);
AudioSubmixVoiceReverb_c* AudioSubmixVoiceReverb_c__AudioSubmixVoiceReverb_c(AudioSubmixVoiceReverb_c* self, AudioWorkspace_c* workspace);
void AudioSubmixVoiceReverb_c__SetWetDryMix(AudioSubmixVoiceReverb_c* self, float mix);
float AudioSubmixVoiceReverb_c__GetWetDryMix(const AudioSubmixVoiceReverb_c* self);
uint32_t AudioSubmixVoiceReverb_c__GetReverbType(const AudioSubmixVoiceReverb_c* self);
int32_t AudioSubmixVoiceReverb_c__GetListenerId(const AudioSubmixVoiceReverb_c* self);
void AudioSubmixVoiceReverb_c__CreateChannelMap(AudioSubmixVoiceReverb_c* self);
void AudioSubmixVoiceReverb_c__SetReverbType(AudioSubmixVoiceReverb_c* self, uint32_t type);
AudioSubmixVoiceReverb_c* AudioSubmixVoiceReverb_c__vector_deleting_dtor(AudioSubmixVoiceReverb_c* self, uint32_t flags);
int32_t AudioSubmixVoiceReverb_c__GraduallyChangeReverb(AudioSubmixVoiceReverb_c* self);
int32_t AudioSubmixVoiceReverb_c__Refresh(AudioSubmixVoiceReverb_c* self);
void AudioSubmixVoiceReverb_c__Update(AudioSubmixVoiceReverb_c* self);
bool AudioSubmixVoiceReverb_c__Create(AudioSubmixVoiceReverb_c* self, const AudioSubmixVoicePtrVector_s* sends, uint32_t flags);
const AudioSubmixVoiceFuncs_s* AudioSubmixVoiceReverbFuncs();
uint32_t AudioSubmixVoiceReverb_c__Bytes();
int32_t AudioSubmixVoiceReverb_c__RefCount(const AudioSubmixVoiceReverb_c* self);
bool AudioSubmixVoiceReverb_c__IsOwned(const AudioSubmixVoiceReverb_c* self);
int32_t AudioSubmixVoiceReverb_c__Owner(const AudioSubmixVoiceReverb_c* self);
void AudioSubmixVoiceReverb_c__SetOwner(AudioSubmixVoiceReverb_c* self, int32_t owner, bool owned);

// audiosubmixvoicevolume.cpp: AudioSubmixVoiceVolume_c.
AudioSubmixVoiceVolume_c* AudioSubmixVoiceVolume_c__AudioSubmixVoiceVolume_c(AudioSubmixVoiceVolume_c* self, AudioWorkspace_c* workspace);
void AudioSubmixVoiceVolume_c__UpdateVolume(AudioSubmixVoiceVolume_c* self);
void AudioSubmixVoiceVolume_c__CreateChannelMap(AudioSubmixVoiceVolume_c* self);
void AudioSubmixVoiceVolume_c__SetChannelVolumes(AudioSubmixVoiceVolume_c* self);
void AudioSubmixVoiceVolume_c__SetVolume(AudioSubmixVoiceVolume_c* self, float volume);
void AudioSubmixVoiceVolume_c__SetReverbVolume(AudioSubmixVoiceVolume_c* self, float volume);
AudioSubmixVoiceVolume_c* AudioSubmixVoiceVolume_c__vector_deleting_dtor(AudioSubmixVoiceVolume_c* self, uint32_t flags);
void AudioSubmixVoiceVolume_c__Update(AudioSubmixVoiceVolume_c* self);
bool AudioSubmixVoiceVolume_c__Create(AudioSubmixVoiceVolume_c* self, const AudioSubmixVoicePtrVector_s* sends, int32_t channels, uint32_t flags, int32_t effectChain, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect);
const AudioSubmixVoiceFuncs_s* AudioSubmixVoiceVolumeFuncs();

// audiosubmixvoicemanager.cpp: AudioSubmixVoiceManager_c, AudioCluster_c::Reset and the int keyed maps' find.
void AudioCluster_c__Reset(AudioCluster_c* self);
AudioSubmixVoiceManager_c* AudioSubmixVoiceManager_c__GetManager(uint32_t workspace);
void AudioSubmixVoiceManager_c__DisplayDebugInfo(AudioSubmixVoiceManager_c* self, char* text, uint32_t size);
void AudioSubmixVoiceManager_c__ResetAllClusters(AudioSubmixVoiceManager_c* self);
int32_t AudioSubmixVoiceManager_c__FindAdequateCluster(AudioSubmixVoiceManager_c* self, const ml::mlVec* position, int32_t listener, uint32_t workspace, int32_t channels, uint32_t reverbType);
AudioCluster_c* AudioSubmixVoiceManager_c__FindCluster(AudioSubmixVoiceManager_c* self, int32_t id);
AudioSubmixVoice_c* AudioSubmixVoiceManager_c__FindSubmixVoice(AudioSubmixVoiceManager_c* self, int32_t id);
ml::mlVec* AudioSubmixVoiceManager_c__GetClusterPosition(AudioSubmixVoiceManager_c* self, int32_t id);
float AudioSubmixVoiceManager_c__GetClusterRadiusSq(AudioSubmixVoiceManager_c* self, int32_t id);
float AudioSubmixVoiceManager_c__GetClusterOcclusionInfo(AudioSubmixVoiceManager_c* self, int32_t id, bool* obstructed);
void AudioSubmixVoiceManager_c__SetSubmixVoiceListener(AudioSubmixVoiceManager_c* self, int32_t id, int32_t listener);
void AudioSubmixVoiceManager_c__SetClusterInfo(AudioSubmixVoiceManager_c* self, int32_t id, const ml::mlVec* position, float maxDistance, int32_t listener);
void AudioSubmixVoiceManager_c__SetClusterInfoWorkspace(AudioSubmixVoiceManager_c* self, int32_t id, const ml::mlVec* position, float maxDistance, int32_t listener, uint32_t workspace);
void AudioSubmixVoiceManager_c__SetClusterAdvancedInfo(AudioSubmixVoiceManager_c* self, int32_t id, const ml::mlVec* velocity, const ml::mlVec* front, const ml::mlVec* top, const cue::X3DCone* cone, float radius);
int32_t AudioSubmixVoiceManager_c__GetClusterSoundsNum(AudioSubmixVoiceManager_c* self, int32_t id);
void AudioSubmixVoiceManager_c__ForceUpdateSubmixVoice(AudioSubmixVoiceManager_c* self, int32_t id);
void AudioSubmixVoiceManager_c__UpdateSubmixVoiceEffect(AudioSubmixVoiceManager_c* self, int32_t id, uint32_t effect, uint32_t param, float value);
void AudioSubmixVoiceManager_c__SetSubmixVoiceVolume(AudioSubmixVoiceManager_c* self, int32_t id, float volume);
void AudioSubmixVoiceManager_c__SetSubmixVoiceReverbVolume(AudioSubmixVoiceManager_c* self, int32_t id, float volume);
void AudioSubmixVoiceManager_c__AddSubmixVoiceRef(AudioSubmixVoiceManager_c* self, int32_t id);
void AudioSubmixVoiceManager_c__ReleaseSubmixVoice(AudioSubmixVoiceManager_c* self, int32_t id);
bool AudioSubmixVoiceManager_c__IsSubmixVoiceValid(AudioSubmixVoiceManager_c* self, int32_t id);
void AudioSubmixVoiceManager_c__Update(AudioSubmixVoiceManager_c* self);
void AudioSubmixVoiceManager_c__dtor(AudioSubmixVoiceManager_c* self);
AudioSubmixVoiceManager_c* AudioSubmixVoiceManager_c__AudioSubmixVoiceManager_c(AudioSubmixVoiceManager_c* self, AudioWorkspace_c* workspace);
void AudioSubmixVoiceManager_c__FindConnectVoices(AudioSubmixVoiceManager_c* self, const AudioDSPEffectIdVector_s* ids, int32_t listener, uint32_t reverbType, AudioSubmixVoicePtrVector_s* voices);
bool AudioSubmixVoiceManager_c__ConnectCue(AudioSubmixVoiceManager_c* self, cue::CueId cue, const AudioDSPEffectIdVector_s* ids, int32_t listener, uint32_t reverbType, int32_t channels, float volume);
int32_t AudioSubmixVoiceManager_c__CreateCluster(AudioSubmixVoiceManager_c* self, const AudioDSPEffectIdVector_s* ids, int32_t listener, uint32_t reverbType, int32_t channels, uint32_t flags, uint32_t effectChain);
uint32_t AudioSubmixVoiceManager_c__SizeOf();

// std::_Tree<int, ...>::find(result, map, key) (sub_82A63F78): one copy the linker folded for every int keyed map of
// pointers (the sound source manager's, the submix voices', the clusters'), so a template over those maps. The key's
// node, or the end (the head). Returns result.
template <typename Map>
msstd::msMapIterator_s<Map>* std__Tree_int_vector_AudioSoundSourceManager_c_SoundInfoPtrPtr__find(msstd::msMapIterator_s<Map>* result, Map* map, const int32_t* key) {
  static_assert(std::is_same_v<typename Map::Key, int32_t>);
  *result = {map, msstd::tree::Find(map, *key)};
  return result;
}
DETIP_NATIVE(sub_82A63F78, std__Tree_int_vector_AudioSoundSourceManager_c_SoundInfoPtrPtr__find);

// ---------------------------------------------------------------------------------------------------------------------
// What the voices share in place of XAudio (not stage 1 functions)

// A pointer as the guest's info and error texts print it (%x).
inline uint32_t AddressText(const void* address) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(address));
}

// The sends of a voice being created (what each Create's loop did before XAudioCreateSubmixVoice): each of the first
// count voices of sends referenced and kept on the voice's own sends, a null one (the mastering voice) kept as null.
void AudioSubmixVoice_c__ConnectSends(AudioSubmixVoice_c* self, const AudioSubmixVoicePtrVector_s* sends, int32_t count);

// XAudioCreateSubmixVoice: the voice's bus made with its channel count and the effect chain (null for none), sending to
// each kept send through the map its kind is made with (the master map for the mastering voice, the voice map for a
// submix voice). True when made; else failText reported with the last error, and false.
bool AudioSubmixVoice_c__CreateBus(AudioSubmixVoice_c* self, const AudioEffectChain_s* chain, const char* failText);

// IXAudioSubmixVoice::SetVoiceOutputVolume: the volume maps of the given sends applied (each entry's volume to the entry
// of the send's map its index names), the bus's sends set again. A send not given keeps its map's own volumes, which is
// what XAudio kept for it: every caller gives every send, the same entries each time. False without a bus.
bool AudioSubmixVoice_c__SetOutputVolumes(AudioSubmixVoice_c* self, std::span<const AudioOutputVolume_s> volumes);

// The vtables' slots: a class function called through the base pointer (Slot<F>::Call, a class pointer it returns
// given back as the base's), the shared empty function (AudioSoundSourceMulti_c::Nothing, 0x82A68D18) and the one
// answering 0 (_matherr, 0x826AFB30).
template <auto Function>
struct Slot;

template <typename R, typename Class, typename... Args, R (*Function)(Class*, Args...)>
struct Slot<Function> {
  using Self = std::conditional_t<std::is_const_v<Class>, const AudioSubmixVoice_c*, AudioSubmixVoice_c*>;
  using Result = std::conditional_t<std::is_pointer_v<R> && std::is_base_of_v<AudioSubmixVoice_c, std::remove_pointer_t<R>>, AudioSubmixVoice_c*, R>;
  static Result Call(Self self, Args... args) { return Function(static_cast<Class*>(self), args...); }
};

template <typename Self, typename... Args>
void SlotNothing(Self self, Args... args) {}

template <typename R, typename Self, typename... Args>
R SlotZero(Self self, Args... args) {
  return R{};
}

}  // namespace detip::native::fwaudio
