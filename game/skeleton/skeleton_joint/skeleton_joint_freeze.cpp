// skeleton_joint_freeze, native: a joint frozen in place: on its start the matrix it would have is kept, afterwards it
// keeps it.

#include "game/skeleton/skeleton.h"
#include "game/skeleton/skeleton_pending.h"
#include "core/native.h"

namespace detip::native::skeleton {

// skeletonJointFreezeCallback(parent, local, world, build, joint, index): the joint callback of a freeze joint. When the
// joint's effect is being reset or blended to the animation, the frozen matrix becomes the joint's world matrix (local
// times parent); otherwise the local matrix is made to give the frozen one. The joint asset is the index'th entry of
// the active joint map's user data; the original reads guest address 8 for the list without a map, which the callback
// is never reached without.
void skeletonJointFreezeCallback(const ml::mlMtx44* parent, ml::mlMtx44* local, ml::mlMtx44* world, void* data, [[maybe_unused]] uint32_t joint, uint32_t index) {
  skeletonBuild_s* build = static_cast<skeletonBuild_s*>(data);
  const skeletonJointCommon_s* asset = skeletonJointMapUserData<const skeletonJointCommon_s>(build->activeJointMap, index);
  const uint32_t effects = asset->effectsMask;
  skeletonBuildFreezeJoint_s* freeze = reinterpret_cast<skeletonBuildFreezeJoint_s*>(build->freezeJoint.base + build->freezeJoint.blockSize * asset->jointUID);
  const uint32_t start = (build->resetCurrentRot & effects) != 0 || (build->blendToAnim & effects) != 0 ? 1 : 0;
  freeze->start = start;
  ml::mlMtx44* frozen = &freeze->freezeMtx;
  if (start != 0) {
    d3dx::D3DXMatrixMultiply(world, local, parent);
    if (world != frozen) {
      *frozen = *world;
    }
    return;
  }
  ml::mlMtx44 inverse;
  d3dx::D3DXMatrixInverse(&inverse, nullptr, parent);
  d3dx::D3DXMatrixMultiply(local, world, &inverse);
  if (frozen != world) {
    *world = *frozen;
  }
}
DETIP_NATIVE(sub_822842D8, skeletonJointFreezeCallback);

}  // namespace detip::native::skeleton
