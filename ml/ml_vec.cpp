// ml_vec, native: vectors.

#include "ml/ml_vec.h"

#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ml {

// mlVec4Lerp(out, a, b, t): a + (b - a) * t per component. out may be a or b.
void mlVec4Lerp(mlVec4* out, const mlVec4* a, const mlVec4* b, float t) {
  *out = {a->x + (b->x - a->x) * t, a->y + (b->y - a->y) * t, a->z + (b->z - a->z) * t, a->w + (b->w - a->w) * t};
}
DETIP_NATIVE(sub_82243390, mlVec4Lerp);

// mlVec3Cross(out, a, b): a x b. Every input is read before out is written, so out may be a or b.
void mlVec3Cross(mlVec* out, const mlVec* a, const mlVec* b) {
  const mlVec place = Cross(*a, *b);
  *out = place;
}
DETIP_NATIVE(sub_8224C2C0, mlVec3Cross);

}  // namespace detip::native::ml
