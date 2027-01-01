// audiowavebank, native (stage 1 lib/fwaudio/audiowavebank.cpp): AudioWavebank_c, one wave bank. Ticked by the wave
// bank manager, a new bank opens and a bank wanted loaded loads; a loaded bank no longer wanted unloads once it has been
// idle for the system's time out.
//
// Natively fwaudio never touches the original wave bank files. The original opened <content>xwavebank\<file> (through
// the game's open callback), then streamed from it or read it whole into a 24 MB budget before handing it to XACT. Here
// the cue engine reads the installed bank json and its waves itself (docs/native_audio.md 4.3), so a bank is open at
// once, with no file and no size, and loading it is the cue engine's LoadWaveBank of the bank of the same name (XACT's
// CreateStreamingWaveBank and CreateInMemoryWaveBank). There is no budget: every bank wanted stays loaded until it is
// idle. IXACTWaveBank::Destroy is UnloadWaveBank. The engine's wave bank prepared notification reaches
// ProcessNotification as XACT's did.

#include "cue/cue_engine.h"
#include "lib/fwaudio/bank.h"
#include "lib/fwaudio/bank_pending.h"
#include "lib/fwaudio/fwaudio_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr const char* kNotReadyText = "WavebankLoaded: wavebank callback recieved but audio system has been destroyed!\n";                                   // 0x8209C468
constexpr const char* kRegisterFailedText = "WavebankLoaded: failed to register in-memory wavebank %s! %x\n";                                             // 0x8209C530
constexpr const char* kStillUsedText = "AudioWavebank_c::Unload: cannot unload wavebank %s, it is still in use!\n";                                       // 0x8209C570
constexpr const char* kDestroyFailedText = "AudioWavebank_c::Unload: could not destroy wavebank %s! %x\n";                                                // 0x8209C5BC
constexpr const char* kNotificationText = "AudioWavebank_c::ProcessNotification: why are we recieving a %d notification for wavebank %s?\n";             // 0x8209C5F8
constexpr const char* kStreamFailedText = "AudioWavebank_c::Load: failed to create streaming wavebank %s! %x\n";                                          // 0x8209C6F8

const char* NameText(const AudioWavebank_c* self) {
  return msstd::StringData(&self->name);
}

// XACT's CreateStreamingWaveBank and CreateInMemoryWaveBank: the cue engine's wave bank of the bank's name loaded, its
// prepared notification queued, and its index kept in engineBank as XACT kept its bank object. kNotFound when the
// project has no such bank or the install lacks it.
cue::Result CreateEngineWaveBank(cue::Engine* engine, AudioWavebank_c* self) {
  const std::optional<uint32_t> bank = engine->FindWaveBank(NameText(self));
  if (!bank || !engine->LoadWaveBank(*bank)) {
    return cue::Result::kNotFound;
  }
  self->engineBank = *bank;
  return cue::Result::kOk;
}

// IXACTWaveBank::Destroy: the cue engine's wave bank unloaded. kNotFound for a bank that has none.
cue::Result DestroyEngineWaveBank(cue::Engine* engine, uint32_t bank) {
  if (bank == kNoEngineBank) {
    return cue::Result::kNotFound;
  }
  engine->UnloadWaveBank(bank);
  return cue::Result::kOk;
}

}  // namespace

// WavebankLoaded(file, size, bank): an in memory bank's data is ready and it is handed to the cue engine; a bank the
// engine cannot load is marked failed. Natively Load calls it at once: there is no read to wait for.
void WavebankLoaded([[maybe_unused]] uint32_t file, [[maybe_unused]] uint32_t size, void* bank) {
  auto* self = static_cast<AudioWavebank_c*>(bank);
  AudioSystem_c* system = AudioSystemGlobal();
  cue::Engine* engine = system->engine;
  if (engine == nullptr) {
    AudioSystem_c__PrintError(system, kNotReadyText);
    self->state = AudioWavebankState::kFailed;
    return;
  }
  const cue::Result result = CreateEngineWaveBank(engine, self);
  if (result != cue::Result::kOk) {
    AudioSystem_c__PrintWarning(system, kRegisterFailedText, NameText(self), static_cast<int32_t>(result));
    self->state = AudioWavebankState::kFailed;
    return;
  }
  self->state = AudioWavebankState::kLoaded;
}
DETIP_NATIVE(sub_82A6C5D0, WavebankLoaded);

// AudioWavebank_c::Unload(self): once the bank has been idle (its idle time above 0) the engine's bank is unloaded;
// before that the refusal is counted (and reported the first time).
void AudioWavebank_c__Unload(AudioWavebank_c* self) {
  if (self->idleTime > 0.0f) {
    self->state = AudioWavebankState::kUnloading;
    const cue::Result result = DestroyEngineWaveBank(AudioSystemGlobal()->engine, self->engineBank);
    if (result != cue::Result::kOk) {
      AudioSystem_c__PrintWarning(AudioSystemGlobal(), kDestroyFailedText, NameText(self), static_cast<int32_t>(result));
    }
    self->engineBank = kNoEngineBank;
    self->state = AudioWavebankState::kOpen;
    return;
  }
  if (self->unloadRefusals == 0) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kStillUsedText, NameText(self));
  }
  ++self->unloadRefusals;
}
DETIP_NATIVE(sub_82A6C6D8, AudioWavebank_c__Unload);

// AudioWavebank_c::ProcessNotification(self, notification): the wave bank prepared notification marks the bank
// prepared; any other is reported.
void AudioWavebank_c__ProcessNotification(AudioWavebank_c* self, const cue::Notification* notification) {
  const int32_t type = static_cast<int32_t>(notification->type);
  if (notification->type != cue::NotificationType::kWaveBankPrepared) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kNotificationText, type, NameText(self));
    return;
  }
  self->state = AudioWavebankState::kPrepared;
}
DETIP_NATIVE(sub_82A6C7E8, AudioWavebank_c__ProcessNotification);

// AudioWavebank_c::Load(self): the bank handed to the cue engine. A streaming bank goes at once; an in memory one went
// through the budget and a whole read first in the original, and natively goes straight to WavebankLoaded.
void AudioWavebank_c__Load(AudioWavebank_c* self) {
  if (self->streaming == 0) {
    WavebankLoaded(self->file, self->size, self);
    return;
  }
  const cue::Result result = CreateEngineWaveBank(AudioSystemGlobal()->engine, self);
  if (result != cue::Result::kOk) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kStreamFailedText, NameText(self), static_cast<int32_t>(result));
    self->state = AudioWavebankState::kFailed;
    return;
  }
  self->state = AudioWavebankState::kLoaded;
}
DETIP_NATIVE(sub_82A6C830, AudioWavebank_c__Load);

// AudioWavebank_c::~AudioWavebank_c(self): a prepared bank unloaded, the strings freed. (The original also closed the
// bank's file; natively there is none.)
void AudioWavebank_c__dtor(AudioWavebank_c* self) {
  if (self->state == AudioWavebankState::kPrepared) {
    self->required = kWavebankNotRequired;
    AudioWavebank_c__Unload(self);
  }
  msstd::std__basic_string_char___Tidy(&self->path, true, 0);
  msstd::std__basic_string_char___Tidy(&self->name, true, 0);
}
DETIP_NATIVE(sub_82A6CA08, AudioWavebank_c__dtor);

// WavebankOpened(file, size, bank): the bank is open; a bank wanted loaded loads now. Natively Open calls it at once
// with no file and no size.
void WavebankOpened(uint32_t file, uint32_t size, void* bank) {
  auto* self = static_cast<AudioWavebank_c*>(bank);
  const uint32_t required = self->required;
  self->file = file;
  self->state = AudioWavebankState::kOpen;
  self->size = size;
  if (required == kWavebankRequired) {
    AudioWavebank_c__Load(self);
  }
}
DETIP_NATIVE(sub_82A6CAA0, WavebankOpened);

// AudioWavebank_c::Open(self): the bank open at once. The original opened its file here (through the game's
// asynchronous open callback); the cue engine finds the installed bank by name, so natively there is nothing to open.
void AudioWavebank_c__Open(AudioWavebank_c* self) {
  self->state = AudioWavebankState::kOpening;
  WavebankOpened(kNoWavebankFile, 0, self);
}
DETIP_NATIVE(sub_82A6CC00, AudioWavebank_c__Open);

// AudioWavebank_c::Tick(self, seconds): a new bank opens; an open one wanted loaded loads; a prepared one no longer
// wanted unloads, and one only required (not kept) unloads once it has been idle past the system's time out. The idle
// time counts up while the bank is open and unwanted, or prepared.
void AudioWavebank_c__Tick(AudioWavebank_c* self, float seconds) {
  bool count = false;
  if (self->state == AudioWavebankState::kNew) {
    AudioWavebank_c__Open(self);
  } else if (self->state == AudioWavebankState::kOpen) {
    const uint32_t required = self->required;
    if (required < kWavebankRequired) {
      count = true;
    } else if (required <= kWavebankRequiredAndKept) {
      AudioWavebank_c__Load(self);
    }
  } else if (self->state == AudioWavebankState::kPrepared) {
    const uint32_t required = self->required;
    if (required < kWavebankRequired) {
      AudioWavebank_c__Unload(self);
    } else if (required == kWavebankRequired) {
      const float timeOut = AudioSystemGlobal()->wavebankTimeOut;
      if (timeOut > 0.0f && self->idleTime > timeOut) {
        self->required = kWavebankNotRequired;
        AudioWavebank_c__Unload(self);
      }
    }
    count = true;
  }
  if (count) {
    self->idleTime += seconds;
  }
}
DETIP_NATIVE(sub_82A6CCE0, AudioWavebank_c__Tick);

// AudioWavebank_c::AudioWavebank_c(self, desc, folder, owner): a new bank of the record. The original also built the
// bank's file path from the folder and the record's file name; natively no file is opened, so the path stays empty.
// Returns self.
AudioWavebank_c* AudioWavebank_c__AudioWavebank_c(AudioWavebank_c* self, const audioDatabaseWavebank_s* desc, [[maybe_unused]] const char* folder, uint32_t owner) {
  msstd::std__basic_string_char__basic_string(&self->name, desc->name);
  self->idleTime = 0.0f;
  self->owner = owner;
  self->engineBank = kNoEngineBank;
  self->required = kWavebankNotRequired;
  self->state = AudioWavebankState::kNew;
  self->id = desc->id;
  msstd::std__basic_string_char___Tidy(&self->path, false, 0);
  self->file = kNoWavebankFile;
  self->streaming = desc->isStreaming;
  self->physical = desc->isCompressed;
  self->data = nullptr;
  self->size = 0;
  self->unloadRefusals = 0;
  return self;
}
DETIP_NATIVE(sub_82A6CDB0, AudioWavebank_c__AudioWavebank_c);

// std::string::append(self, count, ch): count copies of ch appended (one stored directly, more by memset), the string
// grown first; a length error past the largest size. Returns self.
msstd::msString_s* std__basic_string_char__append_uint_char(msstd::msString_s* self, uint32_t count, char ch) {
  if (!(~self->size > count)) {
    msstd::RaiseLengthError(msstd::kStringTooLongText);
  }
  if (count == 0) {
    return self;
  }
  const uint32_t newSize = count + self->size;
  if (!msstd::std__basic_string_char___Grow(self, newSize, false)) {
    return self;
  }
  const uint32_t size = self->size;
  if (count == 1) {
    msstd::StringData(self)[size] = ch;
  } else {
    std::memset(msstd::StringData(self) + size, static_cast<unsigned char>(ch), count);
  }
  self->size = newSize;
  msstd::StringData(self)[newSize] = 0;
  return self;
}
DETIP_NATIVE(sub_82A6CB30, std__basic_string_char__append_uint_char);

}  // namespace detip::native::fwaudio
