// prim_tri, native: triangles as three corners.

#include "game/prim/prim.h"

#include <bit>

#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/prim/prim_support.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::prim {

namespace {

constexpr float kPushOutMargin = std::bit_cast<float>(0x3A83126Fu);  // 0x8204A4A0: 0.001

}  // namespace

// primTriTransform(tri, mtx): every corner moved by the matrix.
void primTriTransform(PrimTri_s* tri, const mlMtx44* mtx) {
  for (mlVec& corner : tri->corner) {
    corner = TransformPoint(corner, *mtx);
  }
}
DETIP_NATIVE(sub_82255340, primTriTransform);

// primTriPushOutSphere(tri, position, radius): a sphere at position closer than radius to the triangle's plane (on the
// side of its normal, or behind it) is pushed out along the normal to radius plus a margin of 0.001. True when it was
// moved.
bool primTriPushOutSphere(const PrimTri_s* tri, mlVec* position, float radius) {
  const mlVec& a = tri->corner[0];
  const mlVec& b = tri->corner[1];
  const mlVec& c = tri->corner[2];
  mlVec normal = Cross(b - a, c - a);
  ml::mlVecMeNormalize(&normal);
  const float position_y = position->y;
  const float position_z = position->z;
  const float dx = position->x - a.x;
  const float dy = position_y - a.y;
  const float dz = position_z - a.z;
  const float distance = normal.x * dx + normal.y * dy + normal.z * dz;
  if (distance > radius) {
    return false;
  }
  const float push = radius - distance;
  position->x += normal.x * push + normal.x * kPushOutMargin;
  position->y = normal.y * push + normal.y * kPushOutMargin + position_y;
  position->z = normal.z * push + normal.z * kPushOutMargin + position_z;
  return true;
}
DETIP_NATIVE(sub_822554C0, primTriPushOutSphere);

// PrimTri_Serialise(stream, tri): the header, then the three corners as a loop. Returns 1.
int32_t PrimTri_Serialise(serialise::serialiseStream_s* stream, PrimTri_s* tri) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(PrimTri_s));
  SerialiseHead(stream, &tri->head);
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (mlVec& corner : tri->corner) {
    SerialiseVec(stream, &corner, "corner");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_82255608, PrimTri_Serialise);

}  // namespace detip::native::prim
