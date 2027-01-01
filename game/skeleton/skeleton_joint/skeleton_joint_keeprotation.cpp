// skeleton_joint_keeprotation, native: joints that keep their rotation: the animation's rotation of the joint, turned by
// the kept rotation, replaces it.

#include "game/skeleton/skeleton.h"
#include "lib/anim/anim.h"
#include "lib/skeleton/skeleton.h"
#include "math/math_quat.h"
#include "math/math_vec.h"
#include "core/native.h"

namespace detip::native::skeleton {

// skeletonJointKeepRotationUpdate(build, ctrl): for each keep rotation joint, the animation's joint rotation (from the
// controller's skeleton) multiplied by the kept rotation and normalised, stored back and kept as the last one. When the
// animation was reset, the kept rotation restarts from the last one.
void skeletonJointKeepRotationUpdate(skeletonBuild_s* build, anim::animCtrl_s* ctrl) {
  if (build->keepRotation.top == build->keepRotation.base) {
    return;
  }
  const skeletonInst_s* inst = build->skeleton;
  const skeletonJointRef_s* first = reinterpret_cast<const skeletonJointRef_s*>(inst->jointList.base.get());
  const skeletonJointRef_s* last = reinterpret_cast<const skeletonJointRef_s*>(inst->jointList.top.get());
  for (const skeletonJointRef_s* entry = first; entry < last; ++entry) {
    if (static_cast<int32_t>(entry->type) != static_cast<int32_t>(kSkeletonJointKeepRotation)) {
      continue;
    }
    const skeletonJointCommon_s* joint = entry->joint;
    skeletonBuildKeepRotation_s* keep = reinterpret_cast<skeletonBuildKeepRotation_s*>(build->keepRotation.base + build->keepRotation.blockSize * joint->jointUID);
    if (build->resetAnimation != 0) {
      keep->applyQuat = keep->lastQuat;
    }
    skeleton* skel;
    float* record;
    anim::animGetSkeleton(&ctrl->state.header, &skel);
    skeletonGetJointRecordQuat(skel, static_cast<uint16_t>(joint->jointId & 0xFFFF), &record);
    const ml::mlQuat quat = {record[0], record[1], record[2], record[3]};
    ml::mlQuat result;
    math::mathQuatMul(&keep->applyQuat, &quat, &result);
    math::mathQuatNormalize(&result, &result);
    record[0] = result.x;
    record[1] = result.y;
    record[2] = result.z;
    record[3] = result.w;
    keep->lastQuat = result;
  }
}
DETIP_NATIVE(sub_822843D8, skeletonJointKeepRotationUpdate);

}  // namespace detip::native::skeleton
