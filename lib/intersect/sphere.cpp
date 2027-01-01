// sphere, native: the intersection library's swept sphere tests: a moving sphere against a moving box and a moving
// oriented box, through a quadratic solver for the edge and corner cases.

#include <bit>
#include <cmath>
#include <cstdint>

#include "lib/intersect/intersect.h"
#include "lib/intersect/intersect_pending.h"
#include "math/math_scalar.h"
#include "math/math_scalar_b4.h"
#include "math/math_vec.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::intersect {

namespace {

constexpr float kEpsilon = std::bit_cast<float>(0x358637BDu);  // 0x82161240: 1e-6

// The box face of one axis nearer to p: min unless max is strictly nearer.
float NearerFace(float lo, float hi, float p) {
  const double to_lo = math::mathAbs(lo - p);
  const double to_hi = math::mathAbs(hi - p);
  return to_lo < to_hi ? lo : hi;
}

// mathRecip of a coefficient. The original hands mathRecip the double in f1; every caller's coefficient is a float, so
// rounding it to float first changes nothing.
float Recip(double value) {
  return math::mathRecip(static_cast<float>(value));
}

// One edge of the box near the corner as a capsule: the motion and the offset without the edge's own axis
// (a = |velocity|^2, b = velocity . offset, c = |offset|^2 - r^2 over the other two axes), then the hit point along the
// edge's axis (position + velocity * s) must lie on the edge. On a hit, *time becomes s.
bool EdgeHit(float a, float b, float c, float* time, float start, float speed, float lo, float hi) {
  if (math::mathIsNearZero(a)) {
    return false;
  }
  float root;
  if (SolveQuadratic(a, b, c, *time, &root) == 0) {
    return false;
  }
  const bool reject = g_intrRejectNegativeEdgeTimes != 0;
  const float s = root;
  const float along = start + s * speed;
  if ((reject && s < 0.0f) || along < lo || along > hi) {
    return false;
  }
  *time = s;
  return true;
}

}  // namespace

// SolveQuadratic(a, b, c, tMax, t): 1 with *t the smaller root in time of a t^2 + 2 b t + c = 0 (the other root when
// the smaller is before 0 and the larger is within reach), else 0. A root beyond tMax is ruled out only when the
// polynomial is still falling there.
int32_t SolveQuadratic(double a, double b, double c, double tMax, float* t) {
  const float ac = static_cast<float>(a * c);
  const float discriminant = static_cast<float>(b * b - ac);
  if (discriminant < 0.0f) {
    return 0;
  }
  const float at_max = static_cast<float>(a * tMax + b);
  if (at_max < 0.0f && at_max * at_max > discriminant) {
    return 0;
  }
  const float root = math::mathSqrt(static_cast<double>(discriminant));
  const float smaller = static_cast<float>(-b - static_cast<double>(root));
  float result;
  if (!(smaller < 0.0f)) {
    const float recip = Recip(a);
    const float sum = static_cast<float>(static_cast<double>(root) + b);
    result = -(recip * sum);
  } else {
    if (root > at_max || static_cast<double>(root) < b) {
      return 0;
    }
    const float recip = Recip(a);
    const float difference = static_cast<float>(static_cast<double>(root) - b);
    result = recip * difference;
  }
  *t = result;
  return 1;
}
DETIP_NATIVE(sub_82937EF0, SolveQuadratic);

// intrSweepSphereAABB(sphCentre, sphRadius, sphVelocity, aabbMin, aabbMax, aabbVelocity, tMax, contactT): 1 with
// *contactT the time the moving sphere first touches the moving box (0 when it already does), else 0. The centre is
// swept against the box grown by the radius; a hit on a face is final, one near an edge or a corner is refined with the
// box's edges as capsules and its nearest corner as a sphere.
int32_t intrSweepSphereAABB(const mlVec* sphCentre, double sphRadius, const mlVec* sphVelocity, const mlVec* aabbMin, const mlVec* aabbMax, const mlVec* aabbVelocity, double tMax, float* contactT) {
  mlVec velocity;
  mlVec offset;  // the centre from the nearest corner
  mlVec grown_max;
  mlVec grown_min;
  mlVec corner;
  float time;
  math::mathVecSub(sphVelocity, aabbVelocity, &velocity);
  const float speed_sq = math::mathVecLengthSq(&velocity);
  if (speed_sq < kEpsilon) {
    if (intrStaticSphereAABB(sphCentre, sphRadius, aabbMin, aabbMax) == 0) {
      return 0;
    }
    *contactT = 0.0f;
    return 1;
  }
  grown_max.x = static_cast<float>(static_cast<double>(aabbMax->x) + sphRadius);
  grown_max.y = static_cast<float>(static_cast<double>(aabbMax->y) + sphRadius);
  grown_max.z = static_cast<float>(static_cast<double>(aabbMax->z) + sphRadius);
  grown_min.x = static_cast<float>(static_cast<double>(aabbMin->x) - sphRadius);
  grown_min.y = static_cast<float>(static_cast<double>(aabbMin->y) - sphRadius);
  grown_min.z = static_cast<float>(static_cast<double>(aabbMin->z) - sphRadius);
  if (intrSweepPointAABB(sphCentre, sphVelocity, &grown_min, &grown_max, aabbVelocity, tMax, &time) == 0) {
    return 0;
  }
  if (intrStaticSphereAABB(sphCentre, sphRadius, aabbMin, aabbMax) != 0) {
    *contactT = 0.0f;
    return 1;
  }
  const float t = time;
  const float px = sphCentre->x + velocity.x * t;
  const float min_x = aabbMin->x;
  const float py = sphCentre->y + velocity.y * t;
  const float pz = sphCentre->z + velocity.z * t;
  uint32_t inside = 0;
  if (!(px < min_x) && !(px > aabbMax->x)) {
    inside = 1;
  }
  if (!(py < aabbMin->y) && !(py > aabbMax->y)) {
    inside = (inside + 1) & 0xFF;
  }
  if (!(pz < aabbMin->z) && !(pz > aabbMax->z)) {
    inside = (inside + 1) & 0xFF;
  }
  if (!(inside < 2)) {
    *contactT = t;
    return 1;
  }
  corner.x = NearerFace(min_x, aabbMax->x, px);
  corner.y = NearerFace(aabbMin->y, aabbMax->y, py);
  corner.z = NearerFace(aabbMin->z, aabbMax->z, pz);
  math::mathVecSub(sphCentre, &corner, &offset);
  time = static_cast<float>(tMax);
  bool found = false;
  const float radius_sq = static_cast<float>(sphRadius * sphRadius);
  // Edge along y: x and z.
  {
    const float a = LengthSqXZ(velocity);
    const float c = LengthSqXZ(offset) - radius_sq;
    found = EdgeHit(a, offset.x * velocity.x + offset.z * velocity.z, c, &time, sphCentre->y, velocity.y, aabbMin->y, aabbMax->y) || found;
  }
  // Edge along x: y and z.
  {
    const float c = offset.y * offset.y + offset.z * offset.z - radius_sq;
    found = EdgeHit(velocity.y * velocity.y + velocity.z * velocity.z, offset.y * velocity.y + offset.z * velocity.z, c, &time, sphCentre->x, velocity.x, aabbMin->x, aabbMax->x) || found;
  }
  // Edge along z: x and y.
  {
    const float c = offset.x * offset.x + offset.y * offset.y - radius_sq;
    found = EdgeHit(velocity.x * velocity.x + velocity.y * velocity.y, offset.x * velocity.x + offset.y * velocity.y, c, &time, sphCentre->z, velocity.z, aabbMin->z, aabbMax->z) || found;
  }
  if (found) {
    *contactT = time;
    return 1;
  }
  const float offset_sq = math::mathVecLengthSq(&offset);
  const float b = math::mathVecDot(&velocity, &offset);
  const float a = math::mathVecLengthSq(&velocity);
  return SolveQuadratic(a, b, offset_sq - radius_sq, tMax, contactT);
}
DETIP_NATIVE(sub_82937FC0, intrSweepSphereAABB);

// intrSweepSphereOBB(sphCentre, sphRadius, sphVelocity, obbCentre, obbHalfLengths, obbAxes, obbVelocity, tMax,
// contactT): intrSweepSphereAABB in the box's frame: the centre and the relative motion turned by the transposed axes,
// against a still box from -obbHalfLengths to obbHalfLengths.
int32_t intrSweepSphereOBB(const mlVec* sphCentre, double sphRadius, const mlVec* sphVelocity, const mlVec* obbCentre, const mlVec* obbHalfLengths, const float* obbAxes, const mlVec* obbVelocity, double tMax, float* contactT) {
  mlVec still;
  mlVec velocity;
  mlVec offset;
  mlVec local_centre;
  mlVec local_velocity;
  mlVec box_min;
  math::mathVecZero(&still);
  math::mathVecSub(sphVelocity, obbVelocity, &velocity);
  math::mathVecSub(sphCentre, obbCentre, &offset);
  maths::mtx33TransMultVec(obbAxes, &offset, &local_centre);
  maths::mtx33TransMultVec(obbAxes, &velocity, &local_velocity);
  math::mathVecNegate(obbHalfLengths, &box_min);
  return intrSweepSphereAABB(&local_centre, sphRadius, &local_velocity, &box_min, obbHalfLengths, &still, tMax, contactT);
}
DETIP_NATIVE(sub_82938478, intrSweepSphereOBB);

}  // namespace detip::native::intersect
