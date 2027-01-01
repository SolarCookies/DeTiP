// audiosoundsource, native (stage 1 lib/fwaudio/audiosoundsource.cpp): AudioSoundSource_c, the base every 3D point,
// 3D line, centre and multichannel source derives from. A source keeps the cues it plays in a std::map by sound handle
// and its loud sound sources in another: a loud sound is handed to a source of its own, so a handle not found among the
// cues is looked for down that chain. Most calls act on one sound by handle, or on every cue and then every loud
// source. A sound's volume is the source's volume times its workspace's volume times its own.
//
// The walks over the maps are the guest's checked iterator loops on the shared tree code (fwaudio_std.h); the debug
// build's ValidateContainer runs where the original runs it. AudioSoundSource_c::GetPlayingSoundsNum (0x82A55938) is
// with the sound source manager. The file's twelve OVERDRIVEFX initializers are in fwaudio_overdrive_limits.cpp.

#include "core/native.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/listener_pending.h"
#include "lib/fwaudio/source.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kDefaultVolume = 1.0f;  // 0x82B9CECC: the volume a new source starts at

constexpr int32_t kNoTag = -1;
constexpr uint32_t kUnset = 0xFFFFFFFFu;  // -1, what the constructor starts several fields at

constexpr const char* kEmptyText = "";  // 0x820A0E08
constexpr const char* kSetOwnHandleFormat = "AudioSoundSource_c::SetOwnHandle (0x%x) : Setting sound source handle to %d.";  // 0x8209B3F0
constexpr const char* kConnectNullText = "AudioSoundSource_c::ConnectAllCuesToSubmixVoices - Retrieved NULL cue pointer.";  // 0x8209B440
constexpr const char* kListenerNullText = "AudioSoundSource_c::UpdateAllCuesToListener - Retrieved NULL cue pointer.";  // 0x8209B490
constexpr const char* kDistanceNullText = "AudioSoundSource_c::SetDistanceForCues - Retrieved NULL cue pointer.";  // 0x8209B4E0
constexpr const char* kVolumesSourceNullText = "AudioSoundSource_c::UpdateAllSoundVolumes - Retrieved NULL pointer for the loud sound source.";  // 0x8209B528
constexpr const char* kVolumesCueNullText = "AudioSoundSource_c::UpdateAllSoundVolumes - Retrieved NULL pointer for the cue.";  // 0x8209B588
constexpr const char* kStopAllSourceNullText = "AudioSoundSource_c::StopAllSounds - Retrieved NULL pointer for the loud sound source.";  // 0x8209B5D8
constexpr const char* kStopAllCueNullText = "AudioSoundSource_c::StopAllSounds - Retrieved NULL pointer for the cue.";  // 0x8209B630
constexpr const char* kPauseAllSourceNullText = "AudioSoundSource_c::PauseAllSounds - Retrieved NULL pointer for the loud sound source.";  // 0x8209B678
constexpr const char* kPauseAllCueNullText = "AudioSoundSource_c::PauseAllSounds - Retrieved NULL pointer for the cue.";  // 0x8209B6D0
constexpr const char* kHandleSourceNullText = "AudioSoundSource_c::GetSoundHandle - Retrieved NULL pointer for the loud sound source.";  // 0x8209B720
constexpr const char* kHandleCueNullText = "AudioSoundSource_c::GetSoundHandle - Retrieved NULL cue pointer from the sounds map.";  // 0x8209B778
constexpr const char* kPlayingSourceNullText = "AudioSoundSource_c::GetPlayingSoundInstances - Retrieved NULL pointer for the loud sound source.";  // 0x8209B7D0
constexpr const char* kPlayingCueNullText = "AudioSoundSource_c::GetPlayingSoundInstances - Retrieved NULL cue pointer from the sounds map.";  // 0x8209B838
constexpr const char* kStoppingSourceNullText = "AudioSoundSource_c::GetStoppingSoundInstances - Retrieved NULL pointer for the loud sound source.";  // 0x8209B898
constexpr const char* kStoppingCueNullText = "AudioSoundSource_c::GetStoppingSoundInstances - Retrieved NULL cue pointer from the sounds map.";  // 0x8209B900
constexpr const char* kReverbSourceNullText = "AudioSoundSource_c::SetAllCuesReverbVolume - Retrieved NULL pointer for the loud sound source.";  // 0x8209B960
constexpr const char* kReverbCueNullText = "AudioSoundSource_c::SetAllCuesReverbVolume - Retrieved NULL cue pointer.";  // 0x8209B9C0
constexpr const char* kTagStopSourceNullText = "AudioSoundSource_c::StopSoundWithTag - Retrieved NULL pointer for the loud sound source.";  // 0x8209BA10
constexpr const char* kTagStopCueNullText = "AudioSoundSource_c::StopSoundWithTag - Retrieved NULL cue pointer.";  // 0x8209BA70
constexpr const char* kClearTagsSourceNullText = "AudioSoundSource_c::ClearAllTags - Retrieved NULL pointer for the loud sound source.";  // 0x8209BAB8
constexpr const char* kClearTagsCueNullText = "AudioSoundSource_c::ClearAllTags - Retrieved NULL cue pointer.";  // 0x8209BB10
constexpr const char* kPriorityMissingText = "AudioSoundSource_c::GetSoundPriority - Could not find the sound with handle %d.";  // 0x8209BB50
constexpr const char* kLoudnessMissingText = "AudioSoundSource_c::GetLoudnessFactor - Could not find the sound with handle %d.";  // 0x8209BBA0
constexpr const char* kSliderMissingText = "AudioSoundSource_c::GetSliderValue - Could not find the sound with handle %d.";  // 0x8209BBF8
constexpr const char* kTagMissingText = "AudioSoundSource_c::TagSound - Could not find the sound %d in the sound source.";  // 0x8209BC48
constexpr const char* kTagSourceNullText = "AudioSoundSource_c::TagSound - Retrieved NULL pointer for the loud sound source.";  // 0x8209BC98
constexpr const char* kTagCueNullText = "AudioSoundSource_c::TagSound - The cue pointer retrieved from the sounds map is NULL.";  // 0x8209BCF0
constexpr const char* kUpdateVolumeMissingText = "AudioSoundSource_c::UpdateSoundVolume - Could not find the sound with handle %d.";  // 0x8209BD48
constexpr const char* kStopMissingText = "AudioSoundSource_c::StopSound - Could not find the sound with handle %d.";  // 0x8209BDA0
constexpr const char* kStopCueNullText = "AudioSoundSource_c::StopSound - The cue pointer retrieved from the sounds map is NULL.";  // 0x8209BDF0
constexpr const char* kStopFormat = "AudioSoundSource_c::StopSound (0x%x - T: %d - F: %d) : Stopping %s (sound handle: %d)";  // 0x8209BE48
constexpr const char* kPauseMissingText = "AudioSoundSource_c::PauseSound - Could not find the sound with handle %d.";  // 0x8209BEA0
constexpr const char* kVolumeMissingText = "AudioSoundSource_c::GetSoundVolume - Could not find the sound with handle %d.";  // 0x8209BEF0
constexpr const char* kPlayingCueNullUpdateText = "AudioSoundSource_c::UpdatePlayingSounds - Retrieved NULL pointer for the cue.";  // 0x8209BF40
constexpr const char* kLoudSourceNullText = "AudioSoundSource_c::UpdateLoudSounds - Retrieved NULL pointer for the loud sound source.";  // 0x8209BF90
constexpr const char* kDetachMissingText = "AudioSoundSource_c::DetachCue - Could not find the sound %d in the sound source.";  // 0x8209BFF0
constexpr const char* kDetachCueNullText = "AudioSoundSource_c::DetachCue - The cue pointer retrieved from the sounds map is NULL.";  // 0x8209C048
constexpr const char* kLoudSuffix = " (LOUD)\n";  // 0x8209C0A0
constexpr const char* kLoudStillPlayingText = "AudioSoundSource_c::~AudioSoundSource_c - There are still %d sounds playing (loud sounds) on this sound source.";  // 0x8209C0B0
constexpr const char* kStillPlayingText = "AudioSoundSource_c::~AudioSoundSource_c - There are still %d sounds playing on this sound source.";  // 0x8209C120
constexpr const char* kCreateSoundName = "AudioSoundSource_c::CreateSound";  // 0x8209C21C
constexpr const char* kFoundFormat = "%s (0x%x - T: %d - F: %d) : Found %s in %s (sound handle: %d)";  // 0x8209C23C
constexpr const char* kChannelsText = "AudioSoundSource_c::CreateSound - The sound source has %d channels and the sound has %d channels.";  // 0x8209C280

// AudioSystem_c::AudioSystemError with the sound handle as its argument.
void ReportHandle(AudioSoundSource_c* source, uint32_t level, const char* text, uint32_t handle) {
  AudioSystem_c__AudioSystemError(source->system, level, text, handle);
}

// The debug build's check of the source's cue map.
void ValidateCues(AudioSoundSource_c* self) {
  ValidateContainer_map_uint_AudioCueInstance_cPtr(&self->cues);
}

void ValidateCuesConst(AudioSoundSource_c* self) {
  ValidateContainer_map_uint_AudioCueInstance_cPtr_const(&self->cues);
}

// A range for over one of the source's maps: visit gets each node.
template <typename Map, typename Visit>
void WalkNodes(Map* map, Visit visit) {
  for (typename Map::Node* node = map->head->left; node != map->head.get(); node = msstd::tree::Next(node)) {
    visit(node);
  }
}

// The same walk with a null value reported with nullText instead of visited.
template <typename Map, typename Visit>
void ForEachValue(AudioSoundSource_c* self, Map* map, const char* nullText, Visit visit) {
  WalkNodes(map, [&](typename Map::Node* node) {
    if (node->value) {
      visit(node->value.get());
    } else {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, nullText);
    }
  });
}

// The cue of handle on source or down its chain of loud sources. source is left at the source that holds it, or at the
// last one of the chain when none does (the cue is then null).
AudioCueInstance_c* FindCueInChain(AudioSoundSource_c*& source, uint32_t handle) {
  for (;;) {
    AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(source, handle);
    if (cue != nullptr) {
      return cue;
    }
    AudioSoundSource_c* loud = AudioSoundSource_c__GetLoudSoundSource(source, handle);
    if (loud == nullptr) {
      return nullptr;
    }
    source = loud;
  }
}

// The volume of the source's workspace, 1 when it has none.
float WorkspaceVolume(const AudioSoundSource_c* source) {
  if (static_cast<int32_t>(source->workspaceId) == -1) {
    return 1.0f;
  }
  return AudioWorkspaceManager_c__GetVolume(AudioWorkspaceManager_c__Instance(), source->workspaceId);
}

// Whether a cue state is one GetStoppingSoundInstances counts (0, 6 and 7).
bool IsStoppedState(int32_t state) {
  return state == 0 || state == 6 || state == 7;
}

// GetPlayingSoundInstances and GetStoppingSoundInstances: the cues of cue id id in the wanted state. Retail quirk: each
// loud source is asked for its own count, which is thrown away, so only this source's cues are counted.
uint32_t CountInstances(AudioSoundSource_c* self, uint32_t id, bool stopped, const char* cueNullText, const char* sourceNullText, uint32_t (*countOnSource)(AudioSoundSource_c*, uint32_t)) {
  uint32_t count = 0;
  ForEachValue(self, &self->cues, cueNullText, [&](AudioCueInstance_c* cue) {
    if (AudioCueInstance_c__CueId(cue) == id && IsStoppedState(AudioCueInstance_c__State(cue)) == stopped) {
      ++count;
    }
  });
  ValidateCues(self);
  ForEachValue(self, &self->loudSources, sourceNullText, [&](AudioSoundSource_c* source) { countOnSource(source, id); });
  return count;
}

}  // namespace

// AudioSoundSource_c::SetOwnHandle(self, handle): the handle the source manager knows the source by.
void AudioSoundSource_c__SetOwnHandle(AudioSoundSource_c* self, int32_t handle) {
  self->ownHandle = handle;
  if (AudioDebugShowSourceInfo()) {
    AudioSystem_c__PrintInfo(self->system, kSetOwnHandleFormat, AddressText(self), handle);
  }
}
DETIP_NATIVE(sub_82A68F28, AudioSoundSource_c__SetOwnHandle);

// AudioSoundSource_c::IsActive(self), vtable slot 0x18: whether the source still plays a cue or has a loud source.
bool AudioSoundSource_c__IsActive(AudioSoundSource_c* self) {
  return self->cues.size != 0 || self->loudSources.size != 0;
}
DETIP_NATIVE(sub_82A68F58, AudioSoundSource_c__IsActive);

// ValidateContainer(map), the const one: the cue map walked from its first node to its head (a line logged for each
// step when the sources' info switch is on), the debug build's consistency check.
void ValidateContainer_map_uint_AudioCueInstance_cPtr_const(const audioSoundSourceCueMap_s* map) {
  for (audioSoundSourceCueNode_s* node = map->head->left; node != map->head.get(); node = msstd::tree::Next(node)) {
    if (AudioDebugShowSourceInfo()) {
      AudioSystem_c__PrintInfo(AudioSystemGlobal(), kEmptyText);
    }
  }
}
DETIP_NATIVE(sub_82A68F80, ValidateContainer_map_uint_AudioCueInstance_cPtr_const);

// AudioSoundSource_c::ConnectAllCuesToSubmixVoices(self, voice, reverbOwner, reverbType): every cue's connection model
// set up again over the voice (a cluster).
void AudioSoundSource_c__ConnectAllCuesToSubmixVoices(AudioSoundSource_c* self, int32_t voice, int32_t reverbOwner, uint32_t reverbType) {
  ForEachValue(self, &self->cues, kConnectNullText, [&](AudioCueInstance_c* cue) { AudioCueInstance_c__InitConnectionModel(cue, self->connectionModel, voice, self->connectionInfo, reverbOwner, reverbType); });
  ValidateCues(self);
}
DETIP_NATIVE(sub_82A69008, AudioSoundSource_c__ConnectAllCuesToSubmixVoices);

// AudioSoundSource_c::UpdateAllCuesToListener(self): every cue's main submix voice made again for the source's
// listener.
void AudioSoundSource_c__UpdateAllCuesToListener(AudioSoundSource_c* self) {
  ForEachValue(self, &self->cues, kListenerNullText, [&](AudioCueInstance_c* cue) { AudioCueInstance_c__CreateMainSubmixVoice(cue, self->listener, self->effectChain, self->connectionInfo); });
  ValidateCues(self);
}
DETIP_NATIVE(sub_82A690E0, AudioSoundSource_c__UpdateAllCuesToListener);

// AudioSoundSource_c::SetDistanceForCues(self, distance): every cue's distance.
void AudioSoundSource_c__SetDistanceForCues(AudioSoundSource_c* self, float distance) {
  ForEachValue(self, &self->cues, kDistanceNullText, [&](AudioCueInstance_c* cue) { AudioCueInstance_c__SetDistance(cue, distance); });
  ValidateCues(self);
}
DETIP_NATIVE(sub_82A691A0, AudioSoundSource_c__SetDistanceForCues);

// AudioSoundSource_c::DebugShowPlayingCues(self), vtable slot 0x5C: every cue shows its status, then every loud source
// its cues. Neither map is checked for null.
void AudioSoundSource_c__DebugShowPlayingCues(AudioSoundSource_c* self) {
  WalkNodes(&self->cues, [&](audioSoundSourceCueNode_s* node) { AudioCueInstance_c__ShowStatus(node->value); });
  ValidateCuesConst(self);
  WalkNodes(&self->loudSources, [&](audioSoundSourceLoudNode_s* node) {
    AudioSoundSource_c* source = node->value;
    source->vtable->debugShowPlayingCues(source);
  });
}
DETIP_NATIVE(sub_82A69260, AudioSoundSource_c__DebugShowPlayingCues);

// AudioSoundSource_c::UpdateAllSoundVolumes(self): every cue's volume scaled by the source's and its workspace's, and
// every loud source updated the same way. Retail quirk: the walk over the cues never steps on from the first node, so a
// source with a cue scales that cue's volume (or reports it null) forever.
void AudioSoundSource_c__UpdateAllSoundVolumes(AudioSoundSource_c* self) {
  const float workspaceVolume = WorkspaceVolume(self);
  audioSoundSourceCueNode_s* const first = self->cues.head->left;
  while (first != self->cues.head.get()) {
    AudioCueInstance_c* cue = first->value;
    if (cue != nullptr) {
      AudioCueInstance_c__SetVolume(cue, self->volume * workspaceVolume * AudioCueInstance_c__Volume(cue));
    } else {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kVolumesCueNullText);
    }
  }
  ValidateCues(self);
  ForEachValue(self, &self->loudSources, kVolumesSourceNullText, [&](AudioSoundSource_c* source) { AudioSoundSource_c__UpdateAllSoundVolumes(source); });
}
DETIP_NATIVE(sub_82A69388, AudioSoundSource_c__UpdateAllSoundVolumes);

// AudioSoundSource_c::StopAllSounds(self, immediate), vtable slot 0x84: every cue stopped, then every loud source's
// sounds. Retail quirk: the walk over the loud sources steps twice each time, so it stops every other one.
void AudioSoundSource_c__StopAllSounds(AudioSoundSource_c* self, bool immediate) {
  ForEachValue(self, &self->cues, kStopAllCueNullText, [&](AudioCueInstance_c* cue) { AudioCueInstance_c__Stop(cue, immediate); });
  ValidateCues(self);
  audioSoundSourceLoudMap_s* loud = &self->loudSources;
  for (audioSoundSourceLoudNode_s* node = loud->head->left; node != loud->head.get(); node = msstd::tree::Next(msstd::tree::Next(node))) {
    AudioSoundSource_c* source = node->value;
    if (source != nullptr) {
      source->vtable->stopAllSounds(source, immediate);
    } else {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kStopAllSourceNullText);
    }
  }
}
DETIP_NATIVE(sub_82A694E8, AudioSoundSource_c__StopAllSounds);

// AudioSoundSource_c::PauseAllSounds(self, pause): every cue paused or resumed, then every loud source's sounds. Retail
// quirk: a null cue is reported and the walk does not step on from it, so it reports it forever.
void AudioSoundSource_c__PauseAllSounds(AudioSoundSource_c* self, bool pause) {
  audioSoundSourceCueMap_s* cues = &self->cues;
  audioSoundSourceCueNode_s* node = cues->head->left;
  while (node != cues->head.get()) {
    AudioCueInstance_c* cue = node->value;
    if (cue == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kPauseAllCueNullText);
      continue;
    }
    AudioCueInstance_c__Pause(cue, pause);
    node = msstd::tree::Next(node);
  }
  ValidateCues(self);
  ForEachValue(self, &self->loudSources, kPauseAllSourceNullText, [&](AudioSoundSource_c* source) { AudioSoundSource_c__PauseAllSounds(source, pause); });
}
DETIP_NATIVE(sub_82A69650, AudioSoundSource_c__PauseAllSounds);

// AudioSoundSource_c::GetSoundHandle(self, id): the handle of the first cue of cue id id, here or on a loud source; -1
// when none plays.
uint32_t AudioSoundSource_c__GetSoundHandle(AudioSoundSource_c* self, uint32_t id) {
  uint32_t handle = kNoSoundHandle;
  audioSoundSourceCueMap_s* cues = &self->cues;
  for (audioSoundSourceCueNode_s* node = cues->head->left; node != cues->head.get(); node = msstd::tree::Next(node)) {
    AudioCueInstance_c* cue = node->value;
    if (cue == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kHandleCueNullText);
    } else if (AudioCueInstance_c__CueId(cue) == id) {
      handle = node->key;
      break;
    }
  }
  ValidateCues(self);
  if (handle != kNoSoundHandle) {
    return handle;
  }
  audioSoundSourceLoudMap_s* loud = &self->loudSources;
  for (audioSoundSourceLoudNode_s* node = loud->head->left; node != loud->head.get() && handle == kNoSoundHandle; node = msstd::tree::Next(node)) {
    AudioSoundSource_c* source = node->value;
    if (source != nullptr) {
      handle = AudioSoundSource_c__GetSoundHandle(source, id);
    } else {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kHandleSourceNullText);
    }
  }
  return handle;
}
DETIP_NATIVE(sub_82A697A8, AudioSoundSource_c__GetSoundHandle);

// AudioSoundSource_c::GetPlayingSoundInstances(self, id): how many of the source's cues of cue id id play (not in state
// 0, 6 or 7).
uint32_t AudioSoundSource_c__GetPlayingSoundInstances(AudioSoundSource_c* self, uint32_t id) {
  return CountInstances(self, id, false, kPlayingCueNullText, kPlayingSourceNullText, AudioSoundSource_c__GetPlayingSoundInstances);
}
DETIP_NATIVE(sub_82A69930, AudioSoundSource_c__GetPlayingSoundInstances);

// AudioSoundSource_c::GetStoppingSoundInstances(self, id): how many of the source's cues of cue id id are in state 0, 6
// or 7.
uint32_t AudioSoundSource_c__GetStoppingSoundInstances(AudioSoundSource_c* self, uint32_t id) {
  return CountInstances(self, id, true, kStoppingCueNullText, kStoppingSourceNullText, AudioSoundSource_c__GetStoppingSoundInstances);
}
DETIP_NATIVE(sub_82A69AC0, AudioSoundSource_c__GetStoppingSoundInstances);

// AudioSoundSource_c::GetSoundCue(self, handle): the cue of the sound on this source, or null.
AudioCueInstance_c* AudioSoundSource_c__GetSoundCue(AudioSoundSource_c* self, uint32_t handle) {
  audioSoundSourceCueNode_s* node = msstd::tree::Find(&self->cues, handle);
  AudioCueInstance_c* cue = node != self->cues.head.get() ? node->value.get() : nullptr;
  ValidateCuesConst(self);
  return cue;
}
DETIP_NATIVE(sub_82A69C50, AudioSoundSource_c__GetSoundCue);

// AudioSoundSource_c::SetSoundStoppedCallback(self, handle, callback, context): kept on the sound's cue, when it is here.
void AudioSoundSource_c__SetSoundStoppedCallback(AudioSoundSource_c* self, uint32_t handle, AudioCueCallback callback, void* context) {
  if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle)) {
    AudioCueInstance_c__SetStoppedCallback(cue, callback, context);
  }
}
DETIP_NATIVE(sub_82A69CF0, AudioSoundSource_c__SetSoundStoppedCallback);

// AudioSoundSource_c::SetSoundPreparedCallback(self, handle, callback, context): kept on the sound's cue, when it is
// here.
void AudioSoundSource_c__SetSoundPreparedCallback(AudioSoundSource_c* self, uint32_t handle, AudioCueCallback callback, void* context) {
  if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle)) {
    AudioCueInstance_c__SetPreparedCallback(cue, callback, context);
  }
}
DETIP_NATIVE(sub_82A69D38, AudioSoundSource_c__SetSoundPreparedCallback);

// AudioSoundSource_c::SetSoundMarkerCallback(self, handle, callback, context): kept on the sound's cue, when it is here.
void AudioSoundSource_c__SetSoundMarkerCallback(AudioSoundSource_c* self, uint32_t handle, AudioCueMarkerCallback callback, void* context) {
  if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle)) {
    AudioCueInstance_c__SetMarkerCallback(cue, callback, context);
  }
}
DETIP_NATIVE(sub_82A69D80, AudioSoundSource_c__SetSoundMarkerCallback);

// AudioSoundSource_c::SetAllCuesReverbVolume(self, volume): every cue's reverb send, here and on the loud sources.
void AudioSoundSource_c__SetAllCuesReverbVolume(AudioSoundSource_c* self, float volume) {
  ForEachValue(self, &self->cues, kReverbCueNullText, [&](AudioCueInstance_c* cue) { AudioCueInstance_c__SetReverbVolume(cue, volume); });
  ValidateCues(self);
  ForEachValue(self, &self->loudSources, kReverbSourceNullText, [&](AudioSoundSource_c* source) { AudioSoundSource_c__SetAllCuesReverbVolume(source, volume); });
}
DETIP_NATIVE(sub_82A69DC8, AudioSoundSource_c__SetAllCuesReverbVolume);

// AudioSoundSource_c::FindExistingCueInstance(self, bankId, name): a cue already playing whose cue info has the bank id
// and the second name (AudioCueInfo_c +0x24), here or on a loud source, or null. Neither map is checked for null.
AudioCueInstance_c* AudioSoundSource_c__FindExistingCueInstance(AudioSoundSource_c* self, uint32_t bankId, const msstd::msString_s* name) {
  audioSoundSourceCueMap_s* cues = &self->cues;
  for (audioSoundSourceCueNode_s* node = cues->head->left; node != cues->head.get(); node = msstd::tree::Next(node)) {
    AudioCueInstance_c* cue = node->value;
    const AudioCueInfo_c* info = AudioCueInstance_c__Info(cue);
    if (static_cast<int32_t>(AudioCueInfo_c__BankId(info)) == static_cast<int32_t>(bankId) && msstd::StringCompare(AudioCueInfo_c__MarkerName(info), name) == 0) {
      return cue;
    }
  }
  ValidateCues(self);
  audioSoundSourceLoudMap_s* loud = &self->loudSources;
  for (audioSoundSourceLoudNode_s* node = loud->head->left; node != loud->head.get(); node = msstd::tree::Next(node)) {
    if (AudioCueInstance_c* found = AudioSoundSource_c__FindExistingCueInstance(node->value, bankId, name)) {
      return found;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82A69F28, AudioSoundSource_c__FindExistingCueInstance);

// AudioSoundSource_c::StopSoundWithTag(self, tag, immediate): every cue tagged tag stopped; when none is here, the loud
// sources are asked in turn until one stops some. Whether any was stopped.
bool AudioSoundSource_c__StopSoundWithTag(AudioSoundSource_c* self, int32_t tag, bool immediate) {
  bool stopped = false;
  ForEachValue(self, &self->cues, kTagStopCueNullText, [&](AudioCueInstance_c* cue) {
    if (AudioCueInstance_c__Tag(cue) == tag) {
      AudioCueInstance_c__Stop(cue, immediate);
      stopped = true;
    }
  });
  ValidateCues(self);
  if (stopped) {
    return stopped;
  }
  audioSoundSourceLoudMap_s* loud = &self->loudSources;
  for (audioSoundSourceLoudNode_s* node = loud->head->left; node != loud->head.get() && !stopped; node = msstd::tree::Next(node)) {
    AudioSoundSource_c* source = node->value;
    if (source != nullptr) {
      stopped = AudioSoundSource_c__StopSoundWithTag(source, tag, immediate);
    } else {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kTagStopSourceNullText);
    }
  }
  return stopped;
}
DETIP_NATIVE(sub_82A6A090, AudioSoundSource_c__StopSoundWithTag);

// AudioSoundSource_c::ClearAllTags(self): every cue's tag back to -1, here and on the loud sources.
void AudioSoundSource_c__ClearAllTags(AudioSoundSource_c* self) {
  ForEachValue(self, &self->cues, kClearTagsCueNullText, [&](AudioCueInstance_c* cue) { AudioCueInstance_c__SetTag(cue, kNoTag); });
  ValidateCues(self);
  ForEachValue(self, &self->loudSources, kClearTagsSourceNullText, [&](AudioSoundSource_c* source) { AudioSoundSource_c__ClearAllTags(source); });
}
DETIP_NATIVE(sub_82A6A218, AudioSoundSource_c__ClearAllTags);

// AudioSoundSource_c::GetSoundID(self, handle): the cue id of the sound, or -1.
uint32_t AudioSoundSource_c__GetSoundID(AudioSoundSource_c* self, uint32_t handle) {
  AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle);
  return cue != nullptr ? AudioCueInstance_c__CueId(cue) : kNoSoundHandle;
}
DETIP_NATIVE(sub_82A6A368, AudioSoundSource_c__GetSoundID);

// AudioSoundSource_c::PlayPrepared(self, handle): a prepared sound played; the handle the cue gives back replaces the
// one at handle. Nothing when the sound is not here.
void AudioSoundSource_c__PlayPrepared(AudioSoundSource_c* self, uint32_t* handle) {
  AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, *handle);
  if (cue == nullptr) {
    return;
  }
  *handle = AudioCueInstance_c__PlayPrepared(cue);
}
DETIP_NATIVE(sub_82A6A3A0, AudioSoundSource_c__PlayPrepared);

// AudioSoundSource_c::GetLoudSoundSource(self, handle): the loud source the sound moved to, or null.
AudioSoundSource_c* AudioSoundSource_c__GetLoudSoundSource(AudioSoundSource_c* self, uint32_t handle) {
  audioSoundSourceLoudNode_s* node = msstd::tree::Find(&self->loudSources, handle);
  if (node == self->loudSources.head.get()) {
    return nullptr;
  }
  return node->value;
}
DETIP_NATIVE(sub_82A6A3E0, AudioSoundSource_c__GetLoudSoundSource);

// AudioSoundSource_c::GetSoundPriority(self, handle), vtable slot 0x88: the priority of the sound's cue info, here or
// on its loud source; 0, reported, when neither has it.
uint32_t AudioSoundSource_c__GetSoundPriority(AudioSoundSource_c* self, uint32_t handle) {
  if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle)) {
    return AudioCueInfo_c__Priority(AudioCueInstance_c__Info(cue));
  }
  if (AudioSoundSource_c* loud = AudioSoundSource_c__GetLoudSoundSource(self, handle)) {
    return loud->vtable->getSoundPriority(loud, handle);
  }
  ReportHandle(self, kWarningLevel, kPriorityMissingText, handle);
  return 0;
}
DETIP_NATIVE(sub_82A6A460, AudioSoundSource_c__GetSoundPriority);

// AudioSoundSource_c::GetLoudnessFactor(self, handle): the loudness of the sound's cue info, here or on its loud
// source; 0, reported, when neither has it.
int32_t AudioSoundSource_c__GetLoudnessFactor(AudioSoundSource_c* self, uint32_t handle) {
  if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle)) {
    return AudioCueInfo_c__Loudness(AudioCueInstance_c__Info(cue));
  }
  if (AudioSoundSource_c* loud = AudioSoundSource_c__GetLoudSoundSource(self, handle)) {
    return AudioSoundSource_c__GetLoudnessFactor(loud, handle);
  }
  ReportHandle(self, kWarningLevel, kLoudnessMissingText, handle);
  return 0;
}
DETIP_NATIVE(sub_82A6A4E8, AudioSoundSource_c__GetLoudnessFactor);

// AudioSoundSource_c::IsSoundPlaying(self, handle): whether the sound's cue is in a state other than 0 or 7, here or on
// its loud source.
bool AudioSoundSource_c__IsSoundPlaying(AudioSoundSource_c* self, uint32_t handle) {
  if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle)) {
    const int32_t state = AudioCueInstance_c__State(cue);
    return !(state == 0 || state == 7);
  }
  if (AudioSoundSource_c* loud = AudioSoundSource_c__GetLoudSoundSource(self, handle)) {
    return AudioSoundSource_c__IsSoundPlaying(loud, handle);
  }
  return false;
}
DETIP_NATIVE(sub_82A6A560, AudioSoundSource_c__IsSoundPlaying);

// AudioSoundSource_c::GetCuePlayingStatus(self, handle): the state of the sound's cue down the loud source chain, or 0.
int32_t AudioSoundSource_c__GetCuePlayingStatus(AudioSoundSource_c* self, uint32_t handle) {
  AudioSoundSource_c* source = self;
  AudioCueInstance_c* cue = FindCueInChain(source, handle);
  return cue != nullptr ? AudioCueInstance_c__State(cue) : 0;
}
DETIP_NATIVE(sub_82A6A5D8, AudioSoundSource_c__GetCuePlayingStatus);

// AudioSoundSource_c::SetSliderValue(self, handle, slider, value): an XACT variable of the sound's cue down the loud
// source chain; nothing when the sound is not found.
void AudioSoundSource_c__SetSliderValue(AudioSoundSource_c* self, uint32_t handle, const char* slider, float value) {
  AudioSoundSource_c* source = self;
  if (AudioCueInstance_c* cue = FindCueInChain(source, handle)) {
    AudioCueInstance_c__SetSliderValue(cue, slider, value);
  }
}
DETIP_NATIVE(sub_82A6A648, AudioSoundSource_c__SetSliderValue);

// AudioSoundSource_c::GetSliderValue(self, handle, slider): an XACT variable of the sound's cue, here or on its loud
// source; 0, reported, when neither has it.
float AudioSoundSource_c__GetSliderValue(AudioSoundSource_c* self, uint32_t handle, const char* slider) {
  if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle)) {
    return AudioCueInstance_c__GetSliderValue(cue, slider);
  }
  if (AudioSoundSource_c* loud = AudioSoundSource_c__GetLoudSoundSource(self, handle)) {
    return AudioSoundSource_c__GetSliderValue(loud, handle, slider);
  }
  ReportHandle(self, kWarningLevel, kSliderMissingText, handle);
  return 0.0f;
}
DETIP_NATIVE(sub_82A6A6B0, AudioSoundSource_c__GetSliderValue);

// AudioSoundSource_c::GetDuration(self, handle): the sound's duration in seconds, here or on its loud source, or 0.
float AudioSoundSource_c__GetDuration(AudioSoundSource_c* self, uint32_t handle) {
  if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle)) {
    return AudioCueInstance_c__GetDuration(cue);
  }
  if (AudioSoundSource_c* loud = AudioSoundSource_c__GetLoudSoundSource(self, handle)) {
    return AudioSoundSource_c__GetDuration(loud, handle);
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82A6A740, AudioSoundSource_c__GetDuration);

// AudioSoundSource_c::IsLoudSound(self, handle): whether the sound moved to a loud source.
bool AudioSoundSource_c__IsLoudSound(AudioSoundSource_c* self, uint32_t handle) {
  return msstd::tree::Find(&self->loudSources, handle) != self->loudSources.head.get();
}
DETIP_NATIVE(sub_82A6A7C0, AudioSoundSource_c__IsLoudSound);

// AudioSoundSource_c::TagSound(self, handle, tag): the tag of the sound's cue, found down the loud source chain.
void AudioSoundSource_c__TagSound(AudioSoundSource_c* self, uint32_t handle, int32_t tag) {
  AudioSoundSource_c* source = self;
  for (;;) {
    ValidateCues(source);
    audioSoundSourceCueNode_s* found = msstd::tree::Find(&source->cues, handle);
    if (found != source->cues.head.get()) {
      if (AudioCueInstance_c* cue = found->value) {
        AudioCueInstance_c__SetTag(cue, tag);
      } else {
        AudioSystem_c__AudioSystemError(source->system, kWarningLevel, kTagCueNullText);
      }
      return;
    }
    audioSoundSourceLoudNode_s* loud = msstd::tree::Find(&source->loudSources, handle);
    if (loud == source->loudSources.head.get()) {
      ReportHandle(source, kWarningLevel, kTagMissingText, handle);
      return;
    }
    AudioSoundSource_c* next = loud->value;
    if (next == nullptr) {
      AudioSystem_c__AudioSystemError(source->system, kWarningLevel, kTagSourceNullText);
      return;
    }
    source = next;
  }
}
DETIP_NATIVE(sub_82A6A838, AudioSoundSource_c__TagSound);

// AudioSoundSource_c::UpdateSoundVolume(self, handle): the volume of the sound's cue scaled by its source's and that
// source's workspace's, found down the loud source chain.
void AudioSoundSource_c__UpdateSoundVolume(AudioSoundSource_c* self, uint32_t handle) {
  AudioSoundSource_c* source = self;
  AudioCueInstance_c* cue = FindCueInChain(source, handle);
  if (cue == nullptr) {
    ReportHandle(source, kWarningLevel, kUpdateVolumeMissingText, handle);
    return;
  }
  const float workspaceVolume = WorkspaceVolume(source);
  AudioCueInstance_c__SetVolume(cue, source->volume * workspaceVolume * AudioCueInstance_c__Volume(cue));
}
DETIP_NATIVE(sub_82A6A978, AudioSoundSource_c__UpdateSoundVolume);

// AudioSoundSource_c::StopSound(self, handle, immediate), vtable slot 0x80: the sound's cue stopped here, or the sound
// stopped on its loud source. Whether it was stopped.
bool AudioSoundSource_c__StopSound(AudioSoundSource_c* self, uint32_t handle, bool immediate) {
  audioSoundSourceCueNode_s* node = msstd::tree::Find(&self->cues, handle);
  bool stopped = false;
  if (node != self->cues.head.get()) {
    if (AudioCueInstance_c* cue = node->value) {
      AudioCueInstance_c__Stop(cue, immediate);
      stopped = true;
      if (AudioDebugShowSourceInfo()) {
        const char* name = msstd::StringData(AudioCueInfo_c__Name(AudioCueInstance_c__Info(cue)));
        const uint32_t frame = AudioSystem_c__GetFrameNumber(self->system);
        const uint32_t tick = platform::TickCount();
        AudioSystem_c__PrintInfo(self->system, kStopFormat, AddressText(self), tick, frame, name, handle);
      }
    } else {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kStopCueNullText);
    }
  } else if (AudioSoundSource_c* loud = AudioSoundSource_c__GetLoudSoundSource(self, handle)) {
    stopped = loud->vtable->stopSound(loud, handle, immediate);
  } else {
    ReportHandle(self, kInfoLevel, kStopMissingText, handle);
  }
  ValidateCues(self);
  return stopped;
}
DETIP_NATIVE(sub_82A6AA20, AudioSoundSource_c__StopSound);

// AudioSoundSource_c::PauseSound(self, handle, pause), vtable slot 0x78: the sound's cue paused or resumed, here or on
// its loud source.
void AudioSoundSource_c__PauseSound(AudioSoundSource_c* self, uint32_t handle, bool pause) {
  if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle)) {
    AudioCueInstance_c__Pause(cue, pause);
    return;
  }
  if (AudioSoundSource_c* loud = AudioSoundSource_c__GetLoudSoundSource(self, handle)) {
    loud->vtable->pauseSound(loud, handle, pause);
    return;
  }
  ReportHandle(self, kWarningLevel, kPauseMissingText, handle);
}
DETIP_NATIVE(sub_82A6AB98, AudioSoundSource_c__PauseSound);

// AudioSoundSource_c::IsSoundPaused(self, handle), vtable slot 0x7C: whether the sound's cue is paused, here or on its
// loud source.
bool AudioSoundSource_c__IsSoundPaused(AudioSoundSource_c* self, uint32_t handle) {
  if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle)) {
    return AudioCueInstance_c__IsPaused(cue);
  }
  if (AudioSoundSource_c* loud = AudioSoundSource_c__GetLoudSoundSource(self, handle)) {
    return loud->vtable->isSoundPaused(loud, handle);
  }
  return false;
}
DETIP_NATIVE(sub_82A6AC18, AudioSoundSource_c__IsSoundPaused);

// AudioSoundSource_c::SetSoundVolume(self, handle, volume): the volume of the sound's cue, found down the loud source
// chain, set to volume times its source's and that source's workspace's.
void AudioSoundSource_c__SetSoundVolume(AudioSoundSource_c* self, uint32_t handle, float volume) {
  AudioSoundSource_c* source = self;
  AudioCueInstance_c* cue = FindCueInChain(source, handle);
  if (cue == nullptr) {
    return;
  }
  const float workspaceVolume = WorkspaceVolume(source);
  AudioCueInstance_c__SetVolume(cue, source->volume * workspaceVolume * volume);
}
DETIP_NATIVE(sub_82A6AC90, AudioSoundSource_c__SetSoundVolume);

// AudioSoundSource_c::GetSoundVolume(self, handle): the volume of the sound's cue; 0, reported, when it is not here.
// Retail quirk: a sound on a loud source is asked there, and the answer thrown away, so it reads 0 too.
float AudioSoundSource_c__GetSoundVolume(AudioSoundSource_c* self, uint32_t handle) {
  if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle)) {
    return AudioCueInstance_c__Volume(cue);
  }
  if (AudioSoundSource_c* loud = AudioSoundSource_c__GetLoudSoundSource(self, handle)) {
    AudioSoundSource_c__GetSoundVolume(loud, handle);
  } else {
    ReportHandle(self, kWarningLevel, kVolumeMissingText, handle);
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82A6AD20, AudioSoundSource_c__GetSoundVolume);

// AudioSoundSource_c::GetSoundName(self, handle, name): the name of the sound's cue copied into the std::string name;
// nothing when the sound is not here.
void AudioSoundSource_c__GetSoundName(AudioSoundSource_c* self, uint32_t handle, msstd::msString_s* name) {
  AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(self, handle);
  if (cue == nullptr) {
    return;
  }
  msstd::std__basic_string_char__assign_basic_string_uint_uint(name, AudioCueInfo_c__Name(AudioCueInstance_c__Info(cue)), 0, msstd::kNpos);
}
DETIP_NATIVE(sub_82A6ADB8, AudioSoundSource_c__GetSoundName);

// AudioSoundSource_c::UpdatePlayingSounds(self): every cue ticked by the frame time. A cue that has finished is erased,
// taken off its workspace and the source manager's registers, and deleted; a null one is erased.
void AudioSoundSource_c__UpdatePlayingSounds(AudioSoundSource_c* self) {
  audioSoundSourceCueMap_s* cues = &self->cues;
  ValidateCues(self);
  audioSoundSourceCueNode_s* node = cues->head->left;
  while (node != cues->head.get()) {
    AudioCueInstance_c* cue = node->value;
    if (cue == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kPlayingCueNullUpdateText);
      node = msstd::tree::EraseNode(cues, node);
      ValidateCues(self);
      continue;
    }
    const float seconds = AudioSystem_c__GetFrameTimeInSecs(AudioSystemGlobal());
    if (AudioCueInstance_c__Tick(cue, seconds)) {
      node = msstd::tree::Next(node);
      continue;
    }
    node = msstd::tree::EraseNode(cues, node);
    const uint32_t sound = AudioCueInstance_c__Handle(cue);
    AudioWorkspaceManager_c__RemoveSound(AudioWorkspaceManager_c__Instance(), self->workspaceId, self->ownHandle, sound);
    AudioSoundSourceManager_c__UnregisterSoundFromSoundSource(self->workspace->sources, AudioCueInstance_c__Handle(cue));
    AudioSoundSourceManager_c__UnregisterSoundID(self->workspace->sources, AudioCueInstance_c__CueId(cue));
    AudioCueInstance_c__dtor(cue);
    AudioSpecialEffect_c__operator_delete(cue);
  }
  ValidateCues(self);
}
DETIP_NATIVE(sub_82A6AE08, AudioSoundSource_c__UpdatePlayingSounds);

// AudioSoundSource_c::UpdateLoudSounds(self): every loud source updated; one no longer active is erased from the map
// (not deleted).
void AudioSoundSource_c__UpdateLoudSounds(AudioSoundSource_c* self) {
  audioSoundSourceLoudMap_s* loud = &self->loudSources;
  audioSoundSourceLoudNode_s* node = loud->head->left;
  while (node != loud->head.get()) {
    AudioSoundSource_c* source = node->value;
    if (source == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kLoudSourceNullText);
      node = msstd::tree::Next(node);
      continue;
    }
    source->vtable->update(source);
    if (source->vtable->isActive(source)) {
      node = msstd::tree::Next(node);
      continue;
    }
    audioSoundSourceLoudNode_s* where = node;
    node = msstd::tree::Next(node);
    msstd::tree::EraseNode(loud, where);
  }
}
DETIP_NATIVE(sub_82A6AF70, AudioSoundSource_c__UpdateLoudSounds);

// AudioSoundSource_c::DetachCue(self, handle): the sound's cue taken off this source, paused and disconnected from its
// voices, to be attached to another. The cue, or null.
AudioCueInstance_c* AudioSoundSource_c__DetachCue(AudioSoundSource_c* self, uint32_t handle) {
  ValidateCues(self);
  audioSoundSourceCueNode_s* node = msstd::tree::Find(&self->cues, handle);
  AudioCueInstance_c* cue = nullptr;
  if (node != self->cues.head.get()) {
    cue = node->value;
    if (cue != nullptr) {
      msstd::tree::EraseNode(&self->cues, node);
      AudioCueInstance_c__Pause(cue, true);
      AudioCueInstance_c__ClearConnections(cue);
    } else {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kDetachCueNullText);
    }
  } else {
    ReportHandle(self, kWarningLevel, kDetachMissingText, handle);
  }
  ValidateCues(self);
  return cue;
}
DETIP_NATIVE(sub_82A6B068, AudioSoundSource_c__DetachCue);

// AudioSoundSource_c::DebugDrawLoudCues(self, showText, drawRange, position, text): every cue's 3D range drawn at the
// position and its 3D description appended to the std::string text with " (LOUD)". The cues are not checked for null.
void AudioSoundSource_c__DebugDrawLoudCues(AudioSoundSource_c* self, bool showText, bool drawRange, const ml::mlVec* position, msstd::msString_s* text) {
  WalkNodes(&self->cues, [&](audioSoundSourceCueNode_s* node) {
    AudioCueInstance_c* cue = node->value;
    if (drawRange) {
      AudioCueInstance_c__Draw3DRange(cue, position);
    }
    if (showText) {
      msstd::msString_s line;
      msstd::msString_s joined;
      AudioCueInstance_c__Get3DString(&line, cue);
      msstd::std__operator_plus_char(&joined, &line, kLoudSuffix);
      msstd::std__basic_string_char__append_string_uint(text, &joined, 0, msstd::kNpos);
      msstd::std__basic_string_char___Tidy(&joined, true, 0);
      msstd::std__basic_string_char___Tidy(&line, true, 0);
    }
  });
  ValidateCuesConst(self);
}
DETIP_NATIVE(sub_82A6B160, AudioSoundSource_c__DebugDrawLoudCues);

// AudioSoundSource_c::UpdateSounds(self): the cues, then the loud sources.
void AudioSoundSource_c__UpdateSounds(AudioSoundSource_c* self) {
  AudioSoundSource_c__UpdatePlayingSounds(self);
  AudioSoundSource_c__UpdateLoudSounds(self);
}
DETIP_NATIVE(sub_82A6B270, AudioSoundSource_c__UpdateSounds);

// AudioSoundSource_c::TransferSoundTo(self, handle, target): the sound's cue detached from this source and attached to
// target; nothing when the cue is not here.
void AudioSoundSource_c__TransferSoundTo(AudioSoundSource_c* self, uint32_t handle, AudioSoundSource_c* target) {
  AudioCueInstance_c* cue = AudioSoundSource_c__DetachCue(self, handle);
  if (cue == nullptr) {
    return;
  }
  target->vtable->attachCue(target, handle, cue);
}
DETIP_NATIVE(sub_82A6B2A8, AudioSoundSource_c__TransferSoundTo);

// AudioSoundSource_c::~AudioSoundSource_c(self): sounds still playing reported, then both maps freed.
void AudioSoundSource_c__dtor(AudioSoundSource_c* self) {
  self->vtable = AudioSoundSourceFuncs();
  if (self->cues.size != 0) {
    AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kStillPlayingText, self->cues.size);
  }
  if (self->loudSources.size != 0) {
    AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kLoudStillPlayingText, self->loudSources.size);
  }
  ValidateCues(self);
  msstd::tree::Destroy(&self->loudSources);
  msstd::tree::Destroy(&self->cues);
}
DETIP_NATIVE(sub_82A6B300, AudioSoundSource_c__dtor);

// AudioSoundSource_c::AudioSoundSource_c(self, workspace): a source with no sounds in the workspace, with its
// managers, at the default volume, with no listener, handle, effect chain or connection. Its connection model is the
// audio system's, or 0 when the system has no reverb. Returns self.
AudioSoundSource_c* AudioSoundSource_c__AudioSoundSource_c(AudioSoundSource_c* self, AudioWorkspace_c* workspace) {
  self->vtable = AudioSoundSourceFuncs();
  self->system = AudioSystem_c__Instance();
  self->workspace = workspace;
  self->listeners = workspace->listeners;
  self->submixVoices = workspace->submixVoices;
  msstd::tree::Construct(&self->cues);
  msstd::tree::Construct(&self->loudSources);
  self->listener = kNoSourceListener;
  self->volume = kDefaultVolume;
  self->workspaceId = workspace->id;
  self->ownHandle = -1;
  self->channels = 0;
  self->effectChain = kUnset;
  self->connectionInfo = kUnset;
  self->reverbType = 0;
  self->lastReverbType = 0;
  self->connectionModel = kUnset;
  self->delayScale = AudioSystem_c__Instance()->delayScale;
  AudioSystem_c* second = AudioSystem_c__Instance();
  AudioSystem_c* system = self->system;
  self->fireAndForget = 0;
  self->delayDivisor = second->delayDivisor;
  const uint32_t model = system->submixVoice3DConnectionModel;
  self->connectionModel = model;
  if (system->useReverb == 0 && model != 0) {
    self->connectionModel = 0;
  }
  ValidateCues(self);
  return self;
}
DETIP_NATIVE(sub_82A6B398, AudioSoundSource_c__AudioSoundSource_c);

// AudioSoundSource_c's vector deleting destructor(self, flags), vtable slot 0x8C: freed through the audio system's
// free callback when flags bit 0 is set. Returns self.
AudioSoundSource_c* AudioSoundSource_c__vector_deleting_dtor(AudioSoundSource_c* self, uint32_t flags) {
  AudioSoundSource_c__dtor(self);
  if ((flags & 1) != 0 && self != nullptr) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A6B478, AudioSoundSource_c__vector_deleting_dtor);

// AudioSoundSource_c::CreateSound(self, info, flags, startOffset, positional, registered, delay): a cue instance of the
// cue info made, initialised and added under its handle (and to the source's workspace). A cue info that reuses its
// instance changes one already playing instead (and clears registered). A sound louder than the audio system's
// threshold on a source with a position also raises a loud sound event. The sound's handle; -1 without one, 0 when it
// failed to initialise. (The guest's r6, the channels, is not read and is dropped natively.)
uint32_t AudioSoundSource_c__CreateSoundFromInfo(AudioSoundSource_c* self, AudioCueInfo_c* info, uint32_t flags, int32_t startOffset, bool positional, bool* registered, float delay) {
  if (info == nullptr) {
    return kNoSoundHandle;
  }
  if (AudioCueInfo_c__ReusesInstance(info)) {
    if (AudioCueInstance_c* existing = AudioSoundSource_c__FindExistingCueInstance(self, AudioCueInfo_c__BankId(info), AudioCueInfo_c__MarkerName(info))) {
      AudioCueInstance_c__Change(existing, info);
      const uint32_t handle = AudioCueInstance_c__Handle(existing);
      *registered = false;
      return handle;
    }
  }
  auto* memory = static_cast<AudioCueInstance_c*>(AudioWavebank_c__operator_new(AudioCueInstance_c__SizeOf()));
  AudioCueInstance_c* cue = memory != nullptr ? AudioCueInstance_c__AudioCueInstance_c(memory, info, self->workspace) : nullptr;
  if (cue == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return kNoSoundHandle;
  }
  if (!AudioCueInstance_c__Initialise(cue, flags, startOffset, positional, delay)) {
    AudioCueInstance_c__dtor(cue);
    AudioSpecialEffect_c__operator_delete(cue);
    return 0;
  }
  const int32_t threshold = self->system->loudnessThreshold;
  const ml::mlVec* position = self->vtable->getPosition(self);
  if (threshold >= 0 && position != nullptr) {
    const int32_t loudness = AudioCueInfo_c__Loudness(AudioCueInstance_c__Info(cue));
    if (loudness > threshold) {
      auto* event = static_cast<AudioLoudSoundEvent_s*>(native::Allocate(sizeof(AudioLoudSoundEvent_s)));
      event->frame = AudioCueInstance_c__StartFrame(cue);
      event->tick = AudioCueInstance_c__StartTick(cue);
      event->position = *position;
      event->loudness = loudness;
      AudioSystem_c__AddAudioEvent(self->system, event);
    }
  }
  const uint32_t handle = AudioCueInstance_c__Handle(cue);
  *std__map_IXACTCuePtr_AudioCueInstance_cPtr__operator_index(&self->cues, &handle) = cue;
  ValidateCues(self);
  if (handle != kNoSoundHandle && self->workspaceId != kUnset) {
    AudioWorkspaceManager_c__AddSound(AudioWorkspaceManager_c__Instance(), self->workspaceId, self->ownHandle, handle);
  }
  if (AudioDebugShowSourceInfo()) {
    const char* name = msstd::StringData(AudioCueInfo_c__MarkerName(info));
    const char* bank = msstd::StringData(AudioCueInfo_c__BankName(info));
    AudioSystem_c__PrintInfo(self->system, kFoundFormat, kCreateSoundName, AddressText(self), AudioCueInstance_c__StartTick(cue), AudioCueInstance_c__StartFrame(cue), name, bank, handle);
  }
  return handle;
}
DETIP_NATIVE(sub_82A6B4E0, AudioSoundSource_c__CreateSoundFromInfo);

// AudioSoundSource_c::CreateSound(self, cue, flags, startOffset, positional, registered, delay), vtable slot 0x90: the
// sound of a cue's token. The first sound sets the source's channel count; a sound of another count is reported and
// still made. The sound's handle, -1 for a cue the system does not know.
uint32_t AudioSoundSource_c__CreateSound(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool positional, bool* registered, float delay) {
  AudioCueInfo_c* info = AudioSystem_c__GetCueInfo(self->system, cue);
  if (info == nullptr) {
    return kNoSoundHandle;
  }
  const int32_t ownChannels = self->channels;
  if (ownChannels == 0) {
    self->channels = AudioCueInfo_c__Channels(info);
  } else if (ownChannels != AudioCueInfo_c__Channels(info)) {
    AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kChannelsText, ownChannels, AudioCueInfo_c__Channels(info));
  }
  return AudioSoundSource_c__CreateSoundFromInfo(self, info, flags, startOffset, positional, registered, delay);
}
DETIP_NATIVE(sub_82A6B720, AudioSoundSource_c__CreateSound);

// AudioSoundSource_c's vtable (0x8209C188), built on first use. Its pure slots (_purecall on the guest) are null; 0x00
// is the centre source's SetListener and 0x48 to 0x50 the shared do nothing and return 0 functions.
const AudioSoundSourceFuncs_s* AudioSoundSourceFuncs() {
  static const AudioSoundSourceFuncs_s* const funcs = [] {
    AudioSoundSourceFuncs_s* f = New<AudioSoundSourceFuncs_s>();
    f->setListener = AudioSoundSourceCentre_c__SetListener;
    f->isActive = AudioSoundSource_c__IsActive;
    f->setOwnerGameObject = NothingSlot<void*, uint32_t>;
    f->getOwnerGameObject = NothingSlot<void**, uint32_t*>;
    f->isOwnedByGameObject = ReturnZeroSlot<bool, const void*>;
    f->debugShowPlayingCues = AudioSoundSource_c__DebugShowPlayingCues;
    f->pauseSound = AudioSoundSource_c__PauseSound;
    f->isSoundPaused = AudioSoundSource_c__IsSoundPaused;
    f->stopSound = AudioSoundSource_c__StopSound;
    f->stopAllSounds = AudioSoundSource_c__StopAllSounds;
    f->getSoundPriority = AudioSoundSource_c__GetSoundPriority;
    f->deletingDtor = AudioSoundSource_c__vector_deleting_dtor;
    f->createSound = AudioSoundSource_c__CreateSound;
    return f;
  }();
  return funcs;
}

}  // namespace detip::native::fwaudio
