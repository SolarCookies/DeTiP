// mtx44, native: the maths library's 4x4 matrices, row vectors (a point times the matrix). The guest works them in
// VMX under its own flush to zero mode; host code keeps denormals, as everywhere native.

#include "lib/maths/mtx44.h"

#include "core/native.h"
#include "core/native_alloc.h"

#pragma clang fp contract(off)

namespace detip::native::maths {

// The guest's identity matrix is data at 0x820482A0. Skeletons point at it through a Ptr, so the native one lives in the
// native arena: made there on first use and never freed.
const mlMtx44* Mtx44Identity() {
  static const mlMtx44* const identity = [] {
    mlMtx44* matrix = New<mlMtx44>();
    for (int i = 0; i < 4; ++i) {
      matrix->m[i][i] = 1.0f;
    }
    return matrix;
  }();
  return identity;
}

namespace {

// vmsum4fp as the generated code's dpps over all lanes rounds it: each product rounded, then w + z and y + x, then
// their sum. a and b are four floats, x first.
float Dot4(const float (&a)[4], const float (&b)[4]) {
  const float px = a[0] * b[0], py = a[1] * b[1], pz = a[2] * b[2], pw = a[3] * b[3];
  return (pw + pz) + (py + px);
}

}  // namespace

// mtx44Concat(a, b, out): out = b * a, each element the dot product of a row of b with a column of a. Both are read
// whole before out is written, so out may be either. The rows are written 1, 2, 3, then 0.
void mtx44Concat(const mlMtx44* a, const mlMtx44* b, mlMtx44* out) {
  float columns[4][4];
  for (int k = 0; k < 4; ++k) {
    for (int row = 0; row < 4; ++row) {
      columns[k][row] = a->m[row][k];
    }
  }
  float rows[4][4];
  for (int i = 0; i < 4; ++i) {
    for (int k = 0; k < 4; ++k) {
      rows[i][k] = b->m[i][k];
    }
  }
  float product[4][4];
  for (int i = 0; i < 4; ++i) {
    for (int k = 0; k < 4; ++k) {
      product[i][k] = Dot4(rows[i], columns[k]);
    }
  }
  constexpr int kStoreOrder[4] = {1, 2, 3, 0};
  for (int i : kStoreOrder) {
    for (int k = 0; k < 4; ++k) {
      out->m[i][k] = product[i][k];
    }
  }
}
DETIP_NATIVE(sub_82929E58, mtx44Concat);

// Stage 1 not verified yet.
// mtx44Quat(out, q): the rotation matrix of the unit quaternion q, its translation row (0, 0, 0, 1). Every product is
// of one component and twice another (q + q), and the diagonal is 1 less two squares, subtracted in turn, as the
// original orders them. q is read whole first; the rows are written 3, 2, 0, 1. The guest drops the low four bits of
// out's address (an aligned store); a native out is taken as aligned.
void mtx44Quat(mlMtx44* out, const mlQuat* q) {
  const float x = q->x, y = q->y, z = q->z, w = q->w;
  const float x2 = x + x, y2 = y + y, z2 = z + z;
  const float xx = x * x2, yy = y * y2, zz = z * z2;
  const float xz = x * z2, xy = x * y2, yz = y * z2;
  const float wy = w * y2, wz = w * z2, wx = w * x2;
  out->m[3][0] = 0.0f;
  out->m[3][1] = 0.0f;
  out->m[3][2] = 0.0f;
  out->m[3][3] = 1.0f;
  out->m[2][0] = xz + wy;
  out->m[2][1] = yz - wx;
  out->m[2][2] = (1.0f - xx) - yy;
  out->m[2][3] = 0.0f;
  out->m[0][0] = (1.0f - yy) - zz;
  out->m[0][1] = xy + wz;
  out->m[0][2] = xz - wy;
  out->m[0][3] = 0.0f;
  out->m[1][0] = xy - wz;
  out->m[1][1] = (1.0f - xx) - zz;
  out->m[1][2] = yz + wx;
  out->m[1][3] = 0.0f;
}
DETIP_NATIVE(sub_82929F28, mtx44Quat);

}  // namespace detip::native::maths
