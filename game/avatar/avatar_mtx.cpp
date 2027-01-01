// avatar_mtx, native: an avatar's matrices: its basis from position, rotation and scale (times its attach basis when
// attached) and the inverse, rebuilt when invalidated.

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "ml/ml_mtx_b1.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

// avatarMtxBuild(inst): the matrices rebuilt: always for an attached avatar (its own basis times the attach basis),
// otherwise only when invalidated; the volumes are updated either way.
void avatarMtxBuild(avatarInst_s* inst) {
  if (inst->_attach != nullptr) {
    mlMtx44 own;
    avatarMtx_meConstructBasisMatrices(inst, &own, nullptr, nullptr);
    avatarAttachBuildBasisMtx(inst);
    mlMtx44* basis = &inst->_mtx.basis;
    d3dx::D3DXMatrixMultiply(basis, &own, &inst->_attach->basis);
    d3dx::D3DXMatrixInverse(&inst->_mtx.invBasis, nullptr, basis);
    inst->_mtx.isValid = 1;
  } else if (inst->_mtx.isValid == 0) {
    avatarMtx_meConstructBasisMatrices(inst, &inst->_mtx.basis, &inst->_mtx.invBasis, nullptr);
    inst->_mtx.isValid = 1;
  }
  avatarVolumeUpdate(inst);
}
DETIP_NATIVE(sub_821EA3D8, avatarMtxBuild);

// avatarMtx_meConstructBasisMatrices(inst, mtx, inverse, pos): mtx (and inverse, when given) from the avatar's
// position, or pos plus its pivot, its rotation and its scale times its model's. The tick they were built on is kept.
void avatarMtx_meConstructBasisMatrices(avatarInst_s* inst, mlMtx44* mtx, mlMtx44* inverse, const mlVec* pos) {
  mlVec trans;
  if (pos != nullptr) {
    trans = *pos + inst->pivot;
  } else {
    trans = inst->position;
  }
  mlVec scale{inst->_model.scale.x * inst->scale.x, inst->_model.scale.y * inst->scale.y, inst->_model.scale.z * inst->scale.z};
  mlRot_s rot = inst->rotation;
  ml::mlMtxFromTransRotScale(mtx, inverse, &trans, &rot, &scale);
  app::appScene_s* scene = inst->scene;
  inst->_mtx.lastTickBuilt = scene != nullptr ? app::appSceneGetTick(scene) : 0u;
}
DETIP_NATIVE(sub_821EA478, avatarMtx_meConstructBasisMatrices);

}  // namespace detip::native::avatar
