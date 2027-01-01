// ml_mtx_b1, native: matrices, their basis (the first three rows) and building one from a translation, a rotation and
// a scale.

#include "ml/ml_mtx_b1.h"

#include <cmath>

#include "math/math_trig.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"

namespace detip::native::ml {

// mlMtxBasisMeRescale(m): each basis row of m scaled to unit length by mlFastInvSqrt of its squared length; a zero row
// stays zero.
void mlMtxBasisMeRescale(mlMtx44* m) {
  for (int row = 0; row < 3; ++row) {
    const float length_sq = LengthSq(Row(*m, row));
    const float scale = length_sq == 0.0f ? 1.0f : mlFastInvSqrt(length_sq);
    for (int column = 0; column < 3; ++column) {
      m->m[row][column] *= scale;
    }
  }
}
DETIP_NATIVE(sub_82246490, mlMtxBasisMeRescale);

// mlMtxBasisZeroRotation(m): the basis of m replaced by the diagonal of its row lengths, keeping its scale but not its
// rotation.
void mlMtxBasisZeroRotation(mlMtx44* m) {
  for (int row = 0; row < 3; ++row) {
    const float length = Length(Row(*m, row));
    for (int column = 0; column < 3; ++column) {
      m->m[row][column] = row == column ? length : 0.0f;
    }
  }
}
DETIP_NATIVE(sub_822465E8, mlMtxBasisZeroRotation);

// mlMtxFromTransRotScale(out, inverse, trans, rot, scale): out = scale * rotation(rot) * translation(trans), and, unless
// inverse is null, inverse its inverse: the transposed basis divided by the squared scales and the negated translation
// taken through it. Proposed name.
void mlMtxFromTransRotScale(mlMtx44* out, mlMtx44* inverse, const mlVec* trans, const mlRot_s* rot, const mlVec* scale) {
  mlMtxRotationPYR(out, rot);
  const float scales[3] = {scale->x, scale->y, scale->z};
  for (int row = 0; row < 3; ++row) {
    for (int column = 0; column < 3; ++column) {
      out->m[row][column] *= scales[row];
    }
  }
  out->m[3][0] = trans->x;
  out->m[3][1] = trans->y;
  out->m[3][2] = trans->z;
  if (inverse == nullptr) {
    return;
  }

  *inverse = {};
  for (int row = 0; row < 3; ++row) {
    const float inverse_square = 1.0f / (scales[row] * scales[row]);
    for (int column = 0; column < 3; ++column) {
      inverse->m[column][row] = out->m[row][column] * inverse_square;
    }
  }
  const mlVec back = -TransformVector(*trans, *inverse);
  inverse->m[3][0] = back.x;
  inverse->m[3][1] = back.y;
  inverse->m[3][2] = back.z;
  inverse->m[3][3] = 1.0f;
}
DETIP_NATIVE(sub_82246790, mlMtxFromTransRotScale);

}  // namespace detip::native::ml
