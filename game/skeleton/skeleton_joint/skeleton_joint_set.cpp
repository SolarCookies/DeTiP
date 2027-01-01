// skeleton_joint_set, native: joints whose rotation is set towards a target: the animated rotation is wrapped into a
// turn and the joint's kept rotation eased towards the joint's target (or moved at a rate towards the animation's),
// then the joint's matrix is rebuilt from the kept rotation with the animation's scale and position.

#include <algorithm>
#include <cmath>

#include "game/ml/ml_angle.h"
#include "game/ml/ml_mtx/ml_mtx_basis.h"
#include "game/skeleton/skeleton.h"
#include "game/skeleton/skeleton_pending.h"
#include "ml/ml_mtx_b2.h"
#include "core/native.h"

namespace detip::native::skeleton {

namespace {

// One rotation channel eased towards its target: a step of the speed (scaled down within half a radian of it), no
// further than the target, then wrapped.
float EaseAngle(float current, float target, float speed) {
  const float diff = target - current;
  const float distance = std::fabs(diff);
  const float sign = diff >= 0.0f ? 1.0f : -1.0f;
  const float doubled = distance * 2.0f;
  const float share = std::min(doubled, 1.0f);
  const float step = share * speed;
  const float move = std::min(step, distance);
  return ml::angle::ModPI(current + move * sign);
}

// The rows of an mlRot_s as an array, in mlRot_s order.
float& Channel(ml::mlRot_s& rot, uint32_t i) {
  return i == 0 ? rot.p : i == 1 ? rot.y : rot.r;
}

}  // namespace

// skeletonJointSetCallback(parent, mtx, out, build, joint, index): a set joint's frame. The animated rotation of mtx is
// wrapped (twice for a joint whose rotation is being reset, which also takes it as its kept rotation); its row lengths
// are its scale. The kept rotation then eases towards the joint's target by the build's update seconds, or moves at a
// rate of 1 towards the animated rotation while the joint blends to the animation. mtx is rebuilt from the kept
// rotation and the scale (keeping its position), and out is mtx times parent.
//
// Stage 1 reads its data (r6) as a structure of its own; its offsets are the build's: activeJointMap (+8),
// resetCurrentRot (+12), updateSecs (+20), blendToAnim (+28) and jointRuntimeList (+156). The joint is the index'th
// entry of the active joint map's user data; the original reads guest address 0 for it without that list, which the
// callback is never reached without.
void skeletonJointSetCallback(const ml::mlMtx44* parent, ml::mlMtx44* mtx, ml::mlMtx44* out, void* data, [[maybe_unused]] uint32_t joint, uint32_t index) {
  skeletonBuild_s* build = static_cast<skeletonBuild_s*>(data);
  const skeletonJointSet_s* unit = skeletonJointMapUserData<const skeletonJointSet_s>(build->activeJointMap, index);
  const float speed = build->updateSecs;
  const uint32_t mask = unit->common.effectsMask;
  skeletonBuildJoint_s* runtime = reinterpret_cast<skeletonBuildJoint_s*>(build->jointRuntimeList.base + build->jointRuntimeList.blockSize * unit->common.jointUID);
  ml::mlRot_s& state = runtime->currentRot;
  ml::mlRot_s rot;
  ml::mlMtxBasisGetRot(mtx, &rot);
  ml::mlRot_s target;
  for (uint32_t i = 0; i < 3; ++i) {
    Channel(target, i) = ml::angle::ModPI(Channel(rot, i));
  }
  if ((build->resetCurrentRot & mask) != 0) {
    for (uint32_t i = 0; i < 3; ++i) {
      Channel(target, i) = ml::angle::ModPI(Channel(target, i));
      Channel(state, i) = Channel(target, i);
    }
  }
  // The scale: each row's length (left squared when it is 0).
  for (uint32_t row = 0; row < 3; ++row) {
    const float y = mtx->m[row][1];
    const float length = mtx->m[row][0] * mtx->m[row][0] + mtx->m[row][2] * mtx->m[row][2] + y * y;
    Channel(rot, row) = length;
    if (!(length == 0.0f)) {
      Channel(rot, row) = std::sqrt(length);
    }
  }
  const float x = mtx->m[3][0];
  const float y = mtx->m[3][1];
  const float z = mtx->m[3][2];
  if ((build->blendToAnim & mask) == 0) {
    const ml::mlRot_s current = state;
    state.p = EaseAngle(current.p, unit->target.p, speed);
    state.y = EaseAngle(current.y, unit->target.y, speed);
    state.r = EaseAngle(current.r, unit->target.r, speed);
  } else {
    for (uint32_t i = 0; i < 3; ++i) {
      Channel(state, i) = ml::mlAngleMoveTowards(Channel(state, i), Channel(target, i), 1.0f, speed);
    }
  }
  ml::mlMtx44 rotation;
  ml::mlMtx44 scaling;
  ml::mlMtxRotationPYR(&rotation, &state);
  d3dx::D3DXMatrixScaling(&scaling, rot.p, rot.y, rot.r);
  d3dx::D3DXMatrixMultiply(mtx, &scaling, &rotation);
  mtx->m[3][0] = x;
  mtx->m[3][1] = y;
  mtx->m[3][2] = z;
  d3dx::D3DXMatrixMultiply(out, mtx, parent);
}
DETIP_NATIVE(sub_82284E60, skeletonJointSetCallback);

}  // namespace detip::native::skeleton
