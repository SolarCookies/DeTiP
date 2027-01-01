#pragma once

// bank, native: fwaudio's sound and wave banks (audiosoundbank.cpp, audiosoundbankmanager.cpp, audiowavebank.cpp,
// audiowavebankmanager.cpp), the functions each marked with its guest symbol where it is defined. Times are seconds,
// sizes bytes.
//
// The three library functions the guest folded into one body for every std::vector of pointers (the copy constructor,
// operator= and the uninitialised move under reserve) are templates here, at the end, each marked once: fwaudio calls
// them on its vectors of banks, of cue infos and of events alike.

#include <cstdint>
#include <cstring>
#include <type_traits>

#include "core/native.h"
#include "lib/fwaudio/bank_types.h"

namespace detip::native::cue {

struct Notification;

}  // namespace detip::native::cue

namespace detip::native::fwaudio {

// audiowavebank.cpp: AudioWavebank_c. WavebankOpened and WavebankLoaded were the done callbacks the bank handed the
// game's open and read callbacks (bank is the AudioWavebank_c); natively Open and Load call them at once.
void WavebankLoaded(uint32_t file, uint32_t size, void* bank);
void AudioWavebank_c__Unload(AudioWavebank_c* self);
void AudioWavebank_c__ProcessNotification(AudioWavebank_c* self, const cue::Notification* notification);
void AudioWavebank_c__Load(AudioWavebank_c* self);
void AudioWavebank_c__dtor(AudioWavebank_c* self);
void WavebankOpened(uint32_t file, uint32_t size, void* bank);
void AudioWavebank_c__Open(AudioWavebank_c* self);
void AudioWavebank_c__Tick(AudioWavebank_c* self, float seconds);
AudioWavebank_c* AudioWavebank_c__AudioWavebank_c(AudioWavebank_c* self, const audioDatabaseWavebank_s* desc, const char* folder, uint32_t owner);
msstd::msString_s* std__basic_string_char__append_uint_char(msstd::msString_s* self, uint32_t count, char ch);

// audiowavebankmanager.cpp: AudioWavebankManager_c, the bank lookups and the debug display.
using AudioWavebankPredicate = bool (*)(const AudioWavebank_c* bank, uint32_t key);
AudioWavebankManager_c* AudioWavebankManager_i__vector_deleting_dtor(AudioWavebankManager_c* self, uint32_t flags);
bool AudioWavebank_c__IdEquals(const AudioWavebank_c* self, uint32_t id);
bool AudioWavebank_c__HandleEquals(const AudioWavebank_c* self, uint32_t file);
bool AudioWavebank_c__XactWavebankEquals(const AudioWavebank_c* self, uint32_t engineBank);
void AudioWavebankManager_c__Release();
void AudioWavebankManager_c__Tick(AudioWavebankManager_c* self, float seconds);
void AudioWavebankManager_c__UnloadAllUnused(AudioWavebankManager_c* self);
bool AudioWavebankManager_c__FindEnoughMemory(AudioWavebankManager_c* self, uint32_t bytes);
Ptr<AudioWavebank_c>* std__Find_if_AudioWavebank_cPtrPtr_binder2nd_const_mem_fun1_t_bool_AudioWavebank_c_uint(Ptr<AudioWavebank_c>* first, Ptr<AudioWavebank_c>* last, AudioWavebankPredicate predicate, uint32_t key);
void AudioWavebankManager_c__dtor(AudioWavebankManager_c* self);
AudioWavebank_c* AudioWavebankManager_c__GetWavebankById(AudioWavebankManager_c* self, uint32_t id);
AudioWavebank_c* AudioWavebankManager_c__GetWavebankByHandle(AudioWavebankManager_c* self, uint32_t file);
AudioWavebank_c* AudioWavebankManager_c__GetWavebankByXACTWavebank(AudioWavebankManager_c* self, uint32_t engineBank);
AudioWavebankManager_c* AudioWavebankManager_c__scalar_deleting_dtor(AudioWavebankManager_c* self, uint32_t flags);
void AudioWavebankManager_c__ProcessNotification(AudioWavebankManager_c* self, const cue::Notification* notification);
void AudioWavebankManager_c__SetRequired(AudioWavebankManager_c* self, uint32_t id, uint32_t required, uint32_t keep);
bool AudioWavebankManager_c__IsReady(AudioWavebankManager_c* self, uint32_t id);
AudioWavebankManager_c* AudioWavebankManager_c__Instance();
void AudioWavebankManager_c__CreateWavebanks(AudioWavebankManager_c* self, const audioDatabaseWavebank_s* descs, uint32_t count, const char* folder, uint32_t owner);
void AudioWavebankManager_c__DestroyWavebanks(AudioWavebankManager_c* self, uint32_t owner);
void AudioWavebankManager_c__ShowStatus(AudioWavebankManager_c* self, bool showAll);

// audiosoundbank.cpp: AudioSoundbank_c.
void AudioSoundbank_c__Stop(AudioSoundbank_c* self);
void AudioSoundbank_c__dtor(AudioSoundbank_c* self);
AudioSoundbank_c* AudioSoundbank_c__AudioSoundbank_c(AudioSoundbank_c* self, const audioDatabaseSoundbank_s* desc, uint32_t owner);

// audiosoundbankmanager.cpp: AudioSoundbankManager_c.
void AudioSoundbankManager_c__Stop(AudioSoundbankManager_c* self, uint32_t id);
AudioSoundbankManager_c* AudioSoundbankManager_c__dtor(AudioSoundbankManager_c* self, uint32_t flags);
void AudioSoundbankManager_c__Release();
AudioSoundbankManager_c* AudioSoundbankManager_c__Instance();
void AudioSoundbankManager_c__CreateSoundbanks(AudioSoundbankManager_c* self, const audioDatabaseSoundbank_s* descs, uint32_t count, uint32_t owner);
void AudioSoundbankManager_c__DestroySoundbanks(AudioSoundbankManager_c* self, uint32_t id);

// ---------------------------------------------------------------------------------------------------------------------
// The library functions of every vector of pointers (msstd::msVector_s of Ptr<T> with FwAllocator)

// stdext::_Unchecked_uninitialized_move(first, last, dest) (audiosoundbankmanager.cpp): the pointers of [first, last)
// moved to dest. The end of the destination.
template <typename T>
T* stdext___Unchecked_uninitialized_move__Vector_iterator_AudioSubmixVoiceReverb_cPtr_AudioSubmixVoiceReverb_cPtrPtr(const T* first, const T* last, T* dest) {
  static_assert(std::is_trivially_copyable_v<T>);
  const uint32_t count = static_cast<uint32_t>(last - first);
  if (count != 0) {
    std::memmove(static_cast<void*>(dest), first, count * sizeof(T));
  }
  return dest + count;
}
DETIP_NATIVE(sub_82A4B660, stdext___Unchecked_uninitialized_move__Vector_iterator_AudioSubmixVoiceReverb_cPtr_AudioSubmixVoiceReverb_cPtrPtr);

// std::vector<T*>::vector(self, other) (audiowavebankmanager.cpp): a copy, its storage exactly the size of other.
// Returns self.
template <typename Vector>
Vector* std__vector_AudioSoundbank_cPtr__vector(Vector* self, const Vector* other) {
  if (msstd::vector::Buy(self, msstd::vector::Size(other), kMaxBankPointers)) {
    self->last = stdext___Unchecked_uninitialized_move__Vector_iterator_AudioSubmixVoiceReverb_cPtr_AudioSubmixVoiceReverb_cPtrPtr(other->first.get(), other->last.get(), self->first.get());
  }
  return self;
}
DETIP_NATIVE(sub_82A5BE60, std__vector_AudioSoundbank_cPtr__vector);

// std::vector<T*>::operator=(self, other) (audiowavebankmanager.cpp): the pointers of other copied over, into the
// elements self has when they are enough, else into its storage when that is, else into new storage (the old freed
// first); an empty other clears self. Returns self.
template <typename Vector>
Vector* std__vector_AudioSoundbank_cPtr__operator_assign(Vector* self, const Vector* other) {
  using T = typename Vector::Value;
  static_assert(std::is_trivially_copyable_v<T>);
  if (self == other) {
    return self;
  }
  const uint32_t count = msstd::vector::Size(other);
  if (count == 0) {
    msstd::vector::Clear(self);
    return self;
  }
  if (count <= msstd::vector::Size(self)) {
    std::memmove(static_cast<void*>(self->first.get()), other->first.get(), count * sizeof(T));
    self->last = self->first.get() + count;
    return self;
  }
  if (count <= msstd::vector::Capacity(self)) {
    const T* middle = other->first.get() + msstd::vector::Size(self);
    std::memmove(static_cast<void*>(self->first.get()), other->first.get(), msstd::vector::Size(self) * sizeof(T));
    const uint32_t rest = static_cast<uint32_t>(other->last.get() - middle);
    if (rest != 0) {
      std::memmove(static_cast<void*>(self->last.get()), middle, rest * sizeof(T));
    }
    self->last = self->last.get() + rest;
    return self;
  }
  if (self->first) {
    Vector::Allocator::Free(self->first.get());
  }
  if (!msstd::vector::Buy(self, count, kMaxBankPointers)) {
    return self;
  }
  std::memmove(static_cast<void*>(self->first.get()), other->first.get(), count * sizeof(T));
  self->last = self->first.get() + count;
  return self;
}
DETIP_NATIVE(sub_82A4D5E8, std__vector_AudioSoundbank_cPtr__operator_assign);

}  // namespace detip::native::fwaudio
