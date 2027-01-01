// texanim, native: the texture animation drivers a skeleton carries after its joints.

#include "lib/skeleton/skeleton.h"

#include "core/native.h"

namespace detip::native::skeleton {

// skeletonGetNumTexanimDrivers(skel): the texanim drivers.
uint16_t skeletonGetNumTexanimDrivers(const skeleton* skel) {
  return skel->numTexanimDrivers;
}
DETIP_NATIVE(sub_829357A8, skeletonGetNumTexanimDrivers);

// skeletonSetNumTexanimDrivers(skel, count): sets the texanim drivers and recounts the extra channels.
void skeletonSetNumTexanimDrivers(skeleton* skel, uint16_t count) {
  const uint16_t custom = skel->numCustomChannels;
  const uint16_t blend_shapes = skel->numBlendShapes;
  skel->numTexanimDrivers = count;
  skel->numExtraChannels = static_cast<uint16_t>(custom + blend_shapes + count);
}
DETIP_NATIVE(sub_829357B0, skeletonSetNumTexanimDrivers);

}  // namespace detip::native::skeleton
