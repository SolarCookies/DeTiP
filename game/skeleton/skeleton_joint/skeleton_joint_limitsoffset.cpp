// skeleton_joint_limitsoffset, native: joints whose rotation is limited in pitch and yaw, about an offset frame.

#include <algorithm>
#include <cmath>

#include "game/ml/ml_angle.h"
#include "game/ml/ml_mtx/ml_mtx_basis.h"
#include "game/skeleton/skeleton.h"
#include "game/skeleton/skeleton_pending.h"
#include "ml/ml_constants.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rot.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"

namespace detip::native::skeleton {

namespace {

constexpr uint32_t kNoJoint = 255;

// The limits in radians from an entry's degrees (the minimums negated). Both entry kinds name them alike.
template <typename Asset>
void SetLimits(skeletonJointLimitsOffset_s* joint, const Asset* asset) {
  joint->yawMin = -(asset->yawLimitMin * ml::kDegreesToRadians);
  joint->yawMax = asset->yawLimitMax * ml::kDegreesToRadians;
  joint->pitchMin = -(asset->pitchLimitMin * ml::kDegreesToRadians);
  joint->pitchMax = asset->pitchLimitMax * ml::kDegreesToRadians;
}

// The offset matrix from rot and its inverse.
void SetOffset(skeletonJointLimitsOffset_s* joint, const ml::mlRot_s* rot) {
  ml::mlMtxRotationPYR(&joint->offsetMtx, rot);
  d3dx::D3DXMatrixInverse(&joint->invOffsetMtx, nullptr, &joint->offsetMtx);
}

// One rotation channel turned by `diff` (its target less `current`): a step of the distance times `gain`, no more than
// `maxSpeed`, times the frame's seconds, no further than the target, then wrapped.
float TurnAngle(float current, float diff, float gain, float maxSpeed, float secs) {
  const float distance = std::fabs(diff);
  const float sign = diff >= 0.0f ? 1.0f : -1.0f;
  const float wanted = distance * gain;
  const float speed = std::min(wanted, maxSpeed);
  const float step = speed * secs;
  const float move = std::min(step, distance);
  return ml::angle::ModPI(current + move * sign);
}

// An angle held within [min, max] (fsel: a NaN takes min, then max).
float ClampAngle(float angle, float min, float max) {
  return std::min(std::max(min, angle), max);
}

// The rows of an mlRot_s as an array, in mlRot_s order.
float& Channel(ml::mlRot_s& rot, uint32_t i) {
  return i == 0 ? rot.p : i == 1 ? rot.y : rot.r;
}

// The rotation a limits offset joint turns to while it is not blending back to the animation, into rot (which starts
// as the animation's rotation): the joint's world position (pos through parent) and the look at effects turn rot
// towards their targets, else the body turn effect towards the body turn's position. baseRot gets offsetFrame's
// rotation.
void LookAtRotation(const skeletonBuild_s* build, uint32_t mask, const ml::mlMtx44* parent, const ml::mlVec& pos, const ml::mlMtx44* offsetFrame, ml::mlRot_s* baseRot, ml::mlRot_s* rot, const ml::mlRot_s& anim) {
  ml::mlVec position = TransformPoint(pos, *parent);
  ml::mlMtxBasisGetRot(offsetFrame, baseRot);
  *rot = anim;
  if ((mask & kSkeletonEffectLookAts) != 0) {
    skeletonLookAtGetJointRot(build, mask, baseRot, &position, rot);
  } else if ((mask & kSkeletonEffectBodyTurn) != 0) {
    position = build->bodyTurn.position - position;
    ml::mlRot_s pitchYaw;
    pitchYaw.r = 0.0f;
    ml::mlVecGetPitchYaw(&position, &pitchYaw.p, &pitchYaw.y);
    ml::mlRotSubWrapped(rot, &pitchYaw, baseRot);
  }
}

// The scale of a matrix: each row's length.
ml::mlVec RowLengths(const ml::mlMtx44& m) {
  return {Length(Row(m, 0)), Length(Row(m, 1)), Length(Row(m, 2))};
}

}  // namespace

// skeletonJointLimitsOffsetInit(joint, asset, data, jointUID): a limits joint with an offset frame (the entry's offset
// in degrees) from a skeleton asset's JointLimitsOffset entry. Returns 0 when the skeleton data has no such joint.
uint32_t skeletonJointLimitsOffsetInit(skeletonJointLimitsOffset_s* joint, const dbSkeletonExtra_JointLimitsOffset_s* asset, const db::dbModel_s* data, uint32_t jointUID) {
  const uint32_t index = skeletonDataJointIndex(data, asset->jointRef) & 0xFF;
  if (index == kNoJoint) {
    return 0;
  }
  joint->common.jointUID = jointUID;
  joint->common.jointId = index;
  joint->common.effectsMask = asset->effectsMask;
  joint->yawLimited = static_cast<uint32_t>(asset->enableYaw);
  joint->pitchLimited = static_cast<uint32_t>(asset->enablePitch);
  SetLimits(joint, asset);
  joint->turnGain = asset->rotAcceleration;
  joint->maxTurnSpeed = asset->rotMaxSpeed;
  const ml::mlRot_s rot = {asset->offset.pitch * ml::kDegreesToRadians, asset->offset.yaw * ml::kDegreesToRadians, asset->offset.roll * ml::kDegreesToRadians};
  SetOffset(joint, &rot);
  return 1;
}
DETIP_NATIVE(sub_82284528, skeletonJointLimitsOffsetInit);

// skeletonJointLimitsOffsetInit2(joint, asset, data, jointUID): a limits joint without an offset (an identity frame)
// from a skeleton asset's JointLimits entry. Returns 0 when the skeleton data has no such joint.
uint32_t skeletonJointLimitsOffsetInit2(skeletonJointLimitsOffset_s* joint, const dbSkeletonExtra_JointLimits_s* asset, const db::dbModel_s* data, uint32_t jointUID) {
  const uint32_t index = skeletonDataJointIndex(data, asset->jointRef) & 0xFF;
  if (index == kNoJoint) {
    return 0;
  }
  joint->common.jointUID = jointUID;
  joint->common.jointId = index;
  joint->common.effectsMask = asset->effectsMask;
  joint->yawLimited = static_cast<uint32_t>(asset->enableYaw);
  const ml::mlRot_s rot = {0.0f, 0.0f, 0.0f};
  joint->pitchLimited = static_cast<uint32_t>(asset->enablePitch);
  SetLimits(joint, asset);
  joint->turnGain = asset->rotAcceleration;
  joint->maxTurnSpeed = asset->rotMaxSpeed;
  SetOffset(joint, &rot);
  return 1;
}
DETIP_NATIVE(sub_82284650, skeletonJointLimitsOffsetInit2);

// skeletonJointLimitsOffsetCallback(parent, mtx, out, build, joint, index): a limits offset joint's frame. The joint's
// kept rotation (its runtime entry's currentRot) turns, in the joint's offset frame, towards the look at or body turn
// target within the joint's pitch and yaw limits, or back towards zero while the joint blends to the animation; mtx is
// rebuilt from the result (eased back to the animation's rotation while blending) with the animation's scale and
// position, and out is mtx times parent. The joint is the index'th entry of the active joint map's user data; the
// original reads guest address 0 for it without that list, which the callback is never reached without.
void skeletonJointLimitsOffsetCallback(const ml::mlMtx44* parent, ml::mlMtx44* mtx, ml::mlMtx44* out, void* data, [[maybe_unused]] uint32_t jointIndex, uint32_t index) {
  skeletonBuild_s* build = static_cast<skeletonBuild_s*>(data);
  const skeletonJointLimitsOffset_s* joint = skeletonJointMapUserData<const skeletonJointLimitsOffset_s>(build->activeJointMap, index);
  const float speedScale = build->rotSpeedScale;
  const float gain = joint->turnGain * speedScale * 2.0f;
  const uint32_t mask = joint->common.effectsMask;
  const float maxSpeed = joint->maxTurnSpeed * speedScale;
  const float secs = build->updateSecs;
  skeletonBuildJoint_s* state = reinterpret_cast<skeletonBuildJoint_s*>(build->jointRuntimeList.base + build->jointRuntimeList.blockSize * joint->common.jointUID);

  ml::mlRot_s rot;
  ml::mlMtxBasisGetRot(mtx, &rot);
  ml::mlRot_s animRot;
  for (uint32_t i = 0; i < 3; ++i) {
    Channel(animRot, i) = ml::angle::ModPI(Channel(rot, i));
  }
  if ((build->resetCurrentRot & mask) != 0) {
    state->currentRot = {};
  }
  ml::mlMtx44 world;
  ml::mlMtx44 offsetFrame;
  d3dx::D3DXMatrixMultiply(&world, mtx, parent);
  d3dx::D3DXMatrixMultiply(&offsetFrame, &joint->offsetMtx, &world);

  const ml::mlVec scale = RowLengths(*mtx);
  const ml::mlVec pos = {mtx->m[3][0], mtx->m[3][1], mtx->m[3][2]};
  ml::mlRot_s result = animRot;

  ml::mlRot_s finalRot = animRot;
  if (mask != 0) {
    const float halfSpeed = maxSpeed * 0.5f;
    ml::mlRot_s limited;
    if ((build->blendToAnim & mask) != 0) {
      // Blending to the animation: the kept rotation turns back towards zero.
      for (uint32_t i = 0; i < 3; ++i) {
        const float current = Channel(state->currentRot, i);
        Channel(limited, i) = TurnAngle(current, -current, gain, halfSpeed, secs);
      }
    } else {
      ml::mlRot_s baseRot;
      LookAtRotation(build, mask, parent, pos, &offsetFrame, &baseRot, &rot, animRot);
      limited = {0.0f, 0.0f, 0.0f};
      if (joint->pitchLimited != 0) {
        const float current = state->currentRot.p;
        limited.p = ClampAngle(TurnAngle(current, rot.p - current, gain, maxSpeed, secs), joint->pitchMin, joint->pitchMax);
      }
      if (joint->yawLimited != 0) {
        const float current = state->currentRot.y;
        limited.y = ClampAngle(TurnAngle(current, rot.y - current, gain, maxSpeed, secs), joint->yawMin, joint->yawMax);
      }
    }
    state->currentRot = limited;

    // The limited rotation in the joint's offset frame, back in mtx's frame: its rotation is the final one.
    ml::mlMtx44 limitedMtx;
    ml::mlMtx44 work;
    ml::mlMtxRotationPYR(&limitedMtx, &limited);
    d3dx::D3DXMatrixMultiply(&work, &limitedMtx, &joint->offsetMtx);
    d3dx::D3DXMatrixMultiply(&work, &joint->invOffsetMtx, &work);
    d3dx::D3DXMatrixMultiply(&work, &work, mtx);
    ml::mlMtxBasisGetRot(&work, &result);
    finalRot = result;
    if ((build->blendToAnim & mask) != 0) {
      // Blending to the animation: the final rotation turns towards the animation's.
      for (uint32_t i = 0; i < 3; ++i) {
        const float current = Channel(finalRot, i);
        Channel(finalRot, i) = TurnAngle(current, Channel(animRot, i) - current, gain, halfSpeed, secs);
      }
    }
  }

  for (uint32_t i = 0; i < 3; ++i) {
    Channel(result, i) = ml::angle::ModPI(Channel(finalRot, i));
  }
  ml::mlMtx44 resultMtx;
  ml::mlMtx44 scaling;
  ml::mlMtxRotationPYR(&resultMtx, &result);
  d3dx::D3DXMatrixScaling(&scaling, scale.x, scale.y, scale.z);
  d3dx::D3DXMatrixMultiply(mtx, &scaling, &resultMtx);
  mtx->m[3][0] = pos.x;
  mtx->m[3][1] = pos.y;
  mtx->m[3][2] = pos.z;
  d3dx::D3DXMatrixMultiply(out, mtx, parent);
}
DETIP_NATIVE(sub_82284768, skeletonJointLimitsOffsetCallback);

}  // namespace detip::native::skeleton
