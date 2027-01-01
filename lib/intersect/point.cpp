// point, native: the intersection library's swept point tests: a moving point against a moving sphere, triangle, box and
// oriented box, each giving the first time of contact.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "lib/intersect/intersect.h"
#include "math/math_scalar.h"
#include "math/math_scalar_b4.h"
#include "math/math_vec.h"
#include "core/native.h"

namespace detip::native::intersect {

namespace {

constexpr float kEpsilon = std::bit_cast<float>(0x358637BDu);          // 0x82161240: 1e-6
constexpr float kNegativeEpsilon = std::bit_cast<float>(0xB58637BDu);  // 0x82049918: -1e-6
constexpr float kParallel = std::bit_cast<float>(0x3A03126Fu);         // 0x82161918: 5e-4, relative to the determinant
constexpr float kFltMin = std::bit_cast<float>(0x00800000u);           // 0x821614E8
constexpr float kFltMax = std::bit_cast<float>(0x7F7FFFFFu);           // 0x82161304

// The component of a vector by axis, 0 to 2.
float Axis(const mlVec* v, int axis) {
  return axis == 0 ? v->x : axis == 1 ? v->y : v->z;
}

}  // namespace

// intrSweepPointSphere(pntPosition, pntVelocity, sphCentre, sphRadius, sphVelocity, tMax, contactT): 1 with *contactT
// the time the point meets the sphere (their relative motion, the earlier root; 0 for a point already inside and not
// moving relatively), else 0. A root before 0 is rejected only when the library switch says so; tMax only rules out a
// sphere the point moves away from before reaching.
int32_t intrSweepPointSphere(const mlVec* pntPosition, const mlVec* pntVelocity, const mlVec* sphCentre, double sphRadius, const mlVec* sphVelocity, double tMax, float* contactT) {
  mlVec offset;
  mlVec velocity;
  math::mathVecSub(pntPosition, sphCentre, &offset);
  math::mathVecSub(pntVelocity, sphVelocity, &velocity);
  const float a = math::mathVecLengthSq(&velocity);
  const float offset_sq = math::mathVecLengthSq(&offset);
  const float c = static_cast<float>(offset_sq - sphRadius * sphRadius);
  if (a < kEpsilon) {
    if (c > 0.0f) {
      return 0;
    }
    *contactT = 0.0f;
    return 1;
  }
  const float b = math::mathVecDot(&offset, &velocity);
  if (b > 0.0f && c > 0.0f) {
    return 0;
  }
  const float discriminant = b * b - c * a;
  if (discriminant < 0.0f) {
    return 0;
  }
  const float at_max = static_cast<float>(a * tMax + b);
  if (at_max < 0.0f && at_max * at_max > discriminant) {
    return 0;
  }
  const float root = math::mathSqrt(discriminant);
  const float t = -((root + b) / a);
  if (g_intrRejectNegativeTimes != 0 && t < 0.0f) {
    return 0;
  }
  *contactT = t;
  return 1;
}
DETIP_NATIVE(sub_829375C8, intrSweepPointSphere);

// intrSweepPointTriangle(pntPosition, pntVelocity, triVertex0, triVertex1, triVertex2, triVelocity, tMax, contactT, u,
// v): 1 with the time and the barycentric u and v where the moving point crosses the moving triangle, else 0. A back
// facing triangle is only hit while g_intrTwoSidedTriangles is 0.
int32_t intrSweepPointTriangle(const mlVec* pntPosition, const mlVec* pntVelocity, const mlVec* triVertex0, const mlVec* triVertex1, const mlVec* triVertex2, const mlVec* triVelocity, double tMax, float* contactT, float* u, float* v) {
  mlVec edge0;
  mlVec edge1;
  mlVec velocity;
  mlVec p;
  mlVec offset;
  mlVec q;
  math::mathVecSub(triVertex1, triVertex0, &edge0);
  math::mathVecSub(triVertex2, triVertex0, &edge1);
  math::mathVecSub(pntVelocity, triVelocity, &velocity);
  math::mathVecCross(&velocity, &edge1, &p);
  const float det = math::mathVecDot(&edge0, &p);
  const float tolerance = static_cast<float>(math::mathAbs(det) * kParallel);
  float along_u;
  float along_v;
  float along_t;
  if (det < tolerance) {
    if (g_intrTwoSidedTriangles != 0 || det > kNegativeEpsilon) {
      return 0;
    }
    math::mathVecSub(pntPosition, triVertex0, &offset);
    along_u = math::mathVecDot(&offset, &p);
    if (along_u > tolerance) {
      return 0;
    }
    const float limit = det - tolerance;
    if (along_u < limit) {
      return 0;
    }
    math::mathVecCross(&offset, &edge0, &q);
    along_v = math::mathVecDot(&velocity, &q);
    if (along_v > tolerance || along_v + along_u < limit) {
      return 0;
    }
    along_t = math::mathVecDot(&edge1, &q);
    if (along_t < static_cast<float>(det * tMax - tolerance) || along_t > tolerance) {
      return 0;
    }
  } else {
    if (det < kEpsilon) {
      return 0;
    }
    math::mathVecSub(pntPosition, triVertex0, &offset);
    along_u = math::mathVecDot(&offset, &p);
    const float negative = -tolerance;
    if (along_u < negative) {
      return 0;
    }
    const float limit = tolerance + det;
    if (along_u > limit) {
      return 0;
    }
    math::mathVecCross(&offset, &edge0, &q);
    along_v = math::mathVecDot(&velocity, &q);
    if (along_v < negative || along_v + along_u > limit) {
      return 0;
    }
    along_t = math::mathVecDot(&edge1, &q);
    if (along_t > static_cast<float>(det * tMax + tolerance) || along_t < negative) {
      return 0;
    }
  }
  const float inverse = math::mathRecip(det);
  const float t = inverse * along_t;
  if (t < 0.0f) {
    return 0;
  }
  *contactT = t;
  *u = inverse * along_u;
  *v = inverse * along_v;
  return 1;
}
DETIP_NATIVE(sub_829376E0, intrSweepPointTriangle);

// intrSweepPointAABBInterval(pntPosition, pntVelocity, aabbMin, aabbMax, aabbVelocity, tLo, tHi): narrows [*tLo, *tHi]
// to the times the moving point is inside the moving box, slab by slab. 0 when the point moves parallel to a slab
// outside it, else 1 (the interval may have come out empty).
int32_t intrSweepPointAABBInterval(const mlVec* pntPosition, const mlVec* pntVelocity, const mlVec* aabbMin, const mlVec* aabbMax, const mlVec* aabbVelocity, float* tLo, float* tHi) {
  mlVec velocity;
  math::mathVecSub(pntVelocity, aabbVelocity, &velocity);
  for (int axis = 0; axis < 3; ++axis) {
    const float speed = Axis(&velocity, axis);
    const float origin = Axis(pntPosition, axis);
    if (math::mathAbs(speed) > kEpsilon) {
      const float recip = math::mathRecip(speed);
      const float t0 = (Axis(aabbMin, axis) - origin) * recip;
      const float t1 = (Axis(aabbMax, axis) - origin) * recip;
      const float current_lo = *tLo;
      if (t0 > t1) {
        if (t1 > current_lo) {
          *tLo = t1;
        }
        *tHi = std::min(*tHi, t0);
      } else {
        if (t0 > current_lo) {
          *tLo = t0;
        }
        *tHi = std::min(*tHi, t1);
      }
    } else if (Axis(aabbMin, axis) > origin || Axis(aabbMax, axis) < origin) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_82937918, intrSweepPointAABBInterval);

// intrSweepPointAABB(pntPosition, pntVelocity, aabbMin, aabbMax, aabbVelocity, tMax, t): 1 with *t the time the moving
// point enters the moving box within [0, tMax], else 0.
int32_t intrSweepPointAABB(const mlVec* pntPosition, const mlVec* pntVelocity, const mlVec* aabbMin, const mlVec* aabbMax, const mlVec* aabbVelocity, double tMax, float* t) {
  float t_hi = static_cast<float>(tMax);
  float t_lo = 0.0f;
  if (intrSweepPointAABBInterval(pntPosition, pntVelocity, aabbMin, aabbMax, aabbVelocity, &t_lo, &t_hi) == 0) {
    return 0;
  }
  if (t_lo > t_hi || static_cast<double>(t_lo) > tMax || t_hi < 0.0f || t_lo < 0.0f) {
    return 0;
  }
  *t = t_lo;
  return 1;
}
DETIP_NATIVE(sub_82937B40, intrSweepPointAABB);

// intrSweepPointOBB(pntPosition, pntVelocity, obbCentre, obbHalfLengths, obbAxes, obbVelocity, tMax, contactT): 1 with
// *contactT the time the moving point enters the moving oriented box within tMax (before 0 too, unless the library
// switch rejects it), slab by slab along the box's axes (the columns of the 3x3 obbAxes), else 0.
int32_t intrSweepPointOBB(const mlVec* pntPosition, const mlVec* pntVelocity, const mlVec* obbCentre, const mlVec* obbHalfLengths, const float* obbAxes, const mlVec* obbVelocity, double tMax, float* contactT) {
  mlVec velocity;
  mlVec offset;  // the centre from the point
  math::mathVecSub(pntVelocity, obbVelocity, &velocity);
  math::mathVecSub(obbCentre, pntPosition, &offset);
  float t_lo = 0;
  float t_hi = 0;
  for (int axis = 0; axis < 3; ++axis) {
    const float m0 = obbAxes[axis];
    const float m1 = obbAxes[axis + 3];
    const float m2 = obbAxes[axis + 6];
    const float speed = m2 * velocity.z + m0 * velocity.x + m1 * velocity.y;
    const float distance = m2 * offset.z + m0 * offset.x + m1 * offset.y;
    const float h = Axis(obbHalfLengths, axis);
    if (math::mathAbs(speed) > kEpsilon) {
      const float recip = math::mathRecip(speed);
      const float t0 = (h + distance) * recip;
      const float t1 = (distance - h) * recip;
      if (axis == 0) {
        t_lo = std::min(t0, t1);
        t_hi = std::max(t1, t0);
      } else if (t0 > t1) {
        t_lo = std::max(t_lo, t1);
        t_hi = std::min(t_hi, t0);
      } else {
        t_lo = std::max(t_lo, t0);
        t_hi = std::min(t_hi, t1);
      }
      if (t_lo > t_hi || t_hi < 0.0f || static_cast<double>(t_lo) > tMax) {
        return 0;
      }
    } else {
      if (h + distance < 0.0f || h < distance) {
        return 0;
      }
      if (axis == 0) {
        t_lo = kFltMin;
        t_hi = kFltMax;
      }
    }
  }
  if (g_intrRejectNegativeTimes != 0 && t_lo < 0.0f) {
    return 0;
  }
  *contactT = t_lo;
  return 1;
}
DETIP_NATIVE(sub_82937BD8, intrSweepPointOBB);

}  // namespace detip::native::intersect
