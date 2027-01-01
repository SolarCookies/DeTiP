// audiosoundsource3dpoint, native (stage 1 lib/fwaudio/audiosoundsource3dpoint.cpp): AudioSoundSource3DPoint_c,
// AudioSoundSource_c with a position in the world, the source most 3D sounds play from (the 3D line source is one that
// follows a path). It keeps its position, velocity, orientation and X3DAudio cone, finds the closest listener each
// update, and puts its cues on a 3D cluster of the submix voice manager: a source with only default spatial values
// joins a cluster of nearby sources, any other gets a dry cluster of its own with its own orientation and cone. Sounds
// the game marks loud (a loudness factor with a sphere of influence) move to sources of their own while the listener
// is inside that sphere, kept in a second map, and come back once it leaves.
//
// Also here, as the guest's linker placed them: the library code of the source maps (a rotation of the source
// manager's int keyed maps, the cue map's inserts and operator[]), on the shared tree code of fwaudio_std.h. The
// file's twelve OVERDRIVEFX initializers are in fwaudio_overdrive_limits.cpp.

#include <algorithm>
#include <bit>
#include <cstdio>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/listener_pending.h"
#include "lib/fwaudio/source.h"
#include "math/math_vec.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kNoDelay = -1.0f;                                  // 0x8209A6FC: the delay is to be calculated
constexpr float kFullTurn = std::bit_cast<float>(0x40C90FDBu);     // 0x82161148: 2 pi
constexpr ml::mlVec kDefaultDirection = {0.0f, 0.0f, 1.0f};        // 0x8209A73C
constexpr ml::mlVec kDefaultUp = {0.0f, 1.0f, 0.0f};               // 0x8209A748
constexpr cue::X3DCone kDefaultCone = {0.0f, kFullTurn, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};  // 0x82B9CE94, X3DAudio's default cone
constexpr uint32_t kDryClusterFlags = 1;

// DisplayInfo's look.
constexpr float kInfoScale = std::bit_cast<float>(0x3F19999Au);    // 0x82B9CD0C: 0.6
constexpr float kSphereRadius = 15.0f;                             // 0x8200840C
constexpr uint32_t kInfoBufferSize = 1024;

// The kinds of shape the debug draw record (audioPathDebugDraw_s) asks for here; its unknown_30 is the cone's angle.
constexpr uint32_t kDrawSphere = 0;
constexpr uint32_t kDrawCone = 3;
constexpr uint32_t kValueBufferSize = 50;

constexpr const char* kCreatedFormat = "AudioSoundSource3DPoint_c::AudioSoundSource3DPoint_c (0x%x) : Created 3D point sound source.";  // 0x8209A758
constexpr const char* kDelayNoListenerText = "AudioSoundSource3DPoint_c::CalculateInitialDelay - There is no closest listener.";  // 0x8209A850
constexpr const char* kDelayNoPositionText = "AudioSoundSource3DPoint_c::CalculateInitialDelay - The position pointer is invalid.";  // 0x8209A8A8
constexpr const char* kMaxDistanceNullText = "AudioSoundSource3DPoint_c::UpdateMaxDistance - Retrieved NULL cue pointer from the sounds map.";  // 0x8209A900
constexpr const char* kPrepareNoListenerText = "AudioSoundSource3DPoint_c::PrepareSound - We need an active listener.";  // 0x8209A960
constexpr const char* kCullLoudNullText = "AudioSoundSource3DPoint_c::CheckSoundCulling - NULL cue pointer in loud sounds map.";  // 0x8209A9A8
constexpr const char* kCullPlayingNullText = "AudioSoundSource3DPoint_c::CheckSoundCulling - NULL cue pointer in playing sounds map.";  // 0x8209AA00
constexpr const char* kPlusText = "+";  // 0x8209AA58
constexpr const char* kValueFormat = " (%f)";  // 0x8209AA5C
constexpr const char* kNamesNullText = "AudioSoundSource3DPoint_c::GetCueNames - Retrieved NULL cue pointer from the playing sounds map.";  // 0x8209AA68
constexpr const char* kNewlineText = "\n";  // 0x821185D4
constexpr const char* kLoudNullText = "AudioSoundSource3DPoint_c::CheckExistingLoudSounds - Retrieved NULL pointer from the loud sounds map.";  // 0x8209AAD0
constexpr const char* kLoudNoSphereText = "AudioSoundSource3DPoint_c::CheckExistingLoudSounds - Found a loud sound with no sphere of influence.";  // 0x8209AB38
constexpr const char* kLoudNoFactorText = "AudioSoundSource3DPoint_c::CheckExistingLoudSounds - Found a loud sound with loudness factor of 0.";  // 0x8209ABA0
constexpr const char* kInfoFormat = "Dist:%fm\nListener:%d\n%s:%d\nRadius:%fm\nOcclusion:%f\n%s";  // 0x8209AC04
constexpr const char* kSubmixText = "Submix";  // 0x8209AC3C
constexpr const char* kClusterText = "Cluster";  // 0x8209AC44
constexpr const char* kProspectNullText = "AudioSoundSource3DPoint_c::CheckForProspectiveLoudSounds - Retrieved NULL cue pointer from the sounds map.";  // 0x8209AC50
constexpr const char* kProspectChannelsFormat = "AudioSoundSource3DPoint_c::CheckForProspectiveLoudSounds - Invalid number of channels (%d)";  // 0x8209ACC0
constexpr const char* kDryClusterFormat = "%s (0x%x) : Created dry cluster %d for 3d sound source";  // 0x8209AD1C
constexpr const char* kAssignClusterName = "AudioSoundSource3DPoint_c::AssignCluster";  // 0x8209AD54
constexpr const char* kSelectingFormat = "AudioSoundSource3DPoint_c::AssignCluster (0x%x) : Selecting cluster %d";  // 0x8209AD80
constexpr const char* kAbandoningFormat = "AudioSoundSource3DPoint_c::AssignCluster (0x%x) : Abandoning cluster %d";  // 0x8209ADC8
constexpr const char* kAssignNoListenerText = "AudioSoundSource3DPoint_c::AssignCluster - We need an active listener.";  // 0x8209AE10
constexpr const char* kAttachChannelsFormat = "AudioSoundSource3DPoint_c::AttachCue - Trying to attach a cue with %d channels to a sound source with %d channels.";  // 0x8209AE58

// A slot function's source as the kind it is.
AudioSoundSource3DPoint_c* Point(AudioSoundSource_c* self) {
  return static_cast<AudioSoundSource3DPoint_c*>(self);
}

int32_t ClosestListener(AudioSoundSource3DPoint_c* self) {
  return AudioListenerManager_c__GetClosestListener(self->listeners, &self->position);
}

const ml::mlVec* ListenerPosition(AudioSoundSource3DPoint_c* self, int32_t listener) {
  return AudioListenerManager_c__GetListenerPosition(self->listeners, static_cast<uint32_t>(listener));
}

// The reverb owner of the closest listener when the audio system has reverb, else -1. Without a listener the warning
// noListenerText is printed.
int32_t ListenerReverbOwner(AudioSoundSource3DPoint_c* self, const char* noListenerText) {
  const int32_t listener = self->listener;
  if (listener == kNoSourceListener) {
    AudioSystem_c__PrintWarning(self->system, noListenerText);
    return -1;
  }
  if (self->system->useReverb == 0) {
    return -1;
  }
  return AudioListenerManager_c__GetListenerReverbOwnerID(self->listeners, static_cast<uint32_t>(listener));
}

// The sphere of influence the system's loudness callback gives a loudness factor or emitter class, 0 without one.
float SphereOfInfluence(AudioSoundSource3DPoint_c* self, int32_t value) {
  audioLoudnessFunc callback = self->system->loudnessCallback;
  return callback != nullptr ? callback(value) : 0.0f;
}

// text appended to out the way GetCueNames builds it: through a temporary std::string.
void AppendText(msstd::msString_s* out, const char* text) {
  msstd::msString_s piece;
  msstd::std__basic_string_char__basic_string(&piece, text);
  msstd::std__basic_string_char__append_string_uint(out, &piece, 0, msstd::kNpos);
  msstd::std__basic_string_char___Tidy(&piece, true, 0);
}

void SetColour(audioPathDebugDraw_s* draw, uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) {
  draw->colour[0] = red;
  draw->colour[1] = green;
  draw->colour[2] = blue;
  draw->colour[3] = alpha;
}

// A walk over one of the source's maps: visit gets each node.
template <typename Map, typename Visit>
void WalkNodes(Map* map, Visit visit) {
  for (typename Map::Node* node = map->head->left; node != map->head.get(); node = msstd::tree::Next(node)) {
    visit(node);
  }
}

}  // namespace

// AudioSoundSource3DPoint_c::AudioSoundSource3DPoint_c(self, workspace): at the origin, no velocity, facing +z with +y
// up, X3DAudio's default cone, culled, able to share a cluster, with no cluster and no owner. Returns self.
AudioSoundSource3DPoint_c* AudioSoundSource3DPoint_c__AudioSoundSource3DPoint_c(AudioSoundSource3DPoint_c* self, AudioWorkspace_c* workspace) {
  AudioSoundSource_c__AudioSoundSource_c(self, workspace);
  self->cullingEnabled = 1;
  self->maxDistance = 0.0f;
  self->emitterRadius = 0.0f;
  self->vtable = AudioSoundSource3DPointFuncs();
  self->defaultSpatial = 1;
  self->cluster = kNoCluster;
  self->owner = nullptr;
  self->ownerPart = 0xFFFFFFFFu;
  math::mathVecZero(&self->position);
  math::mathVecZero(&self->lastPosition);
  math::mathVecZero(&self->velocity);
  math::mathVecCopy(&kDefaultDirection, &self->direction);
  math::mathVecCopy(&kDefaultUp, &self->up);
  self->cone = kDefaultCone;
  if (AudioDebugShowSourceInfo()) {
    AudioSystem_c__PrintInfo(self->system, kCreatedFormat, AddressText(self));
  }
  return self;
}
DETIP_NATIVE(sub_82A66500, AudioSoundSource3DPoint_c__AudioSoundSource3DPoint_c);

// AudioSoundSource3DPoint_c::IsCloserThan(self, other), vtable slot 0x68: whether this source is nearer its listener
// than other is to its own.
bool AudioSoundSource3DPoint_c__IsCloserThan(AudioSoundSource_c* self, AudioSoundSource_c* other) {
  const float mine = self->vtable->getDistanceFromListener(self);
  const float theirs = other->vtable->getDistanceFromListener(other);
  return mine < theirs;
}
DETIP_NATIVE(sub_82A665E8, AudioSoundSource3DPoint_c__IsCloserThan);

// AudioSoundSource3DPoint_c::IsFurtherThan(self, other), vtable slot 0x6C.
bool AudioSoundSource3DPoint_c__IsFurtherThan(AudioSoundSource_c* self, AudioSoundSource_c* other) {
  const float mine = self->vtable->getDistanceFromListener(self);
  const float theirs = other->vtable->getDistanceFromListener(other);
  return mine > theirs;
}
DETIP_NATIVE(sub_82A66658, AudioSoundSource3DPoint_c__IsFurtherThan);

// AudioSoundSource3DPoint_c::GetPosition(self), vtable slot 0x0C.
ml::mlVec* AudioSoundSource3DPoint_c__GetPosition(AudioSoundSource_c* self) {
  return &Point(self)->position;
}
DETIP_NATIVE(sub_82A666C8, AudioSoundSource3DPoint_c__GetPosition);

// AudioSoundSource3DPoint_c::Is3D(self), vtable slot 0x14: always.
bool AudioSoundSource3DPoint_c__Is3D(AudioSoundSource_c* self) {
  return true;
}
DETIP_NATIVE(sub_82A666D0, AudioSoundSource3DPoint_c__Is3D);

// AudioSoundSource3DPoint_c::GetCone(self), vtable slot 0x38.
cue::X3DCone* AudioSoundSource3DPoint_c__GetCone(AudioSoundSource_c* self) {
  return &Point(self)->cone;
}
DETIP_NATIVE(sub_82A666D8, AudioSoundSource3DPoint_c__GetCone);

// AudioSoundSource3DPoint_c::GetDirection(self), vtable slot 0x3C.
ml::mlVec* AudioSoundSource3DPoint_c__GetDirection(AudioSoundSource_c* self) {
  return &Point(self)->direction;
}
DETIP_NATIVE(sub_82A666E0, AudioSoundSource3DPoint_c__GetDirection);

// AudioSoundSource3DPoint_c::GetUp(self), vtable slot 0x40.
ml::mlVec* AudioSoundSource3DPoint_c__GetUp(AudioSoundSource_c* self) {
  return &Point(self)->up;
}
DETIP_NATIVE(sub_82A666E8, AudioSoundSource3DPoint_c__GetUp);

// AudioSoundSource3DPoint_c::GetVelocity(self), vtable slot 0x44.
ml::mlVec* AudioSoundSource3DPoint_c__GetVelocity(AudioSoundSource_c* self) {
  return &Point(self)->velocity;
}
DETIP_NATIVE(sub_82A666F0, AudioSoundSource3DPoint_c__GetVelocity);

// AudioSoundSource3DPoint_c::SetOwnerGameObject(self, owner, part), vtable slot 0x48.
void AudioSoundSource3DPoint_c__SetOwnerGameObject(AudioSoundSource_c* self, void* owner, uint32_t part) {
  Point(self)->owner = owner;
  Point(self)->ownerPart = part;
}
DETIP_NATIVE(sub_82A666F8, AudioSoundSource3DPoint_c__SetOwnerGameObject);

// AudioSoundSource3DPoint_c::GetOwnerGameObject(self, owner, part), vtable slot 0x4C: each into its pointer when not
// null.
void AudioSoundSource3DPoint_c__GetOwnerGameObject(AudioSoundSource_c* self, void** owner, uint32_t* part) {
  if (owner != nullptr) {
    *owner = Point(self)->owner;
  }
  if (part != nullptr) {
    *part = Point(self)->ownerPart;
  }
}
DETIP_NATIVE(sub_82A66708, AudioSoundSource3DPoint_c__GetOwnerGameObject);

// AudioSoundSource3DPoint_c::IsOwnedByGameObject(self, owner), vtable slot 0x50.
bool AudioSoundSource3DPoint_c__IsOwnedByGameObject(AudioSoundSource_c* self, const void* owner) {
  return owner == Point(self)->owner.get();
}
DETIP_NATIVE(sub_82A66730, AudioSoundSource3DPoint_c__IsOwnedByGameObject);

// AudioSoundSource3DPoint_c::~AudioSoundSource3DPoint_c(self).
void AudioSoundSource3DPoint_c__dtor(AudioSoundSource3DPoint_c* self) {
  self->vtable = AudioSoundSource3DPointFuncs();
  AudioSoundSource_c__dtor(self);
}
DETIP_NATIVE(sub_82A66748, AudioSoundSource3DPoint_c__dtor);

// AudioSoundSource3DPoint_c::StopAllSounds(self, immediate), vtable slot 0x84: no sounds left, so no distance.
void AudioSoundSource3DPoint_c__StopAllSounds(AudioSoundSource_c* self, bool immediate) {
  Point(self)->maxDistance = 0.0f;
  AudioSoundSource_c__StopAllSounds(self, immediate);
}
DETIP_NATIVE(sub_82A66758, AudioSoundSource3DPoint_c__StopAllSounds);

// AudioSoundSource3DPoint_c::UpdateReverbType(self): the type kept as the last one, and without one reverb voice per
// listener the type at the source's position from the system's callback (0 without one).
void AudioSoundSource3DPoint_c__UpdateReverbType(AudioSoundSource3DPoint_c* self) {
  AudioSystem_c* system = self->system;
  self->lastReverbType = self->reverbType;
  if (system->simpleReverb != 0) {
    return;
  }
  const uint32_t workspace = self->workspace->id;
  AudioReverbTypeFunc callback = AudioSystem_c__ReverbTypeCallback(system);
  uint32_t type = 0;
  if (callback != nullptr && system->simpleReverb == 0) {
    type = callback(&self->position, workspace);
  }
  self->reverbType = type;
}
DETIP_NATIVE(sub_82A66768, AudioSoundSource3DPoint_c__UpdateReverbType);

// AudioSoundSource3DPoint_c::SetProperties(self, position, flags, path, effectChain, connectionInfo), vtable slot
// 0x20: the flags and position set and the two words kept (the path is the line source's).
void AudioSoundSource3DPoint_c__SetProperties(AudioSoundSource_c* self, const ml::mlVec* position, uint32_t flags, AudioPath_c* path, uint32_t effectChain, uint32_t connectionInfo) {
  self->vtable->setFlags(self, flags);
  self->vtable->setPosition(self, position);
  self->effectChain = effectChain;
  self->connectionInfo = connectionInfo;
}
DETIP_NATIVE(sub_82A667E0, AudioSoundSource3DPoint_c__SetProperties);

// AudioSoundSource3DPoint_c::SetPosition(self, position), vtable slot 0x24: the position (also kept as the last one)
// and its closest listener.
void AudioSoundSource3DPoint_c__SetPosition(AudioSoundSource_c* self, const ml::mlVec* position) {
  AudioSoundSource3DPoint_c* point = Point(self);
  point->position = *position;
  point->lastPosition = *position;
  point->listener = ClosestListener(point);
}
DETIP_NATIVE(sub_82A66838, AudioSoundSource3DPoint_c__SetPosition);

// AudioSoundSource3DPoint_c::SetCone(self, innerAngle, innerVolume, innerReverb, innerLpf, outerAngle, outerVolume,
// outerReverb, outerLpf), vtable slot 0x28: the X3DAudio cone, which takes the source off shared clusters. Stored in
// the original's order.
void AudioSoundSource3DPoint_c__SetCone(AudioSoundSource_c* self, float innerAngle, float innerVolume, float innerReverb, float innerLpf, float outerAngle, float outerVolume, float outerReverb, float outerLpf) {
  cue::X3DCone& cone = Point(self)->cone;
  cone.outerVolume = outerVolume;
  cone.outerReverb = outerReverb;
  cone.outerLpf = outerLpf;
  cone.innerVolume = innerVolume;
  cone.innerAngle = innerAngle;
  cone.innerLpf = innerLpf;
  cone.innerReverb = innerReverb;
  cone.outerAngle = outerAngle;
  Point(self)->defaultSpatial = 0;
}
DETIP_NATIVE(sub_82A668A8, AudioSoundSource3DPoint_c__SetCone);

// AudioSoundSource3DPoint_c::SetDirection(self, direction), vtable slot 0x2C.
void AudioSoundSource3DPoint_c__SetDirection(AudioSoundSource_c* self, const ml::mlVec* direction) {
  math::mathVecCopy(direction, &Point(self)->direction);
}
DETIP_NATIVE(sub_82A66920, AudioSoundSource3DPoint_c__SetDirection);

// AudioSoundSource3DPoint_c::SetUp(self, up), vtable slot 0x30.
void AudioSoundSource3DPoint_c__SetUp(AudioSoundSource_c* self, const ml::mlVec* up) {
  math::mathVecCopy(up, &Point(self)->up);
}
DETIP_NATIVE(sub_82A66930, AudioSoundSource3DPoint_c__SetUp);

// AudioSoundSource3DPoint_c::SetVelocity(self, velocity), vtable slot 0x34. Retail quirk: it tests its up vector for
// zero, not the velocity just set; the up vector is never zero in practice, so any velocity, even a zero one, takes the
// source off shared clusters.
void AudioSoundSource3DPoint_c__SetVelocity(AudioSoundSource_c* self, const ml::mlVec* velocity) {
  AudioSoundSource3DPoint_c* point = Point(self);
  math::mathVecCopy(velocity, &point->velocity);
  if (!math::mathVecIsZero(&point->up)) {
    point->defaultSpatial = 0;
  }
}
DETIP_NATIVE(sub_82A66940, AudioSoundSource3DPoint_c__SetVelocity);

// AudioSoundSource3DPoint_c::SetFlags(self, flags), vtable slot 0x60: 1 turns distance culling off, 4 asks for
// advanced spatial values (a cluster of its own), 8 keeps the source from being released.
void AudioSoundSource3DPoint_c__SetFlags(AudioSoundSource_c* self, uint32_t flags) {
  AudioSoundSource3DPoint_c* point = Point(self);
  point->cullingEnabled = (flags & kSourceFlagNoCulling) == 0 ? 1 : 0;
  point->defaultSpatial = (flags & kSourceFlagAdvancedSpatial) == 0 ? 1 : 0;
  point->releasable = (flags & kSourceFlagNotReleasable) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82A66990, AudioSoundSource3DPoint_c__SetFlags);

// AudioSoundSource3DPoint_c::CalculateInitialDelay(self, position): the delay of a sound at position reaching the
// closest listener, its distance times the delay scale over the delay divisor. 0 without a listener or a position.
float AudioSoundSource3DPoint_c__CalculateInitialDelay(AudioSoundSource3DPoint_c* self, const ml::mlVec* position) {
  float delay = 0.0f;
  const int32_t listener = self->listener;
  if (listener == kNoSourceListener) {
    AudioSystem_c__PrintWarning(self->system, kDelayNoListenerText);
  } else if (position == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kDelayNoPositionText);
  } else {
    const float distance = math::mathVecDist(position, ListenerPosition(self, listener));
    delay = self->delayScale * distance / self->delayDivisor;
  }
  return delay;
}
DETIP_NATIVE(sub_82A669B8, AudioSoundSource3DPoint_c__CalculateInitialDelay);

// AudioSoundSource3DPoint_c::GetDistanceFromListener(self), vtable slot 0x04: 0 without a listener.
float AudioSoundSource3DPoint_c__GetDistanceFromListener(AudioSoundSource_c* self) {
  AudioSoundSource3DPoint_c* point = Point(self);
  const int32_t listener = point->listener;
  if (listener == kNoSourceListener) {
    return 0.0f;
  }
  return math::mathVecDist(&point->position, ListenerPosition(point, listener));
}
DETIP_NATIVE(sub_82A66A70, AudioSoundSource3DPoint_c__GetDistanceFromListener);

// AudioSoundSource3DPoint_c::HasDefaultSpatialValues(self): no velocity, no emitter radius and X3DAudio's default cone.
bool AudioSoundSource3DPoint_c__HasDefaultSpatialValues(AudioSoundSource3DPoint_c* self) {
  if (!math::mathVecIsZero(&self->velocity)) {
    return false;
  }
  if (!(self->emitterRadius == 0.0f)) {
    return false;
  }
  const float* cone = &self->cone.innerAngle;
  const float* fallback = &kDefaultCone.innerAngle;
  for (uint32_t i = 0; i < sizeof(cue::X3DCone) / sizeof(float); ++i) {
    if (!(cone[i] == fallback[i])) {
      return false;
    }
  }
  return true;
}
DETIP_NATIVE(sub_82A66AD0, AudioSoundSource3DPoint_c__HasDefaultSpatialValues);

// AudioSoundSource3DPoint_c's vector deleting destructor(self, flags), vtable slot 0x8C: freed through fwaudio's
// operator delete when flags bit 0 is set. Returns self.
AudioSoundSource_c* AudioSoundSource3DPoint_c__vector_deleting_dtor(AudioSoundSource_c* self, uint32_t flags) {
  self->vtable = AudioSoundSource3DPointFuncs();
  AudioSoundSource_c__dtor(self);
  if ((flags & 1) != 0) {
    AudioSpecialEffect_c__operator_delete(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A66D50, AudioSoundSource3DPoint_c__vector_deleting_dtor);

// AudioSoundSource3DPoint_c::UpdateMaxDistance(self): the largest max distance of its cues, scaled by the workspace's
// distance scalar.
void AudioSoundSource3DPoint_c__UpdateMaxDistance(AudioSoundSource3DPoint_c* self) {
  self->maxDistance = 0.0f;
  WalkNodes(&self->cues, [&](audioSoundSourceCueNode_s* node) {
    if (AudioCueInstance_c* cue = node->value) {
      const float distance = AudioCueInfo_c__MaxDistance(AudioCueInstance_c__Info(cue)) * self->workspace->distanceScalar;
      self->maxDistance = std::max(self->maxDistance, distance);
    } else {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kMaxDistanceNullText);
    }
  });
}
DETIP_NATIVE(sub_82A66DA8, AudioSoundSource3DPoint_c__UpdateMaxDistance);

// AudioSoundSource3DPoint_c::UpdateEmitterRadius(self): for each cue of an emitter class, the radius the system's
// loudness callback gives the class (0 without one) as the source's emitter radius; a radius takes it off shared
// clusters. The cues are not checked for null (the guest reads a null one's info from its low memory).
void AudioSoundSource3DPoint_c__UpdateEmitterRadius(AudioSoundSource3DPoint_c* self) {
  WalkNodes(&self->cues, [&](audioSoundSourceCueNode_s* node) {
    const int32_t emitterClass = AudioCueInfo_c__EmitterClass(AudioCueInstance_c__Info(node->value));
    if (emitterClass > 0) {
      const float radius = SphereOfInfluence(self, emitterClass);
      self->emitterRadius = radius;
      if (!(radius == 0.0f)) {
        self->defaultSpatial = 0;
      }
    }
  });
}
DETIP_NATIVE(sub_82A66E80, AudioSoundSource3DPoint_c__UpdateEmitterRadius);

// AudioSoundSource3DPoint_c::PrepareSound(self, cue, flags, startOffset, registered, delay), vtable slot 0x1C: the
// sound made through the source's CreateSound as a positional sound with its initial delay (calculated when -1), its
// cue put on the source's cluster. The sound's handle.
uint32_t AudioSoundSource3DPoint_c__PrepareSound(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool* registered, float delay) {
  AudioSoundSource3DPoint_c* point = Point(self);
  if (delay == kNoDelay) {
    delay = AudioSoundSource3DPoint_c__CalculateInitialDelay(point, &point->position);
  }
  const uint32_t handle = self->vtable->createSound(self, cue, flags, startOffset, true, registered, delay);
  point->listener = ClosestListener(point);
  AudioSoundSource3DPoint_c__UpdateMaxDistance(point);
  if (point->cluster == kNoCluster) {
    return handle;
  }
  AudioCueInstance_c* instance = AudioSoundSource_c__GetSoundCue(self, handle);
  if (instance == nullptr) {
    return handle;
  }
  const int32_t reverbOwner = ListenerReverbOwner(point, kPrepareNoListenerText);
  AudioCueInstance_c__InitConnectionModel(instance, point->connectionModel, point->cluster, point->connectionInfo, reverbOwner, point->reverbType);
  return handle;
}
DETIP_NATIVE(sub_82A66F70, AudioSoundSource3DPoint_c__PrepareSound);

// AudioSoundSource3DPoint_c::StopSound(self, handle, immediate), vtable slot 0x80: the base's, then the max distance
// again.
bool AudioSoundSource3DPoint_c__StopSound(AudioSoundSource_c* self, uint32_t handle, bool immediate) {
  const bool stopped = AudioSoundSource_c__StopSound(self, handle, immediate);
  AudioSoundSource3DPoint_c__UpdateMaxDistance(Point(self));
  return stopped;
}
DETIP_NATIVE(sub_82A67078, AudioSoundSource3DPoint_c__StopSound);

// AudioSoundSource3DPoint_c::CheckSoundCulling(self), vtable slot 0x08: with culling on (here and in the system) and a
// listener, each playing cue and each loud sound culled against the sound source manager's cull distance. The loud
// sources are not checked for null.
void AudioSoundSource3DPoint_c__CheckSoundCulling(AudioSoundSource_c* self) {
  AudioSoundSource3DPoint_c* point = Point(self);
  if (point->cullingEnabled == 0 || point->listener == kNoSourceListener) {
    return;
  }
  if (AudioSystem_c__Instance()->cullByDistance == 0) {
    return;
  }
  const float cullDistance = static_cast<float>(AudioSoundSourceManager_c__CullDistance(point->workspace->sources));
  const float distance = self->vtable->getDistanceFromListener(self);
  WalkNodes(&point->cues, [&](audioSoundSourceCueNode_s* node) {
    if (AudioCueInstance_c* cue = node->value) {
      AudioCueInstance_c__DistanceCull(cue, cullDistance, distance);
    } else {
      AudioSystem_c__AudioSystemError(point->system, kWarningLevel, kCullPlayingNullText);
    }
  });
  WalkNodes(&point->loudSources, [&](audioSoundSourceLoudNode_s* node) {
    if (AudioCueInstance_c* cue = AudioSoundSource_c__GetSoundCue(node->value, node->key)) {
      AudioCueInstance_c__DistanceCull(cue, cullDistance, distance);
    } else {
      AudioSystem_c__AudioSystemError(point->system, kWarningLevel, kCullLoudNullText);
    }
  });
}
DETIP_NATIVE(sub_82A670C0, AudioSoundSource3DPoint_c__CheckSoundCulling);

// AudioSoundSource3DPoint_c::GetCueNames(self, out): "+name (scale)\n" appended to the std::string out for each playing
// cue (the scale is the cue's volume scale, +0x2C).
void AudioSoundSource3DPoint_c__GetCueNames(AudioSoundSource3DPoint_c* self, msstd::msString_s* out) {
  WalkNodes(&self->cues, [&](audioSoundSourceCueNode_s* node) {
    AudioCueInstance_c* cue = node->value;
    if (cue == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNamesNullText);
      return;
    }
    char buffer[kValueBufferSize];
    AppendText(out, kPlusText);
    msstd::std__basic_string_char__append_string_uint(out, AudioCueInfo_c__Name(AudioCueInstance_c__Info(cue)), 0, msstd::kNpos);
    std::snprintf(buffer, kValueBufferSize, kValueFormat, static_cast<double>(AudioCueInstance_c__VolumeScale(cue)));
    AppendText(out, buffer);
    AppendText(out, kNewlineText);
  });
}
DETIP_NATIVE(sub_82A67290, AudioSoundSource3DPoint_c__GetCueNames);

// AudioSoundSource3DPoint_c::CheckExistingLoudSounds(self, distance): each loud sound's source told the distance; once
// the listener is outside the sound's sphere of influence the sound comes back to this source and its own source is
// deleted.
void AudioSoundSource3DPoint_c__CheckExistingLoudSounds(AudioSoundSource3DPoint_c* self, float distance) {
  audioSoundSourceLoudMap_s* map = &self->loudSources;
  audioSoundSourceLoudNode_s* node = map->head->left;
  while (node != map->head.get()) {
    bool returned = false;
    AudioSoundSource_c* source = node->value;
    if (source == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kLoudNullText);
    } else {
      AudioSoundSource_c__SetDistanceForCues(source, distance);
      const uint32_t key = node->key;
      const int32_t loudness = AudioSoundSource_c__GetLoudnessFactor(source, key);
      if (loudness == 0) {
        AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kLoudNoFactorText);
      } else if (self->system->loudnessCallback == nullptr) {
        AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kLoudNoSphereText);
      } else {
        const float sphere = SphereOfInfluence(self, loudness);
        if (sphere == 0.0f) {
          AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kLoudNoSphereText);
        } else if (distance > sphere) {
          AudioSoundSource_c__TransferSoundTo(source, key, self);
          source->vtable->deletingDtor(source, 1);
          returned = true;
        }
      }
    }
    node = returned ? msstd::tree::EraseNode(map, node) : msstd::tree::Next(node);
  }
}
DETIP_NATIVE(sub_82A67420, AudioSoundSource3DPoint_c__CheckExistingLoudSounds);

// std::_Tree::insert(result, map, value) of the cue map (the beta names it the IXACTCue to AudioCueInstance_c map): the
// pair inserted unless its handle is there; result is the iterator to the handle's node and whether it was inserted.
// Returns result.
audioSoundSourceCueInsertResult_s* std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__insert(audioSoundSourceCueInsertResult_s* result, audioSoundSourceCueMap_s* map, const audioSoundSourceCuePair_s* value) {
  *result = msstd::tree::InsertUnique(map, value->handle, value->cue);
  return result;
}
DETIP_NATIVE(sub_82A67A00, std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__insert);

// std::map<IXACTCue*, AudioCueInstance_c*>::operator[](map, key): the value slot of the key, inserted as null at its
// lower bound when missing.
Ptr<AudioCueInstance_c>* std__map_IXACTCuePtr_AudioCueInstance_cPtr__operator_index(audioSoundSourceCueMap_s* map, const uint32_t* key) {
  audioSoundSourceCueNode_s* bound = msstd::tree::LowerBound(map, *key);
  if (bound == map->head.get() || *key < bound->key) {
    const audioSoundSourceCuePair_s value = {*key, nullptr};
    audioSoundSourceCueIterator_s inserted;
    std__Tree_uint_AudioCueInfo_cPtr__insert(&inserted, map, {map, bound}, &value);
    bound = inserted.node;
  }
  return &bound->value;
}
DETIP_NATIVE(sub_82A67CC8, std__map_IXACTCuePtr_AudioCueInstance_cPtr__operator_index);

// AudioSoundSource3DPoint_c::CheckForProspectiveLoudSounds(self, distance): each playing cue with a loudness factor
// whose sphere of influence holds the listener moves to a new source of its own (a centre source for mono, a multi
// source for 2, 4 or 6 channels) on the same listener, kept in the loud sounds map, at full volume. Retail quirk: a cue
// of any other channel count is reported and its null source used as it is.
void AudioSoundSource3DPoint_c__CheckForProspectiveLoudSounds(AudioSoundSource3DPoint_c* self, float distance) {
  audioSoundSourceCueMap_s* map = &self->cues;
  audioSoundSourceCueNode_s* node = map->head->left;
  while (node != map->head.get()) {
    AudioCueInstance_c* cue = node->value;
    if (cue == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kProspectNullText);
      node = msstd::tree::Next(node);
      continue;
    }
    const int32_t loudness = AudioCueInfo_c__Loudness(AudioCueInstance_c__Info(cue));
    if (loudness == 0 || self->system->loudnessCallback == nullptr) {
      node = msstd::tree::Next(node);
      continue;
    }
    const float sphere = SphereOfInfluence(self, loudness);
    if (sphere == 0.0f || distance > sphere) {
      node = msstd::tree::Next(node);
      continue;
    }

    const int32_t channels = AudioCueInfo_c__Channels(AudioCueInstance_c__Info(cue));
    AudioSoundSource_c* source = nullptr;
    if (channels == 1 || channels == 2 || channels == 4 || channels == 6) {
      void* memory = AudioWavebank_c__operator_new(channels == 1 ? sizeof(AudioSoundSourceCentre_c) : sizeof(AudioSoundSourceMulti_c));
      if (memory != nullptr) {
        if (channels == 1) {
          source = AudioSoundSourceCentre_c__AudioSoundSourceCentre_c(static_cast<AudioSoundSourceCentre_c*>(memory), self->workspace);
        } else {
          source = AudioSoundSourceMulti_c__AudioSoundSourceMulti_c(static_cast<AudioSoundSourceMulti_c*>(memory), self->workspace, channels);
        }
      }
      if (source == nullptr) {
        AudioSystem_c__OutOfMemory(self->system, 0);
      }
    } else {
      AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kProspectChannelsFormat, channels);
    }
    source->vtable->setListener(source, self->listener);
    AudioCueInstance_c__Pause(cue, true);
    AudioCueInstance_c__ClearConnections(cue);
    AudioCueInstance_c__SetVolume(cue, 1.0f);
    AudioCueInstance_c__SetDistance(cue, distance);
    const uint32_t key = node->key;
    source->vtable->attachCue(source, key, cue);
    *msstd::tree::Index(&self->loudSources, key) = source;
    node = msstd::tree::EraseNode(map, node);
  }
}
DETIP_NATIVE(sub_82A67DA0, AudioSoundSource3DPoint_c__CheckForProspectiveLoudSounds);

// AudioSoundSource3DPoint_c::AssignCluster(self): the cluster the source plays through. A source with only default
// spatial values joins the nearest adequate cluster, stays on its own while inside its radius (or while it is the
// cluster's last sound), and leaves it when the reverb type changes without one reverb voice per listener. Without a
// cluster it creates a dry one for itself. Clusters of sources with advanced values get the source's orientation,
// velocity, cone and radius.
void AudioSoundSource3DPoint_c__AssignCluster(AudioSoundSource3DPoint_c* self) {
  if (AudioSoundSource_c__GetPlayingSoundsNum(self) == 0) {
    self->cluster = kNoCluster;
    return;
  }
  AudioSubmixVoiceManager_c* submix = self->submixVoices;
  if (self->cluster != kNoCluster && !AudioSubmixVoiceManager_c__IsSubmixVoiceValid(submix, self->cluster)) {
    self->cluster = kNoCluster;
  }

  const ml::mlVec* position = &self->position;
  if (self->defaultSpatial != 0) {
    const int32_t found = AudioSubmixVoiceManager_c__FindAdequateCluster(self->submixVoices, position, self->listener, self->workspaceId, self->channels, self->reverbType);
    const int32_t current = self->cluster;
    bool keep = false;
    if (found != kNoCluster && found != current) {
      if (current != kNoCluster && AudioDebugShowSourceInfo()) {
        AudioSystem_c__PrintInfo(self->system, kAbandoningFormat, AddressText(self), current);
      }
      self->cluster = found;
      if (AudioDebugShowSourceInfo()) {
        AudioSystem_c__PrintInfo(self->system, kSelectingFormat, AddressText(self), found);
      }
      const int32_t reverbOwner = ListenerReverbOwner(self, kAssignNoListenerText);
      AudioSoundSource_c__ConnectAllCuesToSubmixVoices(self, self->cluster, reverbOwner, self->reverbType);
      keep = true;
    } else if (self->cluster != kNoCluster) {
      if (self->system->simpleReverb == 0 && static_cast<int32_t>(self->lastReverbType) != static_cast<int32_t>(self->reverbType)) {
        self->lastReverbType = self->reverbType;
      } else {
        const ml::mlVec* centre = AudioSubmixVoiceManager_c__GetClusterPosition(self->submixVoices, self->cluster);
        const float radiusSq = AudioSubmixVoiceManager_c__GetClusterRadiusSq(self->submixVoices, self->cluster);
        const float distanceSq = math::mathVecDistSq(position, centre);
        if (!(distanceSq > radiusSq)) {
          keep = true;
        } else if (AudioSubmixVoiceManager_c__GetClusterSoundsNum(self->submixVoices, self->cluster) == 1) {
          keep = true;
        } else if (AudioDebugShowSourceInfo()) {
          AudioSystem_c__PrintInfo(self->system, kAbandoningFormat, AddressText(self), self->cluster);
        }
      }
      if (!keep) {
        self->cluster = kNoCluster;
      }
    }
    if (keep) {
      AudioSubmixVoiceManager_c__SetClusterInfo(self->submixVoices, self->cluster, position, self->maxDistance, self->listener);
    }
  }

  if (self->cluster == kNoCluster) {
    AudioDSPEffectIdVector_s ids{};
    msstd::vector::PushBack(&ids, static_cast<uint32_t>(kMasterVoiceId), kMaxVectorWords);  // the word -2 at 0x8209A6F8
    const int32_t reverbOwner = ListenerReverbOwner(self, kAssignNoListenerText);
    const int32_t cluster = AudioSubmixVoiceManager_c__CreateCluster(self->submixVoices, &ids, reverbOwner, self->reverbType, self->channels, kDryClusterFlags, self->effectChain);
    self->cluster = cluster;
    if (AudioDebugShowSourceInfo()) {
      AudioSystem_c__PrintInfo(self->system, kDryClusterFormat, kAssignClusterName, AddressText(self), cluster);
    }
    AudioSoundSource_c__ConnectAllCuesToSubmixVoices(self, self->cluster, reverbOwner, self->reverbType);
    if (self->cluster != kNoCluster) {
      AudioSubmixVoiceManager_c__UpdateSubmixVoiceEffect(self->submixVoices, self->cluster, 0, 0, 0.0f);
      AudioSubmixVoiceManager_c__SetSubmixVoiceListener(self->submixVoices, self->cluster, self->listener);
    }
    AudioSubmixVoiceManager_c__SetClusterInfoWorkspace(self->submixVoices, self->cluster, position, self->maxDistance, self->listener, self->workspaceId);
    std__vector_int___Tidy(&ids);
  } else if (self->defaultSpatial == 0) {
    AudioSubmixVoiceManager_c__SetClusterInfo(self->submixVoices, self->cluster, position, self->maxDistance, self->listener);
  }

  if (self->defaultSpatial != 0 || self->cluster == kNoCluster) {
    return;
  }
  if (AudioSoundSource3DPoint_c__HasDefaultSpatialValues(self)) {
    return;
  }
  AudioSubmixVoiceManager_c__SetClusterAdvancedInfo(self->submixVoices, self->cluster, &self->velocity, &self->direction, &self->up, &self->cone, self->emitterRadius);
}
DETIP_NATIVE(sub_82A68020, AudioSoundSource3DPoint_c__AssignCluster);

// AudioSoundSource3DPoint_c::AttachCue(self, handle, cue), vtable slot 0x74: a cue moved to this source (the first sets
// its channel count, a cue of another count is reported but attached), its listener and distance updated, the cue
// resumed.
void AudioSoundSource3DPoint_c__AttachCue(AudioSoundSource_c* self, uint32_t handle, AudioCueInstance_c* cue) {
  AudioSoundSource3DPoint_c* point = Point(self);
  const int32_t channels = point->channels;
  const AudioCueInfo_c* info = AudioCueInstance_c__Info(cue);
  if (channels == 0) {
    point->channels = AudioCueInfo_c__Channels(info);
  } else {
    const int32_t cueChannels = AudioCueInfo_c__Channels(info);
    if (channels != cueChannels) {
      AudioSystem_c__AudioSystemError(point->system, kWarningLevel, kAttachChannelsFormat, cueChannels, channels);
    }
  }
  *std__map_IXACTCuePtr_AudioCueInstance_cPtr__operator_index(&point->cues, &handle) = cue;
  point->listener = ClosestListener(point);
  AudioSoundSource3DPoint_c__UpdateMaxDistance(point);
  AudioCueInstance_c__Pause(cue, false);
}
DETIP_NATIVE(sub_82A683B8, AudioSoundSource3DPoint_c__AttachCue);

// AudioSoundSource3DPoint_c::UpdateLoudSounds(self, distance): with a listener, loud sounds returned and new ones moved
// out.
void AudioSoundSource3DPoint_c__UpdateLoudSounds(AudioSoundSource3DPoint_c* self, float distance) {
  if (self->listener == kNoSourceListener) {
    return;
  }
  AudioSoundSource3DPoint_c__CheckExistingLoudSounds(self, distance);
  AudioSoundSource3DPoint_c__CheckForProspectiveLoudSounds(self, distance);
}
DETIP_NATIVE(sub_82A68460, AudioSoundSource3DPoint_c__UpdateLoudSounds);

// AudioSoundSource3DPoint_c::Update(self), vtable slot 0x10: the source's frame. An owned source asks the game (the
// system's game object callback) for its owner's position, velocity and orientation; then the closest listener and
// distance, the loud sounds, the cluster's listener, reverb type, sounds, emitter radius, culling and cluster; finally
// the cluster's occlusion decides whether its voice and cues send to reverb, and the debug display.
void AudioSoundSource3DPoint_c__Update(AudioSoundSource_c* self) {
  AudioSoundSource3DPoint_c* point = Point(self);
  if (void* owner = point->owner) {
    if (AudioGameObjectFunc callback = AudioSystem_c__GameObjectCallback(AudioSystemGlobal())) {
      callback(owner, point->ownerPart, &point->position, &point->velocity, &point->direction, &point->up);
      if (point->defaultSpatial != 0 && !AudioSoundSource3DPoint_c__HasDefaultSpatialValues(point)) {
        point->defaultSpatial = 0;
      }
    }
  }

  const int32_t listener = ClosestListener(point);
  point->listener = listener;
  if (listener != kNoSourceListener) {
    const float distance = math::mathVecDist(&point->position, ListenerPosition(point, listener));
    AudioSoundSource_c__SetDistanceForCues(point, distance);
    AudioSoundSource3DPoint_c__UpdateLoudSounds(point, distance);
  }

  if (point->cluster != kNoCluster) {
    const uint32_t playing = AudioSoundSource_c__GetPlayingSoundsNum(point);
    AudioSubmixVoiceManager_c* submix = point->submixVoices;
    const int32_t cluster = point->cluster;
    if (playing != 0) {
      AudioSubmixVoiceManager_c__SetSubmixVoiceListener(submix, cluster, point->listener);
    } else if (!AudioSubmixVoiceManager_c__IsSubmixVoiceValid(submix, cluster)) {
      point->cluster = kNoCluster;
    }
  }

  AudioSoundSource3DPoint_c__UpdateReverbType(point);
  AudioSoundSource_c__UpdateSounds(point);
  AudioSoundSource3DPoint_c__UpdateEmitterRadius(point);
  self->vtable->checkSoundCulling(self);
  AudioSoundSource3DPoint_c__AssignCluster(point);

  if (point->cluster != kNoCluster) {
    bool obstructed = false;
    AudioSubmixVoiceManager_c__GetClusterOcclusionInfo(point->submixVoices, point->cluster, &obstructed);
    AudioSubmixVoiceManager_c__SetSubmixVoiceReverbVolume(point->submixVoices, point->cluster, obstructed ? 0.0f : 1.0f);
    AudioSoundSource_c__SetAllCuesReverbVolume(point, obstructed ? 1.0f : 0.0f);
  }
  AudioSoundSource3DPoint_c__DisplayInfo(point);
}
DETIP_NATIVE(sub_82A684B0, AudioSoundSource3DPoint_c__Update);

// std::_Tree<int, std::vector<AudioSoundSourceManager_c::SoundInfo*>*>::_Rrotate(map, where): the source manager's
// sound lists by priority (an int keyed map of words): where's left child put in its place, where as its right child.
void std__Tree_int_vector_AudioSoundSourceManager_c_SoundInfoPtrPtr___Rrotate(audioIntWordMap_s* map, audioIntWordMap_s::Node* where) {
  msstd::tree::RotateRight(map, where);
}
DETIP_NATIVE(sub_82A50818, std__Tree_int_vector_AudioSoundSourceManager_c_SoundInfoPtrPtr___Rrotate);

// std::_Tree<int, AudioSoundSource_c*>::_Insert(result, map, addLeft, where, value): a red node for the pair linked in
// left or right of where, the tree rebalanced; result is the iterator to it. Returns result.
audioSoundSourceIterator_s* std___Tree_std__Tmap_traits_int_AudioSoundSource_c____Insert(audioSoundSourceIterator_s* result, audioSoundSourceMap_s* map, bool addLeft, audioSoundSourceNode_s* where, const audioSoundSourcePair_s* value) {
  *result = {map, msstd::tree::InsertNode(map, addLeft, where, value->handle, value->source)};
  return result;
}
DETIP_NATIVE(sub_82A50F40, std___Tree_std__Tmap_traits_int_AudioSoundSource_c____Insert);

// std::_Tree::insert(result, map, where, value) of the cue map: the pair linked in right at the hint when it belongs
// there (before the first node, after the last, or just before or after the hint's node), else by the plain insert.
// result is the iterator to the handle's node. Returns result.
audioSoundSourceCueIterator_s* std__Tree_uint_AudioCueInfo_cPtr__insert(audioSoundSourceCueIterator_s* result, audioSoundSourceCueMap_s* map, audioSoundSourceCueIterator_s where, const audioSoundSourceCuePair_s* value) {
  audioSoundSourceCueNode_s* head = map->head;
  const uint32_t key = value->handle;
  const auto insertAt = [&](bool addLeft, audioSoundSourceCueNode_s* node) {
    *result = {map, msstd::tree::InsertNode(map, addLeft, node, value->handle, value->cue)};
    return result;
  };
  // Linked in between two neighbours: right of left when left has no right child, else left of right.
  const auto insertBetween = [&](audioSoundSourceCueNode_s* left, audioSoundSourceCueNode_s* right) { return msstd::tree::IsNil(left->right.get()) ? insertAt(false, left) : insertAt(true, right); };

  if (map->size == 0) {
    return insertAt(true, head);
  }
  audioSoundSourceCueNode_s* node = where.node;
  if (node == head->left.get()) {
    // Before the first node.
    if (key < node->key) {
      return insertAt(true, node);
    }
  } else if (node == head) {
    // After the last node.
    audioSoundSourceCueNode_s* last = head->right;
    if (last->key < key) {
      return insertAt(false, last);
    }
  } else {
    // Just before the hint.
    if (key < node->key) {
      audioSoundSourceCueNode_s* previous = msstd::tree::Previous(node);
      if (previous->key < key) {
        return insertBetween(previous, node);
      }
    }
    // Just after the hint.
    if (node->key < key) {
      audioSoundSourceCueNode_s* next = msstd::tree::Next(node);
      if (next == head || key < next->key) {
        return insertBetween(node, next);
      }
    }
  }
  audioSoundSourceCueInsertResult_s inserted;
  std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__insert(&inserted, map, value);
  *result = inserted.it;
  return result;
}
DETIP_NATIVE(sub_82A67B00, std__Tree_uint_AudioCueInfo_cPtr__insert);

// AudioSoundSource3DPoint_c::DebugDrawCone(self, length), vtable slot 0x54: a source with a cone other than the default
// (all round at full volume) gets its inner cone drawn in cyan and its outer cone in blue, length long.
void AudioSoundSource3DPoint_c__DebugDrawCone(AudioSoundSource_c* self, float length) {
  const cue::X3DCone& cone = Point(self)->cone;
  const bool shaped = cone.innerAngle > 0.0f || cone.outerAngle < kFullTurn || cone.innerVolume < 1.0f || cone.outerVolume < 1.0f;
  if (!shaped) {
    return;
  }
  audioPathDebugDraw_s draw{};
  math::mathVecCopy(self->vtable->getPosition(self), &draw.point);
  math::mathVecCopy(self->vtable->getDirection(self), &draw.lineEnd);
  draw.radius = length;
  draw.kind = kDrawCone;
  SetColour(&draw, 0, 255, 255, 255);
  draw.unknown_30 = cone.innerAngle;
  AudioSystem_c__DrawDebugShape(AudioSystemGlobal(), &draw);
  SetColour(&draw, 0, 0, 255, 255);
  draw.unknown_30 = cone.outerAngle;
  AudioSystem_c__DrawDebugShape(AudioSystemGlobal(), &draw);
}
DETIP_NATIVE(sub_82A66BF0, AudioSoundSource3DPoint_c__DebugDrawCone);

// AudioSoundSource3DPoint_c::DisplayInfo(self): with the 3D info switch on, the source's distance, listener, cluster
// (or submix), cluster radius, occlusion and cue names drawn as text at its position (white while it plays, orange when
// silent), and with the sphere switch a sphere there. Distances are shown scaled by the delay scale. Retail quirk: the
// radius shown is the cluster's squared radius.
void AudioSoundSource3DPoint_c__DisplayInfo(AudioSoundSource3DPoint_c* self) {
  if (!AudioDebugShow3DInfo()) {
    return;
  }
  audioPathDebugDraw_s draw{};
  char buffer[kInfoBufferSize];
  draw.colour[3] = 255;
  draw.colour[2] = 0;
  draw.textScale = kInfoScale;
  if (self->cues.size != 0) {
    draw.colour[0] = 255;
    draw.colour[1] = 255;
  } else {
    draw.colour[1] = 0;
    draw.colour[0] = 176;
  }
  msstd::msString_s names;
  msstd::std__basic_string_char___Tidy(&names, false, 0);
  AudioSoundSource3DPoint_c__GetCueNames(self, &names);
  const float radiusSq = AudioSubmixVoiceManager_c__GetClusterRadiusSq(self->submixVoices, self->cluster);
  const float radius = radiusSq * self->delayScale;
  msstd::msString_s kind;
  msstd::std__basic_string_char___Tidy(&kind, false, 0);
  if (self->defaultSpatial != 0) {
    msstd::std__basic_string_char__assign_charPtr_uint(&kind, kClusterText, 7);
  } else {
    msstd::std__basic_string_char__assign_charPtr_uint(&kind, kSubmixText, 6);
  }
  bool occluded = false;
  const float occlusionInfo = AudioSubmixVoiceManager_c__GetClusterOcclusionInfo(self->submixVoices, self->cluster, &occluded);
  const float occlusion = occluded ? -occlusionInfo : occlusionInfo;
  const char* namesText = msstd::StringData(&names);
  const char* kindText = msstd::StringData(&kind);
  const int32_t cluster = self->cluster;
  const int32_t listener = self->listener;
  const float distance = self->vtable->getDistanceFromListener(self) * self->delayScale;
  std::snprintf(buffer, kInfoBufferSize, kInfoFormat, static_cast<double>(distance), listener, kindText, cluster, static_cast<double>(radius), static_cast<double>(occlusion), namesText);

  draw.text = buffer;
  draw.point = self->position;
  AudioSystem_c__DrawDebugText(self->system, &draw);
  if (AudioDebugShow3DSpheres()) {
    SetColour(&draw, 255, 255, 255, 128);
    draw.kind = kDrawSphere;
    draw.radius = kSphereRadius;
    AudioSystem_c__DrawDebugShape(self->system, &draw);
  }
  msstd::std__basic_string_char___Tidy(&kind, true, 0);
  msstd::std__basic_string_char___Tidy(&names, true, 0);
}
DETIP_NATIVE(sub_82A675B8, AudioSoundSource3DPoint_c__DisplayInfo);

// AudioSoundSource3DPoint_c::DebugDraw3DCues(self, showText, drawRange), vtable slot 0x58: each playing cue's 3D range
// drawn, and with showText its 3D description gathered (the loud sounds' sources add theirs) and drawn in white at the
// source. Neither map is checked for null.
void AudioSoundSource3DPoint_c__DebugDraw3DCues(AudioSoundSource_c* self, bool showText, bool drawRange) {
  AudioSoundSource3DPoint_c* point = Point(self);
  msstd::msString_s text;
  msstd::std__basic_string_char___Tidy(&text, false, 0);
  WalkNodes(&point->cues, [&](audioSoundSourceCueNode_s* node) {
    AudioCueInstance_c* cue = node->value;
    if (drawRange) {
      AudioCueInstance_c__Draw3DRange(cue, &point->position);
    }
    if (showText) {
      msstd::msString_s line;
      msstd::msString_s joined;
      AudioCueInstance_c__Get3DString(&line, cue);
      msstd::std__operator_plus_char(&joined, &line, kNewlineText);
      msstd::std__basic_string_char__append_string_uint(&text, &joined, 0, msstd::kNpos);
      msstd::std__basic_string_char___Tidy(&joined, true, 0);
      msstd::std__basic_string_char___Tidy(&line, true, 0);
    }
  });
  WalkNodes(&point->loudSources, [&](audioSoundSourceLoudNode_s* node) { AudioSoundSource_c__DebugDrawLoudCues(node->value, showText, drawRange, &point->position, &text); });
  if (showText) {
    audioPathDebugDraw_s draw{};
    SetColour(&draw, 255, 255, 255, 255);
    math::mathVecCopy(&point->position, &draw.point);
    draw.text = msstd::StringData(&text);
    AudioSystem_c__DrawDebugText(AudioSystemGlobal(), &draw);
  }
  msstd::std__basic_string_char___Tidy(&text, true, 0);
}
DETIP_NATIVE(sub_82A67800, AudioSoundSource3DPoint_c__DebugDraw3DCues);

// AudioSoundSource3DPoint_c's vtable (0x8209A7B8), built on first use. 0x00 and 0x64 are the shared do nothing
// function, 0x70 the shared return 0.
const AudioSoundSourceFuncs_s* AudioSoundSource3DPointFuncs() {
  static const AudioSoundSourceFuncs_s* const funcs = [] {
    AudioSoundSourceFuncs_s* f = New<AudioSoundSourceFuncs_s>();
    f->setListener = NothingSlot<int32_t>;
    f->getDistanceFromListener = AudioSoundSource3DPoint_c__GetDistanceFromListener;
    f->checkSoundCulling = AudioSoundSource3DPoint_c__CheckSoundCulling;
    f->getPosition = AudioSoundSource3DPoint_c__GetPosition;
    f->update = AudioSoundSource3DPoint_c__Update;
    f->is3D = AudioSoundSource3DPoint_c__Is3D;
    f->isActive = AudioSoundSource_c__IsActive;
    f->prepareSound = AudioSoundSource3DPoint_c__PrepareSound;
    f->setProperties = AudioSoundSource3DPoint_c__SetProperties;
    f->setPosition = AudioSoundSource3DPoint_c__SetPosition;
    f->setCone = AudioSoundSource3DPoint_c__SetCone;
    f->setDirection = AudioSoundSource3DPoint_c__SetDirection;
    f->setUp = AudioSoundSource3DPoint_c__SetUp;
    f->setVelocity = AudioSoundSource3DPoint_c__SetVelocity;
    f->getCone = AudioSoundSource3DPoint_c__GetCone;
    f->getDirection = AudioSoundSource3DPoint_c__GetDirection;
    f->getUp = AudioSoundSource3DPoint_c__GetUp;
    f->getVelocity = AudioSoundSource3DPoint_c__GetVelocity;
    f->setOwnerGameObject = AudioSoundSource3DPoint_c__SetOwnerGameObject;
    f->getOwnerGameObject = AudioSoundSource3DPoint_c__GetOwnerGameObject;
    f->isOwnedByGameObject = AudioSoundSource3DPoint_c__IsOwnedByGameObject;
    f->debugDrawCone = AudioSoundSource3DPoint_c__DebugDrawCone;
    f->debugDraw3DCues = AudioSoundSource3DPoint_c__DebugDraw3DCues;
    f->debugShowPlayingCues = AudioSoundSource_c__DebugShowPlayingCues;
    f->setFlags = AudioSoundSource3DPoint_c__SetFlags;
    f->setPath = NothingSlot<AudioPath_c*>;
    f->isCloserThan = AudioSoundSource3DPoint_c__IsCloserThan;
    f->isFurtherThan = AudioSoundSource3DPoint_c__IsFurtherThan;
    f->unknown_70 = ReturnZeroSlot<bool>;
    f->attachCue = AudioSoundSource3DPoint_c__AttachCue;
    f->pauseSound = AudioSoundSource_c__PauseSound;
    f->isSoundPaused = AudioSoundSource_c__IsSoundPaused;
    f->stopSound = AudioSoundSource3DPoint_c__StopSound;
    f->stopAllSounds = AudioSoundSource3DPoint_c__StopAllSounds;
    f->getSoundPriority = AudioSoundSource_c__GetSoundPriority;
    f->deletingDtor = AudioSoundSource3DPoint_c__vector_deleting_dtor;
    f->createSound = AudioSoundSource_c__CreateSound;
    return f;
  }();
  return funcs;
}

}  // namespace detip::native::fwaudio
