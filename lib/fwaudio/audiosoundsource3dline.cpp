// audiosoundsource3dline, native (stage 1 lib/fwaudio/audiosoundsource3dline.cpp): AudioSoundSource3DLine_c, a 3D
// sound source that follows an AudioPath_c (a river, a fence, a road): each update it takes the point of the path
// nearest its listener as its position, then updates as a 3D point source. The path is reference counted and deletes
// itself on its last release when it owns itself.
//
// The file's twelve OVERDRIVEFX initializers are in fwaudio_overdrive_limits.cpp.

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/listener_pending.h"
#include "lib/fwaudio/source.h"

namespace detip::native::fwaudio {

namespace {

constexpr const char* kCreatedMessage = "AudioSoundSource3DLine_c::AudioSoundSource3DLine_c (0x%x) : Created 3D line sound source.";  // 0x8209AF08
constexpr const char* kNullPathMessage = "AudioSoundSource3DLine_c::SetPath - The path pointer cannot be NULL.";  // 0x8209B000

// A slot function's source as the kind it is.
AudioSoundSource3DLine_c* Line(AudioSoundSource_c* self) {
  return static_cast<AudioSoundSource3DLine_c*>(self);
}

// The source moved to the path's point nearest the listener's position.
void FollowPath(AudioSoundSource3DLine_c* self, const ml::mlVec* listenerPosition) {
  ml::mlVec position;
  AudioPath_c__GetPosition(self->path, listenerPosition, &position);
  self->vtable->setPosition(self, &position);
}

// The listener closest to the source's position (its vtable's GetPosition).
int32_t ClosestListener(AudioSoundSource3DLine_c* self) {
  return AudioListenerManager_c__GetClosestListener(self->listeners, self->vtable->getPosition(self));
}

const ml::mlVec* ListenerPosition(AudioSoundSource3DLine_c* self, int32_t listener) {
  return AudioListenerManager_c__GetListenerPosition(self->listeners, static_cast<uint32_t>(listener));
}

}  // namespace

// AudioSoundSource3DLine_c::AudioSoundSource3DLine_c(self, workspace): a line source without a path yet. Returns self.
AudioSoundSource3DLine_c* AudioSoundSource3DLine_c__AudioSoundSource3DLine_c(AudioSoundSource3DLine_c* self, AudioWorkspace_c* workspace) {
  AudioSoundSource3DPoint_c__AudioSoundSource3DPoint_c(self, workspace);
  self->vtable = AudioSoundSource3DLineFuncs();
  self->path = nullptr;
  if (AudioDebugShowSourceInfo()) {
    AudioSystem_c__PrintInfo(self->system, kCreatedMessage, AddressText(self));
  }
  return self;
}
DETIP_NATIVE(sub_82A68670, AudioSoundSource3DLine_c__AudioSoundSource3DLine_c);

// AudioSoundSource3DLine_c::~AudioSoundSource3DLine_c(self): the path released (deleted on its last release when it
// owns itself), then the point source destroyed. Retail quirk: the path is not checked for null, so a source whose
// SetPath was refused reads and writes through a null path (the guest's low memory; natively a fault).
void AudioSoundSource3DLine_c__dtor(AudioSoundSource3DLine_c* self) {
  AudioPath_c* path = self->path;
  self->vtable = AudioSoundSource3DLineFuncs();
  const uint32_t count = AudioPath_c__RefCount(path) - 1;
  AudioPath_c__SetRefCount(path, count);
  if (count == 0 && AudioPath_c__OwnsItself(path)) {
    AudioPath_c__vector_deleting_dtor(path, 1);
  }
  AudioSoundSource3DPoint_c__dtor(self);
}
DETIP_NATIVE(sub_82A686D8, AudioSoundSource3DLine_c__dtor);

// AudioSoundSource3DLine_c::SetProperties(self, position, flags, path, effectChain, connectionInfo), vtable slot 0x20:
// the flags (with 4, advanced spatial values) and the path set, and the two words kept. The position is not read.
void AudioSoundSource3DLine_c__SetProperties(AudioSoundSource_c* self, const ml::mlVec* position, uint32_t flags, AudioPath_c* path, uint32_t effectChain, uint32_t connectionInfo) {
  self->vtable->setFlags(self, flags | kSourceFlagAdvancedSpatial);
  self->vtable->setPath(self, path);
  self->effectChain = effectChain;
  self->connectionInfo = connectionInfo;
}
DETIP_NATIVE(sub_82A68748, AudioSoundSource3DLine_c__SetProperties);

// AudioSoundSource3DLine_c::SetPath(self, path), vtable slot 0x64: the path followed (referenced once more), and the
// source moved to its point nearest the closest listener; an error for a null path.
void AudioSoundSource3DLine_c__SetPath(AudioSoundSource_c* self, AudioPath_c* path) {
  AudioSoundSource3DLine_c* line = Line(self);
  if (path == nullptr) {
    AudioSystem_c__AudioSystemError(line->system, kErrorLevel, kNullPathMessage);
    return;
  }
  line->path = path;
  AudioPath_c__SetRefCount(path, AudioPath_c__RefCount(path) + 1);
  const int32_t listener = ClosestListener(line);
  line->listener = listener;
  if (listener == kNoSourceListener) {
    return;
  }
  FollowPath(line, ListenerPosition(line, listener));
}
DETIP_NATIVE(sub_82A687A0, AudioSoundSource3DLine_c__SetPath);

// AudioSoundSource3DLine_c::Update(self), vtable slot 0x10: the closest listener found if there is none yet, the source
// moved along the path toward it, then the point source's update.
void AudioSoundSource3DLine_c__Update(AudioSoundSource_c* self) {
  AudioSoundSource3DLine_c* line = Line(self);
  if (line->listener == kNoSourceListener) {
    line->listener = ClosestListener(line);
  }
  const int32_t listener = line->listener;
  if (listener != kNoSourceListener) {
    if (const ml::mlVec* position = ListenerPosition(line, listener)) {
      FollowPath(line, position);
    }
  }
  AudioSoundSource3DPoint_c__Update(self);
}
DETIP_NATIVE(sub_82A68870, AudioSoundSource3DLine_c__Update);

// AudioSoundSource3DLine_c's vector deleting destructor(self, flags), vtable slot 0x8C: freed through fwaudio's
// operator delete when flags bit 0 is set. Returns self.
AudioSoundSource_c* AudioSoundSource3DLine_c__vector_deleting_dtor(AudioSoundSource_c* self, uint32_t flags) {
  AudioSoundSource3DLine_c__dtor(Line(self));
  if ((flags & 1) != 0) {
    AudioSpecialEffect_c__operator_delete(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A68918, AudioSoundSource3DLine_c__vector_deleting_dtor);

// AudioSoundSource3DLine_c's vtable (0x8209AF68), built on first use: the point source's, with its own Update,
// SetProperties, SetPath and destructor.
const AudioSoundSourceFuncs_s* AudioSoundSource3DLineFuncs() {
  static const AudioSoundSourceFuncs_s* const funcs = [] {
    AudioSoundSourceFuncs_s* f = New<AudioSoundSourceFuncs_s>(*AudioSoundSource3DPointFuncs());
    f->update = AudioSoundSource3DLine_c__Update;
    f->setProperties = AudioSoundSource3DLine_c__SetProperties;
    f->setPath = AudioSoundSource3DLine_c__SetPath;
    f->deletingDtor = AudioSoundSource3DLine_c__vector_deleting_dtor;
    return f;
  }();
  return funcs;
}

}  // namespace detip::native::fwaudio
