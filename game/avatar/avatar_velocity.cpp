// avatar_velocity, native: an avatar's velocity, dirtied for the net sync when it changes noticeably, and its
// countdowns.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_b3.h"

namespace detip::native::avatar {

namespace {

constexpr float kVelocityTolerance = std::bit_cast<float>(0x3C23D70Au);  // 0.01, 0x820E62A4: the change that is noticed

}  // namespace

// avatarTimerCountDown(inst, timer): the avatar's countdown at timer run down by the tick, to 0 at the least (name
// proposed; no beta counterpart): 1 when it reached 0 now, 0 when it was not running or still runs. A timer runs while
// its word is not 0, so -0 counts as running.
int32_t avatarTimerCountDown(avatarInst_s* inst, float* timer) {
  uint32_t word;
  std::memcpy(&word, timer, sizeof(word));
  if (word == 0) {
    return 0;
  }
  const float left = *timer - inst->_timer.secs;
  const float value = std::max(left, 0.0f);
  *timer = value;
  return value == 0.0f ? 1 : 0;
}
DETIP_NATIVE(sub_821ED1A8, avatarTimerCountDown);

// avatarVelocitySet(inst, velocity): the avatar's velocity, dirtied unless nearly the old one.
void avatarVelocitySet(avatarInst_s* inst, const mlVec* velocity) {
  if (!ml::mlVecIsNearlyEqual(velocity, &inst->velocity, kVelocityTolerance)) {
    inst->objectInstance._netsync.actualDirtyFlags |= kDirtyVelocity;
  }
  inst->velocity = *velocity;
}
DETIP_NATIVE(sub_821ED1E8, avatarVelocitySet);

}  // namespace detip::native::avatar
