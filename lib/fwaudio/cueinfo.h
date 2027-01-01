#pragma once

// cueinfo, native: AudioCueInfo_c, its ducks and the C entries audioCuePrepare and audioCuePlay (audiocueinfo.cpp), the
// functions each marked with its guest symbol where it is defined. Distances are game units, volumes linear (0 to 1).
//
// The library functions the guest folded into one body for every std::vector of words and pointers (the int and
// pointer vectors' push_back, insert, _Insert_n, _Buy, _Construct_n and reserve, and the word algorithms under them) are
// templates here, at the end, each marked once: fwaudio calls them on its vectors of wave banks, slider hashes, effects
// and events alike.

#include <cstdint>
#include <cstring>
#include <type_traits>

#include "core/native.h"
#include "lib/fwaudio/bank.h"
#include "lib/fwaudio/cueinfo_types.h"
#include "lib/fwaudio/listener_types.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

// audiocueinfo.cpp: AudioCueInfo_c.
AudioCueInfo_c* AudioCueInfo_c__AudioCueInfo_c_AudioCueEntry(AudioCueInfo_c* self, const AudioCueEntry_s* entry);
AudioCueInfo_c* AudioCueInfo_c__AudioCueInfo_c_audioDatabaseCue_AudioSoundbank_c_int(AudioCueInfo_c* self, const audioDatabaseCue_s* cue, AudioSoundbank_c* bank, uint32_t owner);
void AudioCueInfo_c__dtor(AudioCueInfo_c* self);
bool AudioCueInfo_c__AreWavebanksReady(const AudioCueInfo_c* self);
bool AudioCueInfo_c__AreWavebanksAvailable(const AudioCueInfo_c* self);
void AudioCueInfo_c__RequestWavebanks(AudioCueInfo_c* self);
void AudioCueInfo_c__MarkWavebanksAsUsed(AudioCueInfo_c* self);
bool AudioCueInfo_c__IsWavebankRequired(const AudioCueInfo_c* self, const AudioWavebank_c* bank);
bool AudioCueInfo_c__CullByDistance(const AudioCueInfo_c* self, const ml::mlVec* position, void* object, uint32_t part, const AudioWorkspace_c* workspace);
bool AudioCueInfo_c__IsSliderPresent(const AudioCueInfo_c* self, uint32_t slider);

// AudioCueInfo_c's fields (no guest symbol), declared as the other groups' headers have them: fwaudio_pending.h,
// source_pending.h, cueinstance_pending.h and sourcemanager_pending.h.
uint32_t AudioCueInfo_c__Flags(const AudioCueInfo_c* self);
const msstd::msString_s* AudioCueInfo_c__Name(const AudioCueInfo_c* self);         // +0x08: the cue's name
const msstd::msString_s* AudioCueInfo_c__MarkerName(const AudioCueInfo_c* self);   // +0x24: the second name, the one its markers carry
uint32_t AudioCueInfo_c__BankId(const AudioCueInfo_c* self);                        // +0x44: its sound bank's id
const msstd::msString_s* AudioCueInfo_c__BankName(const AudioCueInfo_c* self);     // +0x48
uint32_t AudioCueInfo_c__Priority(const AudioCueInfo_c* self);                      // +0x9C
int32_t AudioCueInfo_c__Channels(const AudioCueInfo_c* self);                       // +0xA0
float AudioCueInfo_c__MaxDistance(const AudioCueInfo_c* self);                      // +0xA8
bool AudioCueInfo_c__ReusesInstance(const AudioCueInfo_c* self);                    // +0xDC: an instance already playing is changed rather than a new one made
int32_t AudioCueInfo_c__Loudness(const AudioCueInfo_c* self);                       // +0x100: 0 for a sound that is not loud
int32_t AudioCueInfo_c__EmitterClass(const AudioCueInfo_c* self);                   // +0x104: 0 for none
uint32_t AudioCueInfo_c__Token(const AudioCueInfo_c* self);                                     // +0x04: the cue's token
AudioSoundbank_c* AudioCueInfo_c__Soundbank(const AudioCueInfo_c* self);                        // +0x40: its sound bank
uint16_t AudioCueInfo_c__CueIndex(const AudioCueInfo_c* self);                                  // +0x64: the cue's index in its sound bank
float AudioCueInfo_c__MinDistance(const AudioCueInfo_c* self);                                  // +0xA4
const cue::X3DDistanceCurvePoint* AudioCueInfo_c__DistanceCurvePoints(const AudioCueInfo_c* self);
uint32_t AudioCueInfo_c__DistanceCurvePointCount(const AudioCueInfo_c* self);
float AudioCueInfo_c__InteractiveValue(const AudioCueInfo_c* self);                             // +0xE0: the interactive variable's starting value
const msstd::msString_s* AudioCueInfo_c__InteractiveVariable(const AudioCueInfo_c* self);       // +0xE4: the interactive variable's name
const int32_t* AudioCueInfo_c__Levels(const AudioCueInfo_c* self);                              // +0x108: eight levels for the main voice
const int32_t* AudioCueInfo_c__Percents(const AudioCueInfo_c* self);                            // +0x128: five speaker percentages
const AudioSpecialEffectDesc_s* AudioCueInfo_c__SpecialEffect(const AudioCueInfo_c* self);      // +0x13C: five words, the kind first
uint32_t AudioCueInfo_c__DuckCount(const AudioCueInfo_c* self);
const char* AudioCueInfo_c__DuckCategory(const AudioCueInfo_c* self, uint32_t index);
float AudioCueInfo_c__DuckVolume(const AudioCueInfo_c* self, uint32_t index);
float AudioCueInfo_c__DuckFadeIn(const AudioCueInfo_c* self, uint32_t index);
float AudioCueInfo_c__DuckFadeOut(const AudioCueInfo_c* self, uint32_t index);
int32_t AudioCueInfo_c__InstanceLimit(const AudioCueInfo_c* self);  // +0x98

// audiocueinfo.cpp: AudioDuck.
AudioDuck_s* AudioDuck__AudioDuck(AudioDuck_s* self);
AudioDuck_s* AudioDuck__AudioDuck_AudioDuck(AudioDuck_s* self, const AudioDuck_s* other);
AudioDuck_s* AudioDuck__AudioDuck_AudioDatabaseDuck(AudioDuck_s* self, const audioDatabaseDuck_s* duck);
AudioDuck_s* AudioDuck__operator_assign(AudioDuck_s* self, const AudioDuck_s* other);

// An AudioDuck as the shared vector code (msstd::vector) makes and destroys it: through its copy constructor, and its
// category name freed.
inline void ConstructElement(AudioDuck_s* at, const AudioDuck_s& from) {
  AudioDuck__AudioDuck_AudioDuck(at, &from);
}

inline void DestroyElement(AudioDuck_s& duck) {
  msstd::std__basic_string_char___Tidy(&duck.category, true, 0);
}

// audiocueinfo.cpp: the vectors of strings, ducks and distance curve points.
void std__Destroy_range_string(msstd::msString_s* first, msstd::msString_s* last);
msstd::msString_s* std___Uninit_move_stringPtr(msstd::msString_s* first, msstd::msString_s* last, msstd::msString_s* dest);
msstd::msString_s* stdext___Unchecked_move_backward_stringPtr(msstd::msString_s* first, msstd::msString_s* last, msstd::msString_s* dest);
void std__vector_string___Tidy(audioCueStringVector_s* self);
bool std__vector_string___Buy(audioCueStringVector_s* self, uint32_t count);
msstd::msString_s* std__vector_string___Ufill(audioCueStringVector_s* self, msstd::msString_s* where, uint32_t count, const msstd::msString_s* value);
audioCueStringVector_s* std__vector_string__vector(audioCueStringVector_s* self, uint32_t count);
void std__vector_string__reserve(audioCueStringVector_s* self, uint32_t count);
void std__vector_string___Insert_n(audioCueStringVector_s* self, msstd::msString_s* where, uint32_t count, const msstd::msString_s* value);
msstd::msVectorIterator_s<audioCueStringVector_s>* std__vector_string__insert(msstd::msVectorIterator_s<audioCueStringVector_s>* result, audioCueStringVector_s* self, msstd::msString_s* where, const msstd::msString_s* value);
void std__vector_string__push_back(audioCueStringVector_s* self, const msstd::msString_s* value);
void std__Destroy_range_AudioDuck(AudioDuck_s* first, AudioDuck_s* last);
AudioDuck_s* stdext___Unchecked_uninitialized_move_AudioDuck(const AudioDuck_s* first, const AudioDuck_s* last, AudioDuck_s* dest);
AudioDuck_s* stdext___Unchecked_move_backward_AudioDuckPtr(const AudioDuck_s* first, const AudioDuck_s* last, AudioDuck_s* dest);
void std__vector_AudioDuck___Tidy(audioCueDuckVector_s* self);
bool std__vector_AudioDuck___Buy(audioCueDuckVector_s* self, uint32_t count);
AudioDuck_s* std__vector_AudioDuck___Ufill(audioCueDuckVector_s* self, AudioDuck_s* where, uint32_t count, const AudioDuck_s* value);
audioCueDuckVector_s* std__vector_AudioDuck__vector(audioCueDuckVector_s* self, uint32_t count);
void std__vector_AudioDuck__reserve(audioCueDuckVector_s* self, uint32_t count);
void std__vector_AudioDuck___Insert_n(audioCueDuckVector_s* self, AudioDuck_s* where, uint32_t count, const AudioDuck_s* value);
msstd::msVectorIterator_s<audioCueDuckVector_s>* std__vector_AudioDuck__insert(msstd::msVectorIterator_s<audioCueDuckVector_s>* result, audioCueDuckVector_s* self, AudioDuck_s* where, const AudioDuck_s* value);
void std__vector_AudioDuck__push_back(audioCueDuckVector_s* self, const AudioDuck_s* value);
void std__vector_DistanceCurvePoint__reserve(audioCueCurveVector_s* self, uint32_t count);
void std__vector_DistanceCurvePoint___Insert_n(audioCueCurveVector_s* self, DistanceCurvePoint_s* where, uint32_t count, const DistanceCurvePoint_s* value);
msstd::msVectorIterator_s<audioCueCurveVector_s>* std__vector_DistanceCurvePoint__insert(msstd::msVectorIterator_s<audioCueCurveVector_s>* result, audioCueCurveVector_s* self, DistanceCurvePoint_s* where, const DistanceCurvePoint_s* value);
void std__vector_DistanceCurvePoint__push_back(audioCueCurveVector_s* self, const DistanceCurvePoint_s* value);

// audiocueinfo.cpp: std::_Ptr_cat(first, last) of words, the iterator category tag (an empty struct, a byte here).
uint8_t std___Ptr_cat_int_int();

}  // namespace detip::native::fwaudio

namespace detip::native::msstd {

// std::string::swap(self, other) (audiocueinfo.cpp): the two strings' characters, sizes and capacities exchanged.
void std__basic_string_char__swap(msString_s* self, msString_s* other);

}  // namespace detip::native::msstd

namespace detip::native::fwaudio {

// ---------------------------------------------------------------------------------------------------------------------
// The library functions of every vector of words and pointers (msstd::msVector_s of a word or a Ptr with FwAllocator)

// std::_Checked_base(it): the iterator's pointer.
template <typename T>
T* std___Checked_base_int(T* const* it) {
  return *it;
}
DETIP_NATIVE(sub_82A51CD8, std___Checked_base_int);

// std::fill(first, last, value) of words.
template <typename T>
void std__fill_int_int(T* first, T* last, const T* value) {
  for (; first != last; ++first) {
    *first = *value;
  }
}
DETIP_NATIVE(sub_82A52000, std__fill_int_int);

// stdext::_Unchecked_move_backward(first, last, dest) of words: [first, last) moved to end at dest. The start of the
// destination.
template <typename T>
T* stdext___Unchecked_move_backward_intPtr(const T* first, const T* last, T* dest) {
  static_assert(std::is_trivially_copyable_v<T>);
  const int32_t count = static_cast<int32_t>(last - first);
  T* start = dest - count;
  if (count > 0) {
    std::memmove(static_cast<void*>(start), first, static_cast<uint32_t>(count) * sizeof(T));
  }
  return start;
}
DETIP_NATIVE(sub_82A52020, stdext___Unchecked_move_backward_intPtr);

// stdext::unchecked_fill_n(first, count, value) of words.
template <typename T>
void stdext__unchecked_fill_n_int_uint_int(T* first, uint32_t count, const T* value) {
  for (; count != 0; --count, ++first) {
    *first = *value;
  }
}
DETIP_NATIVE(sub_82A52070, stdext__unchecked_fill_n_int_uint_int);

// std::vector<T*>::_Buy(self, count): storage for count words, none for 0. Whether there is storage.
template <typename Vector>
bool std__vector_AudioEventPtr___Buy(Vector* self, uint32_t count) {
  return msstd::vector::Buy(self, count, kMaxVectorWords);
}
DETIP_NATIVE(sub_82A53070, std__vector_AudioEventPtr___Buy);

// std::vector<T*>::_Construct_n(self, count, value): storage for count words, each a copy of value. Whether there is
// storage.
template <typename Vector>
bool std__vector_AudioWavebank_cPtr___Construct_n(Vector* self, uint32_t count, const typename Vector::Value* value) {
  if (!std__vector_AudioEventPtr___Buy(self, count)) {
    return false;
  }
  typename Vector::Value* slot = self->first;
  for (uint32_t left = count; left != 0; --left, ++slot) {
    *slot = *value;
  }
  self->last = self->first.get() + count;
  return true;
}
DETIP_NATIVE(sub_82A53380, std__vector_AudioWavebank_cPtr___Construct_n);

// std::vector<T*>::_Insert_n(self, where, count, value): count copies of the word inserted before where.
template <typename Vector>
void std__vector_AudioSoundSourceManager_c_ListenerInfoPtr___Insert_n(Vector* self, typename Vector::Value* where, uint32_t count, const typename Vector::Value* value) {
  msstd::vector::InsertN(self, where, count, *value, kMaxVectorWords);
}
DETIP_NATIVE(sub_82A52410, std__vector_AudioSoundSourceManager_c_ListenerInfoPtr___Insert_n);

// std::vector<T*>::insert(result, self, where, value): one word inserted before where. The result is the iterator to it
// (its index kept across a move of the storage). Returns result.
template <typename Vector>
msstd::msVectorIterator_s<Vector>* std__vector_AudioDSPEffect_cPtr__insert(msstd::msVectorIterator_s<Vector>* result, Vector* self, typename Vector::Value* where, const typename Vector::Value* value) {
  const uint32_t offset = msstd::vector::Size(self) != 0 ? static_cast<uint32_t>(where - self->first.get()) : 0;
  std__vector_AudioSoundSourceManager_c_ListenerInfoPtr___Insert_n(self, where, 1, value);
  *result = {self, self->first.get() + offset};
  return result;
}
DETIP_NATIVE(sub_82A52D48, std__vector_AudioDSPEffect_cPtr__insert);

// std::vector<int>::push_back(self, value): the word appended, through insert at the end when the storage is full.
template <typename Vector>
void std__vector_int__push_back(Vector* self, const typename Vector::Value* value) {
  if (self->first && msstd::vector::Size(self) < msstd::vector::Capacity(self)) {
    *self->last = *value;
    ++self->last;
    return;
  }
  msstd::msVectorIterator_s<Vector> inserted;
  std__vector_AudioDSPEffect_cPtr__insert(&inserted, self, self->last.get(), value);
}
DETIP_NATIVE(sub_82A53180, std__vector_int__push_back);

// std::vector<T*>::reserve(self, count): storage for at least count words, the words moved over and the old storage
// freed. Past max_size it raises.
template <typename Vector>
void std__vector_AudioSubmixVoice_cPtr__reserve(Vector* self, uint32_t count) {
  using T = typename Vector::Value;
  if (count > kMaxVectorWords) {
    msstd::RaiseLengthError(msstd::kVectorTooLongText);
  }
  if (!(msstd::vector::Capacity(self) < count)) {
    return;
  }
  T* storage = static_cast<T*>(Vector::Allocator::Allocate(count * static_cast<uint32_t>(sizeof(T))));
  stdext___Unchecked_uninitialized_move__Vector_iterator_AudioSubmixVoiceReverb_cPtr_AudioSubmixVoiceReverb_cPtrPtr(self->first.get(), self->last.get(), storage);
  const uint32_t size = msstd::vector::Size(self);
  if (self->first) {
    Vector::Allocator::Free(self->first.get());
  }
  self->first = storage;
  self->end = storage + count;
  self->last = storage + size;
}
DETIP_NATIVE(sub_82A624B8, std__vector_AudioSubmixVoice_cPtr__reserve);

}  // namespace detip::native::fwaudio
