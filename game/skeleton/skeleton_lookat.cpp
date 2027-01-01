// skeleton_lookat, native: joints that turn to look at a target, within the yaw limits and distance of their skeleton.
//
// Not native: skeletonLookAtUpdate (it reads the avatar's world matrix at avatarInst_s +0x2D0, which waits for the
// avatar's native layout).

#include <bit>

#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "game/skeleton/skeleton.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rot.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::skeleton {

namespace {

namespace fpu = ml::fpu;

constexpr double kTurnsToRad = std::bit_cast<double>(0x401921FB60000000ull);  // 0x821612B0, 2 pi from a float

// A turn count wrapped to radians either way of 0 (fctid rounds to the nearest turn).
float WrapTurns(float turns) {
  const float whole = static_cast<float>(fpu::ConvertToInt64(turns));
  return static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTurnsToRad);
}

}  // namespace

// skeletonLookAtIsInRange(inst, lookAt, from, yaw, target): 1 when target is within the look at's distance of from and
// its yaw (relative to yaw, turned half way round for an inverted look at) inside the yaw limits.
uint32_t skeletonLookAtIsInRange(const skeletonInst_s* inst, uint32_t lookAt, const ml::mlVec* from, float yaw, const ml::mlVec* target) {
  const ml::mlVec dir = *target - *from;
  float dirYaw;
  ml::mlVecGetYaw(&dir, &dirYaw);
  const skeletonLookAt_s& limits = inst->lookAt[lookAt];
  if (limits.invertLookAt != 0) {
    yaw = WrapTurns((yaw - ml::kPi) * ml::kInverseTwoPi);
  }
  const float distanceSqr = LengthSq(dir);
  const float angle = WrapTurns((dirYaw - yaw) * ml::kInverseTwoPi);
  if (!(distanceSqr < limits.maxDistanceSqr) || angle < limits.yawLimitMin) {
    return 0;
  }
  return angle < limits.yawLimitMax ? 1 : 0;
}
DETIP_NATIVE(sub_82285430, skeletonLookAtIsInRange);

// skeletonLookAtGetJointRot(build, effects, baseRot, jointPos, rot): for the first enabled valid look at, the rotation
// from jointPos to its local target (no roll) less baseRot, wrapped. Returns 0 without one.
uint32_t skeletonLookAtGetJointRot(const skeletonBuild_s* build, uint32_t effects, const ml::mlRot_s* baseRot, const ml::mlVec* jointPos, ml::mlRot_s* rot) {
  for (uint32_t i = 0; i < 4; ++i) {
    const skeletonLookAtBuild_s& lookAt = build->lookAt[i];
    if ((effects & (1u << i)) == 0 || lookAt.isValid == 0) {
      continue;
    }
    const ml::mlVec dir = lookAt.lookAtPosLocal - *jointPos;
    ml::mlVecGetPitchYaw(&dir, &rot->p, &rot->y);
    rot->r = 0.0f;
    ml::mlRotSubWrapped(rot, rot, baseRot);
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82285568, skeletonLookAtGetJointRot);

// skeletonLookAtBuild_Serialise(stream, lookAt): the target, its local position and whether it is valid. Returns 1.
int32_t skeletonLookAtBuild_Serialise(serialise::serialiseStream_s* stream, skeletonLookAtBuild_s* lookAt) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(skeletonLookAtBuild_s));
  RWStructure(stream, &lookAt->lookAtPos, "lookAtPos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &lookAt->lookAtPosLocal, "lookAtPosLocal", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &lookAt->isValid, "isValid");
  return 1;
}
DETIP_NATIVE(sub_82285648, skeletonLookAtBuild_Serialise);

// skeletonLookAt_Serialise(stream, lookAt): the limits and flags. Returns 1.
int32_t skeletonLookAt_Serialise(serialise::serialiseStream_s* stream, skeletonLookAt_s* lookAt) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(skeletonLookAt_s));
  RWFloat(stream, &lookAt->yawLimitMin, "yawLimitMin");
  RWFloat(stream, &lookAt->yawLimitMax, "yawLimitMax");
  RWFloat(stream, &lookAt->maxDistanceSqr, "maxDistanceSqr");
  RWBool(stream, &lookAt->exists, "exists");
  RWBool(stream, &lookAt->invertLookAt, "invertLookAt");
  return 1;
}
DETIP_NATIVE(sub_822857C0, skeletonLookAt_Serialise);

}  // namespace detip::native::skeleton
