// audiosoundbankmanager, native (stage 1 lib/fwaudio/audiosoundbankmanager.cpp): AudioSoundbankManager_c, the
// singleton that owns the sound banks in a std::vector of AudioSoundbank_c pointers (the manager is the vector alone,
// with no vtable). Banks are stopped or destroyed by id, -1 meaning every bank.
//
// The vector's library calls whose stage 1 copies live in other files (reserve and push_back in audiocueinfo.cpp,
// erase in audiocueinstance.cpp, _Tidy in audiodspeffects.cpp) run the shared code of fwaudio_std.h, which is what
// those copies run; the debug build's iterator checks are nothing natively.

#include <utility>

#include "core/native.h"
#include "lib/fwaudio/bank.h"
#include "lib/fwaudio/fwaudio_pending.h"

namespace detip::native::fwaudio {

namespace {

// The singleton (0x82C113A4).
AudioSoundbankManager_c*& Instance() {
  static AudioSoundbankManager_c* manager = nullptr;
  return manager;
}

// Whether a bank is one of the id (every bank for -1). A null bank (a failed allocation) is read for its id on the
// console; natively it has none, so only -1 takes it.
bool Matches(const AudioSoundbank_c* bank, uint32_t id) {
  return (bank != nullptr && id == bank->id) || id == kAllBanks;
}

}  // namespace

// AudioSoundbankManager_c::Stop(self, id): every bank of the id stopped (-1 every bank).
void AudioSoundbankManager_c__Stop(AudioSoundbankManager_c* self, uint32_t id) {
  for (Ptr<AudioSoundbank_c>* element = self->banks.first.get(); element != self->banks.last.get(); ++element) {
    AudioSoundbank_c* bank = *element;
    if (Matches(bank, id)) {
      AudioSoundbank_c__Stop(bank);
    }
  }
}
DETIP_NATIVE(sub_82A62330, AudioSoundbankManager_c__Stop);

// AudioSoundbankManager_c's scalar deleting destructor(self, flags): the vector freed (the banks themselves are
// DestroySoundbanks'), and the manager freed through the audio system when flags bit 0 is set. Returns self.
AudioSoundbankManager_c* AudioSoundbankManager_c__dtor(AudioSoundbankManager_c* self, uint32_t flags) {
  msstd::vector::Tidy(&self->banks);
  if ((flags & 1) != 0 && self != nullptr) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A62408, AudioSoundbankManager_c__dtor);

// AudioSoundbankManager_c::Release(): the singleton destroyed.
void AudioSoundbankManager_c__Release() {
  if (AudioSoundbankManager_c* manager = Instance()) {
    AudioSoundbankManager_c__dtor(manager, 1);
  }
  Instance() = nullptr;
}
DETIP_NATIVE(sub_82A62470, AudioSoundbankManager_c__Release);

// AudioSoundbankManager_c::Instance(): the singleton, made on first use with an empty vector; an out of memory report
// when the allocation fails.
AudioSoundbankManager_c* AudioSoundbankManager_c__Instance() {
  if (Instance() != nullptr) {
    return Instance();
  }
  auto* manager = static_cast<AudioSoundbankManager_c*>(FwAllocator::Allocate(sizeof(AudioSoundbankManager_c)));
  if (manager != nullptr) {
    manager->banks.first = nullptr;
    manager->banks.last = nullptr;
    manager->banks.end = nullptr;
  }
  Instance() = manager;
  if (manager != nullptr) {
    return manager;
  }
  AudioSystem_c__OutOfMemory(AudioSystemGlobal(), 0);
  return Instance();
}
DETIP_NATIVE(sub_82A625C0, AudioSoundbankManager_c__Instance);

// AudioSoundbankManager_c::CreateSoundbanks(self, descs, count, owner): a bank made for each of the count records and
// added to the vector; a failed allocation adds a null.
void AudioSoundbankManager_c__CreateSoundbanks(AudioSoundbankManager_c* self, const audioDatabaseSoundbank_s* descs, uint32_t count, uint32_t owner) {
  msstd::vector::Reserve(&self->banks, msstd::vector::Size(&self->banks) + count, kMaxBankPointers);
  for (const audioDatabaseSoundbank_s* desc = descs; count != 0; --count, ++desc) {
    auto* memory = static_cast<AudioSoundbank_c*>(FwAllocator::Allocate(sizeof(AudioSoundbank_c)));
    AudioSoundbank_c* bank = memory != nullptr ? AudioSoundbank_c__AudioSoundbank_c(memory, desc, owner) : nullptr;
    msstd::vector::PushBack(&self->banks, Ptr<AudioSoundbank_c>(bank), kMaxBankPointers);
  }
}
DETIP_NATIVE(sub_82A62650, AudioSoundbankManager_c__CreateSoundbanks);

// AudioSoundbankManager_c::DestroySoundbanks(self, id): every bank of the id (every bank for -1) destroyed and erased,
// then the vector's storage shrunk to fit by swapping it with a copy.
void AudioSoundbankManager_c__DestroySoundbanks(AudioSoundbankManager_c* self, uint32_t id) {
  Ptr<AudioSoundbank_c>* element = self->banks.first.get();
  while (element != self->banks.last.get()) {
    AudioSoundbank_c* bank = *element;
    if (!Matches(bank, id)) {
      ++element;
      continue;
    }
    if (bank != nullptr) {
      AudioSoundbank_c__dtor(bank);
      FwAllocator::Free(bank);
    }
    element = msstd::vector::Erase(&self->banks, element);
  }
  audioSoundbankVector_s copy{};
  std__vector_AudioSoundbank_cPtr__vector(&copy, &self->banks);
  std::swap(self->banks.first, copy.first);
  std::swap(self->banks.last, copy.last);
  std::swap(self->banks.end, copy.end);
  msstd::vector::Tidy(&copy);
}
DETIP_NATIVE(sub_82A626E8, AudioSoundbankManager_c__DestroySoundbanks);

}  // namespace detip::native::fwaudio
