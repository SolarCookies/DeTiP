// audiosoundbank, native (stage 1 lib/fwaudio/audiosoundbank.cpp): AudioSoundbank_c, one sound bank of the project.
// Its record's data is copied into fwaudio's memory, the bank is made from it, and each of its cues is registered with
// the audio system.
//
// XACT's IXACTEngine::CreateSoundBank is natively the cue engine's sound bank of the same name, which the engine read
// with the installed project (docs/native_audio.md 4.3, Project::soundBanks): the copy of the record's bytes is kept and
// freed as the original's, but nothing reads it. IXACTSoundBank::Stop and Destroy are the cue engine's StopSoundBank and
// DestroySoundBank.

#include <cstring>

#include "core/native.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/bank.h"
#include "lib/fwaudio/bank_pending.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/hash/elfhash.h"

namespace detip::native::fwaudio {

namespace {

constexpr uint32_t kNoId = 0xFFFFFFFFu;  // a record's id asking for the hash of its name
constexpr bool kStopImmediate = true;    // XACT_FLAG_SOUNDBANK_STOP_IMMEDIATE

constexpr const char* kStopFailedText = "AudioSoundbank_c::Stop: failed to stop soundbank \"%s\"! %x\n";                                    // 0x8209D250
constexpr const char* kDestroyFailedText = "AudioSoundbank_c::~AudioSoundbank_c: failed to destroy soundbank \"%s\" %x\n";                  // 0x8209D290
constexpr const char* kAllocFailedText = "AudioSoundbank_c::AudioSoundbank_c: failed to allocate %d bytes for raw soundbank data!\n";     // 0x8209D2E0
constexpr const char* kCreateFailedText = "AudioSoundbank_c::AudioSoundbank_c: XACT failed to create soundbank \"%s\" %x\n";              // 0x8209D340

const char* NameText(const AudioSoundbank_c* self) {
  return msstd::StringData(&self->name);
}

cue::Engine* Engine() {
  return AudioSystemGlobal()->engine;
}

// XACT's CreateSoundBank: the project's sound bank of the bank's name, its index kept in engineBank as XACT kept its
// bank object. kNotFound when the project has no such bank.
cue::Result CreateEngineSoundBank(cue::Engine* engine, AudioSoundbank_c* self) {
  const cue::Project& project = engine->project();
  const auto found = project.soundBankByName.find(NameText(self));
  if (found == project.soundBankByName.end()) {
    return cue::Result::kNotFound;
  }
  self->engineBank = found->second;
  return cue::Result::kOk;
}

}  // namespace

// AudioSoundbank_c::Stop(self): every cue of the bank stopped at once.
void AudioSoundbank_c__Stop(AudioSoundbank_c* self) {
  const cue::Result result = self->engineBank != kNoEngineBank ? Engine()->StopSoundBank(static_cast<uint16_t>(self->engineBank), kStopImmediate) : cue::Result::kNotFound;
  if (result != cue::Result::kOk) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kStopFailedText, NameText(self), static_cast<int32_t>(result));
  }
}
DETIP_NATIVE(sub_82A70260, AudioSoundbank_c__Stop);

// AudioSoundbank_c::~AudioSoundbank_c(self): the bank's cues destroyed, its data freed.
void AudioSoundbank_c__dtor(AudioSoundbank_c* self) {
  const cue::Result result = self->engineBank != kNoEngineBank ? Engine()->DestroySoundBank(static_cast<uint16_t>(self->engineBank)) : cue::Result::kNotFound;
  if (result != cue::Result::kOk) {
    AudioSystem_c__PrintError(AudioSystemGlobal(), kDestroyFailedText, NameText(self), static_cast<int32_t>(result));
  }
  FwAllocator::Free(self->data);
  msstd::std__basic_string_char___Tidy(&self->name, true, 0);
}
DETIP_NATIVE(sub_82A702E0, AudioSoundbank_c__dtor);

// AudioSoundbank_c::AudioSoundbank_c(self, desc, owner): a bank of the record, its id the record's (or the hash of its
// name), its data copied, the engine's bank found and each cue registered. Returns self.
AudioSoundbank_c* AudioSoundbank_c__AudioSoundbank_c(AudioSoundbank_c* self, const audioDatabaseSoundbank_s* desc, uint32_t owner) {
  self->owner = owner;
  self->data = nullptr;
  self->engineBank = kNoEngineBank;
  self->id = desc->id;
  msstd::std__basic_string_char__basic_string(&self->name, desc->name);
  if (self->id == kNoId) {
    self->id = hash::hashElfHashCaseInsensitive(desc->name);
  }
  void* data = FwAllocator::Allocate(desc->xsbSize);
  self->data = data;
  const uint32_t size = desc->xsbSize;
  if (data == nullptr) {
    AudioSystem_c__PrintError(AudioSystemGlobal(), kAllocFailedText, size);
    return self;
  }
  std::memcpy(data, desc->xsbData, size);
  const cue::Result result = CreateEngineSoundBank(Engine(), self);
  if (result != cue::Result::kOk) {
    AudioSystem_c__PrintError(AudioSystemGlobal(), kCreateFailedText, desc->name.get(), static_cast<int32_t>(result));
    return self;
  }
  for (uint32_t cue = 0; cue < desc->numCues; ++cue) {
    AudioSystem_c__RegisterCueInfo_audioDatabaseCue(AudioSystemGlobal(), &desc->cues[cue], self, owner);
  }
  return self;
}
DETIP_NATIVE(sub_82A70380, AudioSoundbank_c__AudioSoundbank_c);

}  // namespace detip::native::fwaudio
