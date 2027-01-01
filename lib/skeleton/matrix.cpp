// matrix, native: building a skeleton's world matrices from its pose: each joint's local matrix from its record,
// concatenated onto its parent's (or handed to a joint callback), then the blend shape values copied out, and the
// pivots taken off the world matrices. BuildMatricesFromJoints is the scalar builder for masked skeletons; the VMX
// builders (BuildMatricesFromJointsVMX, BuildMatricesFromJointsVMXPostCallback) do the same four floats at a time.
//
// The guest reaches a skeleton's origin through symboltableGetLongNamePtrFromSymbol, which the linker folded with every
// getter of a struct's first word; here it is the field. skeletonSetMatrixBuffer, skeletonSetJointsParentScaleCompensate,
// skeletonSetJointCallbacks and skeletonClearJointCallbacks have no stage 1 decompile of their own yet: they are
// written from the retail disassembly.

#include <bit>
#include <cstdint>
#include <cstring>

#include "lib/skeleton/skeleton.h"

#include "lib/maths/mtx44.h"
#include "lib/skeleton/skeleton_vmx.h"
#include "math/math_bits.h"
#include "ml/ml_mtx.h"
#include "core/native.h"

namespace detip::native::skeleton {

using ml::mlMtx44;
using namespace vmx;

namespace {

// The floats of a pose record: a quaternion, a translation and a scale.
constexpr uint32_t kRecordQuat = 0;
constexpr uint32_t kRecordTranslation = 4;
constexpr uint32_t kRecordScale = 8;

// The build mode bits.
constexpr uint32_t kBuildLocalOnly = 2;   // only the local matrices, nothing concatenated
constexpr uint32_t kBuildKeepPivots = 3;  // either bit skips skeletonSubtractPivots

// The cache line XMemSet128 clears.
constexpr uintptr_t kCacheLine = 128;

// One axis of ParentScaleCompensate: the column scaled by 1 / scale, unless scale is 1 or 0.
void CompensateAxis(float one, float zero, float scale, float& m0, float& m1, float& m2) {
  if (scale == one || scale == zero) {
    return;
  }
  const float inverse = one / scale;
  const float a = m0;
  const float b = m1;
  const float c = m2;
  m0 = a * inverse;
  m1 = b * inverse;
  m2 = c * inverse;
}

// A 4x4 matrix as four row vectors.
struct Rows {
  Vec row[4];
};

Rows LoadRows(const mlMtx44* m) {
  Rows rows;
  for (int i = 0; i < 4; ++i) {
    rows.row[i] = Load(m->m[i]);
  }
  return rows;
}

void StoreRows(mlMtx44* m, const Rows& rows) {
  for (int i = 0; i < 4; ++i) {
    Store(m->m[i], rows.row[i]);
  }
}

// What the VMX builders keep in registers for the whole loop.
struct VmxConstants {
  Vec unpacked;  // vupkd3d128 type 4 of zero as the generated code makes it: (3, 3, 0, 1); its 0 and 1 build the rest
  Vec selectW;   // element 3 set (0x82B94BC0, and the same 16 bytes again at 0x82B94BD0 for the callback builder)
  Rows origin;   // the skeleton's origin matrix as it was when the build began: a root joint's parent
};

VmxConstants LoadVmxConstants(const mlMtx44* origin) {
  VmxConstants c;
  c.unpacked = {{std::bit_cast<float>(0x40400000u), std::bit_cast<float>(0x40400000u), 0.0f, 1.0f}};
  c.selectW = {{0.0f, 0.0f, 0.0f, std::bit_cast<float>(0xFFFFFFFFu)}};
  c.origin = LoadRows(origin);
  return c;
}

// lvlx and lvrx together: the 16 bytes at the joint, its bind position and the first float of its world position.
Vec BindVector(const skeletonJoint* joint) {
  return {{joint->position[0], joint->position[1], joint->position[2], joint->worldPosition[0]}};
}

// The local matrix of a joint outside the current LOD: no rotation, the bind position with w = 1.
Rows BindPoseRows(const Vec& bind, const VmxConstants& c) {
  Rows m;
  m.row[0] = PermuteWords<0x15>(c.unpacked);  // vpermwi 234: (1, 0, 0, 0)
  m.row[1] = PermuteWords<0x45>(c.unpacked);  // vpermwi 186: (0, 1, 0, 0)
  m.row[2] = PermuteWords<0x51>(c.unpacked);  // vpermwi 174: (0, 0, 1, 0)
  m.row[3] = Select(bind, c.unpacked, c.selectW);
  return m;
}

// The local matrix of a joint in the current LOD: the rotation of its quaternion (x, y, z, w) with each row scaled by
// its scale splat, and the translation row position with w = 1. The rotation rows are
// (1 - 2yy - 2zz, 2xy + 2wz, 2xz - 2wy, 0), (2xy - 2wz, 1 - 2xx - 2zz, 2yz + 2wx, 0) and
// (2xz + 2wy, 2yz - 2wx, 1 - 2xx - 2yy, 0), built from doubled products and shuffled together as the original does.
// The lane comments give elements 0 to 3.
Rows PoseRows(const Vec& quat, const Vec& position, const Vec& scale_x, const Vec& scale_y, const Vec& scale_z, const VmxConstants& c) {
  const Vec doubled = Add(quat, quat);                 // (2x, 2y, 2z, 2w)
  const Vec w = PermuteWords<0x00>(quat);              // vspltw 3
  const Vec xxyw = PermuteWords<0xF8>(quat);           // vpermwi 7: (x, x, y, w)
  const Vec translation = Select(position, c.unpacked, c.selectW);
  const Vec ones = PermuteWords<0x01>(c.unpacked);     // vpermwi 254: (1, 1, 1, 0)
  const Vec squares = Mul(quat, doubled);              // (2xx, 2yy, 2zz, 2ww)
  const Vec zyzw2 = PermuteWords<0x64>(doubled);       // vpermwi 155: (2z, 2y, 2z, 2w)
  const Vec yzxw2 = PermuteWords<0x9C>(doubled);       // vpermwi 99: (2y, 2z, 2x, 2w)
  const Vec products = Mul(xxyw, zyzw2);               // (2xz, 2xy, 2yz, 2ww)
  const Vec w_products = Mul(w, yzxw2);                // (2wy, 2wz, 2wx, 2ww)
  const Vec squares_a = PermuteWords<0xBF>(squares);   // vpermwi 64: (2yy, 2xx, 2xx, 2xx)
  const Vec squares_b = PermuteWords<0x5B>(squares);   // vpermwi 164: (2zz, 2zz, 2yy, 2xx)
  const Vec partial = Sub(ones, squares_a);
  const Vec sums = Add(products, w_products);          // (2xz + 2wy, 2xy + 2wz, 2yz + 2wx, 4ww)
  const Vec differences = Sub(products, w_products);   // (2xz - 2wy, 2xy - 2wz, 2yz - 2wx, 0)
  const Vec diagonal = Sub(partial, squares_b);        // (1 - 2yy - 2zz, 1 - 2xx - 2zz, 1 - 2xx - 2yy, -4xx)
  const Vec mixed = RotateInsert<6, 57>(PermuteWords<0xBD>(sums), differences);   // vpermwi 66, vrlimi 6,3
  const Vec row2_base = PermuteWords<0x77>(ShiftPairLeft8(differences, sums));    // vsldoi 8, vpermwi 136
  const Vec diagonal_w0 = RotateInsert<1, 57>(diagonal, c.unpacked);              // vrlimi 1,3: w = 0
  const Vec row0 = RotateInsert<6, 57>(diagonal_w0, mixed);                       // vrlimi 6,3
  const Vec row1 = MergeLow(mixed, PermuteWords<0xF8>(diagonal_w0));              // vpermwi 7, vmrglw
  const Vec row2 = RotateInsert<3, 228>(row2_base, diagonal_w0);                  // vrlimi 3,0
  Rows m;
  m.row[0] = Mul(row0, scale_x);
  m.row[1] = Mul(row1, scale_y);
  m.row[2] = Mul(row2, scale_z);
  m.row[3] = translation;
  return m;
}

// A world matrix: the local rows times the parent matrix, each element the four lane dot product of a local row with
// a column of the parent (the parent transposed by word merges), the four products of a row merged back into one.
Rows ConcatRows(const Rows& local, const Rows& parent) {
  const Vec high02 = MergeHigh(parent.row[0], parent.row[2]);
  const Vec high13 = MergeHigh(parent.row[1], parent.row[3]);
  const Vec low02 = MergeLow(parent.row[0], parent.row[2]);
  const Vec low13 = MergeLow(parent.row[1], parent.row[3]);
  const Vec columns[4] = {MergeHigh(high02, high13), MergeLow(high02, high13), MergeHigh(low02, low13), MergeLow(low02, low13)};
  Rows world;
  for (int i = 0; i < 4; ++i) {
    const Vec c0 = Dot4(local.row[i], columns[0]);
    const Vec c1 = Dot4(local.row[i], columns[1]);
    const Vec c2 = Dot4(local.row[i], columns[2]);
    const Vec c3 = Dot4(local.row[i], columns[3]);
    world.row[i] = MergeHigh(MergeHigh(c0, c2), MergeHigh(c1, c3));
  }
  return world;
}

// XMemSet128 on the matrix buffer before a VMX build: its whole 128 byte lines cleared, when there is at least one.
// Which lines those are depends on where the buffer sits, as in the guest.
void ClearMatrixLines(mlMtx44* matrices, uint32_t joints) {
  const uintptr_t start = reinterpret_cast<uintptr_t>(matrices);
  const uintptr_t first_line = (start + kCacheLine - 1) & ~(kCacheLine - 1);
  const uint32_t bytes = (joints << 6) - static_cast<uint32_t>(first_line - start);
  if (static_cast<int32_t>(bytes) < static_cast<int32_t>(kCacheLine)) {
    return;
  }
  std::memset(reinterpret_cast<void*>(first_line), 0, bytes & ~static_cast<uint32_t>(kCacheLine - 1));
}

// The local matrix of a joint in the current LOD, from its pose record and bind position. Where the joint's
// parentScaleCompensate bit is set and its parent is in the LOD too, the scale splats are first divided by the
// parent's scale (its w taken from the unpacked constant, 1).
Rows PoseLocalRows(const skeleton* skel, uint32_t index, const skeletonJoint* joint, const float* pose, const Vec& bind, const VmxConstants& c) {
  const uint8_t* compensate = skel->parentScaleCompensate;
  const Vec scale = Load(pose + kRecordScale);
  const Vec quat = Load(pose + kRecordQuat);
  const Vec translation = Load(pose + kRecordTranslation);
  Vec scale_x = PermuteWords<0xFF>(scale);  // vspltw 0
  Vec scale_y = PermuteWords<0xAA>(scale);  // vspltw 1
  Vec scale_z = PermuteWords<0x55>(scale);  // vspltw 2
  if (compensate != nullptr && math::mathBitTest(compensate, index) != 0) {
    const uint16_t parent = joint->parent;
    if (parent != kNoParent && skeletonJointInCurrentLOD(skel, parent) != 0) {
      const Vec parent_scale = Load(skel->poseBuffer + static_cast<uint32_t>(parent) * kPoseRecordFloats + kRecordScale);
      const Vec inverse = Reciprocal(Select(parent_scale, c.unpacked, c.selectW));
      scale_x = Mul(scale_x, inverse);
      scale_y = Mul(scale_y, inverse);
      scale_z = Mul(scale_z, inverse);
    }
  }
  return PoseRows(quat, Add(bind, translation), scale_x, scale_y, scale_z, c);
}

// The parent's world matrix as the concatenation reads it: the origin's rows for a root joint, else the parent's
// matrix in the buffer.
Rows ParentRows(const skeleton* skel, const skeletonJoint* joint, const VmxConstants& c) {
  const uint16_t parent = joint->parent;
  if (parent == kNoParent) {
    return c.origin;
  }
  return LoadRows(skel->matrixBuffer + parent);
}

// Whether the next joint callback is this joint's: the callback list's next index, while it has one.
bool HasCallback(const skeletonJointCallbackHandle* callback, const uint16_t* callback_joint, uint32_t index) {
  if (callback == nullptr || callback_joint == nullptr) {
    return false;
  }
  const uint16_t next = *callback_joint;
  return next != 0xFFFF && next == index;
}

}  // namespace

// skeletonSetMatrixBuffer(skel, buffer): the world matrices the builds write, one per joint. The retail linker folded
// it with playbackSetPlayMode and every other setter of a word at +0x10.
// Stage 1 not decompiled yet.
void skeletonSetMatrixBuffer(skeleton* skel, mlMtx44* buffer) {
  skel->matrixBuffer = buffer;
}
DETIP_NATIVE(sub_82A73720, skeletonSetMatrixBuffer);

// skeletonSetJointsParentScaleCompensate(skel, bits): the joints whose local matrices take their parent's scale out,
// one bit each. The retail linker folded it with vkfSetOutputBufferSize (stage 1 decompiles it there, on a
// VKFDecompressor).
void skeletonSetJointsParentScaleCompensate(skeleton* skel, const uint8_t* bits) {
  skel->parentScaleCompensate = bits;
}
DETIP_NATIVE(sub_82A73BF0, skeletonSetJointsParentScaleCompensate);

// skeletonSetJointCallbacks(skel, callbacks, data, jointIndices): the joint callbacks, run for the joints jointIndices
// lists in order (ended by 0xFFFF), each given data. The original first walks jointIndices to its end and drops what
// it finds; that changes nothing and is left out.
// Stage 1 not decompiled yet.
void skeletonSetJointCallbacks(skeleton* skel, const skeletonJointCallbackHandle* callbacks, void* data, const uint16_t* jointIndices) {
  skel->jointCallbackFunctions = callbacks;
  skel->skeletonCallbackData = data;
  skel->jointCallbackIndices = jointIndices;
}
DETIP_NATIVE(sub_829344D0, skeletonSetJointCallbacks);

// skeletonClearJointCallbacks(skel): no joint callbacks.
// Stage 1 not decompiled yet.
void skeletonClearJointCallbacks(skeleton* skel) {
  skel->jointCallbackFunctions = nullptr;
  skel->skeletonCallbackData = nullptr;
  skel->jointCallbackIndices = nullptr;
}
DETIP_NATIVE(sub_82934490, skeletonClearJointCallbacks);

// ParentScaleCompensate(psx, psy, psz, scratchMtx): divides the matrix's first three columns by the parent's scale,
// leaving a column alone whose scale is 1 or 0.
// Stage 1 not verified yet.
void ParentScaleCompensate(float psx, float psy, float psz, mlMtx44* scratchMtx) {
  auto& m = scratchMtx->m;
  CompensateAxis(1.0f, 0.0f, psx, m[0][0], m[1][0], m[2][0]);
  CompensateAxis(1.0f, 0.0f, psy, m[0][1], m[1][1], m[2][1]);
  if (psz == 1.0f || psz == 0.0f) {
    return;
  }
  const float inverse = 1.0f / psz;
  const float a = m[0][2];
  const float b = m[1][2];
  const float c = m[2][2];
  m[0][2] = inverse * a;
  m[1][2] = inverse * b;
  m[2][2] = inverse * c;
}
DETIP_NATIVE(sub_829349B8, ParentScaleCompensate);

// SetBlendShapeValues(skel): copies each blend shape channel of the pose to the float its blendShapeBuffer entry
// points at, where the buffer and the entry are set.
void SetBlendShapeValues(const skeleton* skel) {
  uint32_t count = skeletonGetNumBlendShapes(skel);
  if (count == 0) {
    return;
  }
  const float* values = skel->poseBuffer + static_cast<uint32_t>(skel->numJoints) * kPoseRecordFloats;
  for (uint32_t i = 0; count != 0; --count, ++i) {
    Ptr<float>* buffer = skel->blendShapeBuffer;
    if (buffer == nullptr) {
      continue;
    }
    float* target = buffer[i];
    if (target == nullptr) {
      continue;
    }
    *target = values[i];
  }
}
DETIP_NATIVE(sub_82934A78, SetBlendShapeValues);

// BuildMatricesFromJoints(skel, buildMode): the world matrix of every joint the mask buffer leaves in, in joint order
// (parents first). A joint's local matrix is built from its record and its bind pose position when it is in the
// current LOD, else from its bind pose position alone; it goes in the joint's delta matrix when there are delta
// matrices, else in a scratch matrix. A parent in the LOD with parentScaleCompensate set for the joint has its scale
// divided out of the local matrix. Then, unless buildMode has kBuildLocalOnly, the world matrix is the parent's
// (the skeleton's origin for a root) times the local one, or whatever the next joint callback makes of them when
// that callback is for this joint and the joint is in the LOD. Without either mode bit the pivots are subtracted after.
// Stage 1 not verified yet.
void BuildMatricesFromJoints(skeleton* skel, uint32_t buildMode) {
  mlMtx44 scratch;
  const skeletonJointCallbackHandle* callback = skel->jointCallbackFunctions;
  void* const callback_data = skel->skeletonCallbackData;
  const uint16_t* callback_joint = skel->jointCallbackIndices;
  const float* record = skel->poseBuffer;
  const uint16_t joints = skeletonGetNumJoints(skel);
  uint32_t callbacks_run = 0;
  for (uint32_t index = 0; index < joints; index = (index + 1) & 0xFFFF, record += kPoseRecordFloats) {
    if (skeletonIsJointMasked(skel, index) != 0) {
      continue;
    }
    mlMtx44* world = skel->matrixBuffer + index;
    mlMtx44* local;
    if (skeletonHasDeltaMatrixBuffer(skel) != 0) {
      skeletonGetDeltaMatrixPtr(skel, index, &local);
    } else {
      local = &scratch;
    }
    const uint32_t in_lod = skeletonJointInCurrentLOD(skel, static_cast<uint16_t>(index));
    const bool has_callback = HasCallback(callback, callback_joint, index);
    const skeletonJoint* joint;
    skeletonGetJointPtr(skel, index, &joint);
    const float* bind = joint->position;
    if (in_lod != 0) {
      const float tz = bind[2] + record[kRecordTranslation + 2];
      const float ty = bind[1] + record[kRecordTranslation + 1];
      const float tx = record[kRecordTranslation] + bind[0];
      ml::mlMtxScaleQuatTranslate(local, record[kRecordScale], record[kRecordScale + 1], record[kRecordScale + 2], record[kRecordQuat], record[kRecordQuat + 1], record[kRecordQuat + 2], record[kRecordQuat + 3], tx, ty, tz);
    } else {
      ml::mlMtxTrans(local, bind[0], bind[1], bind[2]);
    }
    const uint32_t parent = skeletonGetParentIndex(skel, index);
    const mlMtx44* parent_world;
    if (parent == kNoParent) {
      parent_world = skel->origin;
    } else {
      const uint32_t parent_in_lod = skeletonJointInCurrentLOD(skel, static_cast<uint16_t>(parent));
      const uint8_t* compensate = skel->parentScaleCompensate;
      if (compensate != nullptr && math::mathBitTest(compensate, index) != 0 && parent_in_lod != 0) {
        const float* parent_record = skel->poseBuffer + parent * kPoseRecordFloats;
        ParentScaleCompensate(parent_record[kRecordScale], parent_record[kRecordScale + 1], parent_record[kRecordScale + 2], local);
      }
      parent_world = skel->matrixBuffer + parent;
    }
    if ((buildMode & kBuildLocalOnly) != 0) {
      continue;
    }
    if (in_lod != 0 && has_callback) {
      (*callback)(parent_world, local, world, callback_data, index, callbacks_run & 0xFFFF);
    } else {
      maths::mtx44Concat(parent_world, local, world);
    }
    if (has_callback) {
      ++callback;
      ++callback_joint;
      ++callbacks_run;
    }
  }
  if ((buildMode & kBuildKeepPivots) == 0) {
    skeletonSubtractPivots(skel);
  }
}
DETIP_NATIVE(sub_82935440, BuildMatricesFromJoints);

// BuildMatricesFromJointsVMX(skel, buildMode): BuildMatricesFromJoints four floats at a time, for a skeleton without
// a mask buffer or joint callbacks. The matrix buffer's whole cache lines are cleared first. Each joint outside the
// mask gets its local matrix (PoseLocalRows in the current LOD, BindPoseRows outside it), stored to its delta matrix
// when there are delta matrices; then, unless buildMode has kBuildLocalOnly, its world matrix is the local one times
// the parent's (the origin as it was at the start for a root). Without either mode bit the pivots are subtracted after.
// The original's dcbt cache prefetches do nothing here and are left out.
void BuildMatricesFromJointsVMX(skeleton* skel, uint32_t buildMode) {
  const VmxConstants c = LoadVmxConstants(skel->origin);
  mlMtx44* world = skel->matrixBuffer;
  const skeletonJoint* joint = skel->jointBuffer;
  const float* pose = skel->poseBuffer;
  ClearMatrixLines(world, skel->numJoints);
  for (uint32_t index = 0; index < skel->numJoints; index = (index + 1) & 0xFFFF, pose += kPoseRecordFloats, ++world, ++joint) {
    if (skeletonIsJointMasked(skel, index) != 0) {
      continue;
    }
    const Vec bind = BindVector(joint);
    const bool in_lod = skeletonJointInCurrentLOD(skel, static_cast<uint16_t>(index)) != 0;
    const Rows local = in_lod ? PoseLocalRows(skel, index, joint, pose, bind, c) : BindPoseRows(bind, c);
    if (skeletonHasDeltaMatrixBuffer(skel) != 0) {
      mlMtx44* delta;
      skeletonGetDeltaMatrixPtr(skel, index, &delta);
      StoreRows(delta, local);
    }
    if ((buildMode & kBuildLocalOnly) != 0) {
      continue;
    }
    const Rows parent = ParentRows(skel, joint, c);
    StoreRows(world, ConcatRows(local, parent));
  }
  if ((buildMode & kBuildKeepPivots) == 0) {
    skeletonSubtractPivots(skel);
  }
}
DETIP_NATIVE(sub_82934BA0, BuildMatricesFromJointsVMX);

// BuildMatricesFromJointsVMXPostCallback(skel, buildMode): BuildMatricesFromJointsVMX for a skeleton with joint
// callbacks. The local matrix is built in a local the callback can reach. A joint in the current LOD whose turn it is
// in the callback list (the next index of jointCallbackIndices) has the next callback make its world matrix from the
// parent's (the origin for a root) and the local one; any other joint is concatenated as in the plain builder, the
// result also written back over the local matrix. The delta matrix is a copy of the local one, which the original
// makes by way of a second copy in its frame.
void BuildMatricesFromJointsVMXPostCallback(skeleton* skel, uint32_t buildMode) {
  const skeletonJointCallbackHandle* callback = skel->jointCallbackFunctions;
  void* const callback_data = skel->skeletonCallbackData;
  const uint16_t* callback_joint = skel->jointCallbackIndices;
  const mlMtx44* origin = skel->origin;
  const VmxConstants c = LoadVmxConstants(origin);
  mlMtx44* world = skel->matrixBuffer;
  const skeletonJoint* joint = skel->jointBuffer;
  const float* pose = skel->poseBuffer;
  ClearMatrixLines(world, skel->numJoints);
  alignas(16) mlMtx44 local_matrix;
  uint32_t callbacks_run = 0;
  for (uint32_t index = 0; index < skel->numJoints; index = (index + 1) & 0xFFFF, pose += kPoseRecordFloats, ++world, ++joint) {
    if (skeletonIsJointMasked(skel, index) != 0) {
      continue;
    }
    const Vec bind = BindVector(joint);
    const bool in_lod = skeletonJointInCurrentLOD(skel, static_cast<uint16_t>(index)) != 0;
    StoreRows(&local_matrix, in_lod ? PoseLocalRows(skel, index, joint, pose, bind, c) : BindPoseRows(bind, c));
    if (skeletonHasDeltaMatrixBuffer(skel) != 0) {
      mlMtx44* delta;
      skeletonGetDeltaMatrixPtr(skel, index, &delta);
      *delta = local_matrix;
    }
    if ((buildMode & kBuildLocalOnly) != 0) {
      continue;
    }
    const bool has_callback = HasCallback(callback, callback_joint, index);
    if (in_lod && has_callback) {
      const uint16_t parent = joint->parent;
      const mlMtx44* parent_world = parent == kNoParent ? origin : skel->matrixBuffer + parent;
      (*callback)(parent_world, &local_matrix, world, callback_data, index, callbacks_run & 0xFFFF);
    } else {
      const Rows parent = ParentRows(skel, joint, c);
      const Rows result = ConcatRows(LoadRows(&local_matrix), parent);
      StoreRows(&local_matrix, result);
      StoreRows(world, result);
    }
    if (has_callback) {
      ++callback;
      ++callback_joint;
      ++callbacks_run;
    }
  }
  if ((buildMode & kBuildKeepPivots) == 0) {
    skeletonSubtractPivots(skel);
  }
}
DETIP_NATIVE(sub_82934F28, BuildMatricesFromJointsVMXPostCallback);

// skeletonBuildMatrices(skel): the world matrices, by BuildMatricesFromJoints when there is a mask buffer, else by
// the VMX builders (with joint callbacks or without), each with build mode 0, then the blend shape values.
void skeletonBuildMatrices(skeleton* skel) {
  if (skel->maskBuffer != nullptr) {
    BuildMatricesFromJoints(skel, 0);
  } else if (skel->jointCallbackFunctions != nullptr) {
    BuildMatricesFromJointsVMXPostCallback(skel, 0);
  } else {
    BuildMatricesFromJointsVMX(skel, 0);
  }
  SetBlendShapeValues(skel);
}
DETIP_NATIVE(sub_82935698, skeletonBuildMatrices);

// skeletonSubtractPivots(skel): each joint's world position (its pivot) turned by its world matrix's rotation and
// taken off the matrix's translation, so the matrix turns about the pivot. Each dot product is the original's vmsum3fp
// as the generated code does it (dpps over three lanes): +0 plus the z product, added to the y product plus the x
// product.
void skeletonSubtractPivots(const skeleton* skel) {
  mlMtx44* matrix = skel->matrixBuffer;
  const skeletonJoint* joint = skel->jointBuffer;
  for (uint32_t i = 0; i < skel->numJoints; ++i, ++matrix, ++joint) {
    const float* p = joint->worldPosition;
    float (&m)[4][4] = matrix->m;
    const float dx = (0.0f + m[2][0] * p[2]) + (m[1][0] * p[1] + m[0][0] * p[0]);
    const float dz = (0.0f + m[2][2] * p[2]) + (m[1][2] * p[1] + m[0][2] * p[0]);
    const float dy = (0.0f + m[2][1] * p[2]) + (m[1][1] * p[1] + m[0][1] * p[0]);
    m[3][0] -= dx;
    m[3][1] -= dy;
    m[3][2] -= dz;
    m[3][3] -= 0.0f;
  }
}
DETIP_NATIVE(sub_82934AF8, skeletonSubtractPivots);

}  // namespace detip::native::skeleton
