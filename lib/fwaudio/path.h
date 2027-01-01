#pragma once

// path, native: fwaudio's audio paths (audiopath.cpp, audiopathmanager.cpp), the functions each marked with its guest
// symbol where it is defined. Path ids, node ids and node indexes are the game's signed ints (-1 for none). Positions
// are world positions; a path's variable is 0 to 1 unless its nodes' values say otherwise.

#include <cstdint>

#include "lib/fwaudio/listener_types.h"
#include "lib/fwaudio/path_types.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

// audiopath.cpp: AudioPath_c, its vector<vec3d> and vector<float> code, the shared vector _Xlen and fwaudio's operator
// delete.
[[noreturn]] void std__vector_AudioSoundSourceManager_c_ListenerInfoPtr___Xlen();
void AudioSpecialEffect_c__operator_delete(void* block);
void AudioPath_c__SetType(AudioPath_c* self, int32_t type);
void AudioPath_c__SetBehaviour(AudioPath_c* self, int32_t behaviour);
float AudioPath_c__CalcPositionVar(AudioPath_c* self, const ml::mlVec* position, const ml::mlVec* from, const ml::mlVec* to);
int32_t AudioPath_c__FindClosestNode(AudioPath_c* self, const ml::mlVec* position);
void AudioPath_c__TwoSegmentChoice(AudioPath_c* self, const ml::mlVec* position, ml::mlVec* out, int32_t current, int32_t previous, int32_t next);
void AudioPath_c__SegmentMove(AudioPath_c* self, const ml::mlVec* position, ml::mlVec* out, int32_t current, int32_t other);
void AudioPath_c__FindCurrentSegment(AudioPath_c* self, const ml::mlVec* position, ml::mlVec* out);
ml::mlVec* stdext___Unchecked_move_backward_vec3dPtr(const ml::mlVec* first, const ml::mlVec* last, ml::mlVec* dest);
ml::mlVec* stdext___Unchecked_uninitialized_move__Vector_iterator_vec3d_vec3dPtr(const ml::mlVec* first, const ml::mlVec* last, ml::mlVec* dest);
void AudioPath_c__GetPosition(AudioPath_c* self, const ml::mlVec* position, ml::mlVec* out);
float AudioPath_c__GetVarValue(AudioPath_c* self, const ml::mlVec* position);
void AudioPath_c__dtor(AudioPath_c* self);
AudioPath_c* AudioPath_c__vector_deleting_dtor(AudioPath_c* self, uint32_t flags);
void std__vector_vec3d__reserve(audioPathNodeVector_s* self, uint32_t count);
msstd::msVectorIterator_s<audioPathNodeVector_s>* std__vector_vec3d__insert(msstd::msVectorIterator_s<audioPathNodeVector_s>* result, audioPathNodeVector_s* self, ml::mlVec* where, const ml::mlVec* value);
void std__vector_vec3d__push_back(audioPathNodeVector_s* self, const ml::mlVec* value);
msstd::msVectorIterator_s<audioPathValueVector_s>* std__vector_float__insert(msstd::msVectorIterator_s<audioPathValueVector_s>* result, audioPathValueVector_s* self, float* where, const float* value);
AudioPath_c* AudioPath_c__AudioPath_c(AudioPath_c* self);
void std__vector_float__push_back(audioPathValueVector_s* self, const float* value);
bool AudioPath_c__Init(AudioPath_c* self, const audioPathPoint_s* nodes, int32_t count, int32_t type, int32_t behaviour, const audioPathEnd_s* ends);
void AudioPath_c__AddNode(AudioPath_c* self, const ml::mlVec* node, float value);
void std__vector_float___Insert_n(audioPathValueVector_s* self, float* where, uint32_t count, const float* value);
void std__vector_vec3d___Insert_n(audioPathNodeVector_s* self, ml::mlVec* where, uint32_t count, const ml::mlVec* value);
void AudioPath_c__DisplayDebugInfo(AudioPath_c* self, const ml::mlVec* position, const ml::mlVec* out);

// The line sources' count on a path and whether it deletes itself on its last release (native only).
uint32_t AudioPath_c__RefCount(const AudioPath_c* self);
void AudioPath_c__SetRefCount(AudioPath_c* self, uint32_t count);
bool AudioPath_c__OwnsItself(const AudioPath_c* self);

// audiopathmanager.cpp: AudioPathManager_c, the start map of ProcessPath, the int keyed word maps' library code the
// linker placed here, and the workspace lookups of the listener and path managers.
audioIntWordNode_s* std___Tree_std__Tmap_traits_int_AudioSubmixVoice_c____Buynode(audioIntWordMap_s* map, audioIntWordNode_s* left, audioIntWordNode_s* parent, audioIntWordNode_s* right, const audioPathWordPair_s* value, uint8_t colour);
AudioListenerManager_c* AudioListenerManager_i__scalar_deleting_dtor(AudioListenerManager_c* self, uint32_t flags);
AudioListenerManager_c* AudioListenerManager_c__GetManager(uint32_t workspace);
AudioPathManager_c* AudioPathManager_c__GetManager(uint32_t workspace);
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Rrotate(audioPathStartMap_s* map, audioPathStartNode_s* node);
void std__Tree_int_AudioListener_cPtr__const_iterator___Dec(audioPathStartIterator_s* it);
audioPathStartNode_s* std__Allocate__Tree_nod_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__Node(uint32_t count);
audioIntWordNode_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Lbound(const audioIntWordMap_s* map, const int32_t* key);
audioPathStartNode_s* std__Tree_int_LinkInfo___Lbound(const audioPathStartMap_s* map, const int32_t* key);
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__const_iterator___Inc(audioPathStartIterator_s* it);
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Lrotate(audioPathStartMap_s* map, audioPathStartNode_s* node);
audioIntWordIterator_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__lower_bound(audioIntWordIterator_s* result, audioIntWordMap_s* map, const int32_t* key);
audioPathStartIterator_s* std__Tree_int_LinkInfo__lower_bound(audioPathStartIterator_s* result, audioPathStartMap_s* map, const int32_t* key);
audioPathStartNode_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Buynode();
audioPathStartNode_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Buynode_node_it_char(audioPathStartMap_s* map, audioPathStartNode_s* left, audioPathStartNode_s* parent, audioPathStartNode_s* right, const audioPathStartPair_s* value, uint8_t colour);
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Erase(audioPathStartMap_s* map, audioPathStartNode_s* node);
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Init(audioPathStartMap_s* map);
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__clear(audioPathStartMap_s* map);
AudioPath_c* AudioPathManager_c__GetAudioPath(AudioPathManager_c* self, int32_t id);
void std__Tree_uint_int___Tidy(audioIntWordMap_s* map);
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Tidy(audioPathStartMap_s* map);
void AudioPathManager_c__dtor(AudioPathManager_c* self);
AudioPathManager_c* AudioPathManager_c__AudioPathManager_c(AudioPathManager_c* self, AudioWorkspace_c* workspace);
AudioPathManager_c* AudioPathManager_c__scalar_deleting_dtor(AudioPathManager_c* self, uint32_t flags);
uint32_t AudioPathManager_c__SizeOf();
bool AudioPathManager_c__CreateAudioPath(AudioPathManager_c* self, int32_t id, int32_t type, int32_t behaviour, const audioPathPoint_s* points, int32_t count, const AudioPathLimiter_s* limiter);
void AudioPathManager_c__DestroyAudioPath(AudioPathManager_c* self, int32_t id);
void AudioPathManager_c__DestroyAllAudioPaths(AudioPathManager_c* self);
float AudioPathManager_c__GetVariableValue(AudioPathManager_c* self, int32_t id, const ml::mlVec* position);
void AudioPathManager_c__AddAudioNodeSimple(AudioPathManager_c* self, int32_t id, const ml::mlVec* node, float value);
void AudioPathManager_c__AddAudioNode(AudioPathManager_c* self, const ml::mlVec* position, int32_t behaviour, int32_t nodeId, int32_t pathId, float value);
void AudioPathManager_c__AddAudioLink(AudioPathManager_c* self, int32_t id, int32_t from, int32_t to);
void AudioPathManager_c__AddAudioPathLimiter(AudioPathManager_c* self, const ml::mlVec* position, int32_t type, int32_t id);
Ptr<void>* std__map_int_AudioPathManager_c_NodeInfoPtr__operator_index(audioIntWordMap_s* map, const int32_t* key);
audioPathStartIterator_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__find(audioPathStartIterator_s* result, audioPathStartMap_s* map, const int32_t* key);
audioIntWordIterator_s* std__Tree_int_AudioCluster_cPtr__erase(audioIntWordIterator_s* result, audioIntWordMap_s* map, audioIntWordIterator_s where);
audioIntWordIterator_s* std__Tree_uint_int__erase(audioIntWordIterator_s* result, audioIntWordMap_s* map, audioIntWordIterator_s first, audioIntWordIterator_s last);
audioPathStartIterator_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Insert(audioPathStartIterator_s* result, audioPathStartMap_s* map, bool addLeft, audioPathStartNode_s* where, const audioPathStartPair_s* value);
audioPathStartIterator_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__erase_it(audioPathStartIterator_s* result, audioPathStartMap_s* map, audioPathStartIterator_s where);
audioPathStartInsertResult_s* std__Tree_int_AudioCluster_cPtr__insert_value(audioPathStartInsertResult_s* result, audioPathStartMap_s* map, const audioPathStartPair_s* value);
audioPathStartIterator_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__erase_it_it(audioPathStartIterator_s* result, audioPathStartMap_s* map, audioPathStartIterator_s first, audioPathStartIterator_s last);
audioPathStartIterator_s* std__Tree_int_AudioCluster_cPtr__insert_it_value(audioPathStartIterator_s* result, audioPathStartMap_s* map, audioPathStartIterator_s where, const audioPathStartPair_s* value);
audioPathLinkIterator_s* std__map_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__operator_index(audioPathStartMap_s* map, const int32_t* key);
void AudioPathManager_c__ProcessPath(AudioPathManager_c* self, int32_t id, audioPathNodeInfoMap_s* nodes, audioPathLinkVector_s* links, const AudioPathLimiter_s* limiter);
void AudioPathManager_c__CreateAvailablePaths(AudioPathManager_c* self);

}  // namespace detip::native::fwaudio
