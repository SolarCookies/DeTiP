// ml_mtx_basis, native: basis matrices, a rotation and scale with a translation, built and taken apart.

#include "game/ml/ml_mtx/ml_mtx_basis.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"
#include "ml/ml_matstack.h"

#include <cstring>

#include "ml/ml_mtx_b1.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

// basis copied into copy (mlMtxCopy, inlined: no copy onto itself) and rescaled to unit axes.
void CopyUnitBasis(mlMtx44* copy, const mlMtx44* basis) {
  *copy = *basis;
  mlMtxBasisMeRescale(copy);
}

}  // namespace

// mlMtxBasisMulVecRotOnly(basis, in, out): in rotated by basis with its axes rescaled to unit length, no translation.
// out may be in.
void mlMtxBasisMulVecRotOnly(const mlMtx44* basis, const mlVec* in, mlVec* out) {
  mlMtx44 unit;
  CopyUnitBasis(&unit, basis);
  *out = TransformVector(*in, unit);
}
DETIP_NATIVE(sub_822466C8, mlMtxBasisMulVecRotOnly);

// mlMtxBasisGetRot(basis, rot): the pitch, yaw and roll of basis with its axes rescaled to unit length. Placed in
// ml_mtx_stack by its link neighbour; the beta has it as the last function before the stack's.
void mlMtxBasisGetRot(const mlMtx44* basis, mlRot_s* rot) {
  mlMtx44 unit;
  CopyUnitBasis(&unit, basis);
  mlMtxGetYPR(&unit, rot);
}
DETIP_NATIVE(sub_82246A78, mlMtxBasisGetRot);

// mlMtxBasisConstruct(out, position, rotation, quat, scale): the basis of a position, rotation and scale, built on the
// calling thread's matrix stack from the identity (the quaternion is not read).
void mlMtxBasisConstruct(mlMtx44* out, const mlVec* position, const mlRot_s* rotation, [[maybe_unused]] const mlQuat* quat, const mlVec* scale) {
  mlMtxStack_s* stack = mlMtxStackGetThread();
  mlMtx44* const first = stack->mtx;
  stack->top = first;
  *first = mlMtx44{};
  for (int i = 0; i < 4; ++i) {
    first->m[i][i] = 1.0f;
  }
  matStackPosRotScale(position, rotation, 0, scale);
  mlMtxStackGet(out);
}
DETIP_NATIVE(sub_82246580, mlMtxBasisConstruct);

}  // namespace detip::native::ml
