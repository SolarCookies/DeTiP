// skeleton_lookat_rest, native: the look at targets of an actor put into its frame (stage 1
// game/skeleton/skeleton_lookat.cpp's skeletonLookAtUpdate).

#include "game/skeleton/skeleton_lookat_rest.h"

#include "core/native.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/avatar/avatar_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::skeleton {

namespace {

constexpr uint32_t kLookAts = 4;

// A look at target put into the avatar's frame (its inverse basis), at its lookAtPosLocal.
void ToAvatarFrame(skeletonLookAtBuild_s* lookAt, const avatar::avatarInst_s* avatar) {
  lookAt->lookAtPosLocal = TransformPoint(lookAt->lookAtPos, avatar->_mtx.invBasis);
}

}  // namespace

// skeletonLookAtUpdate(build, avatar): the targets of the active joint map's look at effects put into the avatar's
// frame. The avatar's position is asked for and not used, as the original does.
void skeletonLookAtUpdate(skeletonBuild_s* build, const avatar::avatarInst_s* avatar) {
  const skeletonJointMap_s* const map = build->activeJointMap;
  if (map == nullptr) {
    return;
  }
  const uint32_t effects = map->effectsMask;
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  for (uint32_t i = 0; i < kLookAts; ++i) {
    if ((effects & (1u << i)) != 0) {
      ToAvatarFrame(&build->lookAt[i], avatar);
    }
  }
}
DETIP_NATIVE(sub_822851E0, skeletonLookAtUpdate);

}  // namespace detip::native::skeleton
