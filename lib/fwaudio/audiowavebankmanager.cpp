// audiowavebankmanager, native (stage 1 lib/fwaudio/audiowavebankmanager.cpp): AudioWavebankManager_c, the singleton
// that owns the wave banks (the sample data cues play from) in a std::vector of AudioWavebank_c pointers. It finds
// banks by id, by file handle or by the cue engine's bank, marks them required, ticks them, and makes room in the wave
// bank memory budget by unloading the idle bank unused the longest. Its virtual calls (SetRequired at slot 0x00,
// UnloadAllUnused at 0x08, the deleting destructor at 0x10) are direct calls natively.
//
// The vector's library calls whose stage 1 copies live in other files (reserve and push_back in audiocueinfo.cpp,
// erase in audiocueinstance.cpp, _Tidy in audiodspeffects.cpp) run the shared code of fwaudio_std.h, which is what
// those copies run.

#include <cstdio>
#include <utility>

#include "core/native.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/bank.h"
#include "lib/fwaudio/bank_pending.h"
#include "lib/fwaudio/fwaudio_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr uint32_t kTextBytes = 1024;

constexpr const char* kUnknownBankMessage = "AudioWavebankManager_c::ProcessNotification: notification recieved for unknown wavebank! (Probably OK if you're auditioning?)\n";  // 0x82097300

// ShowStatus's texts.
constexpr const char* kStreamingText = "streaming";                           // 0x820972E0
constexpr const char* kInMemoryText = "in-memory";                            // 0x820972D4
constexpr const char* kBankFormat = "%s (%s): %d bytes: %s - unused %.2fs";   // 0x820972AC
constexpr const char* kTotalFormat = "Total in-memory wavebank size: %d bytes";  // 0x8209723C
constexpr const char* kBudgetFormat = "(max %d bytes)";                       // 0x8209722C
constexpr const char* kUnknownStateText = "???";                              // 0x8215A990

// The name and colour of each wave bank state on the debug display.
struct StateLook {
  const char* text;
  uint8_t red;
  uint8_t green;
  uint8_t blue;
};

constexpr StateLook kStateLooks[8] = {
    {"Not ready", 255, 0, 0},    // 0x82097264
    {"ERROR!", 255, 0, 0},       // 0x82097270
    {"Opening", 255, 128, 0},    // 0x82097278
    {"Waiting", 0, 128, 0},      // 0x82097280
    {"Reading", 0, 128, 0},      // 0x82097288
    {"Priming", 0, 128, 0},      // 0x82097290
    {"Ready", 0, 255, 0},        // 0x82097298
    {"Unloading", 255, 0, 255},  // 0x820972A0
};

constexpr StateLook kUnknownStateLook = {kUnknownStateText, 255, 0, 0};

// The singleton (0x82C11310).
AudioWavebankManager_c*& Instance() {
  static AudioWavebankManager_c* manager = nullptr;
  return manager;
}

// Bank index of the vector (operator[]: its checks are nothing natively).
AudioWavebank_c* BankAt(AudioWavebankManager_c* self, uint32_t index) {
  return self->banks.first[index];
}

// How SetRequired marks a bank (required and keep are the original's bytes, their low byte): required, and kept, or
// not.
void MarkRequired(AudioWavebank_c* bank, uint32_t required, uint32_t keep) {
  uint32_t state = kWavebankNotRequired;
  if ((required & 0xFF) != 0) {
    bank->idleTime = 0.0f;
    state = ((keep & 0xFF) != 0 ? 1u : 0u) + kWavebankRequired;
  }
  bank->required = state;
}

// GetWavebankBy...: the first bank the predicate accepts for the key, null for none.
AudioWavebank_c* FindBank(AudioWavebankManager_c* self, uint32_t key, AudioWavebankPredicate predicate) {
  Ptr<AudioWavebank_c>* found = std__Find_if_AudioWavebank_cPtrPtr_binder2nd_const_mem_fun1_t_bool_AudioWavebank_c_uint(self->banks.first.get(), self->banks.last.get(), predicate, key);
  if (found == self->banks.last.get()) {
    return nullptr;
  }
  return *found;
}

// A debug display line in its colour (the bytes at +0x04 to +0x07 as the original writes them: red, green, blue, then
// 255) handed to the system's text callback.
void ShowLine(AudioSystemTextLine_s* line, char* text) {
  line->text = text;
  if (AudioSystemTextFunc show = AudioSystemGlobal()->showText) {
    show(line);
  }
}

void SetColour(AudioSystemTextLine_s* line, uint8_t red, uint8_t green, uint8_t blue) {
  line->colour[0] = red;
  line->colour[1] = green;
  line->colour[2] = blue;
}

}  // namespace

// AudioWavebankManager_i's vector deleting destructor(self, flags): the interface's vtable back, deleted when flags
// bit 0 is set. Returns self.
AudioWavebankManager_c* AudioWavebankManager_i__vector_deleting_dtor(AudioWavebankManager_c* self, uint32_t flags) {
  self->vtable = nullptr;
  if ((flags & 1) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A5B140, AudioWavebankManager_i__vector_deleting_dtor);

// AudioWavebank_c::IdEquals(bank, id).
bool AudioWavebank_c__IdEquals(const AudioWavebank_c* self, uint32_t id) {
  return self->id == id;
}
DETIP_NATIVE(sub_82A5B188, AudioWavebank_c__IdEquals);

// AudioWavebank_c::HandleEquals(bank, file).
bool AudioWavebank_c__HandleEquals(const AudioWavebank_c* self, uint32_t file) {
  return self->file == file;
}
DETIP_NATIVE(sub_82A5B1A0, AudioWavebank_c__HandleEquals);

// AudioWavebank_c::XactWavebankEquals(bank, engineBank): the bank holds the cue engine's bank.
bool AudioWavebank_c__XactWavebankEquals(const AudioWavebank_c* self, uint32_t engineBank) {
  return self->engineBank == engineBank;
}
DETIP_NATIVE(sub_82A5B1B8, AudioWavebank_c__XactWavebankEquals);

// AudioWavebankManager_c::Release(): the singleton destroyed (its deleting destructor, slot 0x10).
void AudioWavebankManager_c__Release() {
  if (AudioWavebankManager_c* manager = Instance()) {
    AudioWavebankManager_c__scalar_deleting_dtor(manager, 1);
  }
  Instance() = nullptr;
}
DETIP_NATIVE(sub_82A5B1D0, AudioWavebankManager_c__Release);

// AudioWavebankManager_c::Tick(self, seconds): every bank ticked.
void AudioWavebankManager_c__Tick(AudioWavebankManager_c* self, float seconds) {
  for (uint32_t index = 0; index < msstd::vector::Size(&self->banks); ++index) {
    AudioWavebank_c__Tick(BankAt(self, index), seconds);
  }
}
DETIP_NATIVE(sub_82A5B220, AudioWavebankManager_c__Tick);

// AudioWavebankManager_c::UnloadAllUnused(self): every prepared bank that has been idle at all no longer required, so
// its next tick unloads it.
void AudioWavebankManager_c__UnloadAllUnused(AudioWavebankManager_c* self) {
  for (uint32_t index = 0; index < msstd::vector::Size(&self->banks); ++index) {
    AudioWavebank_c* bank = BankAt(self, index);
    if (bank->state != AudioWavebankState::kPrepared || !(bank->idleTime > 0.0f)) {
      continue;
    }
    bank->required = kWavebankNotRequired;
  }
}
DETIP_NATIVE(sub_82A5B2A8, AudioWavebankManager_c__UnloadAllUnused);

// AudioWavebankManager_c::FindEnoughMemory(self, bytes): room for bytes more in the wave bank budget, unloading the idle
// in memory bank unused the longest (never one required and kept) until it fits. True when it fits, or when there is
// no budget or no time out; false when nothing more can go. Natively nothing calls it: banks hold no bytes of their own
// (the cue engine reads the installed waves), so audioMainInit's budget of 24 MiB (wavebankMemoryLimit) is never met.
bool AudioWavebankManager_c__FindEnoughMemory(AudioWavebankManager_c* self, uint32_t bytes) {
  AudioSystem_c* system = AudioSystemGlobal();
  if (system->wavebankMemoryLimit == 0) {
    return true;
  }
  if (system->wavebankTimeOut <= 0.0f) {
    return true;
  }
  for (;;) {
    AudioWavebank_c* victim = nullptr;
    uint32_t used = 0;
    for (uint32_t index = 0; index < msstd::vector::Size(&self->banks); ++index) {
      AudioWavebank_c* bank = BankAt(self, index);
      if (bank->streaming != 0 || bank->state != AudioWavebankState::kPrepared) {
        continue;
      }
      const float idle = bank->idleTime;
      used += bank->size;
      if (!(idle > 0.0f) || bank->required == kWavebankRequiredAndKept) {
        continue;
      }
      if (victim == nullptr || !(victim->idleTime >= idle)) {
        victim = bank;
      }
    }
    if (used + bytes <= system->wavebankMemoryLimit) {
      return true;
    }
    if (victim == nullptr) {
      return false;
    }
    AudioWavebank_c__Unload(victim);
    system = AudioSystemGlobal();
  }
}
DETIP_NATIVE(sub_82A5B390, AudioWavebankManager_c__FindEnoughMemory);

// std::_Find_if(first, last, predicate): the first bank the predicate (a member function bound to its key) accepts,
// last for none.
Ptr<AudioWavebank_c>* std__Find_if_AudioWavebank_cPtrPtr_binder2nd_const_mem_fun1_t_bool_AudioWavebank_c_uint(Ptr<AudioWavebank_c>* first, Ptr<AudioWavebank_c>* last, AudioWavebankPredicate predicate, uint32_t key) {
  for (; first != last; ++first) {
    if (predicate(*first, key)) {
      break;
    }
  }
  return first;
}
DETIP_NATIVE(sub_82A5B918, std__Find_if_AudioWavebank_cPtrPtr_binder2nd_const_mem_fun1_t_bool_AudioWavebank_c_uint);

// AudioWavebankManager_c::~AudioWavebankManager_c(self): the vector freed (the banks themselves are
// DestroyWavebanks').
void AudioWavebankManager_c__dtor(AudioWavebankManager_c* self) {
  msstd::vector::Tidy(&self->banks);
  self->vtable = nullptr;
}
DETIP_NATIVE(sub_82A5B980, AudioWavebankManager_c__dtor);

// AudioWavebankManager_c::GetWavebankById(self, id): null for none.
AudioWavebank_c* AudioWavebankManager_c__GetWavebankById(AudioWavebankManager_c* self, uint32_t id) {
  return FindBank(self, id, AudioWavebank_c__IdEquals);
}
DETIP_NATIVE(sub_82A5B9C8, AudioWavebankManager_c__GetWavebankById);

// AudioWavebankManager_c::GetWavebankByHandle(self, file): the bank of an open file, null for none.
AudioWavebank_c* AudioWavebankManager_c__GetWavebankByHandle(AudioWavebankManager_c* self, uint32_t file) {
  return FindBank(self, file, AudioWavebank_c__HandleEquals);
}
DETIP_NATIVE(sub_82A5BAA0, AudioWavebankManager_c__GetWavebankByHandle);

// AudioWavebankManager_c::GetWavebankByXACTWavebank(self, engineBank): the bank holding the cue engine's bank, null for
// none.
AudioWavebank_c* AudioWavebankManager_c__GetWavebankByXACTWavebank(AudioWavebankManager_c* self, uint32_t engineBank) {
  return FindBank(self, engineBank, AudioWavebank_c__XactWavebankEquals);
}
DETIP_NATIVE(sub_82A5BB78, AudioWavebankManager_c__GetWavebankByXACTWavebank);

// AudioWavebankManager_c's scalar deleting destructor(self, flags): freed through the audio system when flags bit 0 is
// set. Returns self.
AudioWavebankManager_c* AudioWavebankManager_c__scalar_deleting_dtor(AudioWavebankManager_c* self, uint32_t flags) {
  AudioWavebankManager_c__dtor(self);
  if ((flags & 1) != 0 && self != nullptr) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A5BC50, AudioWavebankManager_c__scalar_deleting_dtor);

// AudioWavebankManager_c::ProcessNotification(self, notification): a wave bank notification of the cue engine handed
// to the bank holding the engine's bank, a warning for an unknown one.
void AudioWavebankManager_c__ProcessNotification(AudioWavebankManager_c* self, const cue::Notification* notification) {
  if (AudioWavebank_c* bank = AudioWavebankManager_c__GetWavebankByXACTWavebank(self, notification->waveBank)) {
    AudioWavebank_c__ProcessNotification(bank, notification);
    return;
  }
  AudioSystem_c__PrintWarning(AudioSystemGlobal(), kUnknownBankMessage);
}
DETIP_NATIVE(sub_82A5BCB8, AudioWavebankManager_c__ProcessNotification);

// AudioWavebankManager_c::SetRequired(self, id, required, keep): a bank (every bank for -1) required or not; a required
// bank is in use again (its idle time 0), and kept loaded past the time out when keep is set.
void AudioWavebankManager_c__SetRequired(AudioWavebankManager_c* self, uint32_t id, uint32_t required, uint32_t keep) {
  if (id == kAllBanks) {
    for (uint32_t index = 0; index < msstd::vector::Size(&self->banks); ++index) {
      MarkRequired(BankAt(self, index), required, keep);
    }
    return;
  }
  if (AudioWavebank_c* bank = AudioWavebankManager_c__GetWavebankById(self, id)) {
    MarkRequired(bank, required, keep);
  }
}
DETIP_NATIVE(sub_82A5BD10, AudioWavebankManager_c__SetRequired);

// AudioWavebankManager_c::IsReady(self, id): whether the bank is prepared (false for an unknown bank).
bool AudioWavebankManager_c__IsReady(AudioWavebankManager_c* self, uint32_t id) {
  const AudioWavebank_c* bank = AudioWavebankManager_c__GetWavebankById(self, id);
  if (bank == nullptr) {
    return false;
  }
  return bank->state == AudioWavebankState::kPrepared;
}
DETIP_NATIVE(sub_82A5BE20, AudioWavebankManager_c__IsReady);

// AudioWavebankManager_c::Instance(): the singleton, made on first use with an empty vector; an out of memory report
// when the allocation fails.
AudioWavebankManager_c* AudioWavebankManager_c__Instance() {
  if (Instance() != nullptr) {
    return Instance();
  }
  auto* manager = static_cast<AudioWavebankManager_c*>(FwAllocator::Allocate(sizeof(AudioWavebankManager_c)));
  if (manager != nullptr) {
    manager->vtable = nullptr;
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
DETIP_NATIVE(sub_82A5BF10, AudioWavebankManager_c__Instance);

// AudioWavebankManager_c::CreateWavebanks(self, descs, count, folder, owner): a bank made for each of the count records
// (their files in folder) and added to the vector; a failed allocation adds a null.
void AudioWavebankManager_c__CreateWavebanks(AudioWavebankManager_c* self, const audioDatabaseWavebank_s* descs, uint32_t count, const char* folder, uint32_t owner) {
  msstd::vector::Reserve(&self->banks, msstd::vector::Size(&self->banks) + count, kMaxBankPointers);
  for (const audioDatabaseWavebank_s* desc = descs; count != 0; --count, ++desc) {
    auto* memory = static_cast<AudioWavebank_c*>(FwAllocator::Allocate(sizeof(AudioWavebank_c)));
    AudioWavebank_c* bank = memory != nullptr ? AudioWavebank_c__AudioWavebank_c(memory, desc, folder, owner) : nullptr;
    msstd::vector::PushBack(&self->banks, Ptr<AudioWavebank_c>(bank), kMaxBankPointers);
  }
}
DETIP_NATIVE(sub_82A5BFB0, AudioWavebankManager_c__CreateWavebanks);

// AudioWavebankManager_c::DestroyWavebanks(self, owner): every bank of the owner (every bank for -1) destroyed and
// erased, then the vector's storage shrunk to fit by swapping it with a copy. A null bank (a failed allocation) is read
// for its owner on the console; natively it belongs to no owner, so only -1 erases it.
void AudioWavebankManager_c__DestroyWavebanks(AudioWavebankManager_c* self, uint32_t owner) {
  Ptr<AudioWavebank_c>* element = self->banks.first.get();
  while (element != self->banks.last.get()) {
    AudioWavebank_c* bank = *element;
    if (owner != kAllBanks && (bank == nullptr || owner != bank->owner)) {
      ++element;
      continue;
    }
    if (bank != nullptr) {
      AudioWavebank_c__dtor(bank);
      FwAllocator::Free(bank);
    }
    element = msstd::vector::Erase(&self->banks, element);
  }
  audioWavebankVector_s copy{};
  std__vector_AudioSoundbank_cPtr__vector(&copy, &self->banks);
  std::swap(self->banks.first, copy.first);
  std::swap(self->banks.last, copy.last);
  std::swap(self->banks.end, copy.end);
  msstd::vector::Tidy(&copy);
}
DETIP_NATIVE(sub_82A5C050, AudioWavebankManager_c__DestroyWavebanks);

// AudioWavebankManager_c::ShowStatus(self, showAll): a debug line for each wave bank that is prepared or failed (every
// bank with showAll): its name, whether it streams, its size, its state in the state's colour and its idle time; then
// the total size of the prepared in memory banks and the memory budget.
void AudioWavebankManager_c__ShowStatus(AudioWavebankManager_c* self, bool showAll) {
  char text[kTextBytes] = {};
  AudioSystemTextLine_s line{};
  uint32_t total = 0;
  for (uint32_t index = 0; index < msstd::vector::Size(&self->banks); ++index) {
    const AudioWavebank_c* bank = BankAt(self, index);
    if (bank->state != AudioWavebankState::kPrepared && bank->state != AudioWavebankState::kFailed && !showAll) {
      continue;
    }
    line.colour[3] = 255;
    const uint32_t state = static_cast<uint32_t>(bank->state);
    const StateLook& look = state < 8 ? kStateLooks[state] : kUnknownStateLook;
    SetColour(&line, look.red, look.green, look.blue);
    const char* storage = bank->streaming != 0 ? kStreamingText : kInMemoryText;
    std::snprintf(text, kTextBytes, kBankFormat, msstd::StringData(&bank->name), storage, static_cast<int32_t>(bank->size), look.text, static_cast<double>(bank->idleTime));
    ShowLine(&line, text);
    if (bank->state == AudioWavebankState::kPrepared && bank->streaming == 0) {
      total += bank->size;
    }
  }

  SetColour(&line, 255, 255, 255);
  line.colour[3] = 255;
  std::snprintf(text, kTextBytes, kTotalFormat, static_cast<int32_t>(total));
  ShowLine(&line, text);
  if (const uint32_t budget = AudioSystemGlobal()->wavebankMemoryLimit; budget != 0) {
    std::snprintf(text, kTextBytes, kBudgetFormat, static_cast<int32_t>(budget));
    ShowLine(&line, text);
  }
}
DETIP_NATIVE(sub_82A5B4D0, AudioWavebankManager_c__ShowStatus);

}  // namespace detip::native::fwaudio
