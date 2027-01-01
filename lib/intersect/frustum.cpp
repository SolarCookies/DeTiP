// frustum, native: the intersection library's inexact frustum tests: a sphere, a box and an oriented box against the six
// planes of a frustum, starting from the plane that culled last time.

#include <cmath>
#include <cstdint>

#include "lib/intersect/intersect.h"
#include "lib/intersect/intersect_pending.h"
#include "lib/maths/mtx44.h"
#include "ml/ml_mtx.h"
#include "core/native.h"

namespace detip::native::intersect {

namespace {

using ml::mlMtx44;

// intrFrustumContact.
constexpr int32_t kFrustumOutside = 0;
constexpr int32_t kFrustumIntersects = 1;
constexpr int32_t kFrustumInside = 2;

// Per plane: bit 0 when part of the shape is in front of it, bit 1 when all of it is; both culls the shape.
constexpr uint32_t kPlaneCulls = 3;

constexpr uint32_t kPlanes = 6;

// The frustum's plane at index (the low byte of it, as the original masks it; a stored index above 5 reads past the
// six planes, as in the original).
const mlVec4* Plane(const mlFrustum_s* frustum, uint32_t index) {
  return frustum->planes + (index & 0xFF);
}

uint32_t NextPlane(uint32_t index) {
  const uint32_t next = (index + 1) & 0xFF;
  return next > 5 ? 0 : next;
}

// The result of the culling bits once every plane has been tried.
int32_t Contact(uint32_t bits) {
  return (bits & 0xFFFF) - 1 != 0 ? kFrustumInside : kFrustumIntersects;
}

}  // namespace

// intrStaticFrustumSphereInexact(frustum, sphCentre, sphRadius, cullPlaneIdxPtr): 0 when a plane has the sphere wholly
// in front of it (that plane becomes *cullPlaneIdxPtr), 1 when some plane cuts it, else 2. The radius is used as the
// double it arrives as.
int32_t intrStaticFrustumSphereInexact(const mlFrustum_s* frustum, const mlVec* sphCentre, double sphRadius, uint8_t* cullPlaneIdxPtr) {
  int32_t result = kFrustumInside;
  uint32_t index = *cullPlaneIdxPtr;
  const double negative_radius = -sphRadius;
  for (uint32_t tried = 0; tried < kPlanes; tried = (tried + 1) & 0xFF) {
    const float distance = maths::plane3dDistanceToPoint(Plane(frustum, index), sphCentre);
    if (static_cast<double>(distance) > negative_radius) {
      result = kFrustumIntersects;
      if (static_cast<double>(distance) > sphRadius) {
        *cullPlaneIdxPtr = static_cast<uint8_t>(index);
        return kFrustumOutside;
      }
    }
    index = NextPlane(index & 0xFF);
  }
  return result;
}
DETIP_NATIVE(sub_82936AC8, intrStaticFrustumSphereInexact);

// plane3dTransform(mtx, translation, plane, out) (proposed name): out is plane moved by the 3x3 rotation mtx (applied
// transposed to the normal) and the translation; the new d comes from a point of the plane (on the first axis the
// normal has), moved by the same transform. A plane with no normal leaves that point as the original's stack had it;
// here it starts at the origin.
void plane3dTransform(const float* mtx, const mlVec* translation, const mlVec4* plane, mlVec4* out) {
  mlVec point = {};
  mlMtx44 rotation;
  mlMtx44 moved;
  mlMtx44 matrix;
  if (!(plane->x == 0.0f)) {
    point = {plane->w / plane->x, 0.0f, 0.0f};
  } else if (!(plane->y == 0.0f)) {
    point = {0.0f, plane->w / plane->y, 0.0f};
  } else if (!(plane->z == 0.0f)) {
    point = {0.0f, 0.0f, plane->w / plane->z};
  }
  ml::mlMtxTrans(&moved, -translation->x, -translation->y, -translation->z);
  for (int row = 0; row < 3; ++row) {
    for (int column = 0; column < 3; ++column) {
      rotation.m[row][column] = mtx[column * 3 + row];
    }
    rotation.m[row][3] = 0.0f;
  }
  rotation.m[3][0] = 0.0f;
  rotation.m[3][1] = 0.0f;
  rotation.m[3][2] = 0.0f;
  rotation.m[3][3] = 1.0f;
  maths::mtx44Concat(&rotation, &moved, &matrix);
  ml::mlMtxTrans(&moved, translation->x, translation->y, translation->z);
  maths::mtx44Concat(&moved, &matrix, &matrix);
  ml::mlMtxMultVecProject(&matrix, &point, &point);
  maths::mtx33TransMultVec(mtx, reinterpret_cast<const mlVec*>(plane), reinterpret_cast<mlVec*>(out));
  out->w = out->x * point.x + out->y * point.y + out->z * point.z;
}
DETIP_NATIVE(sub_82936B80, plane3dTransform);

// intrStaticFrustumAABBInexact(frustum, AABBMin, AABBMax, cullPlaneIdxPtr): as intrStaticFrustumSphereInexact for a
// box, from its corners nearest and farthest along each plane's normal. This one works in double throughout.
int32_t intrStaticFrustumAABBInexact(const mlFrustum_s* frustum, const mlVec* AABBMin, const mlVec* AABBMax, uint8_t* cullPlaneIdxPtr) {
  uint32_t index = *cullPlaneIdxPtr;
  const float min_z = AABBMin->z;
  const float min_y = AABBMin->y;
  const float min_x = AABBMin->x;
  const float max_z = AABBMax->z;
  const float max_y = AABBMax->y;
  const float max_x = AABBMax->x;
  constexpr double kZeroDouble = 0.0;  // 0x82161220
  // fsel on the doubles: every value is a float, so selecting as floats picks the same one.
  const auto select = [](float test, float on_not_negative, float otherwise) { return static_cast<double>(test >= 0.0f ? on_not_negative : otherwise); };
  uint32_t bits = 0;
  for (uint32_t tried = 0; tried < kPlanes; tried = (tried + 1) & 0xFF) {
    const uint32_t current = index & 0xFF;
    const mlVec4* plane = Plane(frustum, index);
    const float a = plane->x;
    const float c = plane->z;
    const float b = plane->y;
    const double d = plane->w;
    const double near = select(a, min_x, max_x) * a + select(b, min_y, max_y) * b + select(c, min_z, max_z) * c - d;
    uint32_t plane_bits;
    if (near > kZeroDouble) {
      plane_bits = 3;
    } else {
      const double far = select(a, max_x, min_x) * a + select(b, max_y, min_y) * b + select(c, max_z, min_z) * c - d;
      plane_bits = far > kZeroDouble ? 1 : 0;
    }
    bits = ((plane_bits & 0xFFFF) | bits) & 0xFFFF;
    if (bits == kPlaneCulls) {
      *cullPlaneIdxPtr = static_cast<uint8_t>(current);
      return kFrustumOutside;
    }
    index = NextPlane(current);
  }
  return Contact(bits);
}
DETIP_NATIVE(sub_82936D20, intrStaticFrustumAABBInexact);

// intrStaticFrustumOBBInexact(frustum, centre, halfExtents, mtx, cullPlaneIdxPtr) (proposed name): as
// intrStaticFrustumAABBInexact for an oriented box, each plane first brought into the box's frame by plane3dTransform.
int32_t intrStaticFrustumOBBInexact(const mlFrustum_s* frustum, const mlVec* centre, const mlVec* halfExtents, const float* mtx, uint8_t* cullPlaneIdxPtr) {
  mlVec4 local;
  uint32_t index = *cullPlaneIdxPtr;
  uint32_t bits = 0;
  for (uint32_t tried = 0; tried < kPlanes; tried = (tried + 1) & 0xFF) {
    const uint32_t current = index & 0xFF;
    plane3dTransform(mtx, centre, Plane(frustum, index), &local);
    const float nx = local.x;
    const float ny = local.y;
    const float nz = local.z;
    float near_x;
    float far_x;
    if (nx < 0.0f) {
      near_x = halfExtents->x + centre->x;
      far_x = centre->x - halfExtents->x;
    } else {
      near_x = centre->x - halfExtents->x;
      far_x = halfExtents->x + centre->x;
    }
    float near_y;
    float far_y;
    if (ny < 0.0f) {
      near_y = halfExtents->y + centre->y;
      far_y = centre->y - halfExtents->y;
    } else {
      near_y = centre->y - halfExtents->y;
      far_y = halfExtents->y + centre->y;
    }
    float near_z;
    float far_z;
    if (nz < 0.0f) {
      near_z = halfExtents->z + centre->z;
      far_z = centre->z - halfExtents->z;
    } else {
      near_z = centre->z - halfExtents->z;
      far_z = halfExtents->z + centre->z;
    }
    const float d = local.w;
    const float near = nx * near_x + near_y * ny + near_z * nz - d;
    uint32_t plane_bits;
    if (near > 0.0f) {
      plane_bits = 3;
    } else {
      const float far = nx * far_x + far_y * ny + far_z * nz - d;
      plane_bits = far > 0.0f ? 1 : 0;
    }
    bits = ((plane_bits & 0xFFFF) | bits) & 0xFFFF;
    if (bits == kPlaneCulls) {
      *cullPlaneIdxPtr = static_cast<uint8_t>(current);
      return kFrustumOutside;
    }
    index = NextPlane(current);
  }
  return Contact(bits);
}
DETIP_NATIVE(sub_82936E30, intrStaticFrustumOBBInexact);

}  // namespace detip::native::intersect
