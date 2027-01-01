// db_locator, native: named points of a model, each on a joint or the model itself.

#include "game/db/db.h"

#include <cstring>

#include "core/native.h"
#include "game/db/db_pending.h"
#include "game/db/db_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::db {

// dbLocatorGetNextUnitWithId(locators, last, id): the locator after *last (or the first, when *last is null) with the
// id (its low 16 bits, the guest's halfword argument), stored in *last. 0 when there is none.
int32_t dbLocatorGetNextUnitWithId(const dbLocator_s* locators, Ptr<const dbLocatorUnit_s>* last, uint32_t id) {
  const dbLocatorUnit_s* first = LocatorUnits(locators);
  const dbLocatorUnit_s* end = first + locators->numLocators;
  const dbLocatorUnit_s* previous = *last;
  for (const dbLocatorUnit_s* unit = previous != nullptr ? previous + 1 : first; unit < end; ++unit) {
    if (unit->id == static_cast<uint16_t>(id)) {
      *last = unit;
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_821FAFD8, dbLocatorGetNextUnitWithId);

// dbLocatorGetPosition(unit, mtx, joints, position): the locator's position, moved by its joint's matrix when it has
// one and then by mtx when given.
void dbLocatorGetPosition(const dbLocatorUnit_s* unit, const mlMtx44* mtx, const anim::animPose_s* joints, mlVec* position) {
  *position = {unit->mtx[0][3], unit->mtx[1][3], unit->mtx[2][3]};
  if (unit->joint >= 0) {
    *position = TransformPoint(*position, *PoseJointMtx(joints, unit->joint));
  }
  if (mtx != nullptr) {
    *position = TransformPoint(*position, *mtx);
  }
}
DETIP_NATIVE(sub_821FB040, dbLocatorGetPosition);

// dbLocatorGetMtx(unit, mtx, joints, out): the locator's matrix: its own (stored transposed, 3 by 4) times its joint's
// matrix times mtx, or times mtx alone without a joint.
void dbLocatorGetMtx(const dbLocatorUnit_s* unit, const mlMtx44* mtx, const anim::animPose_s* joints, mlMtx44* out) {
  mlMtx44 local;
  const int32_t joint = unit->joint;
  if (joint != -1) {
    d3dx::D3DXMatrixMultiply(out, PoseJointMtx(joints, joint), mtx);
  } else {
    *out = *mtx;
  }
  std::memcpy(&local, unit->mtx, sizeof(unit->mtx));
  local.m[3][2] = 0.0f;
  local.m[3][1] = 0.0f;
  local.m[3][0] = 0.0f;
  local.m[3][3] = 1.0f;
  d3dx::D3DXMatrixTranspose(&local, &local);
  d3dx::D3DXMatrixMultiply(out, &local, out);
}
DETIP_NATIVE(sub_821FB170, dbLocatorGetMtx);

uint32_t dbLocatorGetNumUnits(const dbLocator_s* locators) {
  return locators->numLocators;
}

const dbLocatorUnit_s* dbLocatorGetUnit(const dbLocator_s* locators, uint32_t index) {
  return LocatorUnits(locators) + index;
}

uint16_t dbLocatorUnitGetId(const dbLocatorUnit_s* unit) {
  return unit->id;
}

mlVec dbLocatorUnitGetBindPosition(const dbLocatorUnit_s* unit) {
  return {unit->mtx[0][3], unit->mtx[1][3], unit->mtx[2][3]};
}

}  // namespace detip::native::db
