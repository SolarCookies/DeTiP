// db_trihit_banjocubes, native: a tri hit made of cubes, a grid of primitive arrays.

#include "game/db/db.h"

#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "core/native.h"
#include "game/db/db_support.h"
#include "game/db/db_trihit/db_trihit_support.h"
#include "game/hit/hit.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::db {

namespace {

const dbTriHitPrimArray_s* CubeArray(const dbTriHitBanjoCubes_s* trihit, int32_t x, int32_t y, int32_t z) {
  const uint32_t index = static_cast<uint32_t>(trihit->rowStride) * static_cast<uint32_t>(y) + static_cast<uint32_t>(z) * static_cast<uint32_t>(trihit->layerStride) + static_cast<uint32_t>(x);
  return &trihit->arrays[index];
}

// A coordinate's cell: the division by the cell size the original inlines, one less below zero (so an exact negative
// multiple lands a cell low). The compiler's traps around it (twllei on a zero size before, twlgei on INT_MIN / -1
// after) stop the program, as the guest's do.
int32_t CellOf(int32_t offset, int32_t cellSize) {
  if (cellSize == 0 || (offset == INT32_MIN && cellSize == -1)) {
    std::abort();
  }
  return offset < 0 ? offset / cellSize - 1 : offset / cellSize;
}

// The cells meCalculateCubeMinMax works out, in the bytes the original keeps them in: the moving tests write the hit's
// normal over the lowest cell's three words once the loops have read them (a retail quirk kept as storage reuse).
struct CellBox {
  alignas(4) uint8_t low[12];
  int32_t high[3];

  int32_t Low(int axis) const {
    int32_t value;
    std::memcpy(&value, low + axis * 4, sizeof(value));
    return value;
  }

  mlVec* LowAsNormal() {
    return reinterpret_cast<mlVec*>(low);
  }
};

}  // namespace

// meCalculateCubeMinMax(trihit, start, end, radius, min, max): the cells (relative to the grid's lowest) of the box
// around start and end grown by radius plus one, each axis clamped to the grid.
void meCalculateCubeMinMax(const dbTriHitBanjoCubes_s* trihit, const mlVec* start, const mlVec* end, float radius, int32_t* min, int32_t* max) {
  const float starts[3] = {start->x, start->y, start->z};
  const float ends[3] = {end->x, end->y, end->z};
  int32_t low[3];
  int32_t high[3];
  for (int axis = 0; axis < 3; ++axis) {
    const float a = starts[axis];
    const float b = ends[axis];
    if (a < b) {
      low[axis] = fpu::ConvertToInt32TowardZero(a);
      high[axis] = fpu::ConvertToInt32TowardZero(b);
    } else {
      low[axis] = fpu::ConvertToInt32TowardZero(b);
      high[axis] = fpu::ConvertToInt32TowardZero(a);
    }
  }
  const int32_t cellSize = trihit->cellSize;
  const int32_t pad = fpu::ConvertToInt32TowardZero(radius + 1.0f);
  for (int axis = 0; axis < 3; ++axis) {
    const uint32_t origin = static_cast<uint32_t>(trihit->origin[axis]);
    const int32_t lowOffset = static_cast<int32_t>(static_cast<uint32_t>(low[axis]) - origin - static_cast<uint32_t>(pad));
    const int32_t highOffset = static_cast<int32_t>(static_cast<uint32_t>(pad) - origin + static_cast<uint32_t>(high[axis]));
    const int32_t minCell = CellOf(lowOffset, cellSize);
    min[axis] = minCell;
    const int32_t maxCell = CellOf(highOffset, cellSize);
    max[axis] = maxCell;
    const int32_t lowest = trihit->lowCell[axis];
    if (minCell < lowest) {
      min[axis] = lowest;
    } else {
      const int32_t highest = trihit->highCell[axis];
      if (minCell > highest) {
        min[axis] = highest;
      }
    }
    if (maxCell < lowest) {
      max[axis] = lowest;
    } else {
      const int32_t highest = trihit->highCell[axis];
      if (maxCell > highest) {
        max[axis] = highest;
      }
    }
    const uint32_t base = static_cast<uint32_t>(trihit->lowCell[axis]);
    min[axis] = static_cast<int32_t>(static_cast<uint32_t>(min[axis]) - base);
    max[axis] = static_cast<int32_t>(static_cast<uint32_t>(max[axis]) - base);
  }
}
DETIP_NATIVE(sub_821FD4A0, meCalculateCubeMinMax);

// dbTriHitBanjoCubesPrimSearch(trihit, mask, typeA, typeB, callback, data): every cube's primitives searched; 0 as
// soon as a search stops, else 1.
int32_t dbTriHitBanjoCubesPrimSearch(dbTriHitBanjoCubes_s* trihit, uint32_t mask, uint32_t typeA, uint32_t typeB, dbTriHitPrimSearchFunc callback, void* data) {
  if (trihit->numArrays == 0) {
    return 1;
  }
  const dbTriHitPrimArray_s* array = trihit->arrays;
  for (uint32_t cube = 0;;) {
    if (dbTriHitPrimArraySearch(array, mask, typeA, typeB, callback, data) == 0) {
      return 0;
    }
    ++cube;
    ++array;
    if (!(cube < trihit->numArrays)) {
      return 1;
    }
  }
}
DETIP_NATIVE(sub_821FD2A0, dbTriHitBanjoCubesPrimSearch);

// dbTriHitBanjoCubes_meMakeHitResult(result, prim, mtx, verts, point, normal, push): a hit at point pushed back by
// push along normal, the primitive's triangle, moved by mtx (hitResultTransform), then the primitive's surface and
// bytes.
void dbTriHitBanjoCubes_meMakeHitResult(hit::HitResult_s* result, const dbTriHitPrim_s* prim, const mlMtx44* mtx, const mlVec* verts, const mlVec* point, const mlVec* normal, float push) {
  if (push == 0.0f) {
    result->point = *point;
  } else {
    result->point = *point - *normal * push;
  }
  result->normal = *normal;
  SetTriHitTriangle(result, prim, verts);
  hit::hitResultTransform(result, mtx);
  SetTriHitFields(result, prim);
}
DETIP_NATIVE(sub_821FD328, dbTriHitBanjoCubes_meMakeHitResult);

// dbTriHitBanjoCubesTestStaticSphere(trihit, mtx, invMtx, joints, groups, verts, centre, radius, mask, flags, hits):
// the sphere moved into the cubes' space (its radius scaled by the length of the inverse's first row) and tested
// against the primitives of every cube it overlaps. 1 when one hit.
int32_t dbTriHitBanjoCubesTestStaticSphere(const dbTriHitBanjoCubes_s* trihit, const mlMtx44* mtx, const mlMtx44* invMtx, [[maybe_unused]] const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* centre, float radius, uint32_t mask, uint32_t flags, Ptr<ds::dsList_s>* hits) {
  const mlVec local = TransformPoint(*centre, *invMtx);
  const float scaled = Length(Row(*invMtx, 0)) * radius;
  int32_t minCell[3];
  int32_t maxCell[3];
  meCalculateCubeMinMax(trihit, &local, &local, scaled, minCell, maxCell);
  int32_t found = 0;
  for (int32_t cellZ = minCell[2]; cellZ <= maxCell[2]; ++cellZ) {
    for (int32_t cellY = minCell[1]; cellY <= maxCell[1]; ++cellY) {
      for (int32_t cellX = minCell[0]; cellX <= maxCell[0]; ++cellX) {
        if (dbTriHitPrimArrayTestStaticSphere(CubeArray(trihit, cellX, cellY, cellZ), mtx, groups, verts, &local, scaled, mask, flags, hits) != 0) {
          found = 1;
        }
      }
    }
  }
  return found;
}
DETIP_NATIVE(sub_821FD0F8, dbTriHitBanjoCubesTestStaticSphere);

// dbTriHitBanjoCubesTestMovingPoint(trihit, mtx, invMtx, joints, groups, verts, start, end, mask, flags, result): the
// segment moved into the cubes' space and tested against the primitives of every cube it crosses, stopping at a hit at
// time 0; on a hit end is moved back to the hit in the world and the hit result (when given) made at it. Retail
// quirks: the time the primitive tests start from is never set (no test reads it before writing it, so it starts at 0
// here), and the triangle normal is written over the first cell's indices (which the loops have already read).
int32_t dbTriHitBanjoCubesTestMovingPoint(const dbTriHitBanjoCubes_s* trihit, const mlMtx44* mtx, const mlMtx44* invMtx, [[maybe_unused]] const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* end, uint32_t mask, uint32_t flags, hit::HitResult_s* result) {
  float time = 0.0f;
  const mlVec localStart = TransformPoint(*start, *invMtx);
  mlVec hitPoint = TransformPoint(*end, *invMtx);
  mlVec dir = hitPoint - localStart;
  CellBox cells;
  int32_t lowCells[3];
  meCalculateCubeMinMax(trihit, &localStart, &hitPoint, 0.0f, lowCells, cells.high);
  std::memcpy(cells.low, lowCells, sizeof(lowCells));
  const dbTriHitPrim_s* hit = nullptr;
  const int32_t minX = cells.Low(0);
  const int32_t minY = cells.Low(1);
  const int32_t minZ = cells.Low(2);
  const int32_t maxX = cells.high[0];
  const int32_t maxY = cells.high[1];
  const int32_t maxZ = cells.high[2];
  bool stop = false;
  for (int32_t cellZ = minZ; !stop && cellZ <= maxZ; ++cellZ) {
    for (int32_t cellY = minY; !stop && cellY <= maxY; ++cellY) {
      for (int32_t cellX = minX; cellX <= maxX; ++cellX) {
        const dbTriHitPrim_s* prim = dbTriHitPrimArrayTestMovingPoint(CubeArray(trihit, cellX, cellY, cellZ), groups, verts, &localStart, &dir, cells.LowAsNormal(), mask, flags, &time);
        if (prim == nullptr) {
          continue;
        }
        hit = prim;
        if (time == 0.0f) {
          stop = true;
          break;
        }
      }
    }
  }
  if (hit == nullptr) {
    return 0;
  }
  hitPoint = localStart + dir;
  *end = TransformPoint(hitPoint, *mtx);
  if (result != nullptr) {
    dbTriHitBanjoCubes_meMakeHitResult(result, hit, mtx, verts, &hitPoint, cells.LowAsNormal(), 0.0f);
  }
  return 1;
}
DETIP_NATIVE(sub_821FCB00, dbTriHitBanjoCubesTestMovingPoint);

// dbTriHitBanjoCubesTestMovingSphere(trihit, mtx, invMtx, joints, groups, verts, start, end, radius, mask, flags,
// result): the swept sphere moved into the cubes' space (its radius scaled by the length of the inverse's first row)
// and tested against the primitives of every cube it crosses, stopping at a hit at time 0. On a hit end is moved back
// to the sphere's centre at the hit in the world, and the hit result (when given) made at the contact, the centre pushed
// back by the radius along the normal. Retail quirk: the normal is written over the lowest cell's indices (which the
// loops have already read).
int32_t dbTriHitBanjoCubesTestMovingSphere(const dbTriHitBanjoCubes_s* trihit, const mlMtx44* mtx, const mlMtx44* invMtx, [[maybe_unused]] const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* end, float radius, uint32_t mask, uint32_t flags, hit::HitResult_s* result) {
  float time = 0.0f;
  const mlVec localStart = TransformPoint(*start, *invMtx);
  mlVec localEnd = TransformPoint(*end, *invMtx);
  mlVec dir = localEnd - localStart;
  const float scaled = Length(Row(*invMtx, 0)) * radius;
  CellBox cells;
  int32_t lowCells[3];
  meCalculateCubeMinMax(trihit, &localStart, &localEnd, scaled, lowCells, cells.high);
  std::memcpy(cells.low, lowCells, sizeof(lowCells));

  const dbTriHitPrim_s* hit = nullptr;
  const int32_t minX = cells.Low(0);
  const int32_t minY = cells.Low(1);
  const int32_t minZ = cells.Low(2);
  const int32_t maxX = cells.high[0];
  const int32_t maxY = cells.high[1];
  const int32_t maxZ = cells.high[2];
  bool stop = false;
  for (int32_t cellZ = minZ; !stop && cellZ <= maxZ; ++cellZ) {
    for (int32_t cellY = minY; !stop && cellY <= maxY; ++cellY) {
      for (int32_t cellX = minX; cellX <= maxX; ++cellX) {
        const dbTriHitPrim_s* prim = dbTriHitPrimArrayTestMovingSphere(CubeArray(trihit, cellX, cellY, cellZ), groups, verts, &localStart, &dir, scaled, cells.LowAsNormal(), mask, flags, &time);
        if (prim == nullptr) {
          continue;
        }
        hit = prim;
        if (time == 0.0f) {
          stop = true;
          break;
        }
      }
    }
  }
  if (hit == nullptr) {
    return 0;
  }
  localEnd = localStart + dir;
  *end = TransformPoint(localEnd, *mtx);
  if (result != nullptr) {
    // The contact is the centre pushed back by the scaled radius, which the original still holds in f1.
    dbTriHitBanjoCubes_meMakeHitResult(result, hit, mtx, verts, &localEnd, cells.LowAsNormal(), scaled);
  }
  return 1;
}
DETIP_NATIVE(sub_821FCDF8, dbTriHitBanjoCubesTestMovingSphere);

}  // namespace detip::native::db
