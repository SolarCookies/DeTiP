// skeleton, native: the skeleton an animation state poses.

#include "lib/anim/anim.h"
#include "core/native.h"

namespace detip::native::anim {

// animGetSkeleton(anim, skel): *skel is the posed skeleton.
void animGetSkeleton(const animState* anim, skeleton::skeleton** skel) {
  *skel = anim->skeleton;
}
DETIP_NATIVE(sub_82927A20, animGetSkeleton);

}  // namespace detip::native::anim
