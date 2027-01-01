#pragma once

// ml_intersect, native: what the intersection tests call that has no native version yet.

#include "ml/ml_types.h"

namespace detip::native::d3dx {

// D3DXMatrixInverse(out, determinant, m) (render_mlMtxInverse, sub_82711658): the inverse of m, null when it has none.
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx
