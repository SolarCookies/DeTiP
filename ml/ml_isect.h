#pragma once

// ml_isect, native: intersection and containment tests (ranges, boxes, planes, frustums, lines and triangles).

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::ml {

// An object with six bounding planes (nx, ny, nz, d) at 0x48, a point p inside each when n . p - d <= 0. Proposed name;
// only the planes are known.
struct mlFrustum_s {
  uint8_t unknown00[0x48];
  mlVec4 planes[6];
};

static_assert(sizeof(mlFrustum_s) == 0xA8);

bool mlIntInRange(int32_t value, int32_t min, int32_t end);
bool mlRayHitPlane(const mlVec* normal, float distance, const mlVec* origin, const mlVec* dir, float* t);
bool mlVecInBox(const mlVec* point, const mlVec* min, const mlVec* max);
bool mlSphereInFrustum(const mlFrustum_s* frustum, const mlVec* centre, float radius, uint8_t* plane);
bool mlLine2DIntersect(const mlVec2* a0, const mlVec2* a1, const mlVec2* b0, const mlVec2* b1, mlVec2* out);
bool mlRayHitTriangle(const mlVec* a, const mlVec* b, const mlVec* c, const mlVec* origin, const mlVec* dir, float* t);
bool mlRayHitTriangleUV(const mlVec* a, const mlVec* b, const mlVec* c, const mlVec* origin, const mlVec* dir, float* t, float* u_out, float* v_out);
void mlSlabProject(const mlVec* a, const mlVec* b, float offset, const mlVec* c, const mlVec* d, float bias, float half_width, float scale, float* a_distance, float* c_distance, uint32_t* inside);

}  // namespace detip::native::ml
