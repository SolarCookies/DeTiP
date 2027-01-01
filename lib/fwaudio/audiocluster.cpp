// audiocluster, native (stage 1 lib/fwaudio/audiocluster.cpp): AudioCluster_c, a 3D submix voice shared by nearby sound
// sources. The cluster sums its sources' positions each frame for the centroid it places the voice at, and every ten
// frames asks the game's occlusion callback how occluded the centroid is from the listener; the level drives the
// workspace's low pass effect on the voice. The AudioSubmixVoice3d_c accessors the linker placed here come with it.

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/submix.h"
#include "lib/fwaudio/submix_pending.h"
#include "math/math_vec.h"
#include "ml/ml_constants.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kDistanceSqScale = std::bit_cast<float>(0x3BD1B717u);  // 0x8209CE18: 0.0064
constexpr float kOcclusionFrames = 10.0f;                              // 0x8209CDBC

// The low pass the occlusion level drives: the DSP manager's first effect, its first parameter.
constexpr uint32_t kLowPassEffect = 0;
constexpr int32_t kOcclusionParam = 0;

constexpr const char* kOcclusionFormat = "AudioCluster_c::Update - Calculated occlusion level %f for cluster 0x%.x. Cluster is %s";  // 0x8209CE20
constexpr const char* kObstructedText = "obstructed.";                                                                             // 0x8209CE84
constexpr const char* kOccludedText = "occluded.";                                                                                 // 0x8209CE78

}  // namespace

// AudioCluster_c::AudioCluster_c(self, workspace): an empty cluster of the workspace at the origin, facing +z with +y
// up, with an all round cone. Returns self.
AudioCluster_c* AudioCluster_c__AudioCluster_c(AudioCluster_c* self, AudioWorkspace_c* workspace) {
  AudioSubmixVoice3d_c__AudioSubmixVoice3d_c(self, workspace);
  self->soundCount = 0;
  self->vtable = AudioClusterFuncs();
  self->distanceSqScaled = 0.0f;
  self->lastSoundCount = 0;
  const uint32_t workspaceId = workspace->id;
  self->occlusionCountdown = 0.0f;
  self->occlusionLevel = 0.0f;
  self->workspaceId = workspaceId;
  math::mathVecZero(&self->centroid);
  math::mathVecZero(&self->sumPosition);
  math::mathVecZero(&self->velocity);
  math::mathVecSet(&self->front, 0.0f, 0.0f, 1.0f);
  math::mathVecSet(&self->top, 0.0f, 1.0f, 0.0f);
  self->cone.innerLpf = 1.0f;
  self->cone.innerReverb = 1.0f;
  self->cone.innerVolume = 1.0f;
  self->cone.innerAngle = 0.0f;
  self->cone.outerAngle = ml::kTwoPi;
  self->cone.outerVolume = 1.0f;
  self->cone.outerReverb = 1.0f;
  self->cone.outerLpf = 1.0f;
  return self;
}
DETIP_NATIVE(sub_82A6F0D8, AudioCluster_c__AudioCluster_c);

// AudioSubmixVoice3d_c::SetMaxDistance(self, distance), vtable slot 0x38: the furthest distance given so far.
void AudioSubmixVoice3d_c__SetMaxDistance(AudioSubmixVoice3d_c* self, float distance) {
  self->maxDistance = std::max(self->maxDistance, distance);
}
DETIP_NATIVE(sub_82A6F200, AudioSubmixVoice3d_c__SetMaxDistance);

// AudioSubmixVoice3d_c::SetMultiChannelEmitterRadius(self, radius), vtable slot 0x3C.
void AudioSubmixVoice3d_c__SetMultiChannelEmitterRadius(AudioSubmixVoice3d_c* self, float radius) {
  self->emitterRadius = radius;
}
DETIP_NATIVE(sub_82A6F218, AudioSubmixVoice3d_c__SetMultiChannelEmitterRadius);

// AudioSubmixVoice3d_c::GetMultiChannelEmitterRadius(self), vtable slot 0x10.
float AudioSubmixVoice3d_c__GetMultiChannelEmitterRadius(const AudioSubmixVoice3d_c* self) {
  return self->emitterRadius;
}
DETIP_NATIVE(sub_82A6F220, AudioSubmixVoice3d_c__GetMultiChannelEmitterRadius);

// AudioSubmixVoice3d_c::SetReverbType(self, type), vtable slot 0x30.
void AudioSubmixVoice3d_c__SetReverbType(AudioSubmixVoice3d_c* self, uint32_t type) {
  self->reverbType = type;
}
DETIP_NATIVE(sub_82A6F238, AudioSubmixVoice3d_c__SetReverbType);

// AudioSubmixVoice3d_c::GetReverbType(self), vtable slot 0x20.
uint32_t AudioSubmixVoice3d_c__GetReverbType(const AudioSubmixVoice3d_c* self) {
  return self->reverbType;
}
DETIP_NATIVE(sub_82A6F240, AudioSubmixVoice3d_c__GetReverbType);

// AudioSubmixVoice3d_c::GetWetDryMix(self), vtable slot 0x08: a 3D voice is always fully wet.
float AudioSubmixVoice3d_c__GetWetDryMix(const AudioSubmixVoice3d_c* self) {
  return 1.0f;
}
DETIP_NATIVE(sub_82A6F248, AudioSubmixVoice3d_c__GetWetDryMix);

// AudioCluster_c::AddToSumPosition(self, position): one more source at position in the centroid's sum.
void AudioCluster_c__AddToSumPosition(AudioCluster_c* self, const ml::mlVec* position) {
  math::mathVecAdd(position, &self->sumPosition, &self->sumPosition);
  ++self->soundCount;
}
DETIP_NATIVE(sub_82A6F258, AudioCluster_c__AddToSumPosition);

// AudioCluster_c::CalcCentroid(self): the average of the summed positions (the sum itself for one source or none).
void AudioCluster_c__CalcCentroid(AudioCluster_c* self) {
  const int32_t count = self->soundCount;
  if (count > 1) {
    const float scale = 1.0f / static_cast<float>(count);
    math::mathVecScale(&self->sumPosition, &self->centroid, scale);
    return;
  }
  self->centroid = self->sumPosition;
}
DETIP_NATIVE(sub_82A6F2A0, AudioCluster_c__CalcCentroid);

// AudioCluster_c's vector deleting destructor(self, flags), vtable slot 0x4C: freed through the audio system's free
// callback when flags bit 0 is set. Returns self.
AudioCluster_c* AudioCluster_c__vector_deleting_dtor(AudioCluster_c* self, uint32_t flags) {
  self->vtable = AudioClusterFuncs();
  AudioSubmixVoice3d_c__dtor(self);
  if ((flags & 1) != 0) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A6F310, AudioCluster_c__vector_deleting_dtor);

// AudioCluster_c::Update(self), vtable slot 0x04: with sources this frame and a listener, the voice placed at their
// centroid (AudioSubmixVoice3d_c::Update with the cluster's orientation, velocity and cone, and the workspace's distance
// scalar, or the system's for no workspace). Every ten frames the game's occlusion callback is asked about the path
// from the listener to the centroid, and its level drives the low pass on the voice.
void AudioCluster_c__Update(AudioCluster_c* self) {
  if (self->soundCount == 0 || self->listenerId == kNoListener) {
    return;
  }
  AudioCluster_c__CalcCentroid(self);
  const ml::mlVec* listenerPosition = AudioListenerManager_c__GetListenerPosition(self->listeners, static_cast<uint32_t>(self->listenerId));
  const ml::mlVec* centroid = &self->centroid;
  const float distanceSq = math::mathVecDistSq(centroid, listenerPosition);
  self->distanceSqScaled = distanceSq * kDistanceSqScale;
  float distanceScalar;
  if (self->workspaceId != kNoWorkspace) {
    distanceScalar = self->workspace->distanceScalar;
  } else {
    distanceScalar = AudioSystem_c__GetGlobalDistanceScalar(self->system);
  }
  AudioSubmixVoice3d_c__Update(self, centroid, &self->velocity, &self->front, &self->top, &self->cone, distanceScalar);
  if (self->occlusionCountdown > 0.0f) {
    const float frames = AudioSystem_c__GetFrameTimeInFrames(self->system);
    self->occlusionCountdown -= frames;
    return;
  }
  AudioOcclusionQuery_s query{};
  query.level = 0.0f;
  query.listener = listenerPosition;
  query.obstructed = 0;
  query.position = centroid;
  self->occlusionCountdown = kOcclusionFrames;
  float level = 0.0f;
  if (AudioOcclusionFunc callback = AudioSystem_c__OcclusionCallback(self->system)) {
    callback(&query);
    level = query.level;
  }
  self->occlusionLevel = level;
  self->obstructed = query.obstructed;
  AudioDSPManager_c__UpdateEffect(self->dsp, kLowPassEffect, kOcclusionParam, self->voice, false, level);
  if (!AudioDebugShowOcclusionInfo()) {
    return;
  }
  const char* state = self->obstructed != 0 ? kObstructedText : kOccludedText;
  AudioSystem_c__PrintInfo(self->system, kOcclusionFormat, static_cast<double>(self->occlusionLevel), AddressText(self), state);
}
DETIP_NATIVE(sub_82A6F378, AudioCluster_c__Update);

// The cluster's vtable (0x8209CDC0), built on first use: the 3D voice's, with its own Update and destructor.
const AudioSubmixVoiceFuncs_s* AudioClusterFuncs() {
  static const AudioSubmixVoiceFuncs_s* const funcs = [] {
    AudioSubmixVoiceFuncs_s table = *AudioSubmixVoice3dFuncs();
    table.update = Slot<&AudioCluster_c__Update>::Call;
    table.deletingDtor = Slot<&AudioCluster_c__vector_deleting_dtor>::Call;
    return New<AudioSubmixVoiceFuncs_s>(table);
  }();
  return funcs;
}

}  // namespace detip::native::fwaudio
