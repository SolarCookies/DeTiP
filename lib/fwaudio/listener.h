#pragma once

// listener, native: fwaudio's workspaces and listeners (audioworkspace.cpp, audioworkspacemanager.cpp, audiolistener.cpp,
// audiolistenermanager.cpp), the functions each marked with its guest symbol where it is defined. Workspace ids are the
// game's (unsigned in the map, -1 for none); listener ids are the game's too, kept signed in the listener map. Volumes
// are linear (0 to 1).

#include <cstdint>

#include "lib/fwaudio/listener_types.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

// audiolistener.cpp: AudioListener_c.
AudioListener_c* AudioListener_c__AudioListener_c(AudioListener_c* self, AudioWorkspace_c* workspace, uint32_t id, int32_t reverbOwner, uint32_t reverbType, float wetDryMix);
void AudioListener_c__dtor(AudioListener_c* self);
void AudioListener_c__Update(AudioListener_c* self, const ml::mlVec* front, const ml::mlVec* top, const ml::mlVec* position, const ml::mlVec* velocity);
void AudioListener_c__Tick(AudioListener_c* self);

// audiolistenermanager.cpp: AudioListenerManager_c and its map.
void AudioListenerManager_c__CreateListenerNextId(AudioListenerManager_c* self, int32_t reverbOwner, uint32_t reverbType, float wetDryMix);
void AudioListenerManager_c__CreateListener(AudioListenerManager_c* self, uint32_t listener, int32_t reverbOwner, uint32_t reverbType, float wetDryMix);
void AudioListenerManager_c__DestroyListener(AudioListenerManager_c* self, uint32_t listener);
AudioListener_c* AudioListenerManager_c__FindListener(AudioListenerManager_c* self, uint32_t listener);
void AudioListenerManager_c__Tick(AudioListenerManager_c* self);
int32_t AudioListenerManager_c__GetClosestListener(AudioListenerManager_c* self, const ml::mlVec* position);
ml::mlVec* AudioListenerManager_c__GetClosestListenerPos(AudioListenerManager_c* self, const ml::mlVec* position);
ml::mlVec* AudioListenerManager_c__GetListenerPosition(AudioListenerManager_c* self, uint32_t listener);
AudioX3DListener_s* AudioListenerManager_c__GetListenerInfo(AudioListenerManager_c* self, uint32_t listener);
void AudioListenerManager_c__SetReverbType(AudioListenerManager_c* self, uint32_t listener, uint32_t type);
uint32_t AudioListenerManager_c__GetListenerReverbType(AudioListenerManager_c* self, uint32_t listener);
void AudioListenerManager_c__SetWetDryMix(AudioListenerManager_c* self, uint32_t listener, float wetDryMix);
int32_t AudioListenerManager_c__GetListenerReverbOwnerID(AudioListenerManager_c* self, uint32_t listener);
void AudioListenerManager_c__SetActive(AudioListenerManager_c* self, uint32_t listener, bool active);
bool AudioListenerManager_c__GetActive(AudioListenerManager_c* self, uint32_t listener);
void AudioListenerManager_c__UpdateListener(AudioListenerManager_c* self, uint32_t listener, const ml::mlVec* front, const ml::mlVec* top, const ml::mlVec* position, const ml::mlVec* velocity, uint32_t reverbType, float wetDryMix);
AudioListenerManager_c* AudioListenerManager_c__AudioListenerManager_c(AudioListenerManager_c* self, AudioWorkspace_c* workspace);
void AudioListenerManager_c__dtor(AudioListenerManager_c* self);
AudioListenerManager_c* AudioListenerManager_c__vector_deleting_dtor(AudioListenerManager_c* self, uint32_t flags);
audioListenerNode_s* std__Tree_int_AudioListener_cPtr___Ubound(const audioListenerMap_s* map, const int32_t* key);
audioListenerIterator_s* std__Tree_int_AudioListener_cPtr__upper_bound(audioListenerIterator_s* result, audioListenerMap_s* map, const int32_t* key);
audioListenerRange_s* std__Tree_int_AudioListener_cPtr__equal_range(audioListenerRange_s* result, audioListenerMap_s* map, const int32_t* key);
void std__Distance2__Tree_int_AudioListener_cPtr_iterator_uint(audioListenerIterator_s first, audioListenerIterator_s last, uint32_t* count);
uint32_t std__Tree_int_AudioListener_cPtr__erase(audioListenerMap_s* map, const int32_t* key);
audioListenerInsertResult_s* std__Tree_int_AudioListener_cPtr__insert_value(audioListenerInsertResult_s* result, audioListenerMap_s* map, const audioListenerPair_s* value);
audioListenerIterator_s* std__Tree_int_AudioListener_cPtr__insert_it_value(audioListenerIterator_s* result, audioListenerMap_s* map, audioListenerIterator_s where, const audioListenerPair_s* value);

// audioworkspace.cpp: AudioWorkspace_c, the vector<AudioDSPEffectID> code and fwaudio's operator new.
AudioWorkspace_c* AudioWorkspace_c__AudioWorkspace_c(AudioWorkspace_c* self, uint32_t id);
void AudioWorkspace_c__dtor(AudioWorkspace_c* self);
void AudioWorkspace_c__Tick(AudioWorkspace_c* self, float seconds);
void AudioWorkspace_c__Show3DCues(AudioWorkspace_c* self, bool showText, bool drawRange);
void AudioWorkspace_c__StopAllSounds(AudioWorkspace_c* self, uint32_t flags);
void AudioWorkspace_c__PauseAllSounds(AudioWorkspace_c* self, bool pause);
void AudioWorkspace_c__AddSound(AudioWorkspace_c* self, int32_t source, uint32_t cue);
void AudioWorkspace_c__RemoveSound(AudioWorkspace_c* self, int32_t source, uint32_t cue);
void AudioWorkspace_c__SetVolume(AudioWorkspace_c* self, float volume);
void* AudioWavebank_c__operator_new(uint32_t size);
msstd::msVectorIterator_s<AudioDSPEffectIdVector_s>* std__vector_AudioDSPEffectID__insert(msstd::msVectorIterator_s<AudioDSPEffectIdVector_s>* result, AudioDSPEffectIdVector_s* self, uint32_t* where, const uint32_t* value);
void std__vector_AudioDSPEffectID__push_back(AudioDSPEffectIdVector_s* self, const uint32_t* value);
void std__vector_AudioDSPEffectID___Insert_n(AudioDSPEffectIdVector_s* self, uint32_t* where, uint32_t count, const uint32_t* value);

// audioworkspacemanager.cpp: AudioWorkspaceManager_c and its map.
AudioWorkspaceManager_c* AudioWorkspaceManager_c__Instance();
void AudioWorkspaceManager_c__Release();
AudioWorkspaceManager_c* AudioWorkspaceManager_c__AudioWorkspaceManager_c(AudioWorkspaceManager_c* self);
void AudioWorkspaceManager_c__dtor(AudioWorkspaceManager_c* self);
AudioWorkspaceManager_c* AudioWorkspaceManager_c__vector_deleting_dtor(AudioWorkspaceManager_c* self, uint32_t flags);
AudioWorkspaceManager_c* AudioWorkspaceManager_i__vector_deleting_dtor(AudioWorkspaceManager_c* self, uint32_t flags);
void AudioWorkspaceManager_c__Create(AudioWorkspaceManager_c* self, uint32_t workspace);
uint32_t AudioWorkspaceManager_c__CreateWorkspace(AudioWorkspaceManager_c* self);
AudioWorkspace_c* AudioWorkspaceManager_c__CreateWorkspaceObject(AudioWorkspaceManager_c* self, uint32_t workspace);
void AudioWorkspaceManager_c__DestroyWorkspace(AudioWorkspaceManager_c* self, uint32_t workspace);
AudioWorkspace_c* AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c* self, uint32_t workspace);
bool AudioWorkspaceManager_c__AnySoundsExist(AudioWorkspaceManager_c* self);
void AudioWorkspaceManager_c__Tick(AudioWorkspaceManager_c* self, float seconds);
void AudioWorkspaceManager_c__StopAllSounds(AudioWorkspaceManager_c* self, uint32_t workspace, uint32_t flags);
void AudioWorkspaceManager_c__PauseAllSounds(AudioWorkspaceManager_c* self, uint32_t workspace, bool pause);
bool AudioWorkspaceManager_c__IsPaused(AudioWorkspaceManager_c* self, uint32_t workspace);
void AudioWorkspaceManager_c__SetVolume(AudioWorkspaceManager_c* self, uint32_t workspace, float volume);
float AudioWorkspaceManager_c__GetVolume(AudioWorkspaceManager_c* self, uint32_t workspace);
void AudioWorkspaceManager_c__Mute(AudioWorkspaceManager_c* self, uint32_t workspace, bool mute);
bool AudioWorkspaceManager_c__IsMuted(AudioWorkspaceManager_c* self, uint32_t workspace);
void AudioWorkspaceManager_c__SetDistanceScalar(AudioWorkspaceManager_c* self, uint32_t workspace, float scalar);
float AudioWorkspaceManager_c__GetDistanceScalar(AudioWorkspaceManager_c* self, uint32_t workspace);
void AudioWorkspaceManager_c__AddSound(AudioWorkspaceManager_c* self, uint32_t workspace, int32_t source, uint32_t cue);
void AudioWorkspaceManager_c__RemoveSound(AudioWorkspaceManager_c* self, uint32_t workspace, int32_t source, uint32_t cue);
void AudioWorkspaceManager_c__Show3DCues(AudioWorkspaceManager_c* self, uint32_t workspace, bool showText, bool drawRange);
void std__Tree_int_map_int_AudioPathManager_c_NodeInfoPtrPtr___Lrotate(audioIntWordMap_s* map, audioIntWordMap_s::Node* where);

}  // namespace detip::native::fwaudio
