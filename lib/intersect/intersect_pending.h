#pragma once

// intersect, native: functions the intersection library calls that have no native version yet (both are decompiled in
// stage 1 lib/maths). Declared only.

#include "ml/ml_types.h"

namespace detip::native::maths {

// plane3dDistanceToPoint(plane, point) (sub_82B15178): the signed distance of point from plane (a, b, c, d), the dot
// product less d.
float plane3dDistanceToPoint(const ml::mlVec4* plane, const ml::mlVec* point);

// mtx33TransMultVec(mtx, v, out) (sub_82B151A8): v times the transpose of the 3x3 matrix mtx (nine floats, row major);
// out may be v.
void mtx33TransMultVec(const float* mtx, const ml::mlVec* v, ml::mlVec* out);

}  // namespace detip::native::maths
