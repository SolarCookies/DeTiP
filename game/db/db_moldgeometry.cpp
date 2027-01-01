// db_moldgeometry, native: a mould's geometry (the shape a house block, a fence or a path presses into the garden's
// surface), tested from above at a point of the ground plane.

#include "game/db/db.h"

#include "core/native.h"
#include "game/db/db_support.h"
#include "ml/ml_isect.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::db {

namespace {

// At most three triangles are hit before the test stops (the callers' arrays hold three).
constexpr int32_t kMostHits = 3;

constexpr float kRayStartHeight = 50.0f;  // 0x820E74EC, the height the ray starts at
constexpr float kRayDirX = 0.0f;          // 0x8215C724, the ray's x and z
constexpr float kRayDirY = -100.0f;       // 0x8215C71C, straight down

// A vertex moved by a matrix.
mlVec TransformVertex(const dbMoldVertex_s& vertex, const mlMtx44& matrix) {
  return TransformPoint({vertex.x, vertex.y, vertex.z}, matrix);
}

}  // namespace

// dbMoldGeometryDoXZHitTest(mold, x, z, matrix, maxHits, heights, types, values): a ray from 50 above (x, z) straight
// down 100, tested against each of the mould's triangles placed by matrix. Each hit (up to three) fills the next slot
// of the three arrays: the triangle's hit layer, the height hit, and its vertices' values blended by the hit's
// barycentric u and v. Returns the hits. maxHits is not read: the limit of three is the original's own.
int32_t dbMoldGeometryDoXZHitTest(const dbMoldGeometry_s* mold, float x, float z, const mlMtx44* matrix, [[maybe_unused]] uint32_t maxHits, float* heights, int32_t* types, float* values) {
  const uint32_t count = mold->count;
  const mlVec origin{x, kRayStartHeight, z};
  const mlVec dir{kRayDirX, kRayDirY, kRayDirX};
  int32_t hits = 0;
  if (count == 0) {
    return hits;
  }
  const dbMoldVertex_s* vertices = mold->vertices;
  const dbMoldTriangle_s* triangle = mold->triangles;
  uint32_t slot = 0;
  for (uint32_t i = 0; i < count; ++i, ++triangle) {
    const dbMoldVertex_s& a = vertices[triangle->index[0]];
    const dbMoldVertex_s& b = vertices[triangle->index[1]];
    const dbMoldVertex_s& c = vertices[triangle->index[2]];
    const mlVec cornerA = TransformVertex(a, *matrix);
    const mlVec cornerB = TransformVertex(b, *matrix);
    const mlVec cornerC = TransformVertex(c, *matrix);
    float t;
    float u;
    float v;
    if (!ml::mlRayHitTriangleUV(&cornerA, &cornerB, &cornerC, &origin, &dir, &t, &u, &v)) {
      continue;
    }
    ++hits;
    types[slot] = static_cast<int32_t>(triangle->type);
    heights[slot] = kRayStartHeight + t * kRayDirY;
    values[slot] = a.value * (1.0f - u - v) + b.value * u + c.value * v;
    ++slot;
    if (hits >= kMostHits) {
      break;
    }
  }
  return hits;
}
DETIP_NATIVE(sub_821FB958, dbMoldGeometryDoXZHitTest);

// The two corners of the mould's bounds, which the diggable surface reads inline (native only, unmarked).
const mlVec* dbMoldGeometryGetBoundA(const dbMoldGeometry_s* mold) {
  return &mold->boundA;
}

const mlVec* dbMoldGeometryGetBoundB(const dbMoldGeometry_s* mold) {
  return &mold->boundB;
}

}  // namespace detip::native::db
