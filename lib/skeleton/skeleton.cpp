// skeleton, native: the skeleton an animation poses: its joints, its pose buffer layout and mirroring.
//
// skeletonSetPoseBuffer, skeletonSetBlendShapeBuffer and skeletonGetPoseBufferSize have no stage 1 decompile yet: they
// are written from the retail disassembly.

#include "lib/skeleton/skeleton.h"

#include "lib/maths/mtx44.h"
#include "core/native.h"

namespace detip::native::skeleton {

namespace {

// The floats of the pose buffer before the animated bits: 12 per joint, then one per custom channel, texanim driver
// and blend shape.
uint32_t PoseFloats(const skeleton* skel) {
  return static_cast<uint32_t>(skel->numJoints) * kPoseRecordFloats + skel->numCustomChannels + skel->numTexanimDrivers + skel->numBlendShapes;
}

// The bytes the bits of `count` channels take: (count + 7) >> 3, the add done signed as the original's srawi.
uint32_t BitBytes(uint32_t count) {
  return static_cast<uint32_t>(static_cast<int32_t>(count + 7) >> 3);
}

}  // namespace

// skeletonGetJointRecordQuat(skel, joint, out): *out is joint's record in the pose buffer.
void skeletonGetJointRecordQuat(const skeleton* skel, uint16_t joint, float** out) {
  *out = skel->poseBuffer + static_cast<uint32_t>(joint) * kPoseRecordFloats;
}
DETIP_NATIVE(sub_829344B8, skeletonGetJointRecordQuat);

// skeletonSetPoseBuffer(skel, buffer): the pose buffer the animation decodes into.
// Stage 1 not decompiled yet.
void skeletonSetPoseBuffer(skeleton* skel, float* buffer) {
  skel->poseBuffer = buffer;
}
DETIP_NATIVE(sub_829344A8, skeletonSetPoseBuffer);

// skeletonGetPoseBuffer(skel, out): *out is the pose buffer.
void skeletonGetPoseBuffer(const skeleton* skel, float** out) {
  *out = skel->poseBuffer;
}
DETIP_NATIVE(sub_82934510, skeletonGetPoseBuffer);

// skeletonGetPoseBufferSize(skel): the bytes of the pose buffer: 12 floats per joint and one per extra channel, then
// one bit per extra channel and one per joint, each rounded up to whole bytes.
// Stage 1 not decompiled yet.
uint32_t skeletonGetPoseBufferSize(const skeleton* skel) {
  const uint32_t joints = skel->numJoints;
  const uint32_t extra = skel->numExtraChannels;
  return ((joints * kPoseRecordFloats + extra) << 2) + BitBytes(extra) + BitBytes(joints);
}
DETIP_NATIVE(sub_82934788, skeletonGetPoseBufferSize);

// skeletonGetPoseAnimatedBuffer(skel, out): *out is the animated flags after the joint records and the extra
// channels: one bit per joint, then the extra channels' bits.
void skeletonGetPoseAnimatedBuffer(const skeleton* skel, uint8_t** out) {
  *out = reinterpret_cast<uint8_t*>(skel->poseBuffer.get()) + (PoseFloats(skel) << 2);
}
DETIP_NATIVE(sub_82934520, skeletonGetPoseAnimatedBuffer);

// skeletonGetExtraAnimatedBuffer(skel, out): *out is the extra channels' animated flags, past the pose animated
// buffer's one bit per joint.
void skeletonGetExtraAnimatedBuffer(const skeleton* skel, uint8_t** out) {
  const uint32_t joints = skel->numJoints;
  const uint32_t floats = static_cast<uint32_t>(skel->numCustomChannels) + skel->numTexanimDrivers + skel->numBlendShapes + joints * kPoseRecordFloats;
  *out = reinterpret_cast<uint8_t*>(skel->poseBuffer.get()) + (floats << 2) + BitBytes(joints);
}
DETIP_NATIVE(sub_82934558, skeletonGetExtraAnimatedBuffer);

// skeletonGetExtraChannelBuffer(skel, out): *out is the first extra channel, after the joint records.
void skeletonGetExtraChannelBuffer(const skeleton* skel, float** out) {
  *out = skel->poseBuffer + static_cast<uint32_t>(skel->numJoints) * kPoseRecordFloats;
}
DETIP_NATIVE(sub_82934598, skeletonGetExtraChannelBuffer);

// skeletonSetBlendShapeBuffer(skel, buffer): where each blend shape value goes when the matrices are built.
// Stage 1 not decompiled yet.
void skeletonSetBlendShapeBuffer(skeleton* skel, Ptr<float>* buffer) {
  skel->blendShapeBuffer = buffer;
}
DETIP_NATIVE(sub_829344B0, skeletonSetBlendShapeBuffer);

// skeletonGetNumBlendShapes(skel): the blend shape channels.
uint16_t skeletonGetNumBlendShapes(const skeleton* skel) {
  return skel->numBlendShapes;
}
DETIP_NATIVE(sub_829345B0, skeletonGetNumBlendShapes);

// skeletonSetNumBlendShapes(skel, count): sets the blend shape channels and recounts the extra channels.
// Stage 1 not verified yet.
void skeletonSetNumBlendShapes(skeleton* skel, uint16_t count) {
  const uint16_t custom = skel->numCustomChannels;
  const uint16_t texanim = skel->numTexanimDrivers;
  skel->numBlendShapes = count;
  skel->numExtraChannels = static_cast<uint16_t>(custom + texanim + count);
}
DETIP_NATIVE(sub_829345B8, skeletonSetNumBlendShapes);

// skeletonMirror(skel): mirrors the pose: each joint swaps its record with its mirror joint's, then negates its
// floats 1, 2 and 4. A joint that mirrors itself (0xEEEE) has them negated twice, which leaves them as they were.
// Stage 1 not verified yet.
void skeletonMirror(skeleton* skel) {
  const skeletonJoint* joint = skel->jointBuffer;
  float* record = skel->poseBuffer;
  for (uint32_t i = 0; i < skel->numJoints; ++i, record += kPoseRecordFloats, ++joint) {
    const uint16_t mirror = joint->mirror;
    if (mirror == kMirrorSelf) {
      record[1] = -record[1];
      record[2] = -record[2];
      record[4] = -record[4];
    } else if (mirror != kMirrorNone) {
      float* other = skel->poseBuffer + static_cast<uint32_t>(mirror) * kPoseRecordFloats;
      for (uint32_t k = 0; k < kPoseRecordFloats; ++k) {
        const float mine = record[k];
        record[k] = other[k];
        other[k] = mine;
      }
    }
    record[1] = -record[1];
    record[2] = -record[2];
    record[4] = -record[4];
  }
}
DETIP_NATIVE(sub_829345D8, skeletonMirror);

// skeletonGetNumJoints(skel): the joints.
uint16_t skeletonGetNumJoints(const skeleton* skel) {
  return skel->numJoints;
}
DETIP_NATIVE(sub_829346B0, skeletonGetNumJoints);

// skeletonSetNumJoints(skel, count): sets the joints.
// Stage 1 not verified yet.
void skeletonSetNumJoints(skeleton* skel, uint16_t count) {
  skel->numJoints = count;
}
DETIP_NATIVE(sub_829346B8, skeletonSetNumJoints);

// skeletonGetParentIndex(skel, joint): joint's parent.
// Stage 1 not verified yet.
uint16_t skeletonGetParentIndex(const skeleton* skel, uint32_t joint) {
  return skel->jointBuffer[joint].parent;
}
DETIP_NATIVE(sub_829346C0, skeletonGetParentIndex);

// skeletonInitSkeleton(skel, pose): a skeleton for pose, or an empty one without it: no buffers, LOD 0, the origin at
// MTX44_IDENTITY. With a pose, the extra channel count adds the old texanim and custom counts to the pose's blend
// shapes until skeletonSetNumTexanimDrivers and skeletonSetNumCustomChannels recount it. Without one the joint and
// channel counts and the move data are left as they were.
void skeletonInitSkeleton(skeleton* skel, const poseBase* pose) {
  skel->header = pose;
  skel->deltaMatrixBuffer = nullptr;
  skel->origin = maths::Mtx44Identity();
  skel->matrixBuffer = nullptr;
  skel->numExtraChannels = 0;
  skel->parentScaleCompensate = nullptr;
  skel->jointBuffer = nullptr;
  if (pose != nullptr) {
    const uint16_t custom = skel->numCustomChannels;
    const uint16_t texanim = skel->numTexanimDrivers;
    skel->jointBuffer = pose->bindPoseData;
    skel->numJoints = pose->numJoints;
    const uint16_t blend_shapes = pose->numBlendshapes;
    skel->numBlendShapes = blend_shapes;
    skel->numExtraChannels = static_cast<uint16_t>(custom + texanim + blend_shapes);
    skeletonSetNumTexanimDrivers(skel, pose->numTexanimChannels);
    skeletonSetNumCustomChannels(skel, pose->numCustomChannels);
  }
  skel->maskBuffer = nullptr;
  skel->poseBuffer = nullptr;
  skel->blendShapeBuffer = nullptr;
  skel->lod = 0;
  skel->lodTableDataPtr = nullptr;
  skel->lodMask = nullptr;
  skel->jointCallbackFunctions = nullptr;
  skel->skeletonCallbackData = nullptr;
  skel->jointCallbackIndices = nullptr;
}
DETIP_NATIVE(sub_829346D8, skeletonInitSkeleton);

// skeletonGetNumLODJointsAndMask(skel, numJoints, mask): the joints the current LOD draws. Without a LOD table that
// is every joint, with the mask skeletonComputeLODMask fills; with one it is the LOD's joint count (at most every
// joint) and no mask.
void skeletonGetNumLODJointsAndMask(skeleton* skel, uint16_t* numJoints, uint8_t** mask) {
  uint8_t* lod_mask;
  if (skel->lodTableDataPtr == nullptr) {
    skeletonComputeLODMask(skel);
    *numJoints = skel->numJoints;
    lod_mask = skel->lodMask;
  } else {
    const uint16_t lod_joints = skeletonGetLODByJoint(skel);
    const uint16_t joints = skel->numJoints;
    *numJoints = joints;
    if (lod_joints < joints) {
      *numJoints = lod_joints;
    }
    lod_mask = nullptr;
  }
  *mask = lod_mask;
}
DETIP_NATIVE(sub_829347B8, skeletonGetNumLODJointsAndMask);

}  // namespace detip::native::skeleton
