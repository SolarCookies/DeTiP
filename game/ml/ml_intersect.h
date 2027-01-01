#pragma once

// ml_intersect, native: intersection tests of spheres, points, circles, cylinders and boxes, mostly on top of the
// intersection library's sweeps (stage 1 game/ml/ml_intersect.cpp).

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::ml {

int32_t mlIntersectStaticSphereWithCylinder(const mlVec* sphCentre, float sphRadius, const mlVec* cylBase, float cylRadius, float cylHeight);
int32_t mlIntersectMovingSphereWithSphere(const mlVec* centre1, float radius1, const mlVec* path1, const mlVec* centre2, float radius2, float* time);
int32_t mlIntersectMovingPointWithStaticSphereTime(const mlVec* from, const mlVec* dir, const mlVec* centre, float radius, float* time);
int32_t mlIntersectMovingSphereWithBox(const mlVec* sphereFrom, const mlVec* spherePath, float sphereRadius, const mlVec* boxCentre, const float* boxAxes, const mlVec* boxExtents, float* time);
int32_t mlIntersectMovingPointWithXZCircle(const mlVec* from, const mlVec* dir, const mlVec* centre, float radius, float* time);
void meGetNearestBoxCorner(mlVec* corner, const mlVec* point, const mlVec* direction, float halfX, float halfZ);
int32_t meIntersectWithNearBoxCorners(float* time, const mlVec* pointA, const mlVec* pointB, float radius, const mlVec* boxDirection, float halfX, float halfZ);
int32_t intrStaticSphereOBB(const mlVec* centre, float radius, const mlVec* boxCentre, const mlVec* boxExtents, const float* boxAxes);
int32_t mlIntersectMovingCircleWithBox(const mlVec* from, const mlVec* to, float radius, const mlVec* xAxis, const mlVec* zAxis, float halfX, float halfZ, float* time, uint32_t* side);
int32_t mlIntersectMovingSphereWithTriangle(const mlVec* v0, const mlVec* v1, const mlVec* v2, const mlVec* centre, const mlVec* vel, float radius, mlVec* normal, float* time);

}  // namespace detip::native::ml
