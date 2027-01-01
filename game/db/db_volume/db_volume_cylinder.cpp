// db_volume_cylinder, native: cylinder volumes of a model, moved to the world with their joint and the model matrix.

#include "game/db/db.h"

#include <cmath>

#include "core/native.h"
#include "game/db/db_support.h"
#include "game/ml/ml_mtx/ml_mtx_basis.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::db {

namespace {

const dbVolumeCylinder_s* Cylinder(const dbModelVolume_s* volume) {
  return reinterpret_cast<const dbVolumeCylinder_s*>(volume);
}

}  // namespace

// dbVolumeCylinderTransformToVerticalPrimCylinder(volume, mtx, joints, cylinder): the volume moved to the world as an
// upright PrimCylinder from its bottom to its top.
void dbVolumeCylinderTransformToVerticalPrimCylinder(const dbModelVolume_s* volume, const mlMtx44* mtx, const anim::animPose_s* joints, prim::PrimCylinder_s* cylinder) {
  mlVec base;
  mlVec axis;
  float radius;
  float top;
  float bottom;
  meCylinderTransform(volume, mtx, joints, &base, &axis, &radius, &top, &bottom);
  cylinder->head.type = prim::kPrimTypeCylinder;
  cylinder->head.size = sizeof(prim::PrimCylinder_s);
  cylinder->head.valid = 1;
  cylinder->base = {base.x, base.y + bottom, base.z};
  cylinder->axis = {0.0f, top - bottom, 0.0f};
  cylinder->radius = radius;
}
DETIP_NATIVE(sub_821FF688, dbVolumeCylinderTransformToVerticalPrimCylinder);

// meCylinderTransform(volume, mtx, joints, base, axis, radius, top, bottom): the base and axis moved to the world, the
// radius as the distance the base's x offset by the radius moves to, and the top and bottom as plus and minus the
// distance the base raised by the height moves to.
void meCylinderTransform(const dbModelVolume_s* volume, const mlMtx44* mtx, const anim::animPose_s* joints, mlVec* base, mlVec* axis, float* radius, float* top, float* bottom) {
  const dbVolumeCylinder_s* cylinder = Cylinder(volume);
  dbVolumeUnitTransform(volume, mtx, joints, &cylinder->base, base);
  ml::mlMtxBasisMulVecRotOnly(mtx, &cylinder->axis, axis);
  mlVec point{cylinder->unit.radius + cylinder->base.x, cylinder->base.y, cylinder->base.z};
  dbVolumeUnitTransform(volume, mtx, joints, &point, &point);
  *radius = Distance(*base, point);
  point = {cylinder->base.x, cylinder->height + cylinder->base.y, cylinder->base.z};
  dbVolumeUnitTransform(volume, mtx, joints, &point, &point);
  const float height = Distance(*base, point);
  *top = height;
  *bottom = -height;
}
DETIP_NATIVE(sub_821FF728, meCylinderTransform);

}  // namespace detip::native::db
