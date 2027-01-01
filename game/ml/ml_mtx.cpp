// ml_mtx, native: 4x4 matrices.

#include "game/ml/ml_mtx.h"

#include "core/native.h"

namespace detip::native::ml {

// mlMtxIdentity(mtx): the identity matrix.
void mlMtxIdentity(mlMtx44* mtx) {
  for (int row = 0; row < 4; ++row) {
    for (int column = 0; column < 4; ++column) {
      mtx->m[row][column] = row == column ? 1.0f : 0.0f;
    }
  }
}
DETIP_NATIVE(sub_82247168, mlMtxIdentity);

}  // namespace detip::native::ml
