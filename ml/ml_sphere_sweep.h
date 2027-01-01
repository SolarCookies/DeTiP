#pragma once

// ml_sphere_sweep, native: a moving sphere against a triangle (mlIntersectMovingSphereWithTriangleVMX, which the
// original inlines into the tests of the trihit primitives and of the diggable surface).

#include "ml/ml_types.h"

namespace detip::native::ml {

// The sphere's sweep: its centre at the start, the path to the end and the radius.
struct SphereSweep {
  mlVec from;
  mlVec path;
  float radius;
};

// The sphere against triangle (a, b, c): whether it touches, and then when along the path (0 to 1) and the normal of
// the contact. None when the triangle faces away along the path. Moving towards its face, the face is tried first:
// where the sphere's leading point (from less radius times the unit normal) crosses the triangle within the path, that
// is the contact, its normal the unit normal. Otherwise the three edges and then the three corners are tried, and the
// earliest touch wins (on a tie the first), its normal the direction from the touched point to the centre over the
// radius. Retail quirk: the face's time is written as soon as it is worked out, so a face the leading point misses
// leaves it in time even without a contact.
bool SweepSphereTriangle(const SphereSweep& sweep, const mlVec& a, const mlVec& b, const mlVec& c, float* time, mlVec* normal);

}  // namespace detip::native::ml
