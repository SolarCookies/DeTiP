// db_trihit, native: a model's triangle hit units tested against moving points and spheres: each unit by the test of
// its type in the hit function table, with the hit result pushed out of the surface afterwards.

#include "game/db/db.h"

#include "core/native.h"
#include "game/db/db_support.h"
#include "game/hit/hit.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::db {

// The shapes the callers know the two functions by (avatar_pending.h and background_pending.h).
using dbTriHitStaticSphereFunc = int32_t (*)(const dbTriHitUnit_s* unit, const ml::mlMtx44* mtx, const ml::mlMtx44* invMtx, const anim::animPose_s* pose, const void* jointHits, const void* positions, const ml::mlVec* centre, float radius, uint32_t mask, uint32_t ignoreMask, Ptr<ds::dsList_s>* results);
using dbTriHitTriangleCallback = int32_t (*)(const uint32_t* triangle, void* user);
using dbTriHitForEachTriangleFunc = int32_t (*)(const dbTriHitUnit_s* unit, uint32_t mask, uint32_t a, uint32_t b, dbTriHitTriangleCallback callback, void* user);

namespace {

constexpr float kShortestMoveSqr = 2.00000002337e-07f;  // 0x82161288, 0x3456BF95

// The tests of a unit type, the columns of the guest's hit function table (0x82109688, 24 bytes a type) this file
// calls: the moving point test (+4) and the moving sphere test (+8). The guest's other columns are the relocate (+0),
// the static sphere test (+12), the primitive search (+16) and the primitive collection (+20).
using MovingPointFunc = int32_t (*)(const dbTriHitUnit_s* unit, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* end, uint32_t mask, uint32_t flags, hit::HitResult_s* result);
using MovingSphereFunc = int32_t (*)(const dbTriHitUnit_s* unit, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* end, float radius, uint32_t mask, uint32_t flags, hit::HitResult_s* result);

struct TriHitFunctions {
  MovingPointFunc movingPoint;
  MovingSphereFunc movingSphere;
};

// A test of a unit type called on the unit as that type (the table's entries take the unit head).
template <typename Unit, auto Test, typename... Args>
int32_t TestAs(const dbTriHitUnit_s* unit, Args... args) {
  return Test(reinterpret_cast<const Unit*>(unit), args...);
}

// The table's rows by unit type: type 0 has none, 1 the banjo cubes and 2 the joint parts.
const TriHitFunctions kTriHitFunctions[] = {
    {nullptr, nullptr},
    {&TestAs<dbTriHitBanjoCubes_s, &dbTriHitBanjoCubesTestMovingPoint>, &TestAs<dbTriHitBanjoCubes_s, &dbTriHitBanjoCubesTestMovingSphere>},
    {&TestAs<dbTriHitJoint_s, &dbTriHitJointTestMovingPoint>, &TestAs<dbTriHitJoint_s, &dbTriHitJointTestMovingSphere>},
};

constexpr uint32_t kTriHitTypes = sizeof(kTriHitFunctions) / sizeof(kTriHitFunctions[0]);

// The row of a unit's type. The guest table's rows past type 2 are the next table's words (the op code records);
// installed tri hits only have types 1 and 2.
const TriHitFunctions& UnitFunctions(const dbTriHitUnit_s* unit) {
  static const TriHitFunctions kNone{nullptr, nullptr};
  return unit->type < kTriHitTypes ? kTriHitFunctions[unit->type] : kNone;
}

const dbTriHitUnit_s* FirstUnit(const dbTriHit_s* hits) {
  return reinterpret_cast<const dbTriHitUnit_s*>(hits + 1);
}

const dbTriHitUnit_s* NextUnit(const dbTriHitUnit_s* unit) {
  return reinterpret_cast<const dbTriHitUnit_s*>(reinterpret_cast<const uint8_t*>(unit) + unit->size);
}

// Whether the move from start to end is too short to test; then end is set to start.
bool TooShort(const mlVec* start, mlVec* end) {
  if (DistanceSq(*start, *end) > kShortestMoveSqr) {
    return false;
  }
  *end = *start;
  return true;
}

}  // namespace

// dbTriHitTestMovingPoint(hits, mtx, invMtx, joints, jointHits, start, end, mask, flags, unused, result): the segment
// tested against every unit by its type's moving point test (each may cut end short); on a hit the result is pushed
// out (hitResultPushOutFudge) when given. A move shorter than about 0.00045 hits nothing and leaves end at start.
int32_t dbTriHitTestMovingPoint(const dbTriHit_s* hits, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* jointHits, const mlVec* start, mlVec* end, uint32_t mask, uint32_t flags, [[maybe_unused]] uint32_t unused, hit::HitResult_s* result) {
  if (TooShort(start, end)) {
    return 0;
  }
  int32_t found = 0;
  const dbTriHitUnit_s* unit = FirstUnit(hits);
  for (int32_t i = 0; i < hits->numUnits; ++i) {
    const MovingPointFunc test = UnitFunctions(unit).movingPoint;
    if (test != nullptr && test(unit, mtx, invMtx, joints, jointHits, hits->posArray.positions, start, end, mask, flags, result) != 0) {
      found = 1;
    }
    unit = NextUnit(unit);
  }
  if (found != 0 && result != nullptr) {
    hit::hitResultPushOutFudge(result, end);
  }
  return found;
}
DETIP_NATIVE(sub_821FEF48, dbTriHitTestMovingPoint);

// dbTriHitTestMovingSphere(hits, mtx, invMtx, joints, jointHits, start, end, radius, mask, flags, unused, result): as
// dbTriHitTestMovingPoint for a sphere, by each type's moving sphere test.
int32_t dbTriHitTestMovingSphere(const dbTriHit_s* hits, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* jointHits, const mlVec* start, mlVec* end, float radius, uint32_t mask, uint32_t flags, [[maybe_unused]] uint32_t unused, hit::HitResult_s* result) {
  if (TooShort(start, end)) {
    return 0;
  }
  int32_t found = 0;
  const dbTriHitUnit_s* unit = FirstUnit(hits);
  for (int32_t i = 0; i < hits->numUnits; ++i) {
    const MovingSphereFunc test = UnitFunctions(unit).movingSphere;
    if (test != nullptr && test(unit, mtx, invMtx, joints, jointHits, hits->posArray.positions, start, end, radius, mask, flags, result) != 0) {
      found = 1;
    }
    unit = NextUnit(unit);
  }
  if (found != 0 && result != nullptr) {
    hit::hitResultPushOutFudge(result, end);
  }
  return found;
}
DETIP_NATIVE(sub_821FF0A0, dbTriHitTestMovingSphere);

// The static sphere test (+12) and the triangle walk (+16) of a unit type's row of the guest's table, for the modules
// that call them in place: null for a type without them. Native only.
dbTriHitStaticSphereFunc dbTriHitGetStaticSphereTest(uint32_t type) {
  switch (type) {
    case 1:
      return reinterpret_cast<dbTriHitStaticSphereFunc>(&dbTriHitBanjoCubesTestStaticSphere);
    case 2:
      return reinterpret_cast<dbTriHitStaticSphereFunc>(&dbTriHitJointTestStaticSphere);
    default:
      return nullptr;
  }
}

dbTriHitForEachTriangleFunc dbTriHitGetForEachTriangle(uint32_t type) {
  switch (type) {
    case 1:
      return reinterpret_cast<dbTriHitForEachTriangleFunc>(&dbTriHitBanjoCubesPrimSearch);
    case 2:
      return reinterpret_cast<dbTriHitForEachTriangleFunc>(&dbTriHitSearchPrims);
    default:
      return nullptr;
  }
}

}  // namespace detip::native::db
