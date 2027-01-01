// anim, native: an animation state: the asset it plays, the skeleton it poses, its clock, and the accessors that pass
// through to the skeleton and playback libraries.

#include "lib/anim/anim.h"

#include <algorithm>

#include "lib/maths/mtx44.h"
#include "lib/playback/playback.h"
#include "lib/skeleton/skeleton.h"
#include "core/native.h"

namespace detip::native::anim {

namespace {

// The texanim drivers a skeleton takes at most.
constexpr uint16_t kMaxTexanimDrivers = 16;

// The move mask bit of each movedataHeader flag.
uint32_t MoveMask(const movedataHeader* move) {
  uint32_t mask = 0;
  if (move->hasRotateX != 0) {
    mask = 1;
  }
  if (move->hasRotateY != 0) {
    mask = (mask & 0xFF) | 2;
  }
  if (move->hasRotateZ != 0) {
    mask = (mask & 0xFF) | 4;
  }
  if (move->hasRotateW != 0) {
    mask = (mask & 0xFF) | 8;
  }
  if (move->hasTranslateX != 0) {
    mask = (mask & 0xFF) | 16;
  }
  if (move->hasTranslateY != 0) {
    mask = (mask & 0xFF) | 32;
  }
  if (move->hasTranslateZ != 0) {
    mask = (mask & 0xFF) | 64;
  }
  if (move->hasScaleX != 0) {
    mask = (mask & 0xFF) | 128;
  }
  return mask;
}

}  // namespace

// animSetSkeleton(anim, skel): anim poses skel from now on: skel goes to its coarsest LOD level, takes the asset's
// parent scale compensation, and its move data is reset for the asset's move data.
void animSetSkeleton(animState* anim, skeleton::skeleton* skel) {
  anim->skeleton = skel;
  const uint16_t levels = skeleton::skeletonGetLODNumLevels(skel);
  skeleton::skeletonSetLOD(skel, static_cast<uint32_t>(levels) - 1);
  skeleton::skeletonSetJointsParentScaleCompensate(skel, anim->header->parentScaleCompensate);
  uint32_t mask = 0;
  const movedataHeader* move = anim->header->moveDataPtr;
  if (move != nullptr) {
    mask = MoveMask(move);
  }
  const uint8_t is_quat = animGetMoveDataIsQuat(anim);
  skeleton::skeletonInitMoveData(skel, is_quat);
  skeleton::skeletonSetMoveMask(skel, static_cast<uint16_t>(mask & 0xFF));
}
DETIP_NATIVE(sub_829264E8, animSetSkeleton);

// animUpdateState(anim, elapsedTime): advances the clock by elapsedTime. Every caller passes a float.
void animUpdateState(animState* anim, float elapsedTime) {
  playback::playbackUpdateState(&anim->time, elapsedTime);
}
DETIP_NATIVE(sub_82926600, animUpdateState);

// animSetWorkSpaceBuffer(anim, buffer): the codec workspaces of the joints' and the extra channels' streams, one after
// the other in buffer (a stream without data gets none), laid out for their codecs. Without a buffer both are cleared.
// The extra channels' workspace size is asked for and not used, as in the original, and both layouts run even for a
// stream that got no workspace.
void animSetWorkSpaceBuffer(animState* anim, uint8_t* buffer) {
  anim->workSpace = nullptr;
  anim->workSpaceExtraChannels = nullptr;
  if (buffer == nullptr) {
    return;
  }
  uint32_t size = 0;
  const timeVaryingData* frames = anim->header->frameDataPtr;
  if (frames->data != nullptr) {
    anim->workSpace = buffer;
    size = animGetDecompressWorkspaceSize(frames);
  }
  const timeVaryingData* extra = anim->header->extraChannelDataPtr;
  if (extra->data != nullptr) {
    anim->workSpaceExtraChannels = buffer + size;
    animGetDecompressWorkspaceSize(extra);
  }
  animInitWorkSpaceBuffer(anim->workSpace, anim->header->frameDataPtr);
  animInitWorkSpaceBuffer(anim->workSpaceExtraChannels, anim->header->extraChannelDataPtr);
}
DETIP_NATIVE(sub_82926608, animSetWorkSpaceBuffer);

// animSetPlayMode(anim, mode): the clock's play mode.
void animSetPlayMode(animState* anim, uint32_t mode) {
  playback::playbackSetPlayMode(&anim->time, mode);
}
DETIP_NATIVE(sub_829266B8, animSetPlayMode);

// animGetPlayMode(anim): the clock's play mode.
uint32_t animGetPlayMode(const animState* anim) {
  return playback::playbackGetPlayMode(&anim->time);
}
DETIP_NATIVE(sub_829266C0, animGetPlayMode);

// animSetPlayDirection(anim, direction): plays forwards (0) or backwards (1).
void animSetPlayDirection(animState* anim, uint32_t direction) {
  playback::playbackSetPlayDirection(&anim->time, direction);
}
DETIP_NATIVE(sub_829266C8, animSetPlayDirection);

// animGetPlayDirection(anim): 1 when playing backwards, else 0.
uint32_t animGetPlayDirection(const animState* anim) {
  return playback::playbackGetPlayDirection(&anim->time);
}
DETIP_NATIVE(sub_829266D0, animGetPlayDirection);

// animSetInterpMethod(anim, method): how frames are interpolated.
void animSetInterpMethod(animState* anim, uint32_t method) {
  anim->interpMethod = method;
}
DETIP_NATIVE(sub_829266D8, animSetInterpMethod);

// animSetPosition(anim, position): the clock's position through the cycle. Every caller passes a float.
void animSetPosition(animState* anim, float position) {
  playback::playbackSetPosition(&anim->time, position);
}
DETIP_NATIVE(sub_829266E0, animSetPosition);

// animGetPosition(anim): the clock's position through the cycle.
float animGetPosition(const animState* anim) {
  return playback::playbackGetPosition(&anim->time);
}
DETIP_NATIVE(sub_829266E8, animGetPosition);

// animGetPlayCount(anim): the cycle boundaries the clock's last update crossed.
int32_t animGetPlayCount(const animState* anim) {
  return playback::playbackGetPlayCount(&anim->time);
}
DETIP_NATIVE(sub_829266F0, animGetPlayCount);

// animGetLength(anim): the asset's duration.
float animGetLength(const animState* anim) {
  return anim->header->duration;
}
DETIP_NATIVE(sub_829266F8, animGetLength);

// animGetNumFrames(anim): the asset's frames.
uint16_t animGetNumFrames(const animState* anim) {
  return anim->header->numFrames;
}
DETIP_NATIVE(sub_82926708, animGetNumFrames);

// animGetNumJoints(anim): the asset's joints (proposed name).
uint16_t animGetNumJoints(const animState* anim) {
  return anim->header->numJoints;
}
DETIP_NATIVE(sub_82926718, animGetNumJoints);

// animGetMirrorMode(anim): 1 when the animation plays mirrored.
uint32_t animGetMirrorMode(const animState* anim) {
  return anim->mirror;
}
DETIP_NATIVE(sub_82926728, animGetMirrorMode);

// animGetMoveDataRelativeBuffer(anim, buffer): *buffer is the posed skeleton's relative move data.
void animGetMoveDataRelativeBuffer(const animState* anim, skeleton::skeletonMoveData** buffer) {
  skeleton::skeletonGetMoveDataRelativeBuffer(anim->skeleton, buffer);
}
DETIP_NATIVE(sub_82926730, animGetMoveDataRelativeBuffer);

// animGetMoveDataAbsoluteBuffer(anim, buffer): *buffer is the posed skeleton's absolute move data.
void animGetMoveDataAbsoluteBuffer(const animState* anim, skeleton::skeletonMoveData** buffer) {
  skeleton::skeletonGetMoveDataAbsoluteBuffer(anim->skeleton, buffer);
}
DETIP_NATIVE(sub_82926738, animGetMoveDataAbsoluteBuffer);

// animSetOutputBuffer(anim, buffer): the posed skeleton's pose buffer.
void animSetOutputBuffer(const animState* anim, float* buffer) {
  skeleton::skeletonSetPoseBuffer(anim->skeleton, buffer);
}
DETIP_NATIVE(sub_82926740, animSetOutputBuffer);

// animGetOutputBuffer(anim, buffer): *buffer is the posed skeleton's pose buffer.
void animGetOutputBuffer(const animState* anim, float** buffer) {
  skeleton::skeletonGetPoseBuffer(anim->skeleton, buffer);
}
DETIP_NATIVE(sub_82926748, animGetOutputBuffer);

// animGetOutputBufferSize(anim): the bytes of the posed skeleton's pose buffer.
uint32_t animGetOutputBufferSize(const animState* anim) {
  return skeleton::skeletonGetPoseBufferSize(anim->skeleton);
}
DETIP_NATIVE(sub_82926750, animGetOutputBufferSize);

// animSetMatrixBuffer(anim, buffer): the posed skeleton's world matrices. The guest calls the folded store at
// 82A73720 (playbackSetPlayMode), which on a skeleton is skeletonSetMatrixBuffer.
void animSetMatrixBuffer(const animState* anim, ml::mlMtx44* buffer) {
  skeleton::skeletonSetMatrixBuffer(anim->skeleton, buffer);
}
DETIP_NATIVE(sub_82926758, animSetMatrixBuffer);

// animSetBlendShapeBuffer(anim, buffer): where the posed skeleton writes its blend shape values.
void animSetBlendShapeBuffer(const animState* anim, Ptr<float>* buffer) {
  skeleton::skeletonSetBlendShapeBuffer(anim->skeleton, buffer);
}
DETIP_NATIVE(sub_82926760, animSetBlendShapeBuffer);

// animSetJointCallbacks(anim, jointCallbacks, animCallbackDataArray, jointIndices): the posed skeleton's joint
// callbacks, run for the joints jointIndices lists (proposed name, from the beta's).
void animSetJointCallbacks(const animState* anim, const skeleton::skeletonJointCallbackHandle* jointCallbacks, void* animCallbackDataArray, const uint16_t* jointIndices) {
  skeleton::skeletonSetJointCallbacks(anim->skeleton, jointCallbacks, animCallbackDataArray, jointIndices);
}
DETIP_NATIVE(sub_82926768, animSetJointCallbacks);

// animClearJointCallbacks(anim): the posed skeleton runs no joint callbacks (proposed name, from the beta's).
void animClearJointCallbacks(const animState* anim) {
  skeleton::skeletonClearJointCallbacks(anim->skeleton);
}
DETIP_NATIVE(sub_82926770, animClearJointCallbacks);

// animInitState(anim, asset): a state playing asset from the start onto its own skeleton, built from the asset's pose
// (or, without one, from the asset's own channel counts, at most 16 texanim drivers), interpolating linearly and not
// mirrored. The guest sets the skeleton's origin to MTX44_IDENTITY through vkfSetDecompressMode, a store of the first
// word the linker folded; here it is the store.
void animInitState(animState* anim, const animBase* asset) {
  skeleton::skeleton* skel = &anim->_skeleton;
  anim->header = asset;
  skeleton::skeletonInitSkeleton(skel, asset->pose);
  if (anim->header->pose == nullptr) {
    skeleton::skeletonSetNumJoints(skel, anim->header->numJoints);
    skeleton::skeletonSetNumBlendShapes(skel, anim->header->numBlendshapes);
    uint16_t texanim = anim->header->numTexanimDrivers;
    texanim = std::min(kMaxTexanimDrivers, texanim);
    skeleton::skeletonSetNumTexanimDrivers(skel, texanim);
    skeleton::skeletonSetNumCustomChannels(skel, anim->header->numCustomChannels);
  }
  const uint16_t* lod_table = anim->header->lodTableDataPtr;
  anim->workSpace = nullptr;
  anim->workSpaceExtraChannels = nullptr;
  anim->jointMap = nullptr;
  anim->interpMethod = kInterpLinear;
  if (lod_table != nullptr) {
    skeleton::skeletonSetLODTableBuffer(skel, lod_table);
  }
  animSetSkeleton(anim, skel);
  playback::playbackInit(&anim->time);
  anim->skeleton->origin = maths::Mtx44Identity();
  anim->mirror = 0;
  animInitMoveRange(anim);
  const animBase* header = anim->header;
  anim->numBlendShapes = header->numBlendshapes;
  anim->numCustomChannels = header->numCustomChannels;
  uint16_t texanim = header->numTexanimDrivers;
  texanim = std::min(kMaxTexanimDrivers, texanim);
  anim->numTexanimDrivers = texanim;
  anim->numExtraChannels = static_cast<uint16_t>(anim->numCustomChannels + texanim + anim->numBlendShapes);
  anim->numComponentsPerJoint = header->numFloatsPerJoint;
}
DETIP_NATIVE(sub_82926778, animInitState);

// animSetSpeed(anim, speed): the clock's speed, its time scale taken against the asset's duration field. Every caller
// passes a float.
void animSetSpeed(animState* anim, float speed) {
  const float duration = anim->header->duration;
  playback::playbackSetSpeed(&anim->time, speed, duration);
}
DETIP_NATIVE(sub_829268A8, animSetSpeed);

// animSetSpeedAsDuration(anim, duration): plays through once in duration seconds. Every caller passes a float.
void animSetSpeedAsDuration(animState* anim, float duration) {
  const float frame_rate = anim->header->duration;
  playback::playbackSetSpeedAsDuration(&anim->time, duration, frame_rate);
}
DETIP_NATIVE(sub_829268B8, animSetSpeedAsDuration);

// animGetSpeedAsDuration(anim): the seconds one play through takes at the clock's speed.
float animGetSpeedAsDuration(const animState* anim) {
  const float length = anim->header->duration;
  const float speed = playback::playbackGetSpeed(&anim->time);
  return static_cast<float>(static_cast<double>(length) / static_cast<double>(speed));
}
DETIP_NATIVE(sub_829268C8, animGetSpeedAsDuration);

}  // namespace detip::native::anim
