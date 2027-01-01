#pragma once

// prim, native: functions the prim module calls that have no native version yet. Declared only.

#include "ml/ml_types.h"

namespace detip::native::render {

// render_D3DXMatrixMultiply(out, a, b) (sub_827113F0): out = a * b, out may be a or b. Returns out.
ml::mlMtx44* render_D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

}  // namespace detip::native::render
