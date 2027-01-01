// db_trihit_primarray, native: a tri hit's primitive array (a count, then 20 byte primitives with their surface mask,
// group and surface type), searched through a callback and tested against spheres and moving points.

#include "game/db/db.h"

#include "core/native.h"
#include "game/db/db_pending.h"
#include "game/db/db_support.h"
#include "game/db/db_trihit/db_trihit_support.h"
#include "game/ds/ds_list.h"
#include "game/hit/hit.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "lib/intersect/intersect.h"
#include "ml/ml_isect.h"
#include "ml/ml_sphere_sweep.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::db {

namespace {

// The surfaces the original's two rlwinm pairs single out (0x4000, 0x40000 and 0x80000).
constexpr uint32_t kSpecialSurfaces = 0x000C4000u;

const mlVec* Corner(const mlVec* verts, const dbTriHitPrim_s* prim, uint32_t corner) {
  return verts + prim->corner[corner];
}

// Whether a primitive takes part in a test: a surface in mask; when flags has bits outside the special surfaces, no
// surface of flags; when the primitive has a special surface, one left after taking flags away; and its group, when it
// has one, enabled in groups.
bool PrimTested(const dbTriHitPrim_s* prim, uint32_t mask, uint32_t flags, const uint8_t* groups) {
  const uint32_t surface = prim->surfaceMask;
  if ((surface & mask) == 0) {
    return false;
  }
  if ((flags & ~kSpecialSurfaces) != 0 && (surface & flags) != 0) {
    return false;
  }
  if ((surface & kSpecialSurfaces) != 0 && ((surface & ~flags) & kSpecialSurfaces) == 0) {
    return false;
  }
  const uint32_t group = prim->group;
  return group == 0 || groups[group] != 0;
}

}  // namespace

// SetTriHitTriangle(result, prim, verts) (db_trihit_support.h): the primitive's triangle as the primitive of the hit,
// its size stored before and after the corners as the original stores it.
void SetTriHitTriangle(hit::HitResult_s* result, const dbTriHitPrim_s* prim, const mlVec* verts) {
  prim::PrimTri_s& tri = result->primitive.tri;
  tri.head.size = kPrimTriSize;
  tri.head.type = prim::kPrimTypeTri;
  tri.head.valid = 1;
  tri.corner[0] = *Corner(verts, prim, 0);
  tri.corner[1] = *Corner(verts, prim, 1);
  tri.corner[2] = *Corner(verts, prim, 2);
  tri.head.size = kPrimTriSize;
}

// SetTriHitFields(result, prim) (db_trihit_support.h): the hit's surface fields from the primitive.
void SetTriHitFields(hit::HitResult_s* result, const dbTriHitPrim_s* prim) {
  result->surfaceFlags = 0;
  result->surfaceType = prim->surfaceType;
  result->triggerId = prim->group;
  result->surfaceMask = prim->surfaceMask;
  result->partId = -1;
  result->label = 0;
  hit::hitResultSetRef(result, prim);
  result->isValid = 1;
}

// dbTriHitSearchPrims(trihit, mask, typeA, typeB, callback, data) (name proposed): the joint part's primitive array
// searched.
int32_t dbTriHitSearchPrims(dbTriHitJoint_s* trihit, uint32_t mask, uint32_t typeA, uint32_t typeB, dbTriHitPrimSearchFunc callback, void* data) {
  return dbTriHitPrimArraySearch(&trihit->prims, mask, typeA, typeB, callback, data);
}
DETIP_NATIVE(sub_821FDD68, dbTriHitSearchPrims);

// dbTriHitPrimArraySearch(array, mask, typeA, typeB, callback, data): the callback (prim, data) run on every primitive
// that has a bit of the mask and the two types (0 matches any); 0 as soon as it returns 0, else 1.
int32_t dbTriHitPrimArraySearch(const dbTriHitPrimArray_s* array, uint32_t mask, uint32_t typeA, uint32_t typeB, dbTriHitPrimSearchFunc callback, void* data) {
  dbTriHitPrim_s* first = array->prims;
  dbTriHitPrim_s* end = first + array->count;
  for (dbTriHitPrim_s* prim = first; prim < end; ++prim) {
    if (mask != 0 && (prim->surfaceMask & mask) == 0) {
      continue;
    }
    if ((typeA & 0xFF) != 0 && prim->group != (typeA & 0xFF)) {
      continue;
    }
    if ((typeB & 0xFF) != 0 && prim->surfaceType != (typeB & 0xFF)) {
      continue;
    }
    if (callback(prim, data) == 0) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_821FED20, dbTriHitPrimArraySearch);

// dbTriHitPrimArray_meMakeHitResult(result, prim, mtx, verts, point, push): a hit at point (moved by push along a
// normal that is still zero, a retail quirk that leaves it at point unless push is infinite), the primitive's
// triangle, moved by mtx (hitResultTransform), then the primitive's surface and bytes.
void dbTriHitPrimArray_meMakeHitResult(hit::HitResult_s* result, const dbTriHitPrim_s* prim, const mlMtx44* mtx, const mlVec* verts, const mlVec* point, float push) {
  if (push == 0.0f) {
    result->point = *point;
  } else {
    const float along = -push * 0.0f;
    result->point = {along + point->x, point->y + along, point->z + along};
  }
  result->normal = {};
  SetTriHitTriangle(result, prim, verts);
  hit::hitResultTransform(result, mtx);
  SetTriHitFields(result, prim);
}
DETIP_NATIVE(sub_821FEDE8, dbTriHitPrimArray_meMakeHitResult);

// dbTriHitPrimArrayTestStaticSphere(array, mtx, groups, verts, centre, radius, mask, flags, hits): 1 when the sphere
// touches a tested primitive's triangle; a hit result is appended to hits (when given) for each one it touches.
int32_t dbTriHitPrimArrayTestStaticSphere(const dbTriHitPrimArray_s* array, const mlMtx44* mtx, const uint8_t* groups, const mlVec* verts, const mlVec* centre, float radius, uint32_t mask, uint32_t flags, Ptr<ds::dsList_s>* hits) {
  const dbTriHitPrim_s* first = array->prims;
  const dbTriHitPrim_s* end = first + array->count;
  int32_t found = 0;
  for (const dbTriHitPrim_s* prim = first; prim < end; ++prim) {
    if (!PrimTested(prim, mask, flags, groups)) {
      continue;
    }
    if (intersect::intrStaticSphereTriangle(centre, radius, Corner(verts, prim, 0), Corner(verts, prim, 1), Corner(verts, prim, 2)) == 0) {
      continue;
    }
    if (hits != nullptr) {
      hit::HitResult_s* result = static_cast<hit::HitResult_s*>(ds::dsListInsert(hits));
      dbTriHitPrimArray_meMakeHitResult(result, prim, mtx, verts, centre, radius);
    }
    found = 1;
  }
  return found;
}
DETIP_NATIVE(sub_821FEBB8, dbTriHitPrimArrayTestStaticSphere);

// dbTriHitPrimArrayTestMovingPoint(array, groups, verts, start, dir, normal, mask, flags, time): the ray from start
// along dir tested against each tested primitive's triangle (mlRayHitTriangle, which shortens time); on each hit dir
// is scaled by the time and normal set to the triangle's. Stops at a hit at time 0. The last primitive hit, or null.
const dbTriHitPrim_s* dbTriHitPrimArrayTestMovingPoint(const dbTriHitPrimArray_s* array, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* dir, mlVec* normal, uint32_t mask, uint32_t flags, float* time) {
  const dbTriHitPrim_s* first = array->prims;
  const dbTriHitPrim_s* end = first + array->count;
  const dbTriHitPrim_s* hit = nullptr;
  for (const dbTriHitPrim_s* prim = first; prim < end; ++prim) {
    if (!PrimTested(prim, mask, flags, groups)) {
      continue;
    }
    if (!ml::mlRayHitTriangle(Corner(verts, prim, 0), Corner(verts, prim, 1), Corner(verts, prim, 2), start, dir, time)) {
      continue;
    }
    hit = prim;
    const float t = *time;
    const mlVec delta = *dir;
    *dir = delta * t;
    const mlVec* a = Corner(verts, prim, 0);
    const mlVec* b = Corner(verts, prim, 1);
    const mlVec* c = Corner(verts, prim, 2);
    const mlVec e1 = *b - *a;
    const mlVec e2 = *c - *a;
    *normal = Cross(e1, e2);
    ml::mlVecMeNormalize(normal);
    if (*time == 0.0f) {
      break;
    }
  }
  return hit;
}
DETIP_NATIVE(sub_821FDD70, dbTriHitPrimArrayTestMovingPoint);

// dbTriHitPrimArrayTestMovingSphere(array, groups, verts, from, dir, radius, normal, mask, flags, time): the sphere of
// radius swept from `from` along dir tested against each tested primitive's triangle (mlIntersectMovingSphereWithTriangle
// VMX, inlined). On a contact time and normal hold it and dir is scaled by the time, so later primitives are tested
// along the shorter path. Stops at a contact at time 0. The last primitive touched, or null.
const dbTriHitPrim_s* dbTriHitPrimArrayTestMovingSphere(const dbTriHitPrimArray_s* array, const uint8_t* groups, const mlVec* verts, const mlVec* from, mlVec* dir, float radius, mlVec* normal, uint32_t mask, uint32_t flags, float* time) {
  const dbTriHitPrim_s* first = array->prims;
  const dbTriHitPrim_s* end = first + array->count;
  if (first >= end) {
    return nullptr;
  }
  const dbTriHitPrim_s* hit = nullptr;
  for (const dbTriHitPrim_s* prim = first; prim < end; ++prim) {
    if (!PrimTested(prim, mask, flags, groups)) {
      continue;
    }
    if (!ml::SweepSphereTriangle({*from, *dir, radius}, *Corner(verts, prim, 0), *Corner(verts, prim, 1), *Corner(verts, prim, 2), time, normal)) {
      continue;
    }
    hit = prim;
    const float t = *time;
    const mlVec delta = *dir;
    *dir = delta * t;
    if (t == 0.0f) {
      break;
    }
  }
  return hit;
}
DETIP_NATIVE(sub_821FDF90, dbTriHitPrimArrayTestMovingSphere);

}  // namespace detip::native::db
