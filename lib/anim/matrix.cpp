// matrix, native: building the world matrices of the skeleton an animation state poses.

#include "lib/anim/anim.h"

#include "lib/skeleton/skeleton.h"
#include "core/native.h"

namespace detip::native::anim {

// animBuildMatrices(anim): skeletonBuildMatrices of the posed skeleton.
void animBuildMatrices(const animState* anim) {
  skeleton::skeletonBuildMatrices(anim->skeleton);
}
DETIP_NATIVE(sub_82927CB8, animBuildMatrices);

}  // namespace detip::native::anim
