// mask, native: the joints a skeleton's mask buffer leaves out of building.

#include "lib/skeleton/skeleton.h"

#include "core/native.h"

namespace detip::native::skeleton {

// skeletonIsJointMasked(skel, joint): 1 when the mask buffer is set for joint, 0 without a mask buffer.
uint32_t skeletonIsJointMasked(const skeleton* skel, uint32_t joint) {
  const uint8_t* mask = skel->maskBuffer;
  if (mask != nullptr && mask[joint] != 0) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_829366B0, skeletonIsJointMasked);

}  // namespace detip::native::skeleton
