#pragma once

// audiocategory, native: fwaudio's sound categories (audiocategory.cpp, audiocategorymanager.cpp), the functions each
// marked with its guest symbol where it is defined. Volumes are linear (0 to 1), times seconds.

#include <cstdint>

#include "lib/fwaudio/audiocategory_types.h"

namespace detip::native::fwaudio {

// audiocategory.cpp: AudioCategoryEntry_c.
bool AudioCategoryEntry_c__SetVolumeImmediate(AudioCategoryEntry_c* self, float volume);
void AudioCategoryEntry_c__SetPauseImmediate(AudioCategoryEntry_c* self, bool pause);
void AudioCategoryEntry_c__Show(AudioCategoryEntry_c* self);
bool AudioCategoryEntry_c__ChangeDuckVolume(AudioCategoryEntry_c* self, uint32_t id, float volume);
bool AudioCategoryEntry_c__UnDuck(AudioCategoryEntry_c* self, uint32_t id, float time);
bool AudioCategoryEntry_c__Tick(AudioCategoryEntry_c* self, float seconds);
uint32_t AudioCategoryEntry_c__DuckVolume(AudioCategoryEntry_c* self, bool pauses, uint32_t id, float volume, float time);
audioCategoryDuck_s* stdext__unchecked_copy_audioCategoryDuckPtr(const audioCategoryDuck_s* first, const audioCategoryDuck_s* last, audioCategoryDuck_s* dest);
audioCategoryDuck_s* std__vector_audioCategoryDuck___Ufill(audioCategoryDuckVector_s* self, audioCategoryDuck_s* where, uint32_t count, const audioCategoryDuck_s* value);
audioCategoryDuck_s* stdext___Unchecked_move_backward_audioCategoryDuckPtr(const audioCategoryDuck_s* first, const audioCategoryDuck_s* last, audioCategoryDuck_s* dest);
msstd::msVectorIterator_s<audioCategoryDuckVector_s>* std__vector_audioCategoryDuck__insert(msstd::msVectorIterator_s<audioCategoryDuckVector_s>* result, audioCategoryDuckVector_s* self, audioCategoryDuck_s* where, const audioCategoryDuck_s* value);
void std__vector_audioCategoryDuck__push_back(audioCategoryDuckVector_s* self, const audioCategoryDuck_s* value);
void std__vector_audioCategoryDuck___Insert_n(audioCategoryDuckVector_s* self, audioCategoryDuck_s* where, uint32_t count, const audioCategoryDuck_s* value);

// audiocategorymanager.cpp: AudioCategoryManager_c and its set.
AudioCategoryManager_c* AudioCategoryManager_c__Instance();
void AudioCategoryManager_c__Release();
void AudioCategoryManager_c__Stop(AudioCategoryManager_c* self, const char* name, bool immediate);
void AudioCategoryManager_c__ShowVolumes(AudioCategoryManager_c* self);
void AudioCategoryManager_c__ChangeDuckVolume(AudioCategoryManager_c* self, uint32_t id, float volume);
void AudioCategoryManager_c__UnDuck(AudioCategoryManager_c* self, uint32_t id, float time);
void AudioCategoryManager_c__Tick(AudioCategoryManager_c* self, float seconds);
void AudioCategoryManager_c__Destroy(AudioCategoryManager_c* self);
AudioCategoryManager_c* AudioCategoryManager_c__AudioCategoryManager_c(AudioCategoryManager_c* self);
void AudioCategoryManager_c__dtor(AudioCategoryManager_c* self);
AudioCategoryManager_c* AudioCategoryManager_c__vector_deleting_dtor(AudioCategoryManager_c* self, uint32_t flags);
AudioCategoryManager_c* AudioCategoryManager_i__scalar_deleting_dtor(AudioCategoryManager_c* self, uint32_t flags);
void AudioCategoryManager_c__SetVolume(AudioCategoryManager_c* self, const char* name, float volume, float time);
uint32_t AudioCategoryManager_c__DuckVolume(AudioCategoryManager_c* self, const char* name, float volume, float time);
uint32_t AudioCategoryManager_c__Pause(AudioCategoryManager_c* self, const char* name, float time);
AudioCategoryEntry_c* AudioCategoryEntry_c__AudioCategoryEntry_c(AudioCategoryEntry_c* self);
AudioCategoryEntry_c* AudioCategoryEntry_c__AudioCategoryEntry_c_AudioCategoryEntry_c(AudioCategoryEntry_c* self, const AudioCategoryEntry_c* other);
audioCategoryDuck_s* stdext__unchecked_uninitialized_copy__Vector_const_iterator_audioCategoryDuck_audioCategoryDuckPtr(const audioCategoryDuck_s* first, const audioCategoryDuck_s* last, audioCategoryDuck_s* dest);
bool std__vector_audioCategoryDuck___Buy(audioCategoryDuckVector_s* self, uint32_t count);
audioCategoryDuckVector_s* std__vector_audioCategoryDuck__vector(audioCategoryDuckVector_s* self, const audioCategoryDuckVector_s* other);
void std__Tree_AudioCategoryEntry_c___Rrotate(audioCategorySet_s* set, audioCategoryNode_s* node);
void std__Tree_AudioCategoryEntry_c___Lrotate(audioCategorySet_s* set, audioCategoryNode_s* node);
void std__Tree_AudioCategoryEntry_c__const_iterator___Inc(audioCategoryIterator_s* it);
void std__Tree_AudioCategoryEntry_c__const_iterator___Dec(audioCategoryIterator_s* it);
audioCategoryNode_s* std__Tree_AudioCategoryEntry_c___Buynode();
void std__Tree_AudioCategoryEntry_c___Init(audioCategorySet_s* set);
audioCategoryNode_s* std__Tree_AudioCategoryEntry_c___Lbound(const audioCategorySet_s* set, const AudioCategoryEntry_c* key);
audioCategoryIterator_s* std__Tree_AudioCategoryEntry_c__lower_bound(audioCategoryIterator_s* result, audioCategorySet_s* set, const AudioCategoryEntry_c* key);
audioCategoryIterator_s* std__Tree_AudioCategoryEntry_c__find(audioCategoryIterator_s* result, audioCategorySet_s* set, const AudioCategoryEntry_c* key);
void std__Tree_AudioCategoryEntry_c___Erase(audioCategorySet_s* set, audioCategoryNode_s* node);
void std__Tree_AudioCategoryEntry_c__clear(audioCategorySet_s* set);
audioCategoryIterator_s* std__Tree_AudioCategoryEntry_c__erase_it_it(audioCategoryIterator_s* result, audioCategorySet_s* set, audioCategoryIterator_s first, audioCategoryIterator_s last);
void std__Tree_AudioCategoryEntry_c___Tidy(audioCategorySet_s* set);
audioCategoryNode_s* std__Tree_AudioCategoryEntry_c___Buynode_node_AudioCategoryEntry_c_char(audioCategorySet_s* set, audioCategoryNode_s* left, audioCategoryNode_s* parent, audioCategoryNode_s* right, const AudioCategoryEntry_c* value, uint8_t colour);
msstd::msMapInsertResult_s<audioCategorySet_s>* std__Tree_AudioCategoryEntry_c__insert(msstd::msMapInsertResult_s<audioCategorySet_s>* result, audioCategorySet_s* set, const AudioCategoryEntry_c* value);
audioCategoryIterator_s* std__Tree_AudioCategoryEntry_c__erase_it(audioCategoryIterator_s* result, audioCategorySet_s* set, audioCategoryIterator_s where);
audioCategoryIterator_s* std__Tree_AudioCategoryEntry_c___Insert(audioCategoryIterator_s* result, audioCategorySet_s* set, bool addLeft, audioCategoryNode_s* where, const AudioCategoryEntry_c* value);

}  // namespace detip::native::fwaudio
