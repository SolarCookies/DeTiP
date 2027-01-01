// ml_intersect, native: intersection tests of spheres, points, circles, cylinders and boxes, mostly on top of the
// intersection library's sweeps. Every moving test here sweeps over a time of 0..1 against a target at rest (the origin
// as its velocity) and hits only when the time found is not negative.

#include "game/ml/ml_intersect.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/ml/ml_intersect_pending.h"
#include "game/ml/ml_mtx/ml_mtx_basis.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "lib/intersect/intersect.h"
#include "lib/maths/maths.h"
#include "math/math_vec.h"
#include "ml/ml_constants.h"
#include "ml/ml_isect.h"
#include "ml/ml_matstack.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

#pragma clang fp contract(off)

namespace detip::native::ml {

namespace {

constexpr float kLowestFloat = std::bit_cast<float>(0xFF7FFFFFu);     // 0x82161300, -FLT_MAX
constexpr float kFaceEpsilon = std::bit_cast<float>(0x38D1B717u);     // 0x82161404, 0.0001

constexpr mlVec kVecConstOrigin = {0.0f, 0.0f, 0.0f};  // 0x820EB760
constexpr mlVec kVecConstOne = {1.0f, 1.0f, 1.0f};     // 0x820EB76C
constexpr mlVec kVecConstUp = {0.0f, 1.0f, 0.0f};      // 0x820EB784

// A sweep's hit: it found a time, and the time is not negative (a NaN time counts).
bool HitAtOrAfterStart(int32_t swept, const float* time) {
  if (swept == 0) {
    return false;
  }
  return !(*time < 0.0f);
}

}  // namespace

// mlIntersectStaticSphereWithCylinder(sphCentre, sphRadius, cylBase, cylRadius, cylHeight): whether the sphere touches
// the upright cylinder standing on cylBase. The centre is taken into the cylinder's space on the matrix stack (which it
// resets) by the inverse basis at cylBase pitched by a quarter turn from up.
int32_t mlIntersectStaticSphereWithCylinder(const mlVec* sphCentre, float sphRadius, const mlVec* cylBase, float cylRadius, float cylHeight) {
  mlRot_s rot;
  mlVecGetPitchYaw(&kVecConstUp, &rot.p, &rot.y);
  rot.r = 0.0f;
  rot.p += ml::kHalfPi;
  mlMtxStack_s* stack = mlMtxStackGetThread();
  mlMtx44* const first = stack->mtx;
  stack->top = first;
  *first = mlMtx44{};
  for (int i = 0; i < 4; ++i) {
    first->m[i][i] = 1.0f;
  }
  matStackInversePosRot(cylBase, &rot);
  mlMtx44 toCylinder;
  mlMtxStackGet(&toCylinder);
  const mlVec local = TransformPoint(*sphCentre, toCylinder);
  if (local.y + sphRadius < 0.0f) {
    return 0;
  }
  if (local.y - sphRadius > cylHeight) {
    return 0;
  }
  const float reach = sphRadius + cylRadius;
  return LengthSqXZ(local) > reach * reach ? 0 : 1;
}
DETIP_NATIVE(sub_82244578, mlIntersectStaticSphereWithCylinder);

// mlIntersectMovingSphereWithSphere(centre1, radius1, path1, centre2, radius2, time): whether sphere 1 moving along
// path1 meets sphere 2 at rest within the move, as a point against a sphere of both radii.
int32_t mlIntersectMovingSphereWithSphere(const mlVec* centre1, float radius1, const mlVec* path1, const mlVec* centre2, float radius2, float* time) {
  const float radius = radius1 + radius2;
  const int32_t swept = intersect::intrSweepPointSphere(centre1, path1, centre2, radius, &kVecConstOrigin, 1.0f, time);
  return HitAtOrAfterStart(swept, time) ? 1 : 0;
}
DETIP_NATIVE(sub_82245470, mlIntersectMovingSphereWithSphere);

// mlIntersectMovingPointWithStaticSphereTime(from, dir, centre, radius, time): whether the point moving from from by
// dir enters the sphere within the move; time is when.
int32_t mlIntersectMovingPointWithStaticSphereTime(const mlVec* from, const mlVec* dir, const mlVec* centre, float radius, float* time) {
  const int32_t swept = intersect::intrSweepPointSphere(from, dir, centre, radius, &kVecConstOrigin, 1.0f, time);
  return HitAtOrAfterStart(swept, time) ? 1 : 0;
}
DETIP_NATIVE(sub_822454E0, mlIntersectMovingPointWithStaticSphereTime);

// mlIntersectMovingSphereWithBox(sphereFrom, spherePath, sphereRadius, boxCentre, boxAxes, boxExtents, time): whether
// the sphere moving along spherePath meets the oriented box at rest within the move.
int32_t mlIntersectMovingSphereWithBox(const mlVec* sphereFrom, const mlVec* spherePath, float sphereRadius, const mlVec* boxCentre, const float* boxAxes, const mlVec* boxExtents, float* time) {
  const int32_t swept = intersect::intrSweepSphereOBB(sphereFrom, sphereRadius, spherePath, boxCentre, boxExtents, boxAxes, &kVecConstOrigin, 1.0f, time);
  return HitAtOrAfterStart(swept, time) ? 1 : 0;
}
DETIP_NATIVE(sub_82245948, mlIntersectMovingSphereWithBox);

// mlIntersectMovingPointWithXZCircle(from, dir, centre, radius, time): mlIntersectMovingPointWithStaticSphereTime on
// the ground plane: from, dir and centre with y set to 0.
int32_t mlIntersectMovingPointWithXZCircle(const mlVec* from, const mlVec* dir, const mlVec* centre, float radius, float* time) {
  const mlVec flatFrom = {from->x, 0.0f, from->z};
  const mlVec flatDir = {dir->x, 0.0f, dir->z};
  const mlVec flatCentre = {centre->x, 0.0f, centre->z};
  const int32_t swept = intersect::intrSweepPointSphere(&flatFrom, &flatDir, &flatCentre, radius, &kVecConstOrigin, 1.0f, time);
  return HitAtOrAfterStart(swept, time) ? 1 : 0;
}
DETIP_NATIVE(sub_82245A30, mlIntersectMovingPointWithXZCircle);

// meGetNearestBoxCorner(corner, point, direction, halfX, halfZ): the corner of a box facing direction (its yaw and
// pitch, at the origin) nearest point in x and z, at +-halfX and +-halfZ in the box's space. corner is in and out: its y
// on entry is the corner's height in the box's space.
void meGetNearestBoxCorner(mlVec* corner, const mlVec* point, const mlVec* direction, float halfX, float halfZ) {
  mlRot_s facing;
  mlVecGetPitchYaw(direction, &facing.p, &facing.y);
  facing.r = 0.0f;
  mlMtx44 toWorld;
  mlMtxBasisConstruct(&toWorld, &kVecConstOrigin, &facing, nullptr, &kVecConstOne);
  mlMtx44 toBox;
  d3dx::D3DXMatrixInverse(&toBox, nullptr, &toWorld);
  const mlVec local = TransformPoint(*point, toBox);
  *corner = TransformPoint({local.x >= 0.0f ? halfX : -halfX, corner->y, local.z >= 0.0f ? halfZ : -halfZ}, toWorld);
}
DETIP_NATIVE(sub_82245BA8, meGetNearestBoxCorner);

// meIntersectWithNearBoxCorners(time, pointA, pointB, radius, boxDirection, halfX, halfZ): whether the circle of radius,
// moving from pointB by pointA - pointB on the ground plane, meets the box corner nearest pointA, or else the one
// nearest pointB. Returns the circle test's result.
//
// The guest passes its corner to meGetNearestBoxCorner uninitialised, which reads the corner's y (a stale stack word for
// the first corner). Only x and z decide the circle test, which flattens y; natively the corner starts at y 0.
int32_t meIntersectWithNearBoxCorners(float* time, const mlVec* pointA, const mlVec* pointB, float radius, const mlVec* boxDirection, float halfX, float halfZ) {
  mlVec corner = {0.0f, 0.0f, 0.0f};
  mlVec path;
  const auto testCorner = [&](const mlVec* nearestTo) {
    meGetNearestBoxCorner(&corner, nearestTo, boxDirection, halfX, halfZ);
    path = *pointA - *pointB;
    return mlIntersectMovingPointWithXZCircle(pointB, &path, &corner, radius, time);
  };
  int32_t hit = testCorner(pointA);
  if (hit == 0) {
    hit = testCorner(pointB);
  }
  return hit;
}
DETIP_NATIVE(sub_82245D20, meIntersectWithNearBoxCorners);

// intrStaticSphereOBB(centre, radius, boxCentre, boxExtents, boxAxes): whether the sphere touches the oriented box: the
// centre taken into the box's space (the transpose of its axes), then tested against the box -extents..extents.
int32_t intrStaticSphereOBB(const mlVec* centre, float radius, const mlVec* boxCentre, const mlVec* boxExtents, const float* boxAxes) {
  mlVec localCentre;
  math::mathVecSub(centre, boxCentre, &localCentre);
  maths::mtx33TransMultVec(boxAxes, &localCentre, &localCentre);
  mlVec boxMin;
  math::mathVecNegate(boxExtents, &boxMin);
  return intersect::intrStaticSphereAABB(&localCentre, radius, &boxMin, boxExtents);
}
DETIP_NATIVE(sub_829370F0, intrStaticSphereOBB);

// mlIntersectMovingCircleWithBox(from, to, radius, xAxis, zAxis, halfX, halfZ, time, side): whether a circle of radius
// moving from from to to meets the box at the origin with half extents halfX along xAxis and halfZ along zAxis. Each of
// the four faces (+x, -x, +z, -z) is a slab: the move's distances from it at the start and the end (mlSlabProject), and
// the corner test of the box (meIntersectWithNearBoxCorners) run for every face. A move starting and ending outside one
// face misses (time set to -1); otherwise the latest entry time over the faces must not pass the earliest exit, and on
// a hit time is the entry and side the face it came through (side is -1 until then).
//
// The guest's corner is a frame local whose y nothing sets before meGetNearestBoxCorner reads it, and which keeps its
// value from face to face; natively it starts at y 0 and keeps it the same way.
int32_t mlIntersectMovingCircleWithBox(const mlVec* from, const mlVec* to, float radius, const mlVec* xAxis, const mlVec* zAxis, float halfX, float halfZ, float* time, uint32_t* side) {
  float aDistance = 0.0f;
  float cDistance = 0.0f;
  uint32_t inside = 0;
  float cornerTime = 0.0f;
  mlVec face;
  mlVec corner = {0.0f, 0.0f, 0.0f};
  *side = 0xFFFFFFFFu;
  float entry = kLowestFloat;
  float exit = 1.0f;
  for (uint32_t k = 0; k < 4; ++k) {
    cornerTime = 0.0f;
    face = {};
    inside = 0;
    // Faces 0 and 1 are the +x and -x faces (xAxis, halfX), 2 and 3 the +z and -z ones; the odd ones look back.
    const bool alongX = k < 2;
    const bool backFace = (k & 1) != 0;
    const mlVec* const axis = alongX ? xAxis : zAxis;
    const mlVec* const across = alongX ? zAxis : xAxis;
    const float half = alongX ? halfX : halfZ;
    const float halfAcross = alongX ? halfZ : halfX;
    mlSlabProject(from, to, radius, axis, across, half, halfAcross, backFace ? -1.0f : 1.0f, &aDistance, &cDistance, &inside);
    mlVecSetLength(&face, axis, half);
    const float c = cDistance;
    const float a = aDistance;
    if (backFace) {
      face = -face;
    }
    const int32_t cornerHit = meIntersectWithNearBoxCorners(&cornerTime, to, from, radius, zAxis, halfX, halfZ);
    if (a > 0.0f && c > 0.0f) {
      *time = -1.0f;
      return 0;
    }
    if (!(a > 0.0f) && !(c > 0.0f)) {
      continue;
    }
    if (a > c) {
      float t = (a - kFaceEpsilon) / (a - c);
      if (cornerHit != 0) {
        meGetNearestBoxCorner(&corner, to, zAxis, halfX, halfZ);
        const bool towardsCorner = Dot(*to - *from, corner - face) < 0.0f;
        t = towardsCorner ? std::max(cornerTime, t) : std::min(cornerTime, t);
      } else if (inside == 0) {
        continue;
      }
      if (t > entry) {
        entry = t;
        *side = k;
      }
    } else if (a < c && inside != 0) {
      exit = std::min(exit, (a + kFaceEpsilon) / (a - c));
    }
  }
  if (entry < 0.0f || entry > exit) {
    return 0;
  }
  *time = entry;
  return 1;
}
DETIP_NATIVE(sub_82245548, mlIntersectMovingCircleWithBox);

namespace {

namespace sphere_triangle {

constexpr float kRootEpsilon = std::bit_cast<float>(0x3456BF95u);  // 0x82161288, about 2e-7

// The moving sphere and what the tests found so far: the earliest contact's time and normal go to the outputs.
struct Sweep {
  const mlVec* centre;
  const mlVec* vel;
  float radius;
  mlVec* normal;
  float* time;
  bool hit;
};

// meCalculateSmallestValidQuadraticRoot: the smaller root of a t^2 + b t + c when it lies in 0..1, else the larger one
// when it does. False when the roots are not real and apart, when a is too near 0, or when neither lies in 0..1 (a NaN
// root counts as in it, as the original's tests pass it).
bool SmallestRootInUnit(float a, float b, float c, float* t) {
  const float discriminant = b * b - 4.0f * a * c;
  if (!(discriminant > 0.0f) || !(std::fabs(a) > kRootEpsilon)) {
    return false;
  }
  const float root = std::sqrt(discriminant);
  const float inverse = 1.0f / (a * 2.0f);
  const float t1 = (root - b) * inverse;
  const float t2 = (-b - root) * inverse;
  const float lower = std::min(t1, t2);
  const float upper = std::max(t2, t1);
  if (!(lower < 0.0f) && !(lower > 1.0f)) {
    *t = lower;
    return true;
  }
  if (!(upper < 0.0f) && !(upper > 1.0f)) {
    *t = upper;
    return true;
  }
  return false;
}

// A contact at time t with the point touched: the normal is from the touched point to the sphere's centre then, over
// the radius. It replaces an earlier contact only when it comes sooner.
void Keep(Sweep& sweep, float t, const mlVec& touched) {
  if (sweep.hit && !(t < *sweep.time)) {
    return;
  }
  *sweep.time = t;
  sweep.hit = true;
  *sweep.normal = (*sweep.centre + *sweep.vel * t - touched) * (1.0f / sweep.radius);
}

// The sphere against the edge from `from` to `to` (an infinite cylinder of its radius, kept where the touched point
// lies on the edge).
void SweepEdge(Sweep& sweep, const mlVec& from, const mlVec& to) {
  const mlVec& vel = *sweep.vel;
  const mlVec edge = to - from;
  const float vv = LengthSq(vel);
  const float ee = LengthSq(edge);
  const float ev = Dot(edge, vel);
  const float a = ev * ev - vv * ee;
  if (std::fabs(a) < kRootEpsilon) {
    return;
  }
  const mlVec d = *sweep.centre - from;
  const float dd = LengthSq(d);
  const float de = Dot(d, edge);
  const float dv = Dot(d, vel);
  const float r = sweep.radius;
  const float b = (de * ev - dv * ee) * 2.0f;
  const float c = de * de - dd * ee + ee * r * r;
  float t;
  if (!SmallestRootInUnit(a, b, c, &t)) {
    return;
  }
  const float s = (de + ev * t) / ee;
  if (s < 0.0f || s > 1.0f) {
    return;
  }
  Keep(sweep, t, from + edge * s);
}

// The sphere against a vertex: the centre's path against a sphere of the radius about the vertex.
void SweepVertex(Sweep& sweep, const mlVec& vertex, float radiusSquared) {
  const mlVec d = *sweep.centre - vertex;
  float t;
  if (!SmallestRootInUnit(LengthSq(*sweep.vel), Dot(d, *sweep.vel) * 2.0f, LengthSq(d) - radiusSquared, &t)) {
    return;
  }
  Keep(sweep, t, vertex);
}

}  // namespace sphere_triangle

}  // namespace

// mlIntersectMovingSphereWithTriangle(v0, v1, v2, centre, vel, radius, normal, time): whether the sphere moving from
// centre by vel meets the triangle within the move. A sphere moving away from the face's side misses; one moving into it
// first tries the face (its nearest point swept against the triangle, the face normal as the contact's); otherwise the
// earliest contact of the three edges and then the three vertices wins, its normal from the touched point to the
// sphere's centre then. time is the contact's share of the move.
int32_t mlIntersectMovingSphereWithTriangle(const mlVec* v0, const mlVec* v1, const mlVec* v2, const mlVec* centre, const mlVec* vel, float radius, mlVec* normal, float* time) {
  using namespace sphere_triangle;
  mlVec faceNormal = Cross(*v1 - *v0, *v2 - *v0);
  mlVecMeNormalize(&faceNormal);
  const float approach = Dot(*vel, faceNormal);
  if (approach > 0.0f) {
    return 0;
  }
  if (approach < 0.0f) {
    const mlVec point = *centre - faceNormal * radius;
    float baryU = 0.0f;
    float baryV = 0.0f;
    const int32_t swept = intersect::intrSweepPointTriangle(&point, vel, v0, v1, v2, &kVecConstOrigin, 1.0f, time, &baryU, &baryV);
    if (swept != 0) {
      *normal = faceNormal;
      return 1;
    }
  }
  Sweep sweep = {centre, vel, radius, normal, time, false};
  SweepEdge(sweep, *v0, *v1);
  SweepEdge(sweep, *v1, *v2);
  SweepEdge(sweep, *v2, *v0);
  const float radiusSquared = radius * radius;
  SweepVertex(sweep, *v0, radiusSquared);
  SweepVertex(sweep, *v1, radiusSquared);
  SweepVertex(sweep, *v2, radiusSquared);
  return sweep.hit ? 1 : 0;
}
DETIP_NATIVE(sub_82244780, mlIntersectMovingSphereWithTriangle);

}  // namespace detip::native::ml
