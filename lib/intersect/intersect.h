#pragma once

// intersect, the intersection library, native (stage 2): static tests (a point in a triangle, a sphere against a box or
// a triangle), swept tests (a moving point or sphere against moving shapes, giving the first time of contact) and the
// inexact frustum tests.
//
// Scalars the original takes in f registers and keeps in double (a radius, tMax, the quadratic's coefficients) stay
// double here, as stage 1 has them. A frustum is the maths library's ml::mlFrustum_s (six planes at +0x48).

#include <cstdint>

#include "ml/ml_isect.h"
#include "ml/ml_types.h"

namespace detip::native::intersect {

using ml::mlFrustum_s;
using ml::mlVec;
using ml::mlVec4;

// The library's switches (guest words, nonzero for on). Retail only ever reads them, so they stay 0 there.
// g_intrTwoSidedTriangles (0x82BFA850): intrSweepPointTriangle rejects a back facing triangle when it is set, and hits
// one when it is 0 (stage 1's name; the code does the opposite of what the name says).
inline int32_t g_intrTwoSidedTriangles = 0;
// g_intrRejectNegativeTimes (0x82BFA854): intrSweepPointSphere and intrSweepPointOBB reject a contact before time 0.
inline int32_t g_intrRejectNegativeTimes = 0;
// g_intrRejectNegativeEdgeTimes (0x82BFA85C): intrSweepSphereAABB rejects an edge contact before time 0.
inline int32_t g_intrRejectNegativeEdgeTimes = 0;

// static.cpp
int32_t PtIn2DTri(float ai, float aj, float bi, float bj, float xi, float xj);
int32_t intrStaticSphereAABB(const mlVec* sphCentre, double sphRadius, const mlVec* aabbMin, const mlVec* aabbMax);
int32_t PtIn3DTri(const mlVec* point, const mlVec* e0, const mlVec* e1, const mlVec* triNormal);
int32_t intrStaticSphereTriangleNearestFeatureFast(const mlVec* sphCentre, double sphRadius, const mlVec* triVertex0, const mlVec* triVertex1, const mlVec* triVertex2, mlVec* feature);
int32_t intrStaticSphereTriangle(const mlVec* sphCentre, double sphRadius, const mlVec* triVertex0, const mlVec* triVertex1, const mlVec* triVertex2);

// point.cpp
int32_t intrSweepPointSphere(const mlVec* pntPosition, const mlVec* pntVelocity, const mlVec* sphCentre, double sphRadius, const mlVec* sphVelocity, double tMax, float* contactT);
int32_t intrSweepPointTriangle(const mlVec* pntPosition, const mlVec* pntVelocity, const mlVec* triVertex0, const mlVec* triVertex1, const mlVec* triVertex2, const mlVec* triVelocity, double tMax, float* contactT, float* u, float* v);
int32_t intrSweepPointAABBInterval(const mlVec* pntPosition, const mlVec* pntVelocity, const mlVec* aabbMin, const mlVec* aabbMax, const mlVec* aabbVelocity, float* tLo, float* tHi);
int32_t intrSweepPointAABB(const mlVec* pntPosition, const mlVec* pntVelocity, const mlVec* aabbMin, const mlVec* aabbMax, const mlVec* aabbVelocity, double tMax, float* t);
int32_t intrSweepPointOBB(const mlVec* pntPosition, const mlVec* pntVelocity, const mlVec* obbCentre, const mlVec* obbHalfLengths, const float* obbAxes, const mlVec* obbVelocity, double tMax, float* contactT);

// sphere.cpp
int32_t SolveQuadratic(double a, double b, double c, double tMax, float* t);
int32_t intrSweepSphereAABB(const mlVec* sphCentre, double sphRadius, const mlVec* sphVelocity, const mlVec* aabbMin, const mlVec* aabbMax, const mlVec* aabbVelocity, double tMax, float* contactT);
int32_t intrSweepSphereOBB(const mlVec* sphCentre, double sphRadius, const mlVec* sphVelocity, const mlVec* obbCentre, const mlVec* obbHalfLengths, const float* obbAxes, const mlVec* obbVelocity, double tMax, float* contactT);

// frustum.cpp
int32_t intrStaticFrustumSphereInexact(const mlFrustum_s* frustum, const mlVec* sphCentre, double sphRadius, uint8_t* cullPlaneIdxPtr);
void plane3dTransform(const float* mtx, const mlVec* translation, const mlVec4* plane, mlVec4* out);
int32_t intrStaticFrustumAABBInexact(const mlFrustum_s* frustum, const mlVec* AABBMin, const mlVec* AABBMax, uint8_t* cullPlaneIdxPtr);
int32_t intrStaticFrustumOBBInexact(const mlFrustum_s* frustum, const mlVec* centre, const mlVec* halfExtents, const float* mtx, uint8_t* cullPlaneIdxPtr);

}  // namespace detip::native::intersect
