// ml_quat, native: quaternions.

#include "ml/ml_quat.h"

#include "core/native.h"

namespace detip::native::ml {

// mlQuatIdentity(out): the identity rotation, (0, 0, 0, 1).
void mlQuatIdentity(mlQuat* out) {
  out->x = 0.0f;  // 0x82000AC0
  out->y = 0.0f;
  out->z = 0.0f;
  out->w = 1.0f;  // 0x82000AB0
}
DETIP_NATIVE(sub_8292A8E8, mlQuatIdentity);

}  // namespace detip::native::ml
