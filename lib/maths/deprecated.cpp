// deprecated, native: the maths library's old 3x3 matrix helpers.

#include "core/native.h"
#include "lib/maths/maths.h"

#pragma clang fp contract(off)

namespace detip::native::maths {

// mtx33TransMultVec(mtx, v, out): v times the transpose of mtx (nine floats, row major: each output the dot product of
// v with a row). Every input is read before out is written, so out may be v.
void mtx33TransMultVec(const float* mtx, const ml::mlVec* v, ml::mlVec* out) {
  const auto m = [mtx](int row, int column) { return mtx[row * 3 + column]; };
  const float x = v->x;
  const float y = v->y;
  const float z = v->z;
  const float outY = m(1, 2) * z + m(1, 0) * x + m(1, 1) * y;
  const float outZ = m(2, 2) * z + m(2, 0) * x + m(2, 1) * y;
  const float outX = m(0, 0) * x + m(0, 1) * y + m(0, 2) * z;
  *out = {outX, outY, outZ};
}
DETIP_NATIVE(sub_82B151A8, mtx33TransMultVec);

}  // namespace detip::native::maths
