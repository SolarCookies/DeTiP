// audiosoundsourcecentre, native (stage 1 lib/fwaudio/audiosoundsourcecentre.cpp): AudioSoundSourceCentre_c, a mono
// sound source on the centre channel of its listener (speech, a loud sound close by): its cues get a main submix voice
// on its listener when they are prepared or attached. The guest's linker also placed two AudioSoundSourceMulti_c
// functions here (SetProperties and Update, which the centre source shares) and the debug check of the cue map.
//
// The file's twelve OVERDRIVEFX initializers are in fwaudio_overdrive_limits.cpp.

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/listener_pending.h"
#include "lib/fwaudio/source.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kUnsetVolume = -1.0f;  // 0x8209B048: a volume left to the cue
constexpr int32_t kCentreChannels = 1;

constexpr const char* kCreatedMessage = "AudioSoundSourceCentre_c::AudioSoundSourceCentre_c (0x%x) : Created centre-channel sound source.";  // 0x8209B088
constexpr const char* kNullCueMessage = "AudioSoundSourceCentre_c::PrepareSound - Cue pointer is NULL.";  // 0x8209B184
constexpr const char* kEmptyMessage = "";  // 0x820A0E08

}  // namespace

// AudioSoundSourceCentre_c::AudioSoundSourceCentre_c(self, workspace): a mono source. Returns self.
AudioSoundSourceCentre_c* AudioSoundSourceCentre_c__AudioSoundSourceCentre_c(AudioSoundSourceCentre_c* self, AudioWorkspace_c* workspace) {
  AudioSoundSource_c__AudioSoundSource_c(self, workspace);
  self->vtable = AudioSoundSourceCentreFuncs();
  self->channels = kCentreChannels;
  if (AudioDebugShowSourceInfo()) {
    AudioSystem_c__PrintInfo(self->system, kCreatedMessage, AddressText(self));
  }
  return self;
}
DETIP_NATIVE(sub_82A68968, AudioSoundSourceCentre_c__AudioSoundSourceCentre_c);

// AudioSoundSourceCentre_c::SetListener(self, listener), vtable slot 0x00 (the base's and the multi source's too): the
// listener the source plays for.
void AudioSoundSourceCentre_c__SetListener(AudioSoundSource_c* self, int32_t listener) {
  self->listener = listener;
}
DETIP_NATIVE(sub_82A689D0, AudioSoundSourceCentre_c__SetListener);

// AudioSoundSourceCentre_c::PrepareSound(self, cue, flags, startOffset, registered, volume), vtable slot 0x1C: the
// sound made through the source's CreateSound, not positional (a volume of -1 becomes 0), its cue given a main submix
// voice on the source's listener. The sound's handle.
uint32_t AudioSoundSourceCentre_c__PrepareSound(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool* registered, float volume) {
  if (volume == kUnsetVolume) {
    volume = 0.0f;
  }
  const uint32_t handle = self->vtable->createSound(self, cue, flags, startOffset, false, registered, volume);
  if (AudioCueInstance_c* instance = AudioSoundSource_c__GetSoundCue(self, handle)) {
    AudioCueInstance_c__CreateMainSubmixVoice(instance, self->listener, self->effectChain, self->connectionInfo);
  } else {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNullCueMessage);
  }
  return handle;
}
DETIP_NATIVE(sub_82A689D8, AudioSoundSourceCentre_c__PrepareSound);

// AudioSoundSourceMulti_c::SetProperties(self, position, flags, path, effectChain, connectionInfo), vtable slot 0x20 of
// the centre and multi sources: the flags set and the two words kept. The position and path are not read.
void AudioSoundSourceMulti_c__SetProperties(AudioSoundSource_c* self, const ml::mlVec* position, uint32_t flags, AudioPath_c* path, uint32_t effectChain, uint32_t connectionInfo) {
  self->vtable->setFlags(self, flags);
  self->effectChain = effectChain;
  self->connectionInfo = connectionInfo;
}
DETIP_NATIVE(sub_82A68A80, AudioSoundSourceMulti_c__SetProperties);

// AudioSoundSourceCentre_c's vector deleting destructor(self, flags), vtable slot 0x8C: freed through fwaudio's
// operator delete when flags bit 0 is set. Returns self.
AudioSoundSource_c* AudioSoundSourceCentre_c__vector_deleting_dtor(AudioSoundSource_c* self, uint32_t flags) {
  self->vtable = AudioSoundSourceCentreFuncs();
  AudioSoundSource_c__dtor(self);
  if ((flags & 1) != 0) {
    AudioSpecialEffect_c__operator_delete(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A68AD0, AudioSoundSourceCentre_c__vector_deleting_dtor);

// ValidateContainer(map): the cue map walked from its first node to its head (a line logged for each step when the
// sources' info switch is on), the debug build's consistency check.
void ValidateContainer_map_uint_AudioCueInstance_cPtr(audioSoundSourceCueMap_s* map) {
  for (audioSoundSourceCueNode_s* node = map->head->left; node != map->head.get(); node = msstd::tree::Next(node)) {
    if (AudioDebugShowSourceInfo()) {
      AudioSystem_c__PrintInfo(AudioSystemGlobal(), kEmptyMessage);
    }
  }
}
DETIP_NATIVE(sub_82A68B28, ValidateContainer_map_uint_AudioCueInstance_cPtr);

// AudioSoundSourceMulti_c::Update(self), vtable slot 0x10 of the centre and multi sources: the listener the multi
// channel sources hear with asked from the audio system's callback (-1 without one); when it changed, every cue moved
// to it while any plays. Then the sounds' update.
void AudioSoundSourceMulti_c__Update(AudioSoundSource_c* self) {
  int32_t listener = kNoSourceListener;
  if (AudioMultiListenerFunc callback = AudioSystem_c__MultiListenerCallback(self->system)) {
    listener = callback();
  }
  if (self->listener != listener) {
    self->listener = listener;
    if (AudioSoundSource_c__GetPlayingSoundsNum(self) != 0) {
      AudioSoundSource_c__UpdateAllCuesToListener(self);
    }
  }
  AudioSoundSource_c__UpdateSounds(self);
}
DETIP_NATIVE(sub_82A68BB8, AudioSoundSourceMulti_c__Update);

// AudioSoundSourceCentre_c::AttachCue(self, handle, cue), vtable slot 0x74: a cue made elsewhere taken on: given a main
// submix voice on the source's listener, resumed, and put in the cue map under its handle. Then the map's check.
void AudioSoundSourceCentre_c__AttachCue(AudioSoundSource_c* self, uint32_t handle, AudioCueInstance_c* cue) {
  if (cue != nullptr) {
    AudioCueInstance_c__CreateMainSubmixVoice(cue, self->listener, self->effectChain, self->connectionInfo);
    AudioCueInstance_c__Pause(cue, false);
    *std__map_IXACTCuePtr_AudioCueInstance_cPtr__operator_index(&self->cues, &handle) = cue;
  }
  ValidateContainer_map_uint_AudioCueInstance_cPtr(&self->cues);
}
DETIP_NATIVE(sub_82A68C30, AudioSoundSourceCentre_c__AttachCue);

// AudioSoundSourceCentre_c's vtable (0x8209B0F0), built on first use. The slots a mono source has no use for are the
// shared do nothing and return 0 functions; its distance from its listener is 0.
const AudioSoundSourceFuncs_s* AudioSoundSourceCentreFuncs() {
  static const AudioSoundSourceFuncs_s* const funcs = [] {
    AudioSoundSourceFuncs_s* f = New<AudioSoundSourceFuncs_s>();
    f->setListener = AudioSoundSourceCentre_c__SetListener;
    f->getDistanceFromListener = ZeroDistanceSlot;
    f->checkSoundCulling = NothingSlot<>;
    f->getPosition = ReturnZeroSlot<ml::mlVec*>;
    f->update = AudioSoundSourceMulti_c__Update;
    f->is3D = ReturnZeroSlot<bool>;
    f->isActive = AudioSoundSource_c__IsActive;
    f->prepareSound = AudioSoundSourceCentre_c__PrepareSound;
    f->setProperties = AudioSoundSourceMulti_c__SetProperties;
    f->setPosition = NothingSlot<const ml::mlVec*>;
    f->setCone = NothingSlot<float, float, float, float, float, float, float, float>;
    f->setDirection = NothingSlot<const ml::mlVec*>;
    f->setUp = NothingSlot<const ml::mlVec*>;
    f->setVelocity = NothingSlot<const ml::mlVec*>;
    f->getCone = ReturnZeroSlot<cue::X3DCone*>;
    f->getDirection = ReturnZeroSlot<ml::mlVec*>;
    f->getUp = ReturnZeroSlot<ml::mlVec*>;
    f->getVelocity = ReturnZeroSlot<ml::mlVec*>;
    f->setOwnerGameObject = NothingSlot<void*, uint32_t>;
    f->getOwnerGameObject = NothingSlot<void**, uint32_t*>;
    f->isOwnedByGameObject = ReturnZeroSlot<bool, const void*>;
    f->debugDrawCone = NothingSlot<float>;
    f->debugDraw3DCues = NothingSlot<bool, bool>;
    f->debugShowPlayingCues = AudioSoundSource_c__DebugShowPlayingCues;
    f->setFlags = AudioSoundSourceMulti_c__SetFlags;
    f->setPath = NothingSlot<AudioPath_c*>;
    f->isCloserThan = ReturnZeroSlot<bool, AudioSoundSource_c*>;
    f->isFurtherThan = ReturnZeroSlot<bool, AudioSoundSource_c*>;
    f->unknown_70 = ReturnZeroSlot<bool>;
    f->attachCue = AudioSoundSourceCentre_c__AttachCue;
    f->pauseSound = AudioSoundSource_c__PauseSound;
    f->isSoundPaused = AudioSoundSource_c__IsSoundPaused;
    f->stopSound = AudioSoundSource_c__StopSound;
    f->stopAllSounds = AudioSoundSource_c__StopAllSounds;
    f->getSoundPriority = AudioSoundSource_c__GetSoundPriority;
    f->deletingDtor = AudioSoundSourceCentre_c__vector_deleting_dtor;
    f->createSound = AudioSoundSource_c__CreateSound;
    return f;
  }();
  return funcs;
}

}  // namespace detip::native::fwaudio
