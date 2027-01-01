// audioworkspacemanager, native (stage 1 lib/fwaudio/audioworkspacemanager.cpp): AudioWorkspaceManager_c, the singleton
// that owns every AudioWorkspace_c, in a std::map by id. Each call forwards to the workspace of the given id (an id of
// -1 is invalid, or means all of them for StopAllSounds), reporting a missing one; CreateWorkspace hands out the next
// free id. The map's library copies the guest's linker placed in other files (find, operator[], erase, _Init, _Tidy,
// const_iterator::_Inc) are the shared code of fwaudio_std.h directly; the _Lrotate copy the linker placed in this
// object is here.
//
// The file's twelve OVERDRIVEFX initializers are in fwaudio_overdrive_limits.cpp.

#include "core/native.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/listener_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr const char* kStopNullText = "AudioWorkspaceManager_c::StopAllSounds - Retrieved NULL workspace pointer.";                    // 0x82095398
constexpr const char* kPauseNullText = "AudioWorkspaceManager_c::PauseAllSounds - Retrieved NULL workspace pointer.";                  // 0x820953E8
constexpr const char* kIsPausedNullText = "AudioWorkspaceManager_c::IsPaused - Retrieved NULL workspace pointer.";                     // 0x82095438
constexpr const char* kSetVolumeNullText = "AudioWorkspaceManager_c::SetVolume - Retrieved NULL workspace pointer.";                   // 0x82095480
constexpr const char* kGetVolumeNullText = "AudioWorkspaceManager_c::GetVolume - Retrieved NULL workspace pointer.";                   // 0x820954C8
constexpr const char* kMuteNullText = "AudioWorkspaceManager_c::Mute - Retrieved NULL workspace pointer.";                             // 0x82095510
constexpr const char* kIsMutedNullText = "AudioWorkspaceManager_c::IsMuted - Retrieved NULL workspace pointer.";                       // 0x82095558
constexpr const char* kSetDistanceNullText = "AudioWorkspaceManager_c::SetDistanceScalar - Retrieved NULL workspace pointer.";         // 0x820955A0
constexpr const char* kGetDistanceNullText = "AudioWorkspaceManager_c::GetDistanceScalar - Retrieved NULL workspace pointer.";         // 0x820955F0
constexpr const char* kRemoveInvalidText = "AudioWorkspaceManager_c::RemoveSound - Invalid workspace ID.";                             // 0x82095640
constexpr const char* kRemoveNullText = "AudioWorkspaceManager_c::RemoveSound - Retrieved NULL pointer for workspace.";                // 0x82095680
constexpr const char* kDestroyMissingText = "AudioWorkspaceManager_c::DestroyWorkspace - Couldn't destroy workspace, couldn't find it.";  // 0x820956D0
constexpr const char* kCreatedFormat = "%s - Created workspace with ID: %d";                                                           // 0x82095768
constexpr const char* kCreateName = "AudioWorkspaceManager_c::CreateWorkspace";                                                        // 0x8209578C
constexpr const char* kRecreateFormat = "%s - Trying to recreate the workspace with ID: %d.";                                          // 0x820957B8
constexpr const char* kCreateObjectName = "AudioWorkspaceManager_c::CreateWorkspaceObject";                                            // 0x820957EC
constexpr const char* kAddInvalidText = "AudioWorkspaceManager_c::AddSound - Invalid workspace ID.";                                   // 0x8209581C

// The singleton (0x82C11248).
AudioWorkspaceManager_c*& Instance() {
  static AudioWorkspaceManager_c* manager = nullptr;
  return manager;
}

// The workspace of the id, or null with nullText reported as a warning.
AudioWorkspace_c* WorkspaceOrReport(AudioWorkspaceManager_c* self, uint32_t workspace, const char* nullText) {
  AudioWorkspace_c* found = AudioWorkspaceManager_c__FindWorkspace(self, workspace);
  if (found == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, nullText);
  }
  return found;
}

// Every workspace of the map in order; visit returns true to stop. Whether it was stopped.
template <typename Visit>
bool WalkWorkspaces(AudioWorkspaceManager_c* self, Visit visit) {
  audioWorkspaceMap_s* map = &self->workspaces;
  for (audioWorkspaceNode_s* node = map->head->left; node != map->head.get(); node = msstd::tree::Next(node)) {
    if (visit(node->value.get())) {
      return true;
    }
  }
  return false;
}

// A new workspace of the id made with fwaudio's operator new, null when the allocation failed.
AudioWorkspace_c* NewWorkspace(uint32_t workspace) {
  auto* memory = static_cast<AudioWorkspace_c*>(AudioWavebank_c__operator_new(sizeof(AudioWorkspace_c)));
  return memory != nullptr ? AudioWorkspace_c__AudioWorkspace_c(memory, workspace) : nullptr;
}

// A workspace destroyed and given back through fwaudio's operator delete (nothing for null).
void DeleteWorkspace(AudioWorkspace_c* workspace) {
  if (workspace != nullptr) {
    AudioWorkspace_c__dtor(workspace);
    AudioSpecialEffect_c__operator_delete(workspace);
  }
}

}  // namespace

// AudioWorkspaceManager_i's vector deleting destructor(self, flags): the interface's vtable back, then freed with the
// game's operator delete when flags bit 0 is set. Returns self.
AudioWorkspaceManager_c* AudioWorkspaceManager_i__vector_deleting_dtor(AudioWorkspaceManager_c* self, uint32_t flags) {
  self->vtable = nullptr;
  if ((flags & 1) != 0) {
    native::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A4FAE8, AudioWorkspaceManager_i__vector_deleting_dtor);

// AudioWorkspaceManager_c::Release(): the singleton destroyed (its deleting destructor, slot 0x34) and forgotten.
void AudioWorkspaceManager_c__Release() {
  if (AudioWorkspaceManager_c* manager = Instance()) {
    AudioWorkspaceManager_c__vector_deleting_dtor(manager, 1);
  }
  Instance() = nullptr;
}
DETIP_NATIVE(sub_82A4FB30, AudioWorkspaceManager_c__Release);

// AudioWorkspaceManager_c::AnySoundsExist(self): whether the sound source manager of any workspace has a sound playing.
bool AudioWorkspaceManager_c__AnySoundsExist(AudioWorkspaceManager_c* self) {
  return WalkWorkspaces(self, [](AudioWorkspace_c* workspace) { return AudioSoundSourceManager_c__SoundsPlaying(workspace->sources) != 0; });
}
DETIP_NATIVE(sub_82A4FB80, AudioWorkspaceManager_c__AnySoundsExist);

// AudioWorkspaceManager_c::Tick(self, seconds), vtable slot 0x38: every workspace ticked with the frame's seconds.
void AudioWorkspaceManager_c__Tick(AudioWorkspaceManager_c* self, float seconds) {
  WalkWorkspaces(self, [seconds](AudioWorkspace_c* workspace) {
    AudioWorkspace_c__Tick(workspace, seconds);
    return false;
  });
}
DETIP_NATIVE(sub_82A4FC30, AudioWorkspaceManager_c__Tick);

// AudioWorkspaceManager_c::FindWorkspace(self, workspace): the workspace of the id, or null.
AudioWorkspace_c* AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c* self, uint32_t workspace) {
  audioWorkspaceMap_s* map = &self->workspaces;
  audioWorkspaceNode_s* node = msstd::tree::Find(map, workspace);
  if (node == map->head.get()) {
    return nullptr;
  }
  return node->value;
}
DETIP_NATIVE(sub_82A4FCD8, AudioWorkspaceManager_c__FindWorkspace);

// AudioWorkspaceManager_c::StopAllSounds(self, workspace, flags), vtable slot 0x0C: the sounds of the workspace
// stopped, or of every workspace for -1.
void AudioWorkspaceManager_c__StopAllSounds(AudioWorkspaceManager_c* self, uint32_t workspace, uint32_t flags) {
  if (workspace != kNoWorkspace) {
    if (AudioWorkspace_c* found = WorkspaceOrReport(self, workspace, kStopNullText)) {
      AudioWorkspace_c__StopAllSounds(found, flags);
    }
    return;
  }
  WalkWorkspaces(self, [flags](AudioWorkspace_c* each) {
    AudioWorkspace_c__StopAllSounds(each, flags);
    return false;
  });
}
DETIP_NATIVE(sub_82A4FD58, AudioWorkspaceManager_c__StopAllSounds);

// AudioWorkspaceManager_c::PauseAllSounds(self, workspace, pause), vtable slot 0x10: the workspace's sounds paused or
// resumed.
void AudioWorkspaceManager_c__PauseAllSounds(AudioWorkspaceManager_c* self, uint32_t workspace, bool pause) {
  if (AudioWorkspace_c* found = WorkspaceOrReport(self, workspace, kPauseNullText)) {
    AudioWorkspace_c__PauseAllSounds(found, pause);
  }
}
DETIP_NATIVE(sub_82A4FE38, AudioWorkspaceManager_c__PauseAllSounds);

// AudioWorkspaceManager_c::IsPaused(self, workspace), vtable slot 0x14: the workspace's paused byte, false when it is
// missing.
bool AudioWorkspaceManager_c__IsPaused(AudioWorkspaceManager_c* self, uint32_t workspace) {
  AudioWorkspace_c* found = WorkspaceOrReport(self, workspace, kIsPausedNullText);
  return found != nullptr && found->paused != 0;
}
DETIP_NATIVE(sub_82A4FE98, AudioWorkspaceManager_c__IsPaused);

// AudioWorkspaceManager_c::SetVolume(self, workspace, volume), vtable slot 0x18: the workspace's volume set.
void AudioWorkspaceManager_c__SetVolume(AudioWorkspaceManager_c* self, uint32_t workspace, float volume) {
  if (AudioWorkspace_c* found = WorkspaceOrReport(self, workspace, kSetVolumeNullText)) {
    AudioWorkspace_c__SetVolume(found, volume);
  }
}
DETIP_NATIVE(sub_82A4FEF8, AudioWorkspaceManager_c__SetVolume);

// AudioWorkspaceManager_c::GetVolume(self, workspace), vtable slot 0x1C: the workspace's volume, 0 while it is muted or
// when it is missing.
float AudioWorkspaceManager_c__GetVolume(AudioWorkspaceManager_c* self, uint32_t workspace) {
  AudioWorkspace_c* found = WorkspaceOrReport(self, workspace, kGetVolumeNullText);
  if (found == nullptr || found->muted != 0) {
    return 0.0f;
  }
  return found->volume;
}
DETIP_NATIVE(sub_82A4FF58, AudioWorkspaceManager_c__GetVolume);

// AudioWorkspaceManager_c::Mute(self, workspace, mute), vtable slot 0x20: the workspace's muted byte set.
void AudioWorkspaceManager_c__Mute(AudioWorkspaceManager_c* self, uint32_t workspace, bool mute) {
  if (AudioWorkspace_c* found = WorkspaceOrReport(self, workspace, kMuteNullText)) {
    found->muted = mute ? 1 : 0;
  }
}
DETIP_NATIVE(sub_82A4FFC8, AudioWorkspaceManager_c__Mute);

// AudioWorkspaceManager_c::IsMuted(self, workspace), vtable slot 0x24: the workspace's muted byte, false when it is
// missing.
bool AudioWorkspaceManager_c__IsMuted(AudioWorkspaceManager_c* self, uint32_t workspace) {
  AudioWorkspace_c* found = WorkspaceOrReport(self, workspace, kIsMutedNullText);
  return found != nullptr && found->muted != 0;
}
DETIP_NATIVE(sub_82A50028, AudioWorkspaceManager_c__IsMuted);

// AudioWorkspaceManager_c::SetDistanceScalar(self, workspace, scalar), vtable slot 0x28: the workspace's distance
// scalar, 1 for one not above 0 (or a NaN).
void AudioWorkspaceManager_c__SetDistanceScalar(AudioWorkspaceManager_c* self, uint32_t workspace, float scalar) {
  if (AudioWorkspace_c* found = WorkspaceOrReport(self, workspace, kSetDistanceNullText)) {
    if (!(scalar > 0.0f)) {
      scalar = 1.0f;
    }
    found->distanceScalar = scalar;
  }
}
DETIP_NATIVE(sub_82A50088, AudioWorkspaceManager_c__SetDistanceScalar);

// AudioWorkspaceManager_c::GetDistanceScalar(self, workspace), vtable slot 0x2C: the workspace's distance scalar, 0
// when it is missing.
float AudioWorkspaceManager_c__GetDistanceScalar(AudioWorkspaceManager_c* self, uint32_t workspace) {
  AudioWorkspace_c* found = WorkspaceOrReport(self, workspace, kGetDistanceNullText);
  return found != nullptr ? found->distanceScalar : 0.0f;
}
DETIP_NATIVE(sub_82A50100, AudioWorkspaceManager_c__GetDistanceScalar);

// AudioWorkspaceManager_c::RemoveSound(self, workspace, source, cue): the sound taken out of the workspace; a warning
// for the id -1 or a missing workspace.
void AudioWorkspaceManager_c__RemoveSound(AudioWorkspaceManager_c* self, uint32_t workspace, int32_t source, uint32_t cue) {
  if (workspace == kNoWorkspace) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kRemoveInvalidText);
    return;
  }
  if (AudioWorkspace_c* found = WorkspaceOrReport(self, workspace, kRemoveNullText)) {
    AudioWorkspace_c__RemoveSound(found, source, cue);
  }
}
DETIP_NATIVE(sub_82A50168, AudioWorkspaceManager_c__RemoveSound);

// AudioWorkspaceManager_c::Show3DCues(self, workspace, showText, drawRange), vtable slot 0x30: the workspace's 3D cue
// display, nothing (and no warning) when it is missing.
void AudioWorkspaceManager_c__Show3DCues(AudioWorkspaceManager_c* self, uint32_t workspace, bool showText, bool drawRange) {
  if (AudioWorkspace_c* found = AudioWorkspaceManager_c__FindWorkspace(self, workspace)) {
    AudioWorkspace_c__Show3DCues(found, showText, drawRange);
  }
}
DETIP_NATIVE(sub_82A501D0, AudioWorkspaceManager_c__Show3DCues);

// AudioWorkspaceManager_c::DestroyWorkspace(self, workspace), vtable slot 0x08: the workspace destroyed and its node
// erased; a warning when there is none.
void AudioWorkspaceManager_c__DestroyWorkspace(AudioWorkspaceManager_c* self, uint32_t workspace) {
  audioWorkspaceMap_s* map = &self->workspaces;
  audioWorkspaceNode_s* node = msstd::tree::Find(map, workspace);
  if (node == map->head.get()) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kDestroyMissingText);
    return;
  }
  DeleteWorkspace(node->value);
  msstd::tree::EraseNode(map, node);
}
DETIP_NATIVE(sub_82A50220, AudioWorkspaceManager_c__DestroyWorkspace);

// AudioWorkspaceManager_c::~AudioWorkspaceManager_c(self): every workspace destroyed, then the map freed.
void AudioWorkspaceManager_c__dtor(AudioWorkspaceManager_c* self) {
  self->vtable = nullptr;
  WalkWorkspaces(self, [](AudioWorkspace_c* workspace) {
    DeleteWorkspace(workspace);
    return false;
  });
  msstd::tree::Destroy(&self->workspaces);
  self->vtable = nullptr;
}
DETIP_NATIVE(sub_82A502F0, AudioWorkspaceManager_c__dtor);

// AudioWorkspaceManager_c::AudioWorkspaceManager_c(self): no workspaces, ids from 0, on the audio system. Returns self.
AudioWorkspaceManager_c* AudioWorkspaceManager_c__AudioWorkspaceManager_c(AudioWorkspaceManager_c* self) {
  self->vtable = nullptr;
  self->system = AudioSystem_c__Instance();
  msstd::tree::Construct(&self->workspaces);
  self->nextId = 0;
  return self;
}
DETIP_NATIVE(sub_82A503B0, AudioWorkspaceManager_c__AudioWorkspaceManager_c);

// AudioWorkspaceManager_c's vector deleting destructor(self, flags), vtable slot 0x34: freed through the audio system
// when flags bit 0 is set. Returns self.
AudioWorkspaceManager_c* AudioWorkspaceManager_c__vector_deleting_dtor(AudioWorkspaceManager_c* self, uint32_t flags) {
  AudioWorkspaceManager_c__dtor(self);
  if ((flags & 1) != 0 && self != nullptr) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A50400, AudioWorkspaceManager_c__vector_deleting_dtor);

// AudioWorkspaceManager_c::Instance(): the singleton, made through the audio system's allocator on first use; an out
// of memory report (and the null singleton) when the allocation fails.
AudioWorkspaceManager_c* AudioWorkspaceManager_c__Instance() {
  if (Instance() != nullptr) {
    return Instance();
  }
  auto* manager = static_cast<AudioWorkspaceManager_c*>(FwAllocator::Allocate(sizeof(AudioWorkspaceManager_c)));
  if (manager != nullptr) {
    manager = AudioWorkspaceManager_c__AudioWorkspaceManager_c(manager);
  }
  Instance() = manager;
  if (manager != nullptr) {
    return manager;
  }
  AudioSystem_c__OutOfMemory(AudioSystem_c__Instance(), 0);
  return Instance();
}
DETIP_NATIVE(sub_82A50468, AudioWorkspaceManager_c__Instance);

// AudioWorkspaceManager_c::CreateWorkspace(self), vtable slot 0x04: a workspace under the next free id (from +0x14),
// which is returned; an info line names it, or an out of memory report. The next id counts on past it. Retail quirk:
// when the next id reaches -1 it is skipped without a new find, so the taken id before it is tested again and the id
// steps on to 0.
uint32_t AudioWorkspaceManager_c__CreateWorkspace(AudioWorkspaceManager_c* self) {
  audioWorkspaceMap_s* map = &self->workspaces;
  uint32_t next = self->nextId;
  uint32_t id = next;
  audioWorkspaceNode_s* found = msstd::tree::Find(map, id);
  while (found != map->head.get()) {
    ++next;
    self->nextId = next;
    if (next == kNoWorkspace) {
      continue;
    }
    id = next;
    found = msstd::tree::Find(map, id);
  }
  if (AudioWorkspace_c* workspace = NewWorkspace(id)) {
    *msstd::tree::Index(map, id) = workspace;
    AudioSystem_c__PrintInfo(self->system, kCreatedFormat, kCreateName, static_cast<int32_t>(id));
  } else {
    AudioSystem_c__OutOfMemory(self->system, 0);
  }
  ++self->nextId;
  return id;
}
DETIP_NATIVE(sub_82A504E8, AudioWorkspaceManager_c__CreateWorkspace);

// AudioWorkspaceManager_c::CreateWorkspaceObject(self, workspace): a new workspace under the id, or null (with a
// warning) when the id is taken, or null (with an out of memory report) when it cannot be made.
AudioWorkspace_c* AudioWorkspaceManager_c__CreateWorkspaceObject(AudioWorkspaceManager_c* self, uint32_t workspace) {
  audioWorkspaceMap_s* map = &self->workspaces;
  if (msstd::tree::Find(map, workspace) != map->head.get()) {
    AudioSystem_c__PrintWarning(self->system, kRecreateFormat, kCreateObjectName, static_cast<int32_t>(workspace));
    return nullptr;
  }
  AudioWorkspace_c* made = NewWorkspace(workspace);
  if (made != nullptr) {
    *msstd::tree::Index(map, workspace) = made;
  } else {
    AudioSystem_c__OutOfMemory(self->system, 0);
  }
  return made;
}
DETIP_NATIVE(sub_82A505F8, AudioWorkspaceManager_c__CreateWorkspaceObject);

// AudioWorkspaceManager_c::AddSound(self, workspace, source, cue): the sound added to the workspace, which is made when
// missing; a warning for the id -1.
void AudioWorkspaceManager_c__AddSound(AudioWorkspaceManager_c* self, uint32_t workspace, int32_t source, uint32_t cue) {
  if (workspace == kNoWorkspace) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kAddInvalidText);
    return;
  }
  AudioWorkspace_c* found = AudioWorkspaceManager_c__FindWorkspace(self, workspace);
  if (found == nullptr) {
    found = AudioWorkspaceManager_c__CreateWorkspaceObject(self, workspace);
    if (found == nullptr) {
      return;
    }
  }
  AudioWorkspace_c__AddSound(found, source, cue);
}
DETIP_NATIVE(sub_82A506C8, AudioWorkspaceManager_c__AddSound);

// AudioWorkspaceManager_c::CreateWorkspace(self, workspace), vtable slot 0x00: CreateWorkspaceObject. The guest returns
// its workspace; the one caller (audioWorkspaceCreate) drops it, and the C interface declares this void
// (fwaudio_pending.h).
void AudioWorkspaceManager_c__Create(AudioWorkspaceManager_c* self, uint32_t workspace) {
  AudioWorkspaceManager_c__CreateWorkspaceObject(self, workspace);
}
DETIP_NATIVE(sub_82A50738, AudioWorkspaceManager_c__Create);

// std::_Tree<int, std::map<int, AudioPathManager_c::NodeInfo*>*>::_Lrotate(map, where), folded with every int keyed
// map of words.
void std__Tree_int_map_int_AudioPathManager_c_NodeInfoPtrPtr___Lrotate(audioIntWordMap_s* map, audioIntWordMap_s::Node* where) {
  msstd::tree::RotateLeft(map, where);
}
DETIP_NATIVE(sub_82A63918, std__Tree_int_map_int_AudioPathManager_c_NodeInfoPtrPtr___Lrotate);

}  // namespace detip::native::fwaudio
