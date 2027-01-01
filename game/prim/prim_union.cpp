// prim_union, native: any primitive shape, by the type in its header.

#include "game/prim/prim.h"

#include <bit>
#include <cmath>

#include "game/prim/prim_support.h"
#include "ml/ml_vec_b3.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::prim {

namespace {

constexpr float kEquivTolerance = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4: 0.01
constexpr float kPushOutMargin = std::bit_cast<float>(0x3A83126Fu);   // 0x8204A4A0: 0.001

}  // namespace

// primUnionIsEquiv(a, b): true when both are triangles with the same corners (within 0.01 each way); any other shape is
// never equivalent.
bool primUnionIsEquiv(const PrimUnion_u* a, const PrimUnion_u* b) {
  if (a->head.type != kPrimTypeTri || b->head.type != kPrimTypeTri) {
    return false;
  }
  for (int i = 0; i < 3; ++i) {
    if (!ml::mlVecIsNearlyEqual(&a->tri.corner[i], &b->tri.corner[i], kEquivTolerance)) {
      return false;
    }
  }
  return true;
}
DETIP_NATIVE(sub_82255740, primUnionIsEquiv);

// PrimUnion_Serialise(stream, shape): the shape as its own registered structure, by type; an unknown type writes
// nothing. On failure a read clears the shape's own size. Returns 1.
int32_t PrimUnion_Serialise(serialise::serialiseStream_s* stream, PrimUnion_u* shape) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(PrimUnion_u));
  switch (shape->head.type) {
    case kPrimTypeTri:
      RWStructure(stream, &shape->tri, "tri", kTypeIdPrimTri, 1, PrimTri_Serialise);
      break;
    case kPrimTypeSphere:
      RWStructure(stream, &shape->sphere, "sphere", kTypeIdPrimSphere, 1, PrimSphere_Serialise);
      break;
    case kPrimTypeAABox:
      RWStructure(stream, &shape->aaBox, "aaBox", kTypeIdPrimAABox, 1, PrimAABox_Serialise);
      break;
    case kPrimTypeOrientedBox:
      RWStructure(stream, &shape->orientedBox, "orientedBox", kTypeIdPrimOrientedBox, 1, PrimOrientedBox_Serialise);
      break;
    case kPrimTypeCylinder:
      RWStructure(stream, &shape->cylinder, "cylinder", kTypeIdPrimCylinder, 1, PrimCylinder_Serialise);
      break;
    default:
      break;
  }
  return 1;
}
DETIP_NATIVE(sub_822557E0, PrimUnion_Serialise);

// primUnionTransform(shape, mtx): a triangle (primTriTransform) or a sphere moved by the matrix, the sphere's radius
// scaled by the length of the matrix's first row. Other shapes stay as they are.
void primUnionTransform(PrimUnion_u* shape, const mlMtx44* mtx) {
  const uint8_t type = shape->head.type;
  if (type < kPrimTypeSphere) {
    primTriTransform(&shape->tri, mtx);
    return;
  }
  if (type != kPrimTypeSphere) {
    return;
  }
  // primSphereTransform, inlined.
  PrimSphere_s* sphere = &shape->sphere;
  sphere->centre = TransformPoint(sphere->centre, *mtx);
  sphere->radius *= Length(Row(*mtx, 0));
}
DETIP_NATIVE(sub_82255A38, primUnionTransform);

// primUnionPushOutSphere(shape, position, radius): a sphere at position overlapping the shape pushed out of it, to
// touching plus a margin of 0.001: for a triangle by primTriPushOutSphere, for a sphere away from its centre. True when
// it was moved; other shapes never move it.
bool primUnionPushOutSphere(const PrimUnion_u* shape, mlVec* position, float radius) {
  const uint8_t type = shape->head.type;
  if (type < kPrimTypeSphere) {
    return primTriPushOutSphere(&shape->tri, position, radius);
  }
  if (type != kPrimTypeSphere) {
    return false;
  }
  // primSpherePushOutSphere, inlined.
  const PrimSphere_s* sphere = &shape->sphere;
  const mlVec delta = *position - sphere->centre;
  const float reach = sphere->radius + radius;
  const float distance = Length(delta);
  if (distance > reach) {
    return false;
  }
  const float inverse = 1.0f / distance;
  const float nx = delta.x * inverse;
  const float ny = inverse * delta.y;
  const float nz = inverse * delta.z;
  const float x = sphere->centre.x + reach * nx;
  position->x = x;
  const float y = sphere->centre.y + reach * ny;
  position->y = y;
  const float z = sphere->centre.z + reach * nz;
  position->z = z;
  *position = {x + nx * kPushOutMargin, y + ny * kPushOutMargin, z + nz * kPushOutMargin};
  return true;
}
DETIP_NATIVE(sub_82255B08, primUnionPushOutSphere);

}  // namespace detip::native::prim
