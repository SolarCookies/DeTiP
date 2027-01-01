// audioworkspace, native (stage 1 lib/fwaudio/audioworkspace.cpp): AudioWorkspace_c, one world of sounds (the garden, a
// menu): the managers its sounds live in (DSP effects, sound sources, listeners, submix voices and paths), its volume,
// mute, pause and distance scalar, and the std::vector of the sounds playing in it, each a pair of the sound source and
// the cue. The linker also placed the vector<AudioDSPEffectID> code and fwaudio's operator new here. The sounds vector's
// library copies the guest's linker placed in other files (push_back, erase, _Tidy) are the shared code of
// fwaudio_std.h directly.
//
// The sound pairs and the DSP manager come from the game's operator new (native Allocate); the other managers from
// fwaudio's (the audio system's allocator). The managers' virtual calls are direct calls (the slot each stands for is
// noted).
//
// The file's twelve OVERDRIVEFX initializers are in fwaudio_overdrive_limits.cpp.

#include "core/native.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/listener_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kMinVolume = 0.0f;  // 0x8209A070
constexpr float kMaxVolume = 1.0f;  // 0x8209A074

constexpr const char* kNullSoundMessage = "AudioWorkspace_c::RemoveSound - Retrieved NULL pointer from the sounds vector.";                                      // 0x8209A118
constexpr const char* kMissingSoundMessage = "AudioWorkspace_c::RemoveSound - Cound not find the sound in the sounds vector (SS Hand: %d, S Hand: %d)";      // 0x8209A0B0
constexpr const char* kNullVolumeMessage = "AudioWorkspace_c::SetVolume - Retrieved NULL pointer from the sounds vector.";                                      // 0x8209A168

// Every element of the sounds vector in order (its end read again after each, as the original does); visit returns
// false to stop.
template <typename Visit>
void ForEachSound(AudioWorkspace_c* self, Visit visit) {
  for (Ptr<AudioWorkspaceSound_s>* element = self->sounds.first; element != self->sounds.last.get(); ++element) {
    if (!visit(element)) {
      return;
    }
  }
}

// A manager made with fwaudio's operator new and constructed for the workspace, null when the allocation failed.
template <typename Manager>
Manager* NewManager(AudioWorkspace_c* self, uint32_t bytes, Manager* (*construct)(Manager*, AudioWorkspace_c*)) {
  auto* memory = static_cast<Manager*>(AudioWavebank_c__operator_new(bytes));
  return memory != nullptr ? construct(memory, self) : nullptr;
}

}  // namespace

// AudioWorkspace_c::Tick(self, seconds): the workspace's managers updated: DSP effects, listeners, the clusters reset,
// the sound sources, then the submix voices. (The workspace manager passes the frame's seconds; nothing reads them.)
void AudioWorkspace_c__Tick(AudioWorkspace_c* self, float seconds) {
  (void)seconds;
  AudioDSPManager_c__Update(self->dsp);
  AudioListenerManager_c__Tick(self->listeners);
  AudioSubmixVoiceManager_c__ResetAllClusters(self->submixVoices);
  AudioSoundSourceManager_c__Update(self->sources);
  AudioSubmixVoiceManager_c__Update(self->submixVoices);
}
DETIP_NATIVE(sub_82A62830, AudioWorkspace_c__Tick);

// AudioWorkspace_c::Show3DCues(self, showText, drawRange): the sound source manager's debug display of the 3D cues.
void AudioWorkspace_c__Show3DCues(AudioWorkspace_c* self, bool showText, bool drawRange) {
  AudioSoundSourceManager_c__Show3DCues(self->sources, showText, drawRange);
}
DETIP_NATIVE(sub_82A62890, AudioWorkspace_c__Show3DCues);

// AudioWorkspace_c::StopAllSounds(self, flags): every sound of the workspace stopped through its source (the sound
// source manager's StopSound, slot 0x6C), the flags passed on; null pairs are skipped.
void AudioWorkspace_c__StopAllSounds(AudioWorkspace_c* self, uint32_t flags) {
  ForEachSound(self, [&](Ptr<AudioWorkspaceSound_s>* element) {
    if (AudioWorkspaceSound_s* sound = *element) {
      AudioSoundSourceManager_c__StopSound(self->sources, sound->source, sound->cue, flags);
    }
    return true;
  });
}
DETIP_NATIVE(sub_82A62898, AudioWorkspace_c__StopAllSounds);

// AudioWorkspace_c::PauseAllSounds(self, pause): every sound paused or resumed through its source (PauseSound, slot
// 0x70), then the paused byte set.
void AudioWorkspace_c__PauseAllSounds(AudioWorkspace_c* self, bool pause) {
  ForEachSound(self, [&](Ptr<AudioWorkspaceSound_s>* element) {
    if (AudioWorkspaceSound_s* sound = *element) {
      AudioSoundSourceManager_c__PauseSound(self->sources, sound->source, sound->cue, pause ? 1 : 0);
    }
    return true;
  });
  self->paused = pause ? 1 : 0;
}
DETIP_NATIVE(sub_82A62948, AudioWorkspace_c__PauseAllSounds);

// AudioWorkspace_c::RemoveSound(self, source, cue): the first pair of the cue (whatever its source) freed and erased
// from the sounds vector; a warning for each null pair passed, and one naming the source and cue when none matches.
void AudioWorkspace_c__RemoveSound(AudioWorkspace_c* self, int32_t source, uint32_t cue) {
  bool removed = false;
  ForEachSound(self, [&](Ptr<AudioWorkspaceSound_s>* element) {
    AudioWorkspaceSound_s* sound = *element;
    if (sound == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNullSoundMessage);
      return true;
    }
    if (sound->cue != cue) {
      return true;
    }
    removed = true;
    native::Free(sound);
    msstd::vector::Erase(&self->sounds, element);
    return false;
  });
  if (removed) {
    return;
  }
  AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kMissingSoundMessage, source, static_cast<int32_t>(cue));
}
DETIP_NATIVE(sub_82A62A00, AudioWorkspace_c__RemoveSound);

// AudioWorkspace_c::SetVolume(self, volume): the workspace's volume, clamped to 0 to 1 (a NaN is kept, as the original
// compares), and every sound's volume updated; a warning for each null pair.
void AudioWorkspace_c__SetVolume(AudioWorkspace_c* self, float volume) {
  if (volume < kMinVolume) {
    volume = kMinVolume;
  } else if (volume > kMaxVolume) {
    volume = kMaxVolume;
  }
  self->volume = volume;
  ForEachSound(self, [&](Ptr<AudioWorkspaceSound_s>* element) {
    if (AudioWorkspaceSound_s* sound = *element) {
      AudioSoundSourceManager_c__UpdateSoundVolume(self->sources, sound->source, sound->cue);
    } else {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNullVolumeMessage);
    }
    return true;
  });
}
DETIP_NATIVE(sub_82A62B00, AudioWorkspace_c__SetVolume);

// AudioWorkspace_c::~AudioWorkspace_c(self): while sounds remain, all stopped at once and the notifications, sources
// and voices ticked until they finish; then the managers destroyed (paths, listeners, sound sources, submix voices, DSP)
// and the vector freed.
void AudioWorkspace_c__dtor(AudioWorkspace_c* self) {
  while (msstd::vector::Size(&self->sounds) != 0) {
    AudioWorkspace_c__StopAllSounds(self, 1);
    AudioSystem_c__NotificationTick(self->system, true);
    AudioSoundSourceManager_c__Update(self->sources);
    AudioSubmixVoiceManager_c__Update(self->submixVoices);
  }
  if (AudioPathManager_c* paths = self->paths) {
    AudioPathManager_c__scalar_deleting_dtor(paths, 1);
  }
  if (AudioListenerManager_c* listeners = self->listeners) {
    AudioListenerManager_c__vector_deleting_dtor(listeners, 1);
  }
  if (AudioSoundSourceManager_c* sources = self->sources) {
    AudioSoundSourceManager_c__scalar_deleting_dtor(sources, 1);
  }
  if (AudioSubmixVoiceManager_c* voices = self->submixVoices) {
    AudioSubmixVoiceManager_c__dtor(voices);
    AudioSpecialEffect_c__operator_delete(voices);
  }
  if (AudioDSPManager_c* dsp = self->dsp) {
    AudioDSPManager_c__vector_deleting_dtor(dsp, 1);
  }
  msstd::vector::Tidy(&self->sounds);
}
DETIP_NATIVE(sub_82A62BE0, AudioWorkspace_c__dtor);

// std::vector<AudioDSPEffectID>::insert(result, self, where, value): one id inserted before where. The result is the
// iterator to it. Returns result.
msstd::msVectorIterator_s<AudioDSPEffectIdVector_s>* std__vector_AudioDSPEffectID__insert(msstd::msVectorIterator_s<AudioDSPEffectIdVector_s>* result, AudioDSPEffectIdVector_s* self, uint32_t* where, const uint32_t* value) {
  const uint32_t offset = msstd::vector::Size(self) != 0 ? static_cast<uint32_t>(where - self->first.get()) : 0;
  std__vector_AudioDSPEffectID___Insert_n(self, where, 1, value);
  *result = {self, self->first.get() + offset};
  return result;
}
DETIP_NATIVE(sub_82A63030, std__vector_AudioDSPEffectID__insert);

// std::vector<AudioDSPEffectID>::push_back(self, value): the id appended, through insert at the end when the storage is
// full.
void std__vector_AudioDSPEffectID__push_back(AudioDSPEffectIdVector_s* self, const uint32_t* value) {
  if (self->first && msstd::vector::Size(self) < msstd::vector::Capacity(self)) {
    *self->last = *value;
    ++self->last;
    return;
  }
  msstd::msVectorIterator_s<AudioDSPEffectIdVector_s> inserted;
  std__vector_AudioDSPEffectID__insert(&inserted, self, self->last, value);
}
DETIP_NATIVE(sub_82A63110, std__vector_AudioDSPEffectID__push_back);

// AudioWorkspace_c::AudioWorkspace_c(self, id): a workspace at full volume and distance scale, unmuted and unpaused,
// with its five managers (an out of memory report when any is missing), its DSP manager set up from the audio system,
// and, when the audio system asks for it, a DSP chain of one empty effect (the DSP manager's CreateDSPChain, slot 0x08).
// Returns self.
AudioWorkspace_c* AudioWorkspace_c__AudioWorkspace_c(AudioWorkspace_c* self, uint32_t id) {
  self->system = AudioSystem_c__Instance();
  self->id = id;
  self->sounds.first = nullptr;
  self->sounds.last = nullptr;
  self->sounds.end = nullptr;
  self->volume = kMaxVolume;
  self->muted = 0;
  self->distanceScalar = kMaxVolume;
  self->paused = 0;
  self->listeners = nullptr;
  self->sources = nullptr;
  self->submixVoices = nullptr;
  self->paths = nullptr;
  self->dsp = nullptr;
  auto* dsp = static_cast<AudioDSPManager_c*>(native::Allocate(AudioDSPManager_c__SizeOf()));
  self->dsp = dsp != nullptr ? AudioDSPManager_c__AudioDSPManager_c(dsp, self) : nullptr;
  self->sources = NewManager(self, AudioSoundSourceManager_c__SizeOf(), AudioSoundSourceManager_c__AudioSoundSourceManager_c);
  self->listeners = NewManager(self, static_cast<uint32_t>(sizeof(AudioListenerManager_c)), AudioListenerManager_c__AudioListenerManager_c);
  self->submixVoices = NewManager(self, AudioSubmixVoiceManager_c__SizeOf(), AudioSubmixVoiceManager_c__AudioSubmixVoiceManager_c);
  AudioPathManager_c* paths = NewManager(self, AudioPathManager_c__SizeOf(), AudioPathManager_c__AudioPathManager_c);
  self->paths = paths;
  if (!self->dsp || !self->listeners || !self->sources || !self->submixVoices || paths == nullptr) {
    AudioSystem_c__OutOfMemory(AudioSystem_c__Instance(), 0);
  }
  AudioDSPManager_c__Init(self->dsp, AudioSystem_c__Instance()->reverbVoiceFlags);
  if (self->system->defaultDspChain != 0) {
    AudioDSPEffectIdVector_s effects{};
    const uint32_t none = 0;
    std__vector_AudioDSPEffectID__push_back(&effects, &none);
    self->effectChain = AudioDSPManager_c__CreateDSPChain(self->dsp, &effects);
    msstd::vector::Tidy(&effects);
  }
  return self;
}
DETIP_NATIVE(sub_82A631B8, AudioWorkspace_c__AudioWorkspace_c);

// AudioWorkspace_c::AddSound(self, source, cue): a pair of the source and the cue appended to the sounds vector (an out
// of memory report when it cannot be made).
void AudioWorkspace_c__AddSound(AudioWorkspace_c* self, int32_t source, uint32_t cue) {
  auto* sound = static_cast<AudioWorkspaceSound_s*>(native::Allocate(sizeof(AudioWorkspaceSound_s)));
  if (sound == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return;
  }
  sound->source = source;
  sound->cue = cue;
  msstd::vector::PushBack(&self->sounds, Ptr<AudioWorkspaceSound_s>(sound), kMaxVectorWords);
}
DETIP_NATIVE(sub_82A63380, AudioWorkspace_c__AddSound);

// fwaudio's operator new(size) (IDA: AudioWavebank_c::operator new): the audio system's allocate callback.
void* AudioWavebank_c__operator_new(uint32_t size) {
  return FwAllocator::Allocate(size);
}
DETIP_NATIVE(sub_82A6C5B8, AudioWavebank_c__operator_new);

// std::vector<AudioDSPEffectID>::_Insert_n(self, where, count, value): count copies of the id inserted before where,
// the storage grown by half (or to fit) when it is full.
void std__vector_AudioDSPEffectID___Insert_n(AudioDSPEffectIdVector_s* self, uint32_t* where, uint32_t count, const uint32_t* value) {
  msstd::vector::InsertN(self, where, count, *value, kMaxVectorWords);
}
DETIP_NATIVE(sub_82A62CE8, std__vector_AudioDSPEffectID___Insert_n);

}  // namespace detip::native::fwaudio
