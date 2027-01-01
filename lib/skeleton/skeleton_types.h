#pragma once

// skeleton, native (stage 2): the structures of stage 1 lib/skeleton/skeleton_types.h on host data: a pose's
// joints, the bind pose asset, the move data records and the skeleton an animation drives.
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr (native_ptr.h)
// and the joint callbacks Fn handles, so in 32 bit pointer mode the sizes and offsets are the guest's (checked below).
// The VMX builders and blends load matrices and pose records sixteen bytes at a time, so matrix buffers and pose
// buffers are 16 byte aligned, as the guest's are.

#include <cstdint>

#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::symboltable {

struct symboltable;  // one of an asset's symbol tables (stage 1 lib/symboltable/symboltable_types.h)

}  // namespace detip::native::symboltable

namespace detip::native::skeleton {

// skeletonJoint: one joint of a bind pose. Holds no pointers, so it keeps the guest's 0x34 byte stride.
struct skeletonJoint {
  float position[3];       // the bind position, relative to the parent
  float worldPosition[3];  // the pivot skeletonSubtractPivots takes off the world matrix
  float orientation[4];
  uint16_t parent;         // 0xFFFF for a root
  uint16_t child;
  uint16_t sibling;
  uint16_t no;
  uint16_t mirror;         // the joint this one mirrors onto, 0xFFFF none, 0xEEEE itself
  uint8_t lod;             // the coarsest LOD level the joint is in
  uint8_t unknown_33[1];
};
static_assert(sizeof(skeletonJoint) == 0x34);

// What skeletonJoint.mirror holds besides a joint index.
inline constexpr uint16_t kMirrorNone = 0xFFFF;
inline constexpr uint16_t kMirrorSelf = 0xEEEE;

// The parent of a root joint.
inline constexpr uint16_t kNoParent = 0xFFFF;

// poseBase: a bind pose asset.
struct poseBase {
  char identifier[10];
  char version[14];
  char terminator;
  uint8_t unknown_19[1];
  uint16_t numJoints;
  uint16_t numBlendshapes;
  uint16_t numTexanimChannels;
  uint16_t numCustomChannels;
  uint8_t unknown_22[2];
  Ptr<symboltable::symboltable> symbols[4];
  Ptr<const skeletonJoint> bindPoseData;  // [numJoints]
};

// skeletonMoveData: the root motion of one frame. The blends treat the floats from rx to sz as channels 0 to 8:
// rotation, translation, scale. Holds no pointers, so it keeps the guest's layout.
struct skeletonMoveData {
  float rx, ry, rz;  // the rotation (a quaternion's x, y, z when quat is set)
  float x, y, z;     // the translation
  float sx, sy, sz;  // the scale
  float rw;          // the quaternion's w
  uint8_t quat;      // the rotation is a quaternion
  uint8_t unknown_29[1];
  uint16_t mask;     // the channels the move data drives
};
static_assert(sizeof(skeletonMoveData) == 0x2C);

// A joint callback: makes the joint's world matrix from its parent's (the skeleton's origin for a root) and its local
// matrix, in place of the plain concatenation: (parent, local, world, skeletonCallbackData, joint, the callbacks run
// before it this build).
using skeletonJointCallback = void (*)(const ml::mlMtx44* parent, ml::mlMtx44* local, ml::mlMtx44* world, void* data, uint32_t joint, uint32_t index);

// What a skeleton's callback list holds: one 4 byte handle per callback in 32 bit pointer mode, as the guest's list
// holds 4 byte function addresses (native_ptr.h, Fn).
using skeletonJointCallbackHandle = Fn<skeletonJointCallback>;

// The floats of one joint's record in the pose buffer: a rotation quaternion, a translation and a scale, four each.
inline constexpr uint32_t kPoseRecordFloats = 12;

// skeleton: the runtime state an animation poses (skeletonInitSkeleton writes every field).
struct skeleton {
  Ptr<const ml::mlMtx44> origin;                                // the parent of the root joints, MTX44_IDENTITY after init
  Ptr<const poseBase> header;
  Ptr<const skeletonJoint> jointBuffer;
  Ptr<const uint8_t> parentScaleCompensate;                     // one bit per joint
  Ptr<ml::mlMtx44> matrixBuffer;                                // the world matrices, one per joint
  Ptr<ml::mlMtx44> deltaMatrixBuffer;                           // the local matrices, one per joint, or null
  Ptr<const uint8_t> maskBuffer;                                // one per joint, nonzero leaves the joint out
  Ptr<const skeletonJointCallbackHandle> jointCallbackFunctions;  // one per entry of jointCallbackIndices
  Ptr<void> skeletonCallbackData;
  Ptr<const uint16_t> jointCallbackIndices;                     // the joint of each callback, ended by 0xFFFF
  uint16_t lod;
  uint16_t numBlendShapes;
  uint16_t numTexanimDrivers;
  uint16_t numCustomChannels;
  uint16_t numExtraChannels;                                    // the three above added up
  uint16_t numJoints;
  skeletonMoveData relativeMoveBuffer;
  skeletonMoveData absoluteMoveBuffer;
  Ptr<float> poseBuffer;                                        // 12 per joint, then the extra channels, then the animated bits
  Ptr<Ptr<float>> blendShapeBuffer;                             // where each blend shape value goes, or null
  Ptr<uint8_t> lodMask;                                         // one per joint
  Ptr<const uint16_t> lodTableDataPtr;                          // the joint count of each LOD level
};

// ExtraChannelBlendData: where one kind of extra channel sits in two skeletons being blended and their result
// (SetExtraChannelBlendData fills it).
struct ExtraChannelBlendData {
  uint32_t type;       // 0 blend shapes, 1 custom channels, 2 texanim drivers
  Ptr<float> data[3];  // the first channel of the kind in skel1, skel2 and the result
  uint32_t count[3];   // the channels of the kind in each
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 lib/skeleton/skeleton_types.h).
static_assert(sizeof(poseBase) == 0x38 && sizeof(skeleton) == 0x9C && sizeof(ExtraChannelBlendData) == 0x1C);
#endif

// The extra channel kinds of ExtraChannelBlendData.type.
inline constexpr uint32_t kChannelsBlendShape = 0;
inline constexpr uint32_t kChannelsCustom = 1;
inline constexpr uint32_t kChannelsTexanim = 2;
inline constexpr uint32_t kChannelKinds = 3;

}  // namespace detip::native::skeleton
