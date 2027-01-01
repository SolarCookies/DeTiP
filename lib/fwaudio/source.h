#pragma once

// source, native: fwaudio's sound sources (audiosoundsource.cpp, audiosoundsource3dpoint.cpp, audiosoundsource3dline.cpp,
// audiosoundsourcecentre.cpp, audiosoundsourcemulti.cpp), the functions each marked with its guest symbol where it is
// defined. Sound handles are uint32_t (-1 for none), listener ids and cluster ids int32_t (-1 for none), volumes linear
// and distances in the game's units.
//
// A function that fills a vtable slot takes the base AudioSoundSource_c, as the slot does; the kind's own functions
// take the kind.

#include <cstdint>

#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/source_pending.h"
#include "lib/fwaudio/source_types.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

// audiosoundsource.cpp: AudioSoundSource_c.
void AudioSoundSource_c__SetOwnHandle(AudioSoundSource_c* self, int32_t handle);
bool AudioSoundSource_c__IsActive(AudioSoundSource_c* self);
void ValidateContainer_map_uint_AudioCueInstance_cPtr_const(const audioSoundSourceCueMap_s* map);
void AudioSoundSource_c__ConnectAllCuesToSubmixVoices(AudioSoundSource_c* self, int32_t voice, int32_t reverbOwner, uint32_t reverbType);
void AudioSoundSource_c__UpdateAllCuesToListener(AudioSoundSource_c* self);
void AudioSoundSource_c__SetDistanceForCues(AudioSoundSource_c* self, float distance);
void AudioSoundSource_c__DebugShowPlayingCues(AudioSoundSource_c* self);
void AudioSoundSource_c__UpdateAllSoundVolumes(AudioSoundSource_c* self);
void AudioSoundSource_c__StopAllSounds(AudioSoundSource_c* self, bool immediate);
void AudioSoundSource_c__PauseAllSounds(AudioSoundSource_c* self, bool pause);
uint32_t AudioSoundSource_c__GetSoundHandle(AudioSoundSource_c* self, uint32_t id);
uint32_t AudioSoundSource_c__GetPlayingSoundInstances(AudioSoundSource_c* self, uint32_t id);
uint32_t AudioSoundSource_c__GetStoppingSoundInstances(AudioSoundSource_c* self, uint32_t id);
AudioCueInstance_c* AudioSoundSource_c__GetSoundCue(AudioSoundSource_c* self, uint32_t handle);
void AudioSoundSource_c__SetSoundStoppedCallback(AudioSoundSource_c* self, uint32_t handle, AudioCueCallback callback, void* context);
void AudioSoundSource_c__SetSoundPreparedCallback(AudioSoundSource_c* self, uint32_t handle, AudioCueCallback callback, void* context);
void AudioSoundSource_c__SetSoundMarkerCallback(AudioSoundSource_c* self, uint32_t handle, AudioCueMarkerCallback callback, void* context);
void AudioSoundSource_c__SetAllCuesReverbVolume(AudioSoundSource_c* self, float volume);
AudioCueInstance_c* AudioSoundSource_c__FindExistingCueInstance(AudioSoundSource_c* self, uint32_t bankId, const msstd::msString_s* name);
bool AudioSoundSource_c__StopSoundWithTag(AudioSoundSource_c* self, int32_t tag, bool immediate);
void AudioSoundSource_c__ClearAllTags(AudioSoundSource_c* self);
uint32_t AudioSoundSource_c__GetSoundID(AudioSoundSource_c* self, uint32_t handle);
void AudioSoundSource_c__PlayPrepared(AudioSoundSource_c* self, uint32_t* handle);
AudioSoundSource_c* AudioSoundSource_c__GetLoudSoundSource(AudioSoundSource_c* self, uint32_t handle);
uint32_t AudioSoundSource_c__GetSoundPriority(AudioSoundSource_c* self, uint32_t handle);
int32_t AudioSoundSource_c__GetLoudnessFactor(AudioSoundSource_c* self, uint32_t handle);
bool AudioSoundSource_c__IsSoundPlaying(AudioSoundSource_c* self, uint32_t handle);
int32_t AudioSoundSource_c__GetCuePlayingStatus(AudioSoundSource_c* self, uint32_t handle);
void AudioSoundSource_c__SetSliderValue(AudioSoundSource_c* self, uint32_t handle, const char* slider, float value);
float AudioSoundSource_c__GetSliderValue(AudioSoundSource_c* self, uint32_t handle, const char* slider);
float AudioSoundSource_c__GetDuration(AudioSoundSource_c* self, uint32_t handle);
bool AudioSoundSource_c__IsLoudSound(AudioSoundSource_c* self, uint32_t handle);
void AudioSoundSource_c__TagSound(AudioSoundSource_c* self, uint32_t handle, int32_t tag);
void AudioSoundSource_c__UpdateSoundVolume(AudioSoundSource_c* self, uint32_t handle);
bool AudioSoundSource_c__StopSound(AudioSoundSource_c* self, uint32_t handle, bool immediate);
void AudioSoundSource_c__PauseSound(AudioSoundSource_c* self, uint32_t handle, bool pause);
bool AudioSoundSource_c__IsSoundPaused(AudioSoundSource_c* self, uint32_t handle);
void AudioSoundSource_c__SetSoundVolume(AudioSoundSource_c* self, uint32_t handle, float volume);
float AudioSoundSource_c__GetSoundVolume(AudioSoundSource_c* self, uint32_t handle);
void AudioSoundSource_c__GetSoundName(AudioSoundSource_c* self, uint32_t handle, msstd::msString_s* name);
void AudioSoundSource_c__UpdatePlayingSounds(AudioSoundSource_c* self);
void AudioSoundSource_c__UpdateLoudSounds(AudioSoundSource_c* self);
AudioCueInstance_c* AudioSoundSource_c__DetachCue(AudioSoundSource_c* self, uint32_t handle);
void AudioSoundSource_c__DebugDrawLoudCues(AudioSoundSource_c* self, bool showText, bool drawRange, const ml::mlVec* position, msstd::msString_s* text);
void AudioSoundSource_c__UpdateSounds(AudioSoundSource_c* self);
void AudioSoundSource_c__TransferSoundTo(AudioSoundSource_c* self, uint32_t handle, AudioSoundSource_c* target);
void AudioSoundSource_c__dtor(AudioSoundSource_c* self);
AudioSoundSource_c* AudioSoundSource_c__AudioSoundSource_c(AudioSoundSource_c* self, AudioWorkspace_c* workspace);
AudioSoundSource_c* AudioSoundSource_c__vector_deleting_dtor(AudioSoundSource_c* self, uint32_t flags);
uint32_t AudioSoundSource_c__CreateSoundFromInfo(AudioSoundSource_c* self, AudioCueInfo_c* info, uint32_t flags, int32_t startOffset, bool positional, bool* registered, float delay);
uint32_t AudioSoundSource_c__CreateSound(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool positional, bool* registered, float delay);
const AudioSoundSourceFuncs_s* AudioSoundSourceFuncs();

// audiosoundsource3dpoint.cpp: AudioSoundSource3DPoint_c, and the library code of the source maps placed there.
void std__Tree_int_vector_AudioSoundSourceManager_c_SoundInfoPtrPtr___Rrotate(audioIntWordMap_s* map, audioIntWordMap_s::Node* where);
AudioSoundSource3DPoint_c* AudioSoundSource3DPoint_c__AudioSoundSource3DPoint_c(AudioSoundSource3DPoint_c* self, AudioWorkspace_c* workspace);
bool AudioSoundSource3DPoint_c__IsCloserThan(AudioSoundSource_c* self, AudioSoundSource_c* other);
bool AudioSoundSource3DPoint_c__IsFurtherThan(AudioSoundSource_c* self, AudioSoundSource_c* other);
ml::mlVec* AudioSoundSource3DPoint_c__GetPosition(AudioSoundSource_c* self);
bool AudioSoundSource3DPoint_c__Is3D(AudioSoundSource_c* self);
cue::X3DCone* AudioSoundSource3DPoint_c__GetCone(AudioSoundSource_c* self);
ml::mlVec* AudioSoundSource3DPoint_c__GetDirection(AudioSoundSource_c* self);
ml::mlVec* AudioSoundSource3DPoint_c__GetUp(AudioSoundSource_c* self);
ml::mlVec* AudioSoundSource3DPoint_c__GetVelocity(AudioSoundSource_c* self);
void AudioSoundSource3DPoint_c__SetOwnerGameObject(AudioSoundSource_c* self, void* owner, uint32_t part);
void AudioSoundSource3DPoint_c__GetOwnerGameObject(AudioSoundSource_c* self, void** owner, uint32_t* part);
bool AudioSoundSource3DPoint_c__IsOwnedByGameObject(AudioSoundSource_c* self, const void* owner);
void AudioSoundSource3DPoint_c__dtor(AudioSoundSource3DPoint_c* self);
void AudioSoundSource3DPoint_c__StopAllSounds(AudioSoundSource_c* self, bool immediate);
void AudioSoundSource3DPoint_c__UpdateReverbType(AudioSoundSource3DPoint_c* self);
void AudioSoundSource3DPoint_c__SetProperties(AudioSoundSource_c* self, const ml::mlVec* position, uint32_t flags, AudioPath_c* path, uint32_t effectChain, uint32_t connectionInfo);
void AudioSoundSource3DPoint_c__SetPosition(AudioSoundSource_c* self, const ml::mlVec* position);
void AudioSoundSource3DPoint_c__SetCone(AudioSoundSource_c* self, float innerAngle, float innerVolume, float innerReverb, float innerLpf, float outerAngle, float outerVolume, float outerReverb, float outerLpf);
void AudioSoundSource3DPoint_c__SetDirection(AudioSoundSource_c* self, const ml::mlVec* direction);
void AudioSoundSource3DPoint_c__SetUp(AudioSoundSource_c* self, const ml::mlVec* up);
void AudioSoundSource3DPoint_c__SetVelocity(AudioSoundSource_c* self, const ml::mlVec* velocity);
void AudioSoundSource3DPoint_c__SetFlags(AudioSoundSource_c* self, uint32_t flags);
float AudioSoundSource3DPoint_c__CalculateInitialDelay(AudioSoundSource3DPoint_c* self, const ml::mlVec* position);
float AudioSoundSource3DPoint_c__GetDistanceFromListener(AudioSoundSource_c* self);
bool AudioSoundSource3DPoint_c__HasDefaultSpatialValues(AudioSoundSource3DPoint_c* self);
AudioSoundSource_c* AudioSoundSource3DPoint_c__vector_deleting_dtor(AudioSoundSource_c* self, uint32_t flags);
void AudioSoundSource3DPoint_c__UpdateMaxDistance(AudioSoundSource3DPoint_c* self);
void AudioSoundSource3DPoint_c__UpdateEmitterRadius(AudioSoundSource3DPoint_c* self);
uint32_t AudioSoundSource3DPoint_c__PrepareSound(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool* registered, float delay);
bool AudioSoundSource3DPoint_c__StopSound(AudioSoundSource_c* self, uint32_t handle, bool immediate);
void AudioSoundSource3DPoint_c__CheckSoundCulling(AudioSoundSource_c* self);
void AudioSoundSource3DPoint_c__GetCueNames(AudioSoundSource3DPoint_c* self, msstd::msString_s* out);
void AudioSoundSource3DPoint_c__CheckExistingLoudSounds(AudioSoundSource3DPoint_c* self, float distance);
audioSoundSourceCueInsertResult_s* std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__insert(audioSoundSourceCueInsertResult_s* result, audioSoundSourceCueMap_s* map, const audioSoundSourceCuePair_s* value);
Ptr<AudioCueInstance_c>* std__map_IXACTCuePtr_AudioCueInstance_cPtr__operator_index(audioSoundSourceCueMap_s* map, const uint32_t* key);
void AudioSoundSource3DPoint_c__CheckForProspectiveLoudSounds(AudioSoundSource3DPoint_c* self, float distance);
void AudioSoundSource3DPoint_c__AssignCluster(AudioSoundSource3DPoint_c* self);
void AudioSoundSource3DPoint_c__AttachCue(AudioSoundSource_c* self, uint32_t handle, AudioCueInstance_c* cue);
void AudioSoundSource3DPoint_c__UpdateLoudSounds(AudioSoundSource3DPoint_c* self, float distance);
void AudioSoundSource3DPoint_c__Update(AudioSoundSource_c* self);
audioSoundSourceIterator_s* std___Tree_std__Tmap_traits_int_AudioSoundSource_c____Insert(audioSoundSourceIterator_s* result, audioSoundSourceMap_s* map, bool addLeft, audioSoundSourceNode_s* where, const audioSoundSourcePair_s* value);
audioSoundSourceCueIterator_s* std__Tree_uint_AudioCueInfo_cPtr__insert(audioSoundSourceCueIterator_s* result, audioSoundSourceCueMap_s* map, audioSoundSourceCueIterator_s where, const audioSoundSourceCuePair_s* value);
void AudioSoundSource3DPoint_c__DebugDrawCone(AudioSoundSource_c* self, float length);
void AudioSoundSource3DPoint_c__DisplayInfo(AudioSoundSource3DPoint_c* self);
void AudioSoundSource3DPoint_c__DebugDraw3DCues(AudioSoundSource_c* self, bool showText, bool drawRange);
const AudioSoundSourceFuncs_s* AudioSoundSource3DPointFuncs();

// audiosoundsource3dline.cpp: AudioSoundSource3DLine_c.
AudioSoundSource3DLine_c* AudioSoundSource3DLine_c__AudioSoundSource3DLine_c(AudioSoundSource3DLine_c* self, AudioWorkspace_c* workspace);
void AudioSoundSource3DLine_c__dtor(AudioSoundSource3DLine_c* self);
void AudioSoundSource3DLine_c__SetProperties(AudioSoundSource_c* self, const ml::mlVec* position, uint32_t flags, AudioPath_c* path, uint32_t effectChain, uint32_t connectionInfo);
void AudioSoundSource3DLine_c__SetPath(AudioSoundSource_c* self, AudioPath_c* path);
void AudioSoundSource3DLine_c__Update(AudioSoundSource_c* self);
AudioSoundSource_c* AudioSoundSource3DLine_c__vector_deleting_dtor(AudioSoundSource_c* self, uint32_t flags);
const AudioSoundSourceFuncs_s* AudioSoundSource3DLineFuncs();

// audiosoundsourcecentre.cpp: AudioSoundSourceCentre_c, two of AudioSoundSourceMulti_c's slots (the centre source
// shares them) and the cue map's check.
AudioSoundSourceCentre_c* AudioSoundSourceCentre_c__AudioSoundSourceCentre_c(AudioSoundSourceCentre_c* self, AudioWorkspace_c* workspace);
void AudioSoundSourceCentre_c__SetListener(AudioSoundSource_c* self, int32_t listener);
uint32_t AudioSoundSourceCentre_c__PrepareSound(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool* registered, float volume);
void AudioSoundSourceMulti_c__SetProperties(AudioSoundSource_c* self, const ml::mlVec* position, uint32_t flags, AudioPath_c* path, uint32_t effectChain, uint32_t connectionInfo);
AudioSoundSource_c* AudioSoundSourceCentre_c__vector_deleting_dtor(AudioSoundSource_c* self, uint32_t flags);
void ValidateContainer_map_uint_AudioCueInstance_cPtr(audioSoundSourceCueMap_s* map);
void AudioSoundSourceMulti_c__Update(AudioSoundSource_c* self);
void AudioSoundSourceCentre_c__AttachCue(AudioSoundSource_c* self, uint32_t handle, AudioCueInstance_c* cue);
const AudioSoundSourceFuncs_s* AudioSoundSourceCentreFuncs();

// audiosoundsourcemulti.cpp: AudioSoundSourceMulti_c.
void AudioSoundSourceMulti_c__SetFlags(AudioSoundSource_c* self, uint32_t flags);
AudioSoundSourceMulti_c* AudioSoundSourceMulti_c__AudioSoundSourceMulti_c(AudioSoundSourceMulti_c* self, AudioWorkspace_c* workspace, int32_t channels);
void AudioSoundSourceMulti_c__Nothing();
uint32_t AudioSoundSourceMulti_c__CreateSound(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool positional, bool* registered, float delay);
uint32_t AudioSoundSourceMulti_c__PrepareSound(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool* registered, float volume);
AudioSoundSource_c* AudioSoundSourceMulti_c__vector_deleting_dtor(AudioSoundSource_c* self, uint32_t flags);
void AudioSoundSourceMulti_c__AttachCue(AudioSoundSource_c* self, uint32_t handle, AudioCueInstance_c* cue);
const AudioSoundSourceFuncs_s* AudioSoundSourceMultiFuncs();

// ---------------------------------------------------------------------------------------------------------------------
// The vtables' shared slots

// The guest's do nothing function (AudioSoundSourceMulti_c::Nothing, 0x82A68D18) in a slot of any type it fills.
template <typename... Args>
void NothingSlot(AudioSoundSource_c* self, Args... args) {
  AudioSoundSourceMulti_c__Nothing();
}

// sub_826AFB30 (li r3, 0, another module's function the linker folded) in a slot of any type: false, 0 or null.
template <typename R, typename... Args>
R ReturnZeroSlot(AudioSoundSource_c* self, Args... args) {
  return R{};
}

// 0x82A6F588 (AudioSubmixVoiceMulti_c::GetMultiChannelEmitterRadius, folded) as the centre and multi sources'
// distance from their listener: 0.
inline float ZeroDistanceSlot(AudioSoundSource_c* self) {
  return 0.0f;
}

}  // namespace detip::native::fwaudio
