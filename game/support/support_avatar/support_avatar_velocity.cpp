// support_avatar_velocity, native: whether an avatar is moving towards another.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_avatar/support_avatar_pending.h"
#include "game/support/support_avatar/support_avatar_support.h"
#include "ml/ml_pitch_yaw.h"

namespace detip::native::support {

using namespace avatar_support;

namespace {

constexpr float kTowardsAngle = std::bit_cast<float>(0x3F490FDBu);  // 0x821613E4: pi / 4

// The pinata body flag byte that says the avatar moves at all (body +1103, flag 63).
constexpr uint32_t kFlagMoves = 63;

// The first volume the test starts from: any surface, switch 1, its switch checked.
constexpr uint32_t kAnySurface = 0xFFFFFFFFu;
constexpr uint32_t kVolumeSwitch = 1;

}  // namespace

// supportAvatarVelocityIsTowardsAvatarXZ(avatar, other): whether the avatar's velocity on the ground points within 45
// degrees of the other avatar (from the centre of its first volume, or its position when it has none). 0 for an avatar
// whose body does not move.
uint32_t supportAvatarVelocityIsTowardsAvatarXZ(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other) {
  ml::mlVec velocity{avatar->velocity.x, 0.0f, avatar->velocity.z};
  if (PinataBodyOf(avatar)->pinataBody.flags[kFlagMoves] == 0) {
    return 0;
  }
  ml::mlVec from;
  const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, kAnySurface, 0, kVolumeSwitch, 1);
  if (volume != nullptr) {
    const anim::animPose_s* pose = avatar::avatarModelGetPose(avatar);
    db::meSphereTransform(reinterpret_cast<const db::dbModelVolume_s*>(volume), &avatar->_mtx.basis, pose, &from);
  } else {
    avatar::avatarPosGet(avatar, &from);
  }
  ml::mlVec to;
  avatar::avatarPosGet(other, &to);
  from = {to.x - from.x, 0.0f, to.z - from.z};
  const float angle = ml::mlVecAngleBetween(&velocity, &from);
  return angle > kTowardsAngle ? 0u : 1u;
}
DETIP_NATIVE(sub_8228A480, supportAvatarVelocityIsTowardsAvatarXZ);

}  // namespace detip::native::support
