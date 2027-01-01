// audiosubmixvoice, native (stage 1 lib/fwaudio/audiosubmixvoice.cpp): AudioSubmixVoice_c, the base of every submix
// voice (3D, cluster, reverb, volume, multi). It holds the voice's bus, the voices it sends to (each referenced while
// connected), a count of the sounds routed through it, the channel count with the speaker azimuths that match it, and
// the speaker table and special effect PrepareChannelMapData sets up. The vector of voices' library functions are here
// too, and the helpers every voice's Create and Update share in place of XAudio's submix voice calls.
//
// XAudio's submix voice is a mixer bus (platform::audio): XAudioCreateSubmixVoice is CreateBus with the effect chain's
// effects and the sends, GetVoiceState's running and pending bits are BusIdle, Release is DestroyBus, and
// SetVoiceOutputVolume sets the bus's send matrices again.

#include <algorithm>
#include <array>
#include <memory>
#include <utility>
#include <vector>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/submix.h"
#include "lib/fwaudio/submix_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kUnknown63CDefault = 2.0f;  // 0x8209CA64
constexpr uint32_t kSendsReserved = 3;

constexpr const char* kChannelsText = "AudioSubmixVoice_c::SetChannelNum - Unsupported number of channels!";                                                       // 0x8209CA68
constexpr const char* kAddRefName = "AudioSubmixVoice_c::AddRef";                                                                                               // 0x8209CAE4
constexpr const char* kAddRefFormat = "%s (0x%x) - Increasing reference of submix voice to %d";                                                                 // 0x8209CAAC
constexpr const char* kReleaseName = "AudioSubmixVoice_c::Release";                                                                                             // 0x8209CB38
constexpr const char* kReleaseFormat = "%s (0x%x) - Decreasing reference of submix voice to %d";                                                                // 0x8209CB00
constexpr const char* kCanBeDeletedName = "AudioSubmixVoice_c::CanBeDeleted";                                                                                   // 0x8209CBDC
constexpr const char* kCanBeDeletedFormat = "%s - Retrieved state 0x%x for submix voice 0x%x.";                                                                 // 0x8209CBA8
constexpr const char* kStillReferencedText = "AudioSubmixVoice_c::~AudioSubmixVoice_c - Deleting a submix voice (0x%08x) that is still being referenced (%d refs, %d connections).";  // 0x8209CC50
constexpr const char* kDtorFormat = "AudioSubmixVoice_c::~AudioSubmixVoice_c (0x%x) - Audio submix voice destructor";                                            // 0x8209CC00
constexpr const char* kCtorFormat = "AudioSubmixVoice_c::AudioSubmixVoice_c (0x%x) - Audio submix voice constructor";                                            // 0x8209CD30
constexpr const char* kBadEffectText = "AudioSubmixVoice_c::PrepareChannelMapData - Invalid special effect type (%d)";                                           // 0x8209CB58

// The speaker azimuth tables of the audio system's channelAzimuths (+0x9C): one channel's at +0, two channels' at +1,
// four channels' at +3, six channels' at +7.
constexpr uint32_t kMonoAzimuths = 0;
constexpr uint32_t kStereoAzimuths = 1;
constexpr uint32_t kQuadAzimuths = 3;
constexpr uint32_t kSixChannelAzimuths = 7;

// XAUDIOVOICESTATE's bits CanBeDeleted prints: the voice is still running (the bus is not idle).
constexpr uint32_t kVoiceStateRunning = 1;

// PrepareChannelMapData's speaker table (0x82B9CF00): six (channel, volume) speakers a channel count, from one channel.
// A volume of -1, -2 or -3 is a sentinel: -1 an unused speaker, -2 and -3 the ones the game's values may set, with the
// system's defaults when they do not.
constexpr float kSentinelUnused = -1.0f;  // 0x8209CA58
constexpr float kSentinelFirst = -2.0f;   // 0x8209CA5C
constexpr float kSentinelSecond = -3.0f;  // 0x8209CA60
constexpr float kPercent = 0.01f;         // 0x82049DF0
constexpr float kFullVolume = 1.0f;       // 0x82000AB0
constexpr uint32_t kMaxTableChannels = 6;

constexpr AudioSubmixSpeaker_s kSpeakerTable[kMaxTableChannels][kSubmixSpeakers] = {
    {{0, 1.0f}, {0, 1.0f}, {0, 1.0f}, {-1, -1.0f}, {-1, -1.0f}, {-1, -1.0f}},
    {{0, 1.0f}, {1, 1.0f}, {-1, -1.0f}, {-1, -1.0f}, {0, -2.0f}, {1, -3.0f}},
    {{-1, -1.0f}, {-1, -1.0f}, {-1, -1.0f}, {-1, -1.0f}, {-1, -1.0f}, {-1, -1.0f}},
    {{0, 1.0f}, {1, 1.0f}, {-1, -1.0f}, {-1, -1.0f}, {2, 1.0f}, {3, 1.0f}},
    {{-1, -1.0f}, {-1, -1.0f}, {-1, -1.0f}, {-1, -1.0f}, {-1, -1.0f}, {-1, -1.0f}},
    {{0, 1.0f}, {1, 1.0f}, {2, 1.0f}, {3, 1.0f}, {4, 1.0f}, {5, 1.0f}},
};

// Which of the game's speaker percentages each speaker takes; the fourth (the LFE) keeps the table's volume.
constexpr int32_t kSpeakerPercent[kSubmixSpeakers] = {0, 1, 2, -1, 3, 4};

// The audio system's default volumes (speakerVolumes, +0x120) for a sentinel left in place.
constexpr uint32_t kStereoFirstDefault = 0;   // +0x120
constexpr uint32_t kStereoSecondDefault = 1;  // +0x124
constexpr uint32_t kMonoFirstDefault = 2;     // +0x128
constexpr uint32_t kMonoSecondDefault = 3;    // +0x12C

// The special effects a description makes, by its kind: below 2 a line pass, 3 one that uses a speaker.
constexpr uint32_t kLinePassKinds = 2;
constexpr uint32_t kUseSpeakerKind = 3;

// A percentage as a volume.
float PercentVolume(int32_t value) {
  return static_cast<float>(value) * kPercent;
}

// A positive percentage for one speaker's volume, capped at full volume; one of 0 or less leaves the volume, unless it
// is still the sentinel, which then takes the system's default.
void SetSpeakerVolume(AudioSubmixVoice_c* self, uint32_t speaker, int32_t value, float sentinel, uint32_t fallback) {
  float& volume = self->speakers[speaker].volume;
  if (value > 0) {
    volume = PercentVolume(value);
    volume = std::min(volume, kFullVolume);
  } else if (volume == sentinel) {
    volume = self->system->speakerVolumes[fallback];
  }
}

// The same without a fallback, the speaker's channel set first: only a positive percentage sets the speaker.
void SetSpeakerIfGiven(AudioSubmixVoice_c* self, uint32_t speaker, int32_t channel, int32_t value) {
  if (value <= 0) {
    return;
  }
  self->speakers[speaker].channel = channel;
  float& volume = self->speakers[speaker].volume;
  volume = PercentVolume(value);
  volume = std::min(volume, kFullVolume);
}

// The bus a send goes to: the send's voice's, the master bus for null (the mastering voice).
platform::audio::BusId SendBus(const AudioSubmixVoice_c* send) {
  return send != nullptr ? send->voice : platform::audio::MasterBus();
}

// The map a send of the voice is made with: the voice map for a submix voice, the master map for the mastering voice.
const AudioChannelMap_s& SendMap(const AudioSubmixVoice_c* self, const AudioSubmixVoice_c* send) {
  return send != nullptr ? self->voiceMap : self->masterMap;
}

// The voice's sends as the mixer takes them: each send's map, its volumes changed by the volume map given for it,
// as a matrix from the voice's channels to its bus's. Entries past either side's channels have nowhere to go.
std::vector<platform::audio::Send> BuildSends(const AudioSubmixVoice_c* self, std::span<const AudioOutputVolume_s> volumes) {
  std::vector<platform::audio::Send> sends;
  const uint32_t count = msstd::vector::Size(&self->sends);
  for (uint32_t index = 0; index < count; ++index) {
    const AudioSubmixVoice_c* target = self->sends.first[index];
    const AudioChannelMap_s& map = SendMap(self, target);
    std::array<AudioChannelMapEntry_s, kSubmixMapEntries> entries{};
    const uint32_t entryCount = std::min<uint32_t>(map.count, kSubmixMapEntries);
    for (uint32_t entry = 0; entry < entryCount; ++entry) {
      entries[entry] = map.entries[entry];
    }
    for (const AudioOutputVolume_s& output : volumes) {
      if (output.output != index || !output.volumes) {
        continue;
      }
      for (uint32_t entry = 0; entry < output.volumes->count; ++entry) {
        const AudioChannelMapEntry_s& change = output.volumes->entries[entry];
        if (change.input < entryCount) {
          entries[change.input].volume = change.volume;
        }
      }
    }
    platform::audio::Send send;
    send.bus = SendBus(target);
    send.inputs = platform::audio::BusChannels(self->voice);
    send.outputs = platform::audio::BusChannels(send.bus);
    for (uint32_t entry = 0; entry < entryCount; ++entry) {
      if (entries[entry].input < send.inputs && entries[entry].output < send.outputs) {
        send.At(entries[entry].input, entries[entry].output) = entries[entry].volume;
      }
    }
    sends.push_back(send);
  }
  return sends;
}

}  // namespace

// std::vector<AudioSubmixVoice_c*>::erase(result, self, first, last): the voices from first up to last taken out, the
// rest moved down. The result is first. Returns result.
msstd::msVectorIterator_s<AudioSubmixVoicePtrVector_s>* std__vector_AudioSubmixVoice_cPtr__erase_it_it(msstd::msVectorIterator_s<AudioSubmixVoicePtrVector_s>* result, AudioSubmixVoicePtrVector_s* self, msstd::msVectorIterator_s<AudioSubmixVoicePtrVector_s> first, msstd::msVectorIterator_s<AudioSubmixVoicePtrVector_s> last) {
  msstd::vector::EraseRange(self, first.element, last.element);
  *result = first;
  return result;
}
DETIP_NATIVE(sub_82A4B590, std__vector_AudioSubmixVoice_cPtr__erase_it_it);

// std::vector<AudioSubmixVoice_c*>::clear(self): erase(begin, end).
void std__vector_AudioSubmixVoice_cPtr__clear(AudioSubmixVoicePtrVector_s* self) {
  msstd::msVectorIterator_s<AudioSubmixVoicePtrVector_s> erased;
  std__vector_AudioSubmixVoice_cPtr__erase_it_it(&erased, self, {self, self->first.get()}, {self, self->last.get()});
}
DETIP_NATIVE(sub_82A4BAB0, std__vector_AudioSubmixVoice_cPtr__clear);

// AudioSubmixVoice_c::SetChannelNum(self, channels): one, two, four or six channels with the system's speaker azimuths
// for that count; any other count is an error and falls back to one. The count in use.
int32_t AudioSubmixVoice_c__SetChannelNum(AudioSubmixVoice_c* self, int32_t channels) {
  self->channels = channels;
  uint32_t azimuths;
  switch (channels) {
    case 1:
      azimuths = kMonoAzimuths;
      break;
    case 2:
      azimuths = kStereoAzimuths;
      break;
    case 4:
      azimuths = kQuadAzimuths;
      break;
    case 6:
      azimuths = kSixChannelAzimuths;
      break;
    default:
      AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kChannelsText);
      self->channels = 1;
      azimuths = kMonoAzimuths;
      break;
  }
  self->channelAzimuths = &self->system->channelAzimuths[azimuths];
  return self->channels;
}
DETIP_NATIVE(sub_82A6E7C8, AudioSubmixVoice_c__SetChannelNum);

// AudioSubmixVoice_c::AddRef(self): one more sound or voice routed through the voice. The new count.
int32_t AudioSubmixVoice_c__AddRef(AudioSubmixVoice_c* self) {
  const int32_t count = self->refCount + 1;
  self->refCount = count;
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(self->system, kAddRefFormat, kAddRefName, AddressText(self), count);
  }
  return self->refCount;
}
DETIP_NATIVE(sub_82A6E868, AudioSubmixVoice_c__AddRef);

// AudioSubmixVoice_c::Release(self): one fewer, never below zero. The new count.
int32_t AudioSubmixVoice_c__Release(AudioSubmixVoice_c* self) {
  const int32_t count = self->refCount;
  if (count > 0) {
    const int32_t released = count - 1;
    self->refCount = released;
    if (AudioDebugShowSubmixInfo()) {
      AudioSystem_c__PrintInfo(self->system, kReleaseFormat, kReleaseName, AddressText(self), released);
    }
  }
  return self->refCount;
}
DETIP_NATIVE(sub_82A6E8D0, AudioSubmixVoice_c__Release);

// AudioSubmixVoice_c::CanBeDeleted(self): true once nothing references the voice and its bus has nothing left to mix
// (XAudio's voice state neither running nor with buffers pending).
bool AudioSubmixVoice_c__CanBeDeleted(AudioSubmixVoice_c* self) {
  if (self->refCount != 0) {
    return false;
  }
  if (!self->voice) {
    return true;
  }
  const bool idle = platform::audio::BusIdle(self->voice);
  const uint32_t state = idle ? 0 : kVoiceStateRunning;
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(self->system, kCanBeDeletedFormat, kCanBeDeletedName, state, AddressText(self));
  }
  return idle;
}
DETIP_NATIVE(sub_82A6ED68, AudioSubmixVoice_c__CanBeDeleted);

// AudioSubmixVoice_c::~AudioSubmixVoice_c(self): the bus destroyed and the special effect deleted, every voice sent to
// released, the sends emptied and freed. A voice still referenced is reported first.
void AudioSubmixVoice_c__dtor(AudioSubmixVoice_c* self) {
  const int32_t refs = self->refCount;
  self->vtable = AudioSubmixVoiceFuncs();
  if (refs != 0) {
    AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kStillReferencedText, AddressText(self), refs, static_cast<int32_t>(msstd::vector::Size(&self->sends)));
  }
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(self->system, kDtorFormat, AddressText(self));
  }
  if (self->voice) {
    platform::audio::DestroyBus(self->voice);
  }
  if (AudioSpecialEffect_c* effect = self->effect) {
    effect->vtable->deletingDtor(effect, 1);
  }
  for (Ptr<AudioSubmixVoice_c>* it = self->sends.first; it != self->sends.last.get(); ++it) {
    if (AudioSubmixVoice_c* send = *it) {
      AudioSubmixVoice_c__Release(send);
    }
  }
  std__vector_AudioSubmixVoice_cPtr__clear(&self->sends);
  msstd::vector::Tidy(&self->sends);
}
DETIP_NATIVE(sub_82A6EE10, AudioSubmixVoice_c__dtor);

// AudioSubmixVoice_c's scalar deleting destructor(self, flags): freed through the audio system's free callback when
// flags bit 0 is set. Returns self.
AudioSubmixVoice_c* AudioSubmixVoice_c__scalar_deleting_dtor(AudioSubmixVoice_c* self, uint32_t flags) {
  AudioSubmixVoice_c__dtor(self);
  if ((flags & 1) != 0 && self != nullptr) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A6EF70, AudioSubmixVoice_c__scalar_deleting_dtor);

// AudioSubmixVoice_c::AudioSubmixVoice_c(self, workspace): a voice of the workspace (its DSP and listener managers), no
// bus yet, no listener or owner, room for three sends. Returns self.
AudioSubmixVoice_c* AudioSubmixVoice_c__AudioSubmixVoice_c(AudioSubmixVoice_c* self, AudioWorkspace_c* workspace) {
  self->vtable = AudioSubmixVoiceFuncs();
  AudioSystem_c* system = AudioSystem_c__Instance();
  self->workspace = workspace;
  self->system = system;
  self->dsp = workspace->dsp;
  self->listeners = workspace->listeners;
  self->voice = {};
  self->sends.first = nullptr;
  self->sends.last = nullptr;
  self->sends.end = nullptr;
  self->unknown_63C = kUnknown63CDefault;
  self->channelAzimuths = nullptr;
  self->listenerId = kNoListener;
  self->effect = nullptr;
  self->channels = 0;
  self->refCount = 0;
  self->owned = 0;
  self->owner = kNoListener;
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(self->system, kCtorFormat, AddressText(self));
  }
  msstd::vector::Reserve(&self->sends, kSendsReserved, kMaxVectorWords);
  if (!self->sends.first || msstd::vector::Capacity(&self->sends) < kSendsReserved) {
    AudioSystem_c__OutOfMemory(self->system, 0);
  }
  return self;
}
DETIP_NATIVE(sub_82A6EFD8, AudioSubmixVoice_c__AudioSubmixVoice_c);

// AudioSubmixVoice_c::PrepareChannelMapData(self, channels, levels, percents, effect): with a special effect described
// for a one channel voice, the effect it asks for (a line pass, or one that uses a speaker) made and prepared;
// otherwise the six speakers taken from the channel count's row of the table, each one not a sentinel set to its
// percentage of percents, and for one or two channels the game's levels (percentages) set on top, capped at full volume,
// with the system's defaults where a sentinel is left.
void AudioSubmixVoice_c__PrepareChannelMapData(AudioSubmixVoice_c* self, int32_t channels, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect) {
  if (channels == 1 && effect->kind != -1) {
    const uint32_t kind = static_cast<uint32_t>(effect->kind);
    AudioSpecialEffect_c* made = nullptr;
    if (kind < kLinePassKinds) {
      if (void* memory = AudioWavebank_c__operator_new(static_cast<uint32_t>(sizeof(AudioSpecialEffectLinePass_c)))) {
        made = AudioSpecialEffectLinePass_c__AudioSpecialEffectLinePass_c(static_cast<AudioSpecialEffectLinePass_c*>(memory), effect);
      }
    } else if (kind == kUseSpeakerKind) {
      if (void* memory = AudioWavebank_c__operator_new(static_cast<uint32_t>(sizeof(AudioSpecialEffectUseSpeaker_c)))) {
        made = AudioSpecialEffectUseSpeaker_c__AudioSpecialEffectUseSpeaker_c(static_cast<AudioSpecialEffectUseSpeaker_c*>(memory), effect);
      }
    } else {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kBadEffectText, effect->kind);
      return;
    }
    self->effect = made;
    if (made == nullptr) {
      AudioSystem_c__OutOfMemory(self->system, 0);
    }
    if (AudioSpecialEffect_c* prepared = self->effect) {
      prepared->vtable->prepareChannelMapData(prepared);
    }
    return;
  }

  const AudioSubmixSpeaker_s* row = kSpeakerTable[channels - 1];
  for (uint32_t speaker = 0; speaker < kSubmixSpeakers; ++speaker) {
    AudioSubmixSpeaker_s& pair = self->speakers[speaker];
    const float volume = row[speaker].volume;
    pair = row[speaker];
    if (volume == kSentinelUnused || volume == kSentinelFirst || volume == kSentinelSecond) {
      continue;
    }
    if (kSpeakerPercent[speaker] >= 0) {
      pair.volume = PercentVolume(percents[kSpeakerPercent[speaker]]);
    }
  }

  if (channels == 1) {
    SetSpeakerVolume(self, 0, levels[4], kSentinelFirst, kMonoFirstDefault);
    SetSpeakerVolume(self, 1, levels[5], kSentinelSecond, kMonoSecondDefault);
    SetSpeakerIfGiven(self, 4, 0, levels[6]);
    SetSpeakerIfGiven(self, 5, 0, levels[7]);
  } else if (channels == 2) {
    if (levels[0] > 0) {
      SetSpeakerIfGiven(self, 2, 0, levels[0]);
    } else {
      SetSpeakerIfGiven(self, 2, 1, levels[1]);
    }
    SetSpeakerVolume(self, 4, levels[2], kSentinelFirst, kStereoFirstDefault);
    SetSpeakerVolume(self, 5, levels[3], kSentinelSecond, kStereoSecondDefault);
  }
}
DETIP_NATIVE(sub_82A6E940, AudioSubmixVoice_c__PrepareChannelMapData);

// The base's vtable (0x8209CCD8), built on first use: every slot pure (_purecall on the guest, null here) but the
// scalar deleting destructor.
const AudioSubmixVoiceFuncs_s* AudioSubmixVoiceFuncs() {
  static const AudioSubmixVoiceFuncs_s* const funcs = [] {
    AudioSubmixVoiceFuncs_s table{};
    table.deletingDtor = AudioSubmixVoice_c__scalar_deleting_dtor;
    return New<AudioSubmixVoiceFuncs_s>(table);
  }();
  return funcs;
}

// ---------------------------------------------------------------------------------------------------------------------
// What the voices share in place of XAudio

void AudioSubmixVoice_c__ConnectSends(AudioSubmixVoice_c* self, const AudioSubmixVoicePtrVector_s* sends, int32_t count) {
  for (int32_t i = 0; i < count; ++i) {
    AudioSubmixVoice_c* voice = sends->first[i];
    if (voice != nullptr) {
      AudioSubmixVoice_c__AddRef(voice);
    }
    msstd::vector::PushBack(&self->sends, Ptr<AudioSubmixVoice_c>(voice), kMaxVectorWords);
  }
}

bool AudioSubmixVoice_c__CreateBus(AudioSubmixVoice_c* self, const AudioEffectChain_s* chain, const char* failText) {
  const platform::audio::BusId bus = platform::audio::CreateBus(static_cast<uint32_t>(self->channels));
  if (!bus) {
    AudioSystem_c__PrintLastAudioError(self->system, failText);
    return false;
  }
  if (chain != nullptr && chain->count != 0) {
    std::vector<std::shared_ptr<platform::audio::BusEffect>> effects;
    for (uint32_t index = 0; index < chain->count; ++index) {
      std::shared_ptr<platform::audio::BusEffect> effect;
      if (platform::audio::CreateBusEffect(bus, chain->inits[index], &effect) < 0 || !effect) {
        platform::audio::DestroyBus(bus);
        AudioSystem_c__PrintLastAudioError(self->system, failText);
        return false;
      }
      effects.push_back(std::move(effect));
    }
    platform::audio::SetBusEffects(bus, std::move(effects));
  }
  self->voice = bus;
  const std::vector<platform::audio::Send> sends = BuildSends(self, {});
  platform::audio::SetBusSends(bus, sends);
  return true;
}

bool AudioSubmixVoice_c__SetOutputVolumes(AudioSubmixVoice_c* self, std::span<const AudioOutputVolume_s> volumes) {
  if (!self->voice) {
    return false;
  }
  const std::vector<platform::audio::Send> sends = BuildSends(self, volumes);
  platform::audio::SetBusSends(self->voice, sends);
  return true;
}

}  // namespace detip::native::fwaudio
