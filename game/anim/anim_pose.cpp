// anim_pose, native: model poses, a header followed by one matrix per joint.

#include <cstring>

#include "game/anim/anim.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_mtx.h"
#include "core/native.h"

namespace detip::native::anim {

namespace {

constexpr uint32_t kMatrixSize = sizeof(ml::mlMtx44);

}  // namespace

// animPoseAllocExtended(numExtendedJoints, numJoints, createMtxBuffer): a new reset pose, with room for its matrices
// when asked for them. A pose without matrices keeps whatever valid word its block held, as in the original.
animPose_s* animPoseAllocExtended(uint32_t numExtendedJoints, uint32_t numJoints, int32_t createMtxBuffer) {
  const uint32_t matrices = createMtxBuffer != 0 ? numJoints * kMatrixSize : 0;
  animPose_s* const pose = static_cast<animPose_s*>(gl::glMemAlloc(matrices + static_cast<uint32_t>(sizeof(animPose_s))));
  pose->numExtendedJoints = static_cast<uint16_t>(numExtendedJoints);
  pose->numJoints = static_cast<uint16_t>(numJoints);
  pose->noMtxBuffer = createMtxBuffer == 0 ? 1 : 0;
  animPoseReset(pose);
  return pose;
}
DETIP_NATIVE(sub_821C3650, animPoseAllocExtended);

// animPoseAllocCopy(pose): a new pose with pose's header and matrices.
animPose_s* animPoseAllocCopy(const animPose_s* pose) {
  const uint32_t size = (static_cast<uint32_t>(pose->numJoints) << 6) + static_cast<uint32_t>(sizeof(animPose_s));
  void* const copy = gl::glMemAlloc(size);
  if (size != 0 && copy != pose) {
    std::memcpy(copy, pose, size);
  }
  return static_cast<animPose_s*>(copy);
}
DETIP_NATIVE(sub_821C36B0, animPoseAllocCopy);

// animPoseReset(pose): a pose with matrices made valid, every matrix the identity.
void animPoseReset(animPose_s* pose) {
  if (pose->noMtxBuffer != 0) {
    return;
  }
  pose->valid = 1;
  ml::mlMtx44* matrix = reinterpret_cast<ml::mlMtx44*>(pose + 1);
  for (int32_t joint = 0; joint < static_cast<int32_t>(pose->numJoints); ++joint) {
    ml::mlMtxIdentity(matrix);
    ++matrix;
  }
}
DETIP_NATIVE(sub_821C3728, animPoseReset);

}  // namespace detip::native::anim
