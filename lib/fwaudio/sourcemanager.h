#pragma once

// sourcemanager, native: fwaudio's sound source manager (audiosoundsourcemanager.cpp, its library copies in
// audiosoundsourcemanager_sort.cpp), the functions each marked with its guest symbol where it is defined. Source
// handles are int32_t (-1 none, -2 whichever multichannel source plays the sound), sound handles uint32_t (-1 none),
// cue ids the cues' tokens, listener ids the game's. The float a sound is prepared with is the sources' initial delay
// (source_types.h, AudioSoundSourcePrepareSoundFunc).
//
// The functions other groups call are declared where they were first needed and defined here with those signatures:
// fwaudio_pending.h (the C interface's), listener_pending.h (the workspace's) and source_pending.h (the sources').

#include <cstdint>

#include "core/native.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/listener_pending.h"
#include "lib/fwaudio/source_pending.h"
#include "lib/fwaudio/sourcemanager_types.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

// audiosoundsourcemanager.cpp: AudioSoundSourceManager_c.
int32_t AudioSoundSourceManager_c__GetGlobalCentreChannelSoundSource(AudioSoundSourceManager_c* self);
int32_t AudioSoundSourceManager_c__GetGlobalStereoChannelSoundSource(AudioSoundSourceManager_c* self);
int32_t AudioSoundSourceManager_c__GetGlobalQuadChannelSoundSource(AudioSoundSourceManager_c* self);
int32_t AudioSoundSourceManager_c__GetGlobalSixChannelSoundSource(AudioSoundSourceManager_c* self);
AudioSoundSourceManager_c* AudioSoundSourceManager_i__scalar_deleting_dtor(AudioSoundSourceManager_c* self, uint32_t flags);
AudioSoundSource_c* AudioSoundSourceManager_c__CreateSoundSourceObject(AudioSoundSourceManager_c* self, uint32_t type);
void AudioSoundSourceManager_c__CreateGlobalSoundSources(AudioSoundSourceManager_c* self, int32_t globalWorkspace);
uint32_t AudioSoundSourceManager_c__PlaySound(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, uint32_t flags, float delay, int32_t startOffset);
uint32_t AudioSoundSourceManager_c__PrepareSoundMulti(AudioSoundSourceManager_c* self, uint32_t cue, uint32_t flags, float delay, int32_t startOffset);
int32_t AudioSoundSourceManager_c__GetNextSoundSourceHandle(AudioSoundSourceManager_c* self);
void AudioSoundSourceManager_c__DisplayDebugInfo(AudioSoundSourceManager_c* self, char* text, uint32_t size);
int32_t AudioSoundSourceManager_c__GetListenerSoundSource(AudioSoundSourceManager_c* self, uint32_t listener);
bool AudioSoundSourceManager_c__CanDestroySoundSource(AudioSoundSourceManager_c* self, int32_t source);
void AudioSoundSourceManager_c__StopObj(AudioSoundSourceManager_c* self, const void* object);
void AudioSoundSourceManager_c__UpdateStoppingSoundSources(AudioSoundSourceManager_c* self);
void AudioSoundSourceManager_c__PlaySoundCentreChannelSpecial(AudioSoundSourceManager_c* self, uint32_t cue, uint32_t flags, float delay, const ml::mlVec* position, int32_t* source, uint32_t* sound, int32_t startOffset);
void AudioSoundSourceManager_c__StopAllSounds(AudioSoundSourceManager_c* self, bool immediate);
bool AudioSoundSourceManager_c__IsListenerRegistered(AudioSoundSourceManager_c* self, uint32_t listener);
void AudioSoundSourceManager_c__PauseAll(AudioSoundSourceManager_c* self, bool pause);
uint32_t AudioSoundSourceManager_c__Get3DSoundsNum(AudioSoundSourceManager_c* self);
AudioSoundSource_c* AudioSoundSourceManager_c__FindMultiSoundSource(AudioSoundSourceManager_c* self, uint32_t sound);
uint32_t AudioSoundSourceManager_c__FindSoundByID(AudioSoundSourceManager_c* self, int32_t source, uint32_t id);
uint32_t AudioSoundSourceManager_c__GetSoundInstancesNum(AudioSoundSourceManager_c* self, const audioSourceManagerIntVector_s* sources, uint32_t id, uint32_t listener, bool stopping);
bool AudioSoundSourceManager_c__IsSoundPlaying(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound);
void AudioSoundSourceManager_c__SetSoundSourceListener(AudioSoundSourceManager_c* self, int32_t source, int32_t listener);
float AudioSoundSourceManager_c__GetSoundVolume(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound);
void AudioSoundSourceManager_c__SetSoundSourceVolume(AudioSoundSourceManager_c* self, int32_t source, float volume);
float AudioSoundSourceManager_c__GetSoundSourceVolume(AudioSoundSourceManager_c* self, int32_t source);
float AudioSoundSourceManager_c__GetSliderValue(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound, const char* slider);
void AudioSoundSourceManager_c__SetSoundSourceFireAndForgetFlag(AudioSoundSourceManager_c* self, int32_t source, bool fireAndForget);
void AudioSoundSourceManager_c__TransferSound(AudioSoundSourceManager_c* self, uint32_t sound, int32_t from, int32_t to);
AudioSoundSource_c* AudioSoundSourceManager_c__FindSoundSource(AudioSoundSourceManager_c* self, int32_t source);
int32_t AudioSoundSourceManager_c__GetSoundIDNum(AudioSoundSourceManager_c* self, uint32_t id);
void AudioSoundSourceManager_c__GetSoundName(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound, msstd::msString_s* name);
uint32_t AudioSoundSourceManager_c__GetSoundID(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound);
void AudioSoundSourceManager_c__SetSoundMarkerCallback(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound, AudioCueMarkerCallback callback, void* context);
void AudioSoundSourceManager_c__SetSoundSourceProperties(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* position, uint32_t flags, int32_t path, uint32_t effectChain, uint32_t connectionInfo);
void AudioSoundSourceManager_c__SetSoundSourceOwnerGameObject(AudioSoundSourceManager_c* self, int32_t source, void* owner, uint32_t part);
void AudioSoundSourceManager_c__GetSoundSourceOwnerGameObject(AudioSoundSourceManager_c* self, int32_t source, void** owner, uint32_t* part);
void AudioSoundSourceManager_c__SetSoundSourceUp(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* up);
void AudioSoundSourceManager_c__SetSoundSourceVelocity(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* velocity);
uint32_t AudioSoundSourceManager_c__PlaySoundMulti(AudioSoundSourceManager_c* self, uint32_t cue, uint32_t flags, float delay, int32_t startOffset);
void AudioSoundSourceManager_c__UpdatePlayingSoundSources(AudioSoundSourceManager_c* self);
void AudioSoundSourceManager_c__FindStopCandidates(AudioSoundSourceManager_c* self, int32_t priority, audioSourceManagerSourceVector_s* candidates);
void AudioSoundSourceManager_c__dtor(AudioSoundSourceManager_c* self);
int32_t AudioSoundSourceManager_c__CreateSoundSource(AudioSoundSourceManager_c* self, uint32_t type);
bool AudioSoundSourceManager_c__DestroySoundSourceAlways(AudioSoundSourceManager_c* self, int32_t source);
void AudioSoundSourceManager_c__DestroyAllSoundSources(AudioSoundSourceManager_c* self);
void AudioSoundSourceManager_c__UnregisterAllListeners(AudioSoundSourceManager_c* self);
void AudioSoundSourceManager_c__AddPriority(AudioSoundSourceManager_c* self, int32_t priority);
void AudioSoundSourceManager_c__AddSoundToPriorityLists(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound, int32_t priority);
bool AudioSoundSourceManager_c__CheckPriorityLists(AudioSoundSourceManager_c* self, AudioSoundSource_c* source, int32_t priority, bool unlimited);
void AudioSoundSourceManager_c__RegisterSoundID(AudioSoundSourceManager_c* self, uint32_t id);
bool AudioSoundSourceManager_c__DestroySoundSource(AudioSoundSourceManager_c* self, int32_t source);
uint32_t AudioSoundSourceManager_c__PrepareSound(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, uint32_t flags, float delay, int32_t startOffset);
void AudioSoundSourceManager_c__PlaySound3DSimple(AudioSoundSourceManager_c* self, uint32_t cue, const ml::mlVec* position, uint32_t effectChain, uint32_t connectionInfo, uint32_t sourceFlags, uint32_t flags, float delay, int32_t startOffset);

// audiosoundsourcemanager_sort.cpp: std::sort of the priorities (int) and of the stop candidates (sources in
// CloserDistanceLast order), its introsort, heap, median, insertion and partition steps.
void std__Push_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, int32_t hole, int32_t top, AudioSoundSource_c* value, AudioSoundSourceCloserDistanceLast_s pred);
void std__Adjust_heap_intPtr_int(int32_t* first, int32_t hole, int32_t bottom, int32_t value);
void std__Med3_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* mid, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred);
void std__Adjust_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, int32_t hole, int32_t bottom, AudioSoundSource_c* value, AudioSoundSourceCloserDistanceLast_s pred);
void std__Median_intPtr(int32_t* first, int32_t* mid, int32_t* last);
void std__Make_heap_intPtr_int(int32_t* first, int32_t* last);
void std__Insertion_sort1_intPtr_int(int32_t* first, int32_t* last);
void std__Median_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* mid, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred);
void std__Make_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred);
void std__Insertion_sort_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred);
void std__Sort_heap_intPtr(int32_t* first, int32_t* last);
void std__Sort_heap_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred);
void std__Sort_intPtr_int(int32_t* first, int32_t* last, int32_t ideal);
void std__Sort_AudioSoundSource_cPtrPtr_int_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* last, int32_t ideal, AudioSoundSourceCloserDistanceLast_s pred);
void std__sort__Vector_iterator_int(msstd::msVectorIterator_s<audioSourceManagerIntVector_s> first, msstd::msVectorIterator_s<audioSourceManagerIntVector_s> last);
void std__sort__Vector_iterator_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(msstd::msVectorIterator_s<audioSourceManagerSourceVector_s> first, msstd::msVectorIterator_s<audioSourceManagerSourceVector_s> last, AudioSoundSourceCloserDistanceLast_s pred);
void std__Rotate_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* mid, Ptr<AudioSoundSource_c>* last);
audioSourceManagerSortRange_s<int32_t>* std__Unguarded_partition_intPtr(audioSourceManagerSortRange_s<int32_t>* result, int32_t* first, int32_t* last);
audioSourceManagerSortRange_s<Ptr<AudioSoundSource_c>>* std__Unguarded_partition_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(audioSourceManagerSortRange_s<Ptr<AudioSoundSource_c>>* result, Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred);

// ---------------------------------------------------------------------------------------------------------------------
// The map library code the linker placed with the manager: one copy of each, folded for every std::map of words in
// fwaudio (the manager's own maps, the sources' cue maps, the submix voices'), so templates over those maps.

// std::_Tree::const_iterator::_Inc(it): the next node (stays on the head, after the debug trap, past the end).
template <typename Map>
void std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(msstd::msMapIterator_s<Map>* it) {
  it->node = msstd::tree::Next(it->node);
}
DETIP_NATIVE(sub_82A5E230, std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc);

// std::_Tree::const_iterator::_Dec(it): the previous node (the last from the head).
template <typename Map>
void std_Tree_const_iterator_Dec(msstd::msMapIterator_s<Map>* it) {
  it->node = msstd::tree::Previous(it->node);
}
DETIP_NATIVE(sub_82A5E2C0, std_Tree_const_iterator_Dec);

// std::_Tree::_Erase(map, node): the subtree under node freed through the system's allocator, right branches first.
template <typename Map>
void std___Tree_std__Tmap_traits_int_std_vector_AudioSoundSourceManager_c_SoundInfo____Erase(Map* map, typename Map::Node* node) {
  msstd::tree::EraseSubtree(map, node);
}
DETIP_NATIVE(sub_82A63788, std___Tree_std__Tmap_traits_int_std_vector_AudioSoundSourceManager_c_SoundInfo____Erase);

// std::_Tree::clear(map): every node freed (_Erase from the root) and the head linked to itself.
template <typename Map>
void std__Tree_int_AudioSubmixVoice_cPtr__clear(Map* map) {
  std___Tree_std__Tmap_traits_int_std_vector_AudioSoundSourceManager_c_SoundInfo____Erase(map, map->head->parent.get());
  map->head->parent = map->head;
  map->size = 0;
  map->head->left = map->head;
  map->head->right = map->head;
}
DETIP_NATIVE(sub_82A63B28, std__Tree_int_AudioSubmixVoice_cPtr__clear);

}  // namespace detip::native::fwaudio
