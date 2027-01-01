// audiosoundsourcemanager, native (stage 1 lib/fwaudio/audiosoundsourcemanager.cpp): AudioSoundSourceManager_c, the
// sound sources of a workspace (sourcemanager_types.h). The game plays, stops and places sounds by source handle and
// sound handle; a destroyed source waits on the stopping vector until its sounds end, a fire and forget source is
// deleted once it goes quiet, and under the audio system's cap on 3D sounds a new sound may stop a sound of a higher
// priority number (or, for a cue outside the priority lists, of its own).
//
// The walks over the maps and vectors are the guest's checked iterator loops on the shared code of fwaudio_std.h, the
// map steps through the marked _Inc copy (sourcemanager.h) and the int keyed finds through the folded find template
// (submix.h). The vectors' and the uint keyed maps' library copies the guest's linker placed in other files (push_back,
// erase, _Tidy, find, operator[], insert) are the shared code directly. AudioSoundSource_c::GetPlayingSoundsNum is
// here, where the linker put it; the sorts are in audiosoundsourcemanager_sort.cpp. The file's twelve OVERDRIVEFX
// initializers are in fwaudio_overdrive_limits.cpp.
//
// The objects a source handle names come from fwaudio's operator new; the ListenerInfo and SoundInfo records and the
// priorities' sound vectors from the game's (native Allocate).

#include <cstdio>
#include <cstring>
#include <limits>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/path.h"
#include "lib/fwaudio/source.h"
#include "lib/fwaudio/sourcemanager.h"
#include "lib/fwaudio/sourcemanager_pending.h"
#include "lib/fwaudio/submix.h"
#include "math/math_vec.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kFarthest = std::numeric_limits<float>::max();  // 0x82161304: FLT_MAX
constexpr uint32_t kNoListenerId = 0xFFFFFFFFu;   // -1: no listener's source to count
constexpr int32_t kNoPriority = -1;
constexpr int32_t kNoInstanceLimit = -1;
constexpr int32_t kStopTag = 0;                   // the tag FindStopCandidates marks a candidate's sound with

constexpr const char* kNoWorkspaceText = "AudioSoundSourceManager_c::GetManager : workspace with ID %d not found!";  // 0x82095D38
constexpr const char* kUnknownTypeText = "AudioSoundSourceManager_c::CreateSoundSourceObject - Unknown sound source type.";  // 0x82095D80
constexpr const char* kInvalidChannelsText = "AudioSoundSourceManager_c::PrepareSoundMulti - Invalid number of channels.";  // 0x82095DD0
constexpr const char* kHandleWrappedText = "Error: The sound source handle ID has wrapped around.";  // 0x82095E1C
constexpr const char* kSourceInfoFormat = "Sound source info\n - Playing: %d\n - Stopping: %d\n";  // 0x82095E70
constexpr const char* kTotalSoundsFormat = "Total sounds playing: %d\n";  // 0x82095E54
constexpr const char* kListenerSourceNullText = "AudioSoundSourceManager_c::GetListenerSoundSource - Retrieved NULL pointer for listener info.";  // 0x82095EA8
constexpr const char* kCanDestroyNullText = "AudioSoundSourceManager_c::CanDestroySoundSource - Retrieved NULL pointer for ListenerInfo.";  // 0x82095F08
constexpr const char* kStoppingNullText = "AudioSoundSourceManager_c::UpdateStoppingSoundSources - Retrieved NULL sound source pointer from the sound source vector.";  // 0x82095F68
constexpr const char* kCentreSpecialNullText = "AudioSoundSourceManager_c::PlaySoundCentreChannelSpecial - Retrieved NULL pointer for listener info.";  // 0x82095FE8
constexpr const char* kRegisteredNullText = "AudioSoundSourceManager_c::IsListenerRegistered - Retrieved NULL pointer for listenerInfo structure.";  // 0x82096050
constexpr const char* kPauseAllNullText = "AudioSoundSourceManager_c::PauseAll - Retrieved NULL pointer from the playing sound sources map.";  // 0x820960B8
constexpr const char* k3DSoundsNullText = "AudioSoundSourceManager_c::Get3DSoundsNum - The retrieved sound source pointer is NULL";  // 0x82096120
constexpr const char* kMultiNotFoundText = "AudioSoundSourceManager_c::FindMultiSoundSource - Cound not find the sound in any of the multi channel sound sources.";  // 0x82096178
constexpr const char* kFindByIdNullText = "AudioSoundSourceManager_c::FindSoundByID - The sound source pointer is NULL.";  // 0x820961F0
constexpr const char* kInstancesNullText = "AudioSoundSourceManager_c::GetSoundInstancesNum - The sound source pointer is NULL.";  // 0x82096240
constexpr const char* kInstancesNoHandleText = "AudioSoundSourceManager_c::GetSoundInstancesNum - The retrieved sound source handle is NULL.";  // 0x82096298
constexpr const char* kIsPlayingNullText = "AudioSoundSourceManager_c::IsSoundPlaying - Sound source pointer is NULL.";  // 0x820962F8
constexpr const char* kSetListenerNullText = "AudioSoundSourceManager_c::SetSoundSourceListener - Sound source pointer is NULL.";  // 0x82096348
constexpr const char* kSetVolumeNullText = "AudioSoundSourceManager_c::SetSoundVolume - Retrieved NULL pointer for sound source.";  // 0x820963A0
constexpr const char* kGetVolumeNullText = "AudioSoundSourceManager_c::GetSoundVolume - Retrieved NULL pointer for sound source.";  // 0x820963F8
constexpr const char* kSetSourceVolumeNullText = "AudioSoundSourceManager_c::SetSoundSourceVolume - Retrieved NULL pointer for sound source.";  // 0x82096450
constexpr const char* kGetSourceVolumeNullText = "AudioSoundSourceManager_c::GetSoundSourceVolume - Retrieved NULL pointer for sound source.";  // 0x820964B0
constexpr const char* kUpdateVolumeNullText = "AudioSoundSourceManager_c::UpdateSoundVolume - Retrieved NULL pointer for sound source.";  // 0x82096510
constexpr const char* kSliderNullText = "AudioSoundSourceManager_c::SetSliderValue - Retrieved NULL pointer for sound source.";  // 0x82096568
constexpr const char* kTransferNoOriginText = "AudioSoundSourceManager_c::TransferSound - Could not find the originating sound source %d";  // 0x820965C0
constexpr const char* kTransferNotPlayingFormat = "AudioSoundSourceManager_c::TransferSound - Sound %d no longer plays on sound source %d";  // 0x82096620
constexpr const char* kTransferToMultiText = "AudioSoundSourceManager_c::TransferSound - The destination sound source cannot have the value MultiSoundSource.";  // 0x82096678
constexpr const char* kTransferNoTargetText = "AudioSoundSourceManager_c::TransferSound - Could not find the destination sound source %d";  // 0x820966E8
constexpr const char* kSoundNameNullText = "AudioSoundSourceManager_c::GetSoundName - Retrieved NULL pointer for sound source.";  // 0x82096748
constexpr const char* kPositionNullText = "AudioSoundSourceManager_c::SetSoundSourcePosition - Invalid sound source pointer.";  // 0x820967A0
constexpr const char* kDirectionNullText = "AudioSoundSourceManager_c::SetSoundSourceDirection - Invalid sound source pointer.";  // 0x820967F8
constexpr const char* kUpNullText = "AudioSoundSourceManager_c::SetSoundSourceUp - Invalid sound source pointer.";  // 0x82096850
constexpr const char* kVelocityNullText = "AudioSoundSourceManager_c::SetSoundSourceVelocity - Invalid sound source pointer.";  // 0x820968A0
constexpr const char* kConeNullText = "AudioSoundSourceManager_c::SetSoundSourceCone - Invalid sound source pointer.";  // 0x820968F8
constexpr const char* kPauseSoundNullText = "AudioSoundSourceManager_c::PauseSound - Retrieved NULL pointer for sound source.";  // 0x82096948
constexpr const char* kPlayingNullText = "AudioSoundSourceManager_c::UpdatePlayingSoundSources - Retrieved NULL sound source pointer from the sound source map.";  // 0x820969A0
constexpr const char* kStopPriorityUnknownText = "AudioSoundSourceManager_c::FindStopCandidates - Could not find priority %d in the prioritised sounds map.";  // 0x82096A18
constexpr const char* kStopListNullText = "AudioSoundSourceManager_c::FindStopCandidates - Retrieved NULL pointer for sound list.";  // 0x82096A88
constexpr const char* kStopCandidateNullText = "AudioSoundSourceManager_c::FindStopCandidates - Retrieved NULL pointer for stopCandidateInfo.";  // 0x82096AE0
constexpr const char* kDestroyBadHandleText = "AudioSoundSourceManager_c::DestroySoundSourceAlways - The given sound source handle is invalid.";  // 0x82096C00
constexpr const char* kDestroyNullText = "AudioSoundSourceManager_c::DestroySoundSourceAlways - Invalid sound source pointer.";  // 0x82096C60
constexpr const char* kListenerKnownText = "AudioSoundSourceManager_c::RegisterListener - The given listener ID is already registered.";  // 0x82096CB8
constexpr const char* kListenerSourceFailedText = "AudioSoundSourceManager_c::RegisterListener - Failed to create a listener sound source.";  // 0x82096D18
constexpr const char* kUnregisterNullText = "AudioSoundSourceManager_c::UnregisterListener - Retrieved NULL pointer for listener info.";  // 0x82096D70
constexpr const char* kUnregisterAllNullText = "AudioSoundSourceManager_c::UnregisterAllListeners - Retrieved NULL pointer for listener info.";  // 0x82096DD0
constexpr const char* kPriorityExistsText = "AudioSoundSourceManager_c::AddPriority - The priority %d already exists in the set.";  // 0x82096E30
constexpr const char* kPriorityUnknownText = "AudioSoundSourceManager_c::AddSoundToPriorityLists - The priority %d is unknown.";  // 0x82096E88
constexpr const char* kPriorityListNullText = "AudioSoundSourceManager_c::AddSoundToPriorityLists - The retrieved sound info vector pointer is NULL";  // 0x82096EE0
constexpr const char* kSoundIdUnknownText = "AudioSoundSourceManager_c::UnregisterSoundID - Trying to unregister the sound ID but it is not in the  sound ID map.";  // 0x82096F48
constexpr const char* kSoundIdMessText = "AudioSoundSourceManager_c::UnregisterSoundID - Trying to unregister the sound ID but the sound ID map is a mess.";  // 0x82096FC0
constexpr const char* kCannotDestroyText = "AudioSoundSourceManager_c::DestroySoundSource - Cannot destroy this sound source.";  // 0x82097038
constexpr const char* kPrepareBadHandleText = "AudioSoundSourceManager_c::PrepareSound - The given sound source handle is invalid.";  // 0x82097090
constexpr const char* kPrepareNullText = "AudioSoundSourceManager_c::PrepareSound - The retrieved sound source pointer is NULL";  // 0x820970E8

// AudioSystem_c::AudioSystemError for a message without arguments.
void Report(AudioSoundSourceManager_c* self, uint32_t level, const char* text) {
  AudioSystem_c__AudioSystemError(self->system, level, text);
}

// The node of an int key (the folded find), null at the end.
template <typename Map>
typename Map::Node* FindIntNode(Map* map, int32_t key) {
  msstd::msMapIterator_s<Map> found;
  std__Tree_int_vector_AudioSoundSourceManager_c_SoundInfoPtrPtr__find(&found, map, &key);
  return found.node == map->head.get() ? nullptr : found.node;
}

// The node of an unsigned key, null at the end.
audioSourceManagerUintIntMap_s::Node* FindUintNode(audioSourceManagerUintIntMap_s* map, uint32_t key) {
  audioSourceManagerUintIntMap_s::Node* node = msstd::tree::Find(map, key);
  return node == map->head.get() ? nullptr : node;
}

// A walk of a map in order with its iterator: visit gets each node, then the iterator steps.
template <typename Map, typename Visit>
void WalkMap(Map* map, Visit visit) {
  msstd::msMapIterator_s<Map> it = {map, map->head->left};
  while (it.node != map->head.get()) {
    visit(it.node);
    std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(&it);
  }
}

// A range for over a vector, its end read again after each element; visit returns true to stop. Whether it stopped.
template <typename Vector, typename Visit>
bool WalkVector(Vector* vector, Visit visit) {
  for (typename Vector::Value* element = vector->first; element != vector->last.get(); ++element) {
    if (visit(element)) {
      return true;
    }
  }
  return false;
}

// The source a sound call names: the multichannel source playing the sound for the handle -2, else the source of the
// handle.
AudioSoundSource_c* SourceOf(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound) {
  if (source == kAnyMultiSoundSource) {
    return AudioSoundSourceManager_c__FindMultiSoundSource(self, sound);
  }
  return AudioSoundSourceManager_c__FindSoundSource(self, source);
}

// A source of a kind made with fwaudio's operator new and constructed for the workspace, null when it could not be
// made.
template <typename Source, typename... Args>
AudioSoundSource_c* NewSource(AudioSoundSourceManager_c* self, Source* (*construct)(Source*, AudioWorkspace_c*, Args...), Args... args) {
  void* memory = AudioWavebank_c__operator_new(sizeof(Source));
  return memory != nullptr ? construct(static_cast<Source*>(memory), self->workspace, args...) : nullptr;
}

// A vector setter of a source (position, direction, up, velocity) through its slot, reported for a handle without one.
void SetSourceVector(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* value, Fn<AudioSoundSourceSetVecFunc> AudioSoundSourceFuncs_s::*slot, const char* nullText) {
  AudioSoundSource_c* found = AudioSoundSourceManager_c__FindSoundSource(self, source);
  if (found == nullptr) {
    Report(self, kWarningLevel, nullText);
    return;
  }
  (found->vtable.get()->*slot)(found, value);
}

// The instances of a cue id on the source of a handle, playing or stopping, or 0 (reported).
uint32_t SoundInstancesOn(AudioSoundSourceManager_c* self, int32_t source, uint32_t id, bool stopping) {
  AudioSoundSource_c* found = AudioSoundSourceManager_c__FindSoundSource(self, source);
  if (found == nullptr) {
    Report(self, kWarningLevel, kInstancesNullText);
    return 0;
  }
  if (stopping) {
    return AudioSoundSource_c__GetStoppingSoundInstances(found, id);
  }
  return AudioSoundSource_c__GetPlayingSoundInstances(found, id);
}

// The stop candidates of a priority gathered (onto those already there). Whether there are any.
bool GatherCandidates(AudioSoundSourceManager_c* self, int32_t priority, audioSourceManagerSourceVector_s* candidates) {
  AudioSoundSourceManager_c__FindStopCandidates(self, priority, candidates);
  return msstd::vector::Size(candidates) != 0;
}

// The candidates sorted closest last, the first one's tagged sounds stopped at once and its tags cleared. Whether
// StopSoundWithTag stopped any.
bool StopFirstCandidate(audioSourceManagerSourceVector_s* candidates) {
  std__sort__Vector_iterator_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast({candidates, candidates->first}, {candidates, candidates->last}, AudioSoundSourceCloserDistanceLast_s{});
  AudioSoundSource_c* source = *candidates->first.get();
  const bool stopped = AudioSoundSource_c__StopSoundWithTag(source, kStopTag, true);
  AudioSoundSource_c__ClearAllTags(source);
  return stopped;
}

// Whether a cue may play under the priority cap, and whether its sound then goes in the priority lists (not for a cue
// without an instance limit); the cue's priority with them.
struct PriorityCheck {
  bool canPlay;
  bool listed;
  int32_t priority;
};

PriorityCheck CheckCuePriority(AudioSoundSourceManager_c* self, AudioSoundSource_c* source, const AudioCueInfo_c* info) {
  const int32_t priority = static_cast<int32_t>(AudioCueInfo_c__Priority(info));
  const bool unlimited = AudioCueInfo_c__InstanceLimit(info) == kNoInstanceLimit;
  const bool canPlay = AudioSoundSourceManager_c__CheckPriorityLists(self, source, priority, unlimited);
  return {canPlay, canPlay && !unlimited, priority};
}

// A prepared sound registered: one more of its cue id, and its source remembered.
void RegisterSound(AudioSoundSourceManager_c* self, uint32_t cue, uint32_t sound, int32_t source) {
  AudioSoundSourceManager_c__RegisterSoundID(self, cue);
  *msstd::tree::Index(&self->soundSources, sound) = source;
}

}  // namespace

// AudioSoundSourceManager_c::GetGlobalCentreChannelSoundSource(self), vtable slot 0x00: the global centre source's
// handle. The linker folded it with XGRAPHICS::GetAsMapInfo, an identical function (a word at +0x7C).
int32_t AudioSoundSourceManager_c__GetGlobalCentreChannelSoundSource(AudioSoundSourceManager_c* self) {
  return self->globalCentre;
}
DETIP_NATIVE(sub_828176C0, AudioSoundSourceManager_c__GetGlobalCentreChannelSoundSource);

// AudioSoundSourceManager_i's scalar deleting destructor(self, flags): freed with the game's operator delete when flags
// bit 0 is set. Returns self.
AudioSoundSourceManager_c* AudioSoundSourceManager_i__scalar_deleting_dtor(AudioSoundSourceManager_c* self, uint32_t flags) {
  self->vtable = nullptr;
  if ((flags & 1) != 0) {
    native::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A54CF0, AudioSoundSourceManager_i__scalar_deleting_dtor);

// AudioSoundSourceManager_c::GetManager(workspace): the workspace's sound source manager (workspace 0's, with a
// warning, for an unknown id).
AudioSoundSourceManager_c* AudioSoundSourceManager_c__GetManager(uint32_t workspace) {
  AudioWorkspace_c* found = AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c__Instance(), workspace);
  if (found == nullptr) {
    AudioSystem_c__AudioSystemError(AudioSystem_c__Instance(), kWarningLevel, kNoWorkspaceText, static_cast<int32_t>(workspace));
    found = AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c__Instance(), 0);
  }
  return found->sources;
}
DETIP_NATIVE(sub_82A54D38, AudioSoundSourceManager_c__GetManager);

// AudioSoundSourceManager_c::CreateSoundSourceObject(self, type): a new source of the kind for the workspace, or null
// (an unknown kind reported as an error, a failed allocation as out of memory).
AudioSoundSource_c* AudioSoundSourceManager_c__CreateSoundSourceObject(AudioSoundSourceManager_c* self, uint32_t type) {
  AudioSoundSource_c* source = nullptr;
  switch (type) {
    case kSoundSourceType3DPoint:
      source = NewSource(self, AudioSoundSource3DPoint_c__AudioSoundSource3DPoint_c);
      break;
    case kSoundSourceType3DLine:
      source = NewSource(self, AudioSoundSource3DLine_c__AudioSoundSource3DLine_c);
      break;
    case kSoundSourceTypeCentre:
      source = NewSource(self, AudioSoundSourceCentre_c__AudioSoundSourceCentre_c);
      break;
    case kSoundSourceTypeStereo:
    case kSoundSourceTypeQuad:
    case kSoundSourceTypeSix: {
      const int32_t channels = type == kSoundSourceTypeStereo ? 2 : type == kSoundSourceTypeQuad ? 4 : 6;
      source = NewSource(self, AudioSoundSourceMulti_c__AudioSoundSourceMulti_c, channels);
      break;
    }
    default:
      Report(self, kErrorLevel, kUnknownTypeText);
      return nullptr;
  }
  if (source == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
  }
  return source;
}
DETIP_NATIVE(sub_82A54DA8, AudioSoundSourceManager_c__CreateSoundSourceObject);

// AudioSoundSourceManager_c::CreateGlobalSoundSources(self, globalWorkspace): the centre, stereo, quad and six channel
// sources every manager has (CreateSoundSource, slot 0x10). The global workspace's id is not read.
void AudioSoundSourceManager_c__CreateGlobalSoundSources(AudioSoundSourceManager_c* self, int32_t globalWorkspace) {
  (void)globalWorkspace;
  self->globalCentre = AudioSoundSourceManager_c__CreateSoundSource(self, kSoundSourceTypeCentre);
  self->globalStereo = AudioSoundSourceManager_c__CreateSoundSource(self, kSoundSourceTypeStereo);
  self->globalQuad = AudioSoundSourceManager_c__CreateSoundSource(self, kSoundSourceTypeQuad);
  self->globalSix = AudioSoundSourceManager_c__CreateSoundSource(self, kSoundSourceTypeSix);
}
DETIP_NATIVE(sub_82A54EE0, AudioSoundSourceManager_c__CreateGlobalSoundSources);

// AudioSoundSourceManager_c::PlaySound(self, source, cue, flags, delay, startOffset), slot 0x4C: the sound prepared on
// the source (slot 0x50) and played (slot 0x64). Its handle, or -1.
uint32_t AudioSoundSourceManager_c__PlaySound(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, uint32_t flags, float delay, int32_t startOffset) {
  uint32_t sound = AudioSoundSourceManager_c__PrepareSound(self, source, cue, flags, delay, startOffset);
  if (sound == kNoSoundHandle) {
    return kNoSoundHandle;
  }
  AudioSoundSourceManager_c__PlayPrepared(self, source, &sound);
  return sound;
}
DETIP_NATIVE(sub_82A54F78, AudioSoundSourceManager_c__PlaySound);

// AudioSoundSourceManager_c::PrepareSoundMulti(self, cue, flags, delay, startOffset), slot 0x5C: the sound prepared on
// the global source of the cue's channel count (1, 2, 4 or 6; another count is an error). Its handle, or -1.
uint32_t AudioSoundSourceManager_c__PrepareSoundMulti(AudioSoundSourceManager_c* self, uint32_t cue, uint32_t flags, float delay, int32_t startOffset) {
  if (AudioDebugSoundsDisabled()) {
    return kNoSoundHandle;
  }
  const AudioCueInfo_c* info = AudioSystem_c__GetCueInfo(self->system, cue);
  if (info == nullptr) {
    return kNoSoundHandle;
  }
  int32_t source = kNoSoundSource;
  switch (AudioCueInfo_c__Channels(info)) {
    case 1:
      source = AudioSoundSourceManager_c__GetGlobalCentreChannelSoundSource(self);
      break;
    case 2:
      source = AudioSoundSourceManager_c__GetGlobalStereoChannelSoundSource(self);
      break;
    case 4:
      source = AudioSoundSourceManager_c__GetGlobalQuadChannelSoundSource(self);
      break;
    case 6:
      source = AudioSoundSourceManager_c__GetGlobalSixChannelSoundSource(self);
      break;
    default:
      Report(self, kErrorLevel, kInvalidChannelsText);
      return kNoSoundHandle;
  }
  if (source == kNoSoundSource) {
    return kNoSoundHandle;
  }
  return AudioSoundSourceManager_c__PrepareSound(self, source, cue, flags, delay, startOffset);
}
DETIP_NATIVE(sub_82A54FE8, AudioSoundSourceManager_c__PrepareSoundMulti);

// AudioSoundSourceManager_c::GetNextSoundSourceHandle(self): the next handle, an error reported when the count wraps
// to 0.
int32_t AudioSoundSourceManager_c__GetNextSoundSourceHandle(AudioSoundSourceManager_c* self) {
  const uint32_t handle = self->nextHandle;
  self->nextHandle = handle + 1;
  if (handle + 1 == 0) {
    Report(self, kErrorLevel, kHandleWrappedText);
  }
  return static_cast<int32_t>(handle);
}
DETIP_NATIVE(sub_82A550E8, AudioSoundSourceManager_c__GetNextSoundSourceHandle);

// AudioSoundSourceManager_c::DisplayDebugInfo(self, text, size): the source counts, then the count of sounds playing,
// appended to text when the switch is on.
void AudioSoundSourceManager_c__DisplayDebugInfo(AudioSoundSourceManager_c* self, char* text, uint32_t size) {
  if (!AudioDebugShowSourceCounts()) {
    return;
  }
  uint32_t used = static_cast<uint32_t>(std::strlen(text));
  std::snprintf(text + used, size - used, kSourceInfoFormat, static_cast<int32_t>(self->sources.size), static_cast<int32_t>(msstd::vector::Size(&self->stopping)));
  used = static_cast<uint32_t>(std::strlen(text));
  std::snprintf(text + used, size - used, kTotalSoundsFormat, static_cast<int32_t>(self->soundsPlaying));
}
DETIP_NATIVE(sub_82A552A0, AudioSoundSourceManager_c__DisplayDebugInfo);

// AudioSoundSource_c::GetPlayingSoundsNum(self): the source's cues that are neither prepared nor stopped (states 0, 6
// and 7 are not counted).
uint32_t AudioSoundSource_c__GetPlayingSoundsNum(AudioSoundSource_c* self) {
  uint32_t count = 0;
  WalkMap(&self->cues, [&](audioSoundSourceCueNode_s* node) {
    const int32_t state = AudioCueInstance_c__State(node->value);
    if (!(state == 0 || state == 6 || state == 7)) {
      ++count;
    }
  });
  return count;
}
DETIP_NATIVE(sub_82A55938, AudioSoundSource_c__GetPlayingSoundsNum);

// AudioSoundSourceManager_c::GetListenerSoundSource(self, listener), slot 0xAC: the handle of the listener's centre
// channel source, or -1; a warning for each null entry passed.
int32_t AudioSoundSourceManager_c__GetListenerSoundSource(AudioSoundSourceManager_c* self, uint32_t listener) {
  int32_t source = kNoSoundSource;
  WalkVector(&self->listeners, [&](Ptr<AudioSoundSourceManagerListenerInfo_s>* element) {
    const AudioSoundSourceManagerListenerInfo_s* info = *element;
    if (info == nullptr) {
      Report(self, kWarningLevel, kListenerSourceNullText);
      return false;
    }
    if (info->listener != listener) {
      return false;
    }
    source = info->source;
    return true;
  });
  return source;
}
DETIP_NATIVE(sub_82A55A08, AudioSoundSourceManager_c__GetListenerSoundSource);

// AudioSoundSourceManager_c::Show3DCues(self, showText, drawRange): every source draws its 3D cues.
void AudioSoundSourceManager_c__Show3DCues(AudioSoundSourceManager_c* self, bool showText, bool drawRange) {
  WalkMap(&self->sources, [&](audioSoundSourceNode_s* node) {
    AudioSoundSource_c* source = node->value;
    source->vtable->debugDraw3DCues(source, showText, drawRange);
  });
}
DETIP_NATIVE(sub_82A55AC8, AudioSoundSourceManager_c__Show3DCues);

// AudioSoundSourceManager_c::CanDestroySoundSource(self, source): false for a global source or a listener's own; a
// warning for each null listener entry passed.
bool AudioSoundSourceManager_c__CanDestroySoundSource(AudioSoundSourceManager_c* self, int32_t source) {
  if (source == self->globalCentre || source == self->globalStereo || source == self->globalQuad || source == self->globalSix) {
    return false;
  }
  const bool listenerSource = WalkVector(&self->listeners, [&](Ptr<AudioSoundSourceManagerListenerInfo_s>* element) {
    const AudioSoundSourceManagerListenerInfo_s* info = *element;
    if (info == nullptr) {
      Report(self, kWarningLevel, kCanDestroyNullText);
      return false;
    }
    return info->source == source;
  });
  return !listenerSource;
}
DETIP_NATIVE(sub_82A560A0, AudioSoundSourceManager_c__CanDestroySoundSource);

// AudioSoundSourceManager_c::StopObj(self, object), slot 0x3C: every sound of the sources a game object
// owns stopped with its release and the sources let go of it (no owner, part -1), the stopping sources included.
// Nothing for a null object.
void AudioSoundSourceManager_c__StopObj(AudioSoundSourceManager_c* self, const void* object) {
  if (object == nullptr) {
    return;
  }
  const auto release = [&](AudioSoundSource_c* source) {
    if (!source->vtable->isOwnedByGameObject(source, object)) {
      return;
    }
    source->vtable->stopAllSounds(source, false);
    source->vtable->setOwnerGameObject(source, nullptr, 0xFFFFFFFFu);
  };
  WalkMap(&self->sources, [&](audioSoundSourceNode_s* node) { release(node->value); });
  WalkVector(&self->stopping, [&](Ptr<AudioSoundSource_c>* element) {
    release(*element);
    return false;
  });
}
DETIP_NATIVE(sub_82A56190, AudioSoundSourceManager_c__StopObj);

// AudioSoundSourceManager_c::UpdateStoppingSoundSources(self): the stopping sources updated, the quiet ones deleted and
// erased. Retail quirk: a null entry is reported and the loop does not step on from it, so it reports it forever.
void AudioSoundSourceManager_c__UpdateStoppingSoundSources(AudioSoundSourceManager_c* self) {
  Ptr<AudioSoundSource_c>* element = self->stopping.first;
  while (element != self->stopping.last.get()) {
    AudioSoundSource_c* source = *element;
    if (source == nullptr) {
      Report(self, kWarningLevel, kStoppingNullText);
      continue;
    }
    source->vtable->update(source);
    if (!source->vtable->isActive(source)) {
      source->vtable->deletingDtor(source, 1);
      element = msstd::vector::Erase(&self->stopping, element);
    } else {
      ++element;
    }
  }
}
DETIP_NATIVE(sub_82A56370, AudioSoundSourceManager_c__UpdateStoppingSoundSources);

// AudioSoundSourceManager_c::PlaySoundCentreChannelSpecial(self, cue, flags, delay, position, source, sound,
// startOffset), slot 0x60: the sound played on the centre channel source of the listener closest to position (the
// global centre source when no listener has a position). The source's handle goes to *source, the sound's to *sound
// (untouched while sounds are disabled).
void AudioSoundSourceManager_c__PlaySoundCentreChannelSpecial(AudioSoundSourceManager_c* self, uint32_t cue, uint32_t flags, float delay, const ml::mlVec* position, int32_t* source, uint32_t* sound, int32_t startOffset) {
  if (AudioDebugSoundsDisabled()) {
    return;
  }
  *source = kNoSoundSource;
  float closest = kFarthest;
  WalkVector(&self->listeners, [&](Ptr<AudioSoundSourceManagerListenerInfo_s>* element) {
    const AudioSoundSourceManagerListenerInfo_s* info = *element;
    if (info == nullptr) {
      Report(self, kWarningLevel, kCentreSpecialNullText);
      return false;
    }
    const ml::mlVec* listenerPosition = AudioListenerManager_c__GetListenerPosition(self->workspace->listeners, info->listener);
    if (listenerPosition != nullptr) {
      const float distance = math::mathVecDistSq(listenerPosition, position);
      if (distance < closest) {
        closest = distance;
        *source = info->source;
      }
    }
    return false;
  });
  if (*source == kNoSoundSource) {
    *source = self->globalCentre;
  }
  *sound = AudioSoundSourceManager_c__PlaySound(self, *source, cue, flags, delay, startOffset);
}
DETIP_NATIVE(sub_82A564A8, AudioSoundSourceManager_c__PlaySoundCentreChannelSpecial);

// AudioSoundSourceManager_c::StopAllSounds(self, immediate), slot 0x68: every source's sounds stopped.
void AudioSoundSourceManager_c__StopAllSounds(AudioSoundSourceManager_c* self, bool immediate) {
  WalkMap(&self->sources, [&](audioSoundSourceNode_s* node) {
    if (AudioSoundSource_c* source = node->value) {
      source->vtable->stopAllSounds(source, immediate);
    }
  });
}
DETIP_NATIVE(sub_82A56620, AudioSoundSourceManager_c__StopAllSounds);

// AudioSoundSourceManager_c::IsListenerRegistered(self, listener); a warning for each null entry passed.
bool AudioSoundSourceManager_c__IsListenerRegistered(AudioSoundSourceManager_c* self, uint32_t listener) {
  return WalkVector(&self->listeners, [&](Ptr<AudioSoundSourceManagerListenerInfo_s>* element) {
    const AudioSoundSourceManagerListenerInfo_s* info = *element;
    if (info == nullptr) {
      Report(self, kWarningLevel, kRegisteredNullText);
      return false;
    }
    return info->listener == listener;
  });
}
DETIP_NATIVE(sub_82A566D8, AudioSoundSourceManager_c__IsListenerRegistered);

// AudioSoundSourceManager_c::PauseAll(self, pause), slot 0x40: every source's sounds paused or resumed, when that
// changes the manager's state; a warning for each null source.
void AudioSoundSourceManager_c__PauseAll(AudioSoundSourceManager_c* self, bool pause) {
  if ((self->paused != 0) == pause) {
    return;
  }
  WalkMap(&self->sources, [&](audioSoundSourceNode_s* node) {
    if (AudioSoundSource_c* source = node->value) {
      AudioSoundSource_c__PauseAllSounds(source, pause);
    } else {
      Report(self, kWarningLevel, kPauseAllNullText);
    }
  });
  self->paused = pause ? 1 : 0;
}
DETIP_NATIVE(sub_82A56798, AudioSoundSourceManager_c__PauseAll);

// AudioSoundSourceManager_c::Get3DSoundsNum(self): the sounds playing on the 3D sources; a warning for each null
// source.
uint32_t AudioSoundSourceManager_c__Get3DSoundsNum(AudioSoundSourceManager_c* self) {
  uint32_t count = 0;
  WalkMap(&self->sources, [&](audioSoundSourceNode_s* node) {
    AudioSoundSource_c* source = node->value;
    if (source == nullptr) {
      Report(self, kWarningLevel, k3DSoundsNullText);
      return;
    }
    if (source->vtable->is3D(source)) {
      count += AudioSoundSource_c__GetPlayingSoundsNum(source);
    }
  });
  return count;
}
DETIP_NATIVE(sub_82A56888, AudioSoundSourceManager_c__Get3DSoundsNum);

// AudioSoundSourceManager_c::FindMultiSoundSource(self, sound): the global stereo, quad or six channel source that
// plays the sound, or null (a warning). The source is asked before it is tested for null, as by the original.
AudioSoundSource_c* AudioSoundSourceManager_c__FindMultiSoundSource(AudioSoundSourceManager_c* self, uint32_t sound) {
  int32_t (*const globals[])(AudioSoundSourceManager_c*) = {AudioSoundSourceManager_c__GetGlobalStereoChannelSoundSource, AudioSoundSourceManager_c__GetGlobalQuadChannelSoundSource, AudioSoundSourceManager_c__GetGlobalSixChannelSoundSource};
  for (const auto global : globals) {
    audioSoundSourceNode_s* node = FindIntNode(&self->sources, global(self));
    if (node == nullptr) {
      continue;
    }
    AudioSoundSource_c* source = node->value;
    if (AudioSoundSource_c__IsSoundPlaying(source, sound) && source != nullptr) {
      return source;
    }
  }
  Report(self, kWarningLevel, kMultiNotFoundText);
  return nullptr;
}
DETIP_NATIVE(sub_82A56A28, AudioSoundSourceManager_c__FindMultiSoundSource);

// AudioSoundSourceManager_c::FindSoundByID(self, source, id), slot 0x74: the handle of the source's
// sound of the cue id, or -1 (a warning without a source).
uint32_t AudioSoundSourceManager_c__FindSoundByID(AudioSoundSourceManager_c* self, int32_t source, uint32_t id) {
  AudioSoundSource_c* found = AudioSoundSourceManager_c__FindSoundSource(self, source);
  if (found == nullptr) {
    Report(self, kWarningLevel, kFindByIdNullText);
    return kNoSoundHandle;
  }
  return AudioSoundSource_c__GetSoundHandle(found, id);
}
DETIP_NATIVE(sub_82A56C20, AudioSoundSourceManager_c__FindSoundByID);

// AudioSoundSourceManager_c::GetSoundInstancesNum(self, sources, id, listener, stopping), slot 0x78: the instances of
// a cue id, playing or stopping, on every source of the handles vector (a warning for a handle of -1), plus on the
// listener's centre source unless the listener is -1.
uint32_t AudioSoundSourceManager_c__GetSoundInstancesNum(AudioSoundSourceManager_c* self, const audioSourceManagerIntVector_s* sources, uint32_t id, uint32_t listener, bool stopping) {
  uint32_t count = 0;
  for (const int32_t* element = sources->first; element != sources->last.get(); ++element) {
    if (*element == kNoSoundSource) {
      Report(self, kWarningLevel, kInstancesNoHandleText);
    } else {
      count += SoundInstancesOn(self, *element, id, stopping);
    }
  }
  if (listener != kNoListenerId) {
    count += SoundInstancesOn(self, AudioSoundSourceManager_c__GetListenerSoundSource(self, listener), id, stopping);
  }
  return count;
}
DETIP_NATIVE(sub_82A56C78, AudioSoundSourceManager_c__GetSoundInstancesNum);

// AudioSoundSourceManager_c::IsSoundPlaying(self, source, sound), slot 0x7C: false (a warning) without a source.
bool AudioSoundSourceManager_c__IsSoundPlaying(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound) {
  AudioSoundSource_c* found = SourceOf(self, source, sound);
  if (found == nullptr) {
    Report(self, kWarningLevel, kIsPlayingNullText);
    return false;
  }
  return AudioSoundSource_c__IsSoundPlaying(found, sound);
}
DETIP_NATIVE(sub_82A56DC0, AudioSoundSourceManager_c__IsSoundPlaying);

// AudioSoundSourceManager_c::GetCuePlayingStatus(self, source, cue): the cue's status on its source, 0 without one.
int32_t AudioSoundSourceManager_c__GetCuePlayingStatus(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue) {
  AudioSoundSource_c* found = SourceOf(self, source, cue);
  if (found == nullptr) {
    return 0;
  }
  return AudioSoundSource_c__GetCuePlayingStatus(found, cue);
}
DETIP_NATIVE(sub_82A56E28, AudioSoundSourceManager_c__GetCuePlayingStatus);

// AudioSoundSourceManager_c::SetSoundSourceListener(self, source, listener): the source's listener (its slot 0x00).
void AudioSoundSourceManager_c__SetSoundSourceListener(AudioSoundSourceManager_c* self, int32_t source, int32_t listener) {
  AudioSoundSource_c* found = AudioSoundSourceManager_c__FindSoundSource(self, source);
  if (found == nullptr) {
    Report(self, kWarningLevel, kSetListenerNullText);
    return;
  }
  found->vtable->setListener(found, listener);
}
DETIP_NATIVE(sub_82A56E80, AudioSoundSourceManager_c__SetSoundSourceListener);

// AudioSoundSourceManager_c::SetSoundVolume(self, source, cue, volume), slot 0x80.
void AudioSoundSourceManager_c__SetSoundVolume(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, float volume) {
  AudioSoundSource_c* found = SourceOf(self, source, cue);
  if (found == nullptr) {
    Report(self, kWarningLevel, kSetVolumeNullText);
    return;
  }
  AudioSoundSource_c__SetSoundVolume(found, cue, volume);
}
DETIP_NATIVE(sub_82A56EF0, AudioSoundSourceManager_c__SetSoundVolume);

// AudioSoundSourceManager_c::GetSoundVolume(self, source, sound), slot 0x84: 0 (a warning) without a source.
float AudioSoundSourceManager_c__GetSoundVolume(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound) {
  float volume = 0.0f;
  AudioSoundSource_c* found = SourceOf(self, source, sound);
  if (found != nullptr) {
    volume = AudioSoundSource_c__GetSoundVolume(found, sound);
  } else {
    Report(self, kWarningLevel, kGetVolumeNullText);
  }
  return volume;
}
DETIP_NATIVE(sub_82A56F78, AudioSoundSourceManager_c__GetSoundVolume);

// AudioSoundSourceManager_c::SetSoundSourceVolume(self, source, volume), slot 0x44: the source's volume, applied to its
// sounds.
void AudioSoundSourceManager_c__SetSoundSourceVolume(AudioSoundSourceManager_c* self, int32_t source, float volume) {
  AudioSoundSource_c* found = AudioSoundSourceManager_c__FindSoundSource(self, source);
  if (found == nullptr) {
    Report(self, kWarningLevel, kSetSourceVolumeNullText);
    return;
  }
  found->volume = volume;
  AudioSoundSource_c__UpdateAllSoundVolumes(found);
}
DETIP_NATIVE(sub_82A57008, AudioSoundSourceManager_c__SetSoundSourceVolume);

// AudioSoundSourceManager_c::GetSoundSourceVolume(self, source), slot 0x48: 0 (a warning) without a source.
float AudioSoundSourceManager_c__GetSoundSourceVolume(AudioSoundSourceManager_c* self, int32_t source) {
  AudioSoundSource_c* found = AudioSoundSourceManager_c__FindSoundSource(self, source);
  if (found == nullptr) {
    Report(self, kWarningLevel, kGetSourceVolumeNullText);
    return 0.0f;
  }
  return found->volume;
}
DETIP_NATIVE(sub_82A57068, AudioSoundSourceManager_c__GetSoundSourceVolume);

// AudioSoundSourceManager_c::UpdateSoundVolume(self, source, cue): the cue's volume worked out again.
void AudioSoundSourceManager_c__UpdateSoundVolume(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue) {
  AudioSoundSource_c* found = SourceOf(self, source, cue);
  if (found == nullptr) {
    Report(self, kWarningLevel, kUpdateVolumeNullText);
    return;
  }
  AudioSoundSource_c__UpdateSoundVolume(found, cue);
}
DETIP_NATIVE(sub_82A570D0, AudioSoundSourceManager_c__UpdateSoundVolume);

// AudioSoundSourceManager_c::SetSliderValue(self, source, cue, slider, value), slot 0x88: one of the cue's variables.
void AudioSoundSourceManager_c__SetSliderValue(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, const char* slider, float value) {
  AudioSoundSource_c* found = SourceOf(self, source, cue);
  if (found == nullptr) {
    Report(self, kWarningLevel, kSliderNullText);
    return;
  }
  AudioSoundSource_c__SetSliderValue(found, cue, slider, value);
}
DETIP_NATIVE(sub_82A57148, AudioSoundSourceManager_c__SetSliderValue);

// AudioSoundSourceManager_c::GetSliderValue(self, source, sound, slider), slot 0x8C: 0 without a source.
float AudioSoundSourceManager_c__GetSliderValue(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound, const char* slider) {
  float value = 0.0f;
  AudioSoundSource_c* found = SourceOf(self, source, sound);
  if (found != nullptr) {
    value = AudioSoundSource_c__GetSliderValue(found, sound, slider);
  }
  return value;
}
DETIP_NATIVE(sub_82A571C0, AudioSoundSourceManager_c__GetSliderValue);

// AudioSoundSourceManager_c::GetDuration(self, source, cue), slot 0x98: the cue's length in seconds, 0 without a
// source.
float AudioSoundSourceManager_c__GetDuration(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue) {
  float duration = 0.0f;
  AudioSoundSource_c* found = SourceOf(self, source, cue);
  if (found != nullptr) {
    duration = AudioSoundSource_c__GetDuration(found, cue);
  }
  return duration;
}
DETIP_NATIVE(sub_82A57238, AudioSoundSourceManager_c__GetDuration);

// AudioSoundSourceManager_c::SetSoundSourceFireAndForgetFlag(self, source, fireAndForget): whether the source is
// deleted once its sounds have ended.
void AudioSoundSourceManager_c__SetSoundSourceFireAndForgetFlag(AudioSoundSourceManager_c* self, int32_t source, bool fireAndForget) {
  if (AudioSoundSource_c* found = AudioSoundSourceManager_c__FindSoundSource(self, source)) {
    found->fireAndForget = fireAndForget ? 1 : 0;
  }
}
DETIP_NATIVE(sub_82A572A0, AudioSoundSourceManager_c__SetSoundSourceFireAndForgetFlag);

// AudioSoundSourceManager_c::TransferSound(self, sound, from, to), slot 0xB0: a playing sound moved to another source.
// A sound no longer playing is a warning only when the transfer switch is on. Retail quirk: the message for a
// destination that is not found names the originating handle.
void AudioSoundSourceManager_c__TransferSound(AudioSoundSourceManager_c* self, uint32_t sound, int32_t from, int32_t to) {
  AudioSoundSource_c* source = SourceOf(self, from, sound);
  if (source == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kTransferNoOriginText, from);
    return;
  }
  if (!AudioSoundSource_c__IsSoundPlaying(source, sound)) {
    if (AudioDebugShowTransferInfo()) {
      AudioSystem_c__PrintWarning(self->system, kTransferNotPlayingFormat, static_cast<int32_t>(sound), from);
    }
    return;
  }
  if (to == kAnyMultiSoundSource) {
    Report(self, kWarningLevel, kTransferToMultiText);
    return;
  }
  AudioSoundSource_c* target = AudioSoundSourceManager_c__FindSoundSource(self, to);
  if (target == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kTransferNoTargetText, from);
    return;
  }
  AudioSoundSource_c__TransferSoundTo(source, sound, target);
}
DETIP_NATIVE(sub_82A572D8, AudioSoundSourceManager_c__TransferSound);

// AudioSoundSourceManager_c::FindSoundSource(self, source): the source of the handle, or null.
AudioSoundSource_c* AudioSoundSourceManager_c__FindSoundSource(AudioSoundSourceManager_c* self, int32_t source) {
  audioSoundSourceNode_s* node = FindIntNode(&self->sources, source);
  return node != nullptr ? node->value.get() : nullptr;
}
DETIP_NATIVE(sub_82A573C8, AudioSoundSourceManager_c__FindSoundSource);

// AudioSoundSourceManager_c::GetSoundIDNum(self, id), slot 0x90: how many sounds of the cue id play, or 0.
int32_t AudioSoundSourceManager_c__GetSoundIDNum(AudioSoundSourceManager_c* self, uint32_t id) {
  audioSourceManagerUintIntMap_s::Node* node = FindUintNode(&self->soundIdCounts, id);
  return node != nullptr ? node->value : 0;
}
DETIP_NATIVE(sub_82A57448, AudioSoundSourceManager_c__GetSoundIDNum);

// AudioSoundSourceManager_c::FindSoundSourceForSound(self, cue): the handle of the source a sound plays on, or -1.
int32_t AudioSoundSourceManager_c__FindSoundSourceForSound(AudioSoundSourceManager_c* self, uint32_t cue) {
  audioSourceManagerUintIntMap_s::Node* node = FindUintNode(&self->soundSources, cue);
  return node != nullptr ? node->value : kNoSoundSource;
}
DETIP_NATIVE(sub_82A574C8, AudioSoundSourceManager_c__FindSoundSourceForSound);

// AudioSoundSourceManager_c::GetSoundName(self, source, sound, name), slot 0x94: the sound's cue name copied into name
// (a warning without a source).
void AudioSoundSourceManager_c__GetSoundName(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound, msstd::msString_s* name) {
  AudioSoundSource_c* found = SourceOf(self, source, sound);
  if (found == nullptr) {
    Report(self, kWarningLevel, kSoundNameNullText);
    return;
  }
  AudioSoundSource_c__GetSoundName(found, sound, name);
}
DETIP_NATIVE(sub_82A57560, AudioSoundSourceManager_c__GetSoundName);

// AudioSoundSourceManager_c::GetSoundID(self, source, sound): the sound's cue id, or -1 without a source.
uint32_t AudioSoundSourceManager_c__GetSoundID(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound) {
  AudioSoundSource_c* found = SourceOf(self, source, sound);
  if (found == nullptr) {
    return kNoSoundHandle;
  }
  return AudioSoundSource_c__GetSoundID(found, sound);
}
DETIP_NATIVE(sub_82A575C8, AudioSoundSourceManager_c__GetSoundID);

// AudioSoundSourceManager_c::SetSoundStoppedCallback(self, source, cue, callback, context), slot 0x9C.
void AudioSoundSourceManager_c__SetSoundStoppedCallback(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, AudioCueCallback callback, void* context) {
  if (AudioSoundSource_c* found = SourceOf(self, source, cue)) {
    AudioSoundSource_c__SetSoundStoppedCallback(found, cue, callback, context);
  }
}
DETIP_NATIVE(sub_82A57620, AudioSoundSourceManager_c__SetSoundStoppedCallback);

// AudioSoundSourceManager_c::SetSoundPreparedCallback(self, source, cue, callback, context), slot 0xA0.
void AudioSoundSourceManager_c__SetSoundPreparedCallback(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, AudioCueCallback callback, void* context) {
  if (AudioSoundSource_c* found = SourceOf(self, source, cue)) {
    AudioSoundSource_c__SetSoundPreparedCallback(found, cue, callback, context);
  }
}
DETIP_NATIVE(sub_82A57670, AudioSoundSourceManager_c__SetSoundPreparedCallback);

// AudioSoundSourceManager_c::SetSoundMarkerCallback(self, source, sound, callback, context), slot 0xA4.
void AudioSoundSourceManager_c__SetSoundMarkerCallback(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound, AudioCueMarkerCallback callback, void* context) {
  if (AudioSoundSource_c* found = SourceOf(self, source, sound)) {
    AudioSoundSource_c__SetSoundMarkerCallback(found, sound, callback, context);
  }
}
DETIP_NATIVE(sub_82A576C0, AudioSoundSourceManager_c__SetSoundMarkerCallback);

// AudioSoundSourceManager_c::SetSoundSourceProperties(self, source, position, flags, path, effectChain,
// connectionInfo), slot 0x30: the source's properties (its slot 0x20), with the workspace's audio path of the id (none
// for -1). Nothing for a handle without a source.
void AudioSoundSourceManager_c__SetSoundSourceProperties(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* position, uint32_t flags, int32_t path, uint32_t effectChain, uint32_t connectionInfo) {
  AudioSoundSource_c* found = AudioSoundSourceManager_c__FindSoundSource(self, source);
  if (found == nullptr) {
    return;
  }
  AudioPath_c* audioPath = nullptr;
  if (path != -1) {
    audioPath = AudioPathManager_c__GetAudioPath(self->workspace->paths, path);
  }
  found->vtable->setProperties(found, position, flags, audioPath, effectChain, connectionInfo);
}
DETIP_NATIVE(sub_82A57710, AudioSoundSourceManager_c__SetSoundSourceProperties);

// AudioSoundSourceManager_c::SetSoundSourceOwnerGameObject(self, source, owner, part), slot 0x34.
void AudioSoundSourceManager_c__SetSoundSourceOwnerGameObject(AudioSoundSourceManager_c* self, int32_t source, void* owner, uint32_t part) {
  if (AudioSoundSource_c* found = AudioSoundSourceManager_c__FindSoundSource(self, source)) {
    found->vtable->setOwnerGameObject(found, owner, part);
  }
}
DETIP_NATIVE(sub_82A57790, AudioSoundSourceManager_c__SetSoundSourceOwnerGameObject);

// AudioSoundSourceManager_c::GetSoundSourceOwnerGameObject(self, source, owner, part), slot 0x38: the source's game
// object and part into the pointers given; nothing without a source.
void AudioSoundSourceManager_c__GetSoundSourceOwnerGameObject(AudioSoundSourceManager_c* self, int32_t source, void** owner, uint32_t* part) {
  if (AudioSoundSource_c* found = AudioSoundSourceManager_c__FindSoundSource(self, source)) {
    found->vtable->getOwnerGameObject(found, owner, part);
  }
}
DETIP_NATIVE(sub_82A577E8, AudioSoundSourceManager_c__GetSoundSourceOwnerGameObject);

// AudioSoundSourceManager_c::SetSoundSourcePosition(self, source, position), slot 0x1C.
void AudioSoundSourceManager_c__SetSoundSourcePosition(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* position) {
  SetSourceVector(self, source, position, &AudioSoundSourceFuncs_s::setPosition, kPositionNullText);
}
DETIP_NATIVE(sub_82A57840, AudioSoundSourceManager_c__SetSoundSourcePosition);

// AudioSoundSourceManager_c::SetSoundSourceDirection(self, source, direction), slot 0x20.
void AudioSoundSourceManager_c__SetSoundSourceDirection(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* direction) {
  SetSourceVector(self, source, direction, &AudioSoundSourceFuncs_s::setDirection, kDirectionNullText);
}
DETIP_NATIVE(sub_82A578B0, AudioSoundSourceManager_c__SetSoundSourceDirection);

// AudioSoundSourceManager_c::SetSoundSourceUp(self, source, up), slot 0x24.
void AudioSoundSourceManager_c__SetSoundSourceUp(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* up) {
  SetSourceVector(self, source, up, &AudioSoundSourceFuncs_s::setUp, kUpNullText);
}
DETIP_NATIVE(sub_82A57920, AudioSoundSourceManager_c__SetSoundSourceUp);

// AudioSoundSourceManager_c::SetSoundSourceVelocity(self, source, velocity), slot 0x28.
void AudioSoundSourceManager_c__SetSoundSourceVelocity(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* velocity) {
  SetSourceVector(self, source, velocity, &AudioSoundSourceFuncs_s::setVelocity, kVelocityNullText);
}
DETIP_NATIVE(sub_82A57990, AudioSoundSourceManager_c__SetSoundSourceVelocity);

// AudioSoundSourceManager_c::SetSoundSourceCone(self, source, innerAngle, innerVolume, innerReverb, innerLpf,
// outerAngle, outerVolume, outerReverb, outerLpf), slot 0x2C: the source's sound cone (its slot 0x28), the eight
// floats passed on in the order the caller gives them. fwaudio_pending.h names the parameters (inner, outer,
// innerVolume, outerVolume, innerLpf, outerLpf, innerReverb, outerReverb); the source's SetCone (the XEX at 0x82A668A8)
// reads them in the order named here.
void AudioSoundSourceManager_c__SetSoundSourceCone(AudioSoundSourceManager_c* self, int32_t source, float innerAngle, float innerVolume, float innerReverb, float innerLpf, float outerAngle, float outerVolume, float outerReverb, float outerLpf) {
  AudioSoundSource_c* found = AudioSoundSourceManager_c__FindSoundSource(self, source);
  if (found == nullptr) {
    Report(self, kWarningLevel, kConeNullText);
    return;
  }
  found->vtable->setCone(found, innerAngle, innerVolume, innerReverb, innerLpf, outerAngle, outerVolume, outerReverb, outerLpf);
}
DETIP_NATIVE(sub_82A57A00, AudioSoundSourceManager_c__SetSoundSourceCone);

// AudioSoundSourceManager_c::PlaySoundMulti(self, cue, flags, delay, startOffset), slot 0x58: the sound prepared on
// the global source of the cue's channel count (slot 0x5C) and played on the source it was registered with. Its
// handle, or -1.
uint32_t AudioSoundSourceManager_c__PlaySoundMulti(AudioSoundSourceManager_c* self, uint32_t cue, uint32_t flags, float delay, int32_t startOffset) {
  uint32_t sound = AudioSoundSourceManager_c__PrepareSoundMulti(self, cue, flags, delay, startOffset);
  if (sound == kNoSoundHandle) {
    return kNoSoundHandle;
  }
  const int32_t source = AudioSoundSourceManager_c__FindSoundSourceForSound(self, sound);
  AudioSoundSourceManager_c__PlayPrepared(self, source, &sound);
  return sound;
}
DETIP_NATIVE(sub_82A57AB0, AudioSoundSourceManager_c__PlaySoundMulti);

// AudioSoundSourceManager_c::PlayPrepared(self, source, cue), slot 0x64: a prepared cue played; the handle the cue
// gives back replaces *cue. Nothing without a source.
void AudioSoundSourceManager_c__PlayPrepared(AudioSoundSourceManager_c* self, int32_t source, uint32_t* cue) {
  AudioSoundSource_c* found = source == kAnyMultiSoundSource ? AudioSoundSourceManager_c__FindMultiSoundSource(self, *cue) : AudioSoundSourceManager_c__FindSoundSource(self, source);
  if (found == nullptr) {
    return;
  }
  AudioSoundSource_c__PlayPrepared(found, cue);
}
DETIP_NATIVE(sub_82A57B18, AudioSoundSourceManager_c__PlayPrepared);

// AudioSoundSourceManager_c::StopSound(self, source, cue, flags), slot 0x6C: the cue stopped on its source (the
// source's slot 0x80), at once when the flags' low byte is set. Nothing without a source.
void AudioSoundSourceManager_c__StopSound(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, uint32_t flags) {
  AudioSoundSource_c* found = SourceOf(self, source, cue);
  if (found == nullptr) {
    return;
  }
  found->vtable->stopSound(found, cue, static_cast<uint8_t>(flags) != 0);
}
DETIP_NATIVE(sub_82A57B68, AudioSoundSourceManager_c__StopSound);

// AudioSoundSourceManager_c::PauseSound(self, source, cue, pause), slot 0x70: the cue paused or resumed on its source
// (the source's slot 0x78, the low byte of pause); a warning without a source.
void AudioSoundSourceManager_c__PauseSound(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, uint32_t pause) {
  AudioSoundSource_c* found = SourceOf(self, source, cue);
  if (found == nullptr) {
    Report(self, kWarningLevel, kPauseSoundNullText);
    return;
  }
  found->vtable->pauseSound(found, cue, static_cast<uint8_t>(pause) != 0);
}
DETIP_NATIVE(sub_82A57BD8, AudioSoundSourceManager_c__PauseSound);

// AudioSoundSourceManager_c::IsSoundPaused(self, source, cue): 1 when the cue is paused, 0 without a source.
uint32_t AudioSoundSourceManager_c__IsSoundPaused(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue) {
  AudioSoundSource_c* found = SourceOf(self, source, cue);
  if (found == nullptr) {
    return 0;
  }
  return found->vtable->isSoundPaused(found, cue) ? 1u : 0u;
}
DETIP_NATIVE(sub_82A57C48, AudioSoundSourceManager_c__IsSoundPaused);

// AudioSoundSourceManager_c::UpdatePlayingSoundSources(self): every source updated; a fire and forget source gone
// quiet deleted and erased; a warning for each null source.
void AudioSoundSourceManager_c__UpdatePlayingSoundSources(AudioSoundSourceManager_c* self) {
  audioSoundSourceIterator_s it = {&self->sources, self->sources.head->left};
  while (it.node != self->sources.head.get()) {
    bool finished = false;
    AudioSoundSource_c* source = it.node->value;
    if (source != nullptr) {
      source->vtable->update(source);
      if (source->fireAndForget != 0 && !source->vtable->isActive(source)) {
        finished = true;
      }
    } else {
      Report(self, kWarningLevel, kPlayingNullText);
    }
    if (finished) {
      source->vtable->deletingDtor(source, 1);
      it.node = msstd::tree::EraseNode(&self->sources, it.node);
    } else {
      std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(&it);
    }
  }
}
DETIP_NATIVE(sub_82A57F88, AudioSoundSourceManager_c__UpdatePlayingSoundSources);

// AudioSoundSourceManager_c::UnregisterSoundFromSoundSource(self, sound): the sound's entry in the map of sound
// sources erased.
void AudioSoundSourceManager_c__UnregisterSoundFromSoundSource(AudioSoundSourceManager_c* self, uint32_t sound) {
  if (audioSourceManagerUintIntMap_s::Node* node = FindUintNode(&self->soundSources, sound)) {
    msstd::tree::EraseNode(&self->soundSources, node);
  }
}
DETIP_NATIVE(sub_82A580B8, AudioSoundSourceManager_c__UnregisterSoundFromSoundSource);

// AudioSoundSourceManager_c::Update(self): the playing sources updated, then the stopping ones.
void AudioSoundSourceManager_c__Update(AudioSoundSourceManager_c* self) {
  AudioSoundSourceManager_c__UpdatePlayingSoundSources(self);
  AudioSoundSourceManager_c__UpdateStoppingSoundSources(self);
}
DETIP_NATIVE(sub_82A58130, AudioSoundSourceManager_c__Update);

// AudioSoundSourceManager_c::FindStopCandidates<ConditionIgnored>(self, priority, candidates): every source with a
// sound playing at the priority that is not a loud one: the sound tagged and its source pushed on candidates (once per
// sound). The condition object the template takes is empty and not passed. An unknown priority or a null list is a
// warning.
void AudioSoundSourceManager_c__FindStopCandidates(AudioSoundSourceManager_c* self, int32_t priority, audioSourceManagerSourceVector_s* candidates) {
  audioSourceManagerPriorityMap_s::Node* node = FindIntNode(&self->priorityLists, priority);
  if (node == nullptr) {
    // The guest's %d reads whatever r6 holds; the priority is what it names.
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kStopPriorityUnknownText, priority);
    return;
  }
  audioSourceManagerSoundInfoVector_s* sounds = node->value;
  if (sounds == nullptr) {
    Report(self, kWarningLevel, kStopListNullText);
    return;
  }
  WalkVector(sounds, [&](Ptr<AudioSoundSourceManagerSoundInfo_s>* element) {
    const AudioSoundSourceManagerSoundInfo_s* info = *element;
    if (info == nullptr) {
      Report(self, kWarningLevel, kStopCandidateNullText);
      return false;
    }
    AudioSoundSource_c* source = AudioSoundSourceManager_c__FindSoundSource(self, info->source);
    if (source != nullptr && !AudioSoundSource_c__IsLoudSound(source, info->sound)) {
      AudioSoundSource_c__TagSound(source, info->sound, kStopTag);
      msstd::vector::PushBack(candidates, Ptr<AudioSoundSource_c>(source), kMaxVectorWords);
    }
    return false;
  });
}
DETIP_NATIVE(sub_82A58168, AudioSoundSourceManager_c__FindStopCandidates);

// AudioSoundSourceManager_c::~AudioSoundSourceManager_c(self): every source deleted, the stopping ones too, and the
// containers freed. The ListenerInfo records and the priorities' sound vectors are not freed, as by the original.
void AudioSoundSourceManager_c__dtor(AudioSoundSourceManager_c* self) {
  self->vtable = nullptr;
  audioSoundSourceNode_s* node = self->sources.head->left;
  while (node != self->sources.head.get()) {
    if (AudioSoundSource_c* source = node->value) {
      source->vtable->deletingDtor(source, 1);
    }
    node = msstd::tree::EraseNode(&self->sources, node);
  }
  Ptr<AudioSoundSource_c>* element = self->stopping.first;
  while (element != self->stopping.last.get()) {
    if (AudioSoundSource_c* source = *element) {
      source->vtable->deletingDtor(source, 1);
    }
    element = msstd::vector::Erase(&self->stopping, element);
  }
  msstd::vector::Tidy(&self->listeners);
  msstd::tree::Destroy(&self->priorityLists);
  msstd::vector::Tidy(&self->priorities);
  msstd::tree::Destroy(&self->soundSources);
  msstd::tree::Destroy(&self->soundIdCounts);
  msstd::vector::Tidy(&self->stopping);
  msstd::tree::Destroy(&self->sources);
  self->vtable = nullptr;
}
DETIP_NATIVE(sub_82A582D0, AudioSoundSourceManager_c__dtor);

// AudioSoundSourceManager_c::GetGlobalStereoChannelSoundSource(self), slot 0x04.
int32_t AudioSoundSourceManager_c__GetGlobalStereoChannelSoundSource(AudioSoundSourceManager_c* self) {
  return self->globalStereo;
}
DETIP_NATIVE(sub_82A58488, AudioSoundSourceManager_c__GetGlobalStereoChannelSoundSource);

// AudioSoundSourceManager_c::GetGlobalQuadChannelSoundSource(self), slot 0x08.
int32_t AudioSoundSourceManager_c__GetGlobalQuadChannelSoundSource(AudioSoundSourceManager_c* self) {
  return self->globalQuad;
}
DETIP_NATIVE(sub_82A58490, AudioSoundSourceManager_c__GetGlobalQuadChannelSoundSource);

// AudioSoundSourceManager_c::GetGlobalSixChannelSoundSource(self), slot 0x0C.
int32_t AudioSoundSourceManager_c__GetGlobalSixChannelSoundSource(AudioSoundSourceManager_c* self) {
  return self->globalSix;
}
DETIP_NATIVE(sub_82A58498, AudioSoundSourceManager_c__GetGlobalSixChannelSoundSource);

// AudioSoundSourceManager_c::CreateSoundSource(self, type), slot 0x10: a new source entered under a new handle. The
// handle, or -1 (sounds disabled, or the source not made).
int32_t AudioSoundSourceManager_c__CreateSoundSource(AudioSoundSourceManager_c* self, uint32_t type) {
  if (AudioDebugSoundsDisabled()) {
    return kNoSoundSource;
  }
  AudioSoundSource_c* source = AudioSoundSourceManager_c__CreateSoundSourceObject(self, type);
  if (source == nullptr) {
    return kNoSoundSource;
  }
  const int32_t handle = AudioSoundSourceManager_c__GetNextSoundSourceHandle(self);
  AudioSoundSource_c__SetOwnHandle(source, handle);
  *msstd::tree::Index(&self->sources, handle) = source;
  return handle;
}
DETIP_NATIVE(sub_82A584A0, AudioSoundSourceManager_c__CreateSoundSource);

// AudioSoundSourceManager_c::DestroySoundSourceAlways(self, source): the source taken out of the map and put on the
// stopping vector. False (a warning) for a handle without a source.
bool AudioSoundSourceManager_c__DestroySoundSourceAlways(AudioSoundSourceManager_c* self, int32_t source) {
  audioSoundSourceNode_s* node = FindIntNode(&self->sources, source);
  if (node == nullptr) {
    Report(self, kWarningLevel, kDestroyBadHandleText);
    return false;
  }
  const Ptr<AudioSoundSource_c> found = node->value;
  if (!found) {
    Report(self, kWarningLevel, kDestroyNullText);
    return false;
  }
  msstd::tree::EraseNode(&self->sources, node);
  msstd::vector::PushBack(&self->stopping, found, kMaxVectorWords);
  return true;
}
DETIP_NATIVE(sub_82A58508, AudioSoundSourceManager_c__DestroySoundSourceAlways);

// AudioSoundSourceManager_c::DestroyAllSoundSources(self), slot 0x18: every source that may be destroyed (not a global
// or a listener's, and releasable) has its sounds stopped with their release and moves to the stopping vector.
void AudioSoundSourceManager_c__DestroyAllSoundSources(AudioSoundSourceManager_c* self) {
  audioSoundSourceIterator_s it = {&self->sources, self->sources.head->left};
  while (it.node != self->sources.head.get()) {
    const int32_t handle = it.node->key;
    const Ptr<AudioSoundSource_c> source = it.node->value;
    if (AudioSoundSourceManager_c__CanDestroySoundSource(self, handle) && source->releasable != 0) {
      source->vtable->stopAllSounds(source, false);
      msstd::vector::PushBack(&self->stopping, source, kMaxVectorWords);
      audioSoundSourceNode_s* erased = it.node;
      std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(&it);
      msstd::tree::EraseNode(&self->sources, erased);
    } else {
      std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(&it);
    }
  }
}
DETIP_NATIVE(sub_82A585D8, AudioSoundSourceManager_c__DestroyAllSoundSources);

// AudioSoundSourceManager_c::RegisterListener(self, listener): a centre channel source made for the listener and
// entered with it. False when the listener is known already or the source cannot be made (each an error).
bool AudioSoundSourceManager_c__RegisterListener(AudioSoundSourceManager_c* self, uint32_t listener) {
  if (AudioSoundSourceManager_c__IsListenerRegistered(self, listener)) {
    Report(self, kErrorLevel, kListenerKnownText);
    return false;
  }
  auto* info = static_cast<AudioSoundSourceManagerListenerInfo_s*>(native::Allocate(sizeof(AudioSoundSourceManagerListenerInfo_s)));
  if (info == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return false;
  }
  info->listener = listener;
  info->source = AudioSoundSourceManager_c__CreateSoundSource(self, kSoundSourceTypeCentre);
  if (info->source == kNoSoundSource) {
    Report(self, kErrorLevel, kListenerSourceFailedText);
    native::Free(info);
    return false;
  }
  AudioSoundSourceManager_c__SetSoundSourceListener(self, info->source, static_cast<int32_t>(listener));
  msstd::vector::PushBack(&self->listeners, Ptr<AudioSoundSourceManagerListenerInfo_s>(info), kMaxVectorWords);
  return true;
}
DETIP_NATIVE(sub_82A586D0, AudioSoundSourceManager_c__RegisterListener);

// AudioSoundSourceManager_c::UnregisterListener(self, listener): the listener's source destroyed and its entry freed
// and erased; a warning for each null entry passed. Whether it was registered.
bool AudioSoundSourceManager_c__UnregisterListener(AudioSoundSourceManager_c* self, uint32_t listener) {
  return WalkVector(&self->listeners, [&](Ptr<AudioSoundSourceManagerListenerInfo_s>* element) {
    AudioSoundSourceManagerListenerInfo_s* info = *element;
    if (info == nullptr) {
      Report(self, kWarningLevel, kUnregisterNullText);
      return false;
    }
    if (info->listener != listener) {
      return false;
    }
    AudioSoundSourceManager_c__DestroySoundSourceAlways(self, info->source);
    native::Free(info);
    msstd::vector::Erase(&self->listeners, element);
    return true;
  });
}
DETIP_NATIVE(sub_82A587A8, AudioSoundSourceManager_c__UnregisterListener);

// AudioSoundSourceManager_c::UnregisterAllListeners(self), slot 0xA8: every listener's source destroyed and its entry
// freed and erased; a null entry is a warning and erased too.
void AudioSoundSourceManager_c__UnregisterAllListeners(AudioSoundSourceManager_c* self) {
  Ptr<AudioSoundSourceManagerListenerInfo_s>* element = self->listeners.first;
  while (element != self->listeners.last.get()) {
    if (AudioSoundSourceManagerListenerInfo_s* info = *element) {
      AudioSoundSourceManager_c__DestroySoundSourceAlways(self, info->source);
      native::Free(info);
    } else {
      Report(self, kWarningLevel, kUnregisterAllNullText);
    }
    element = msstd::vector::Erase(&self->listeners, element);
  }
}
DETIP_NATIVE(sub_82A58898, AudioSoundSourceManager_c__UnregisterAllListeners);

// AudioSoundSourceManager_c::AddPriority(self, priority), slot 0xB4: a new priority entered in the sorted vector with
// an empty list of sounds, and the lowest and highest priorities widened to it. A priority already there is a warning.
void AudioSoundSourceManager_c__AddPriority(AudioSoundSourceManager_c* self, int32_t priority) {
  const int32_t* found = self->priorities.first;
  while (found != self->priorities.last.get() && *found != priority) {
    ++found;
  }
  if (found != self->priorities.last.get()) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kPriorityExistsText, priority);
    return;
  }
  msstd::vector::PushBack(&self->priorities, priority, kMaxVectorWords);
  std__sort__Vector_iterator_int({&self->priorities, self->priorities.first}, {&self->priorities, self->priorities.last});
  // The list's proxy word is left as allocated, as by the original.
  auto* sounds = static_cast<audioSourceManagerSoundInfoVector_s*>(native::Allocate(sizeof(audioSourceManagerSoundInfoVector_s)));
  if (sounds == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return;
  }
  sounds->first = nullptr;
  sounds->last = nullptr;
  sounds->end = nullptr;
  msstd::tree::InsertUnique(&self->priorityLists, priority, Ptr<audioSourceManagerSoundInfoVector_s>(sounds));
  if (priority < self->lowestPriority || self->lowestPriority == kNoPriority) {
    self->lowestPriority = priority;
  }
  if (priority > self->highestPriority || self->highestPriority == kNoPriority) {
    self->highestPriority = priority;
  }
}
DETIP_NATIVE(sub_82A58980, AudioSoundSourceManager_c__AddPriority);

// AudioSoundSourceManager_c::AddSoundToPriorityLists(self, source, sound, priority): the sound entered in its
// priority's list, when it has a priority and the audio system caps the 3D sounds. An unknown priority or a null list
// is a warning.
void AudioSoundSourceManager_c__AddSoundToPriorityLists(AudioSoundSourceManager_c* self, int32_t source, uint32_t sound, int32_t priority) {
  if (priority == kNoPriority || static_cast<int32_t>(self->system->max3DSounds) <= 0) {
    return;
  }
  audioSourceManagerPriorityMap_s::Node* node = FindIntNode(&self->priorityLists, priority);
  if (node == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kPriorityUnknownText, priority);
    return;
  }
  audioSourceManagerSoundInfoVector_s* sounds = node->value;
  if (sounds == nullptr) {
    Report(self, kWarningLevel, kPriorityListNullText);
    return;
  }
  auto* info = static_cast<AudioSoundSourceManagerSoundInfo_s*>(native::Allocate(sizeof(AudioSoundSourceManagerSoundInfo_s)));
  if (info == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return;
  }
  info->source = source;
  info->sound = sound;
  msstd::vector::PushBack(sounds, Ptr<AudioSoundSourceManagerSoundInfo_s>(info), kMaxVectorWords);
}
DETIP_NATIVE(sub_82A58B48, AudioSoundSourceManager_c__AddSoundToPriorityLists);

// AudioSoundSourceManager_c::CheckPriorityLists(self, source, priority, unlimited): whether a new 3D sound of the
// priority may play. Under the audio system's cap (AudioSystem_c +0x160) it may. At the cap, walking down from the
// highest priority while the priorities are above this one, each priority's stop candidates are gathered and the
// furthest candidate's sounds stopped (CloserDistanceLast sorts the closest last); when that stopped nothing and the
// cue has no instance limit, the same with this priority's own candidates. The candidates of every priority visited
// pile up in the one vector, and each stop sorts and stops from all of them. The source is not read.
//
// Retail quirk: the walk never stops at the first priority, so while every priority is higher the guest goes on reading
// the words before the vector's storage (heap bookkeeping, each looked up as a priority and reported unknown). Natively
// the walk ends at the first priority.
bool AudioSoundSourceManager_c__CheckPriorityLists(AudioSoundSourceManager_c* self, AudioSoundSource_c* source, int32_t priority, bool unlimited) {
  (void)source;
  audioSourceManagerSourceVector_s candidates{};
  bool result = false;
  const int32_t max = static_cast<int32_t>(self->system->max3DSounds);
  if (max <= 0 || static_cast<int32_t>(AudioSoundSourceManager_c__Get3DSoundsNum(self)) < max) {
    result = true;
  } else {
    if (self->highestPriority > priority) {
      for (int32_t* it = self->priorities.last.get() - 1; *it > priority; --it) {
        if (GatherCandidates(self, *it, &candidates)) {
          result = StopFirstCandidate(&candidates);
        }
        if (it == self->priorities.first.get()) {
          break;
        }
      }
    }
    if (!result && unlimited) {
      if (GatherCandidates(self, priority, &candidates)) {
        result = StopFirstCandidate(&candidates);
      }
    }
  }
  msstd::vector::Tidy(&candidates);
  return result;
}
DETIP_NATIVE(sub_82A58C58, AudioSoundSourceManager_c__CheckPriorityLists);

// AudioSoundSourceManager_c::RegisterSoundID(self, id): one more sound of the cue id playing.
void AudioSoundSourceManager_c__RegisterSoundID(AudioSoundSourceManager_c* self, uint32_t id) {
  audioSourceManagerUintIntMap_s::Node* node = FindUintNode(&self->soundIdCounts, id);
  const int32_t count = node != nullptr ? node->value + 1 : 1;
  *msstd::tree::Index(&self->soundIdCounts, id) = count;
  ++self->soundsPlaying;
}
DETIP_NATIVE(sub_82A58F30, AudioSoundSourceManager_c__RegisterSoundID);

// AudioSoundSourceManager_c::UnregisterSoundID(self, id): one sound of the cue id less, its entry erased at 0. An id
// not counted, or counted at 0 or less, is a warning.
void AudioSoundSourceManager_c__UnregisterSoundID(AudioSoundSourceManager_c* self, uint32_t id) {
  audioSourceManagerUintIntMap_s::Node* node = FindUintNode(&self->soundIdCounts, id);
  if (node == nullptr) {
    Report(self, kWarningLevel, kSoundIdUnknownText);
    return;
  }
  const int32_t count = node->value;
  if (count <= 0) {
    Report(self, kWarningLevel, kSoundIdMessText);
    return;
  }
  *msstd::tree::Index(&self->soundIdCounts, id) = count - 1;
  --self->soundsPlaying;
  if (node->value == 0) {
    msstd::tree::EraseNode(&self->soundIdCounts, node);
  }
}
DETIP_NATIVE(sub_82A58FF8, AudioSoundSourceManager_c__UnregisterSoundID);

// AudioSoundSourceManager_c::AudioSoundSourceManager_c(self, workspace): empty maps and vectors, no priorities, the
// cull distance 1, then the global sources made. Returns self.
AudioSoundSourceManager_c* AudioSoundSourceManager_c__AudioSoundSourceManager_c(AudioSoundSourceManager_c* self, AudioWorkspace_c* workspace) {
  self->vtable = nullptr;
  self->system = AudioSystem_c__Instance();
  self->workspace = workspace;
  self->nextHandle = 0;
  msstd::tree::Construct(&self->sources);
  self->stopping.first = nullptr;
  self->stopping.last = nullptr;
  self->stopping.end = nullptr;
  msstd::tree::Construct(&self->soundIdCounts);
  self->soundsPlaying = 0;
  msstd::tree::Construct(&self->soundSources);
  self->priorities.first = nullptr;
  self->priorities.last = nullptr;
  self->priorities.end = nullptr;
  msstd::tree::Construct(&self->priorityLists);
  self->lowestPriority = kNoPriority;
  self->highestPriority = kNoPriority;
  self->listeners.first = nullptr;
  self->listeners.last = nullptr;
  self->listeners.end = nullptr;
  self->paused = 0;
  self->cullDistance = 1;
  self->unknown_94 = 0;
  AudioSoundSourceManager_c__CreateGlobalSoundSources(self, AudioSystem_c__GetGlobalWorkspace(self->system));
  return self;
}
DETIP_NATIVE(sub_82A590E8, AudioSoundSourceManager_c__AudioSoundSourceManager_c);

// AudioSoundSourceManager_c's scalar deleting destructor(self, flags), slot 0xB8: freed through the system's allocator
// when flags bit 0 is set. Returns self.
AudioSoundSourceManager_c* AudioSoundSourceManager_c__scalar_deleting_dtor(AudioSoundSourceManager_c* self, uint32_t flags) {
  AudioSoundSourceManager_c__dtor(self);
  if ((flags & 1) != 0 && self != nullptr) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A591B0, AudioSoundSourceManager_c__scalar_deleting_dtor);

// AudioSoundSourceManager_c::DestroySoundSource(self, source), slot 0x14: the source destroyed unless it is a global or
// a listener's one (an info message). Whether it was.
bool AudioSoundSourceManager_c__DestroySoundSource(AudioSoundSourceManager_c* self, int32_t source) {
  if (AudioSoundSourceManager_c__CanDestroySoundSource(self, source)) {
    return AudioSoundSourceManager_c__DestroySoundSourceAlways(self, source);
  }
  Report(self, kInfoLevel, kCannotDestroyText);
  return false;
}
DETIP_NATIVE(sub_82A59218, AudioSoundSourceManager_c__DestroySoundSource);

// AudioSoundSourceManager_c::PrepareSound(self, source, cue, flags, delay, startOffset), slot 0x50: a sound of the cue
// prepared on the source (its slot 0x1C), a 3D source's only when the priority cap allows it; a sound made new (not an
// instance already playing changed) is registered with the manager, and a 3D one with an instance limit entered in its
// priority's list. The sound's handle, or -1 (an unknown handle or a null source is a warning).
uint32_t AudioSoundSourceManager_c__PrepareSound(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, uint32_t flags, float delay, int32_t startOffset) {
  if (AudioDebugSoundsDisabled()) {
    return kNoSoundHandle;
  }
  audioSoundSourceNode_s* node = FindIntNode(&self->sources, source);
  if (node == nullptr) {
    Report(self, kWarningLevel, kPrepareBadHandleText);
    return kNoSoundHandle;
  }
  AudioSoundSource_c* found = node->value;
  if (found == nullptr) {
    Report(self, kWarningLevel, kPrepareNullText);
    return kNoSoundHandle;
  }
  PriorityCheck check = {true, false, kNoPriority};
  if (found->vtable->is3D(found)) {
    if (const AudioCueInfo_c* info = AudioSystem_c__GetCueInfo(self->system, cue)) {
      check = CheckCuePriority(self, found, info);
    }
  }
  if (!check.canPlay) {
    return kNoSoundHandle;
  }
  bool registered = true;
  const uint32_t sound = found->vtable->prepareSound(found, cue, flags, startOffset, &registered, delay);
  if (sound != kNoSoundHandle && registered) {
    RegisterSound(self, cue, sound, source);
  }
  if (check.listed) {
    AudioSoundSourceManager_c__AddSoundToPriorityLists(self, source, sound, check.priority);
  }
  return sound;
}
DETIP_NATIVE(sub_82A59270, AudioSoundSourceManager_c__PrepareSound);

// AudioSoundSourceManager_c::PlaySound3DSimple(self, cue, position, effectChain, connectionInfo, sourceFlags, flags,
// delay, startOffset), slot 0x54: a fire and forget 3D point source made for one sound, given its properties (no
// path), and the sound prepared and played on it when the priority cap allows it (else the source is deleted again);
// the source is entered under its handle at the end. Retail quirk: for a cue the audio system does not know the source
// is neither entered nor deleted (it leaks).
void AudioSoundSourceManager_c__PlaySound3DSimple(AudioSoundSourceManager_c* self, uint32_t cue, const ml::mlVec* position, uint32_t effectChain, uint32_t connectionInfo, uint32_t sourceFlags, uint32_t flags, float delay, int32_t startOffset) {
  if (AudioDebugSoundsDisabled()) {
    return;
  }
  AudioSoundSource_c* source = NewSource(self, AudioSoundSource3DPoint_c__AudioSoundSource3DPoint_c);
  if (source == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return;
  }
  const int32_t handle = AudioSoundSourceManager_c__GetNextSoundSourceHandle(self);
  AudioSoundSource_c__SetOwnHandle(source, handle);
  source->fireAndForget = 1;
  source->vtable->setProperties(source, position, sourceFlags, nullptr, effectChain, connectionInfo);
  const AudioCueInfo_c* info = AudioSystem_c__GetCueInfo(self->system, cue);
  if (info == nullptr) {
    return;
  }
  const PriorityCheck check = CheckCuePriority(self, source, info);
  if (!check.canPlay) {
    source->vtable->deletingDtor(source, 1);
    return;
  }
  bool registered = true;
  uint32_t sound = source->vtable->prepareSound(source, cue, flags, startOffset, &registered, delay);
  if (sound != kNoSoundHandle) {
    AudioSoundSource_c__PlayPrepared(source, &sound);
    if (sound != kNoSoundHandle && registered) {
      RegisterSound(self, cue, sound, handle);
    }
  }
  if (check.listed) {
    AudioSoundSourceManager_c__AddSoundToPriorityLists(self, handle, sound, check.priority);
  }
  *msstd::tree::Index(&self->sources, handle) = source;
}
DETIP_NATIVE(sub_82A59458, AudioSoundSourceManager_c__PlaySound3DSimple);

// The manager's size, and the fields other groups read (native only).
uint32_t AudioSoundSourceManager_c__SizeOf() {
  return static_cast<uint32_t>(sizeof(AudioSoundSourceManager_c));
}

uint32_t AudioSoundSourceManager_c__SoundsPlaying(const AudioSoundSourceManager_c* self) {
  return self->soundsPlaying;
}

int32_t AudioSoundSourceManager_c__CullDistance(const AudioSoundSourceManager_c* self) {
  return self->cullDistance;
}

}  // namespace detip::native::fwaudio
