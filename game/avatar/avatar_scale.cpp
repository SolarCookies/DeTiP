// avatar_scale, native: an avatar's scale, kept above a minimum.

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "ml/ml_fpu.h"

namespace detip::native::avatar {

namespace {

constexpr float kMinScale = std::bit_cast<float>(0x3727C5ACu);  // 1e-5, 0x821613DC

// The larger of value and the minimum (fsel: the minimum when it is not below value; a NaN value is kept).
float AtLeastMin(float value) {
  return std::max(value, kMinScale);
}

}  // namespace

// avatarScaleSetVec(inst, scale): the avatar's scale, each axis at least 1e-5; when it changed the matrices are
// invalidated and the scale dirtied.
void avatarScaleSetVec(avatarInst_s* inst, const mlVec* scale) {
  const float x = scale->x;
  mlVec& current = inst->scale;
  if (x == current.x && scale->y == current.y && scale->z == current.z) {
    return;
  }
  const uint32_t flags = inst->objectInstance._netsync.actualDirtyFlags | kDirtyScale;
  current.x = AtLeastMin(x);
  current.y = AtLeastMin(scale->y);
  current.z = AtLeastMin(scale->z);
  inst->_mtx.isValid = 0;
  inst->objectInstance._netsync.actualDirtyFlags = flags;
}
DETIP_NATIVE(sub_821EC398, avatarScaleSetVec);

}  // namespace detip::native::avatar
