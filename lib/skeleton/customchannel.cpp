// customchannel, native: the custom float channels a skeleton carries after its joints.
//
// skeletonGetCustomChannelValue has no stage 1 decompile yet: it is written from the retail disassembly.

#include "lib/skeleton/skeleton.h"

#include "core/native.h"

namespace detip::native::skeleton {

// skeletonGetNumCustomChannels(skel): the custom channels.
uint16_t skeletonGetNumCustomChannels(const skeleton* skel) {
  return skel->numCustomChannels;
}
DETIP_NATIVE(sub_82935730, skeletonGetNumCustomChannels);

// skeletonSetNumCustomChannels(skel, count): sets the custom channels and recounts the extra channels.
void skeletonSetNumCustomChannels(skeleton* skel, uint16_t count) {
  const uint16_t texanim = skel->numTexanimDrivers;
  const uint16_t blend_shapes = skel->numBlendShapes;
  skel->numCustomChannels = count;
  skel->numExtraChannels = static_cast<uint16_t>(texanim + blend_shapes + count);
}
DETIP_NATIVE(sub_82935738, skeletonSetNumCustomChannels);

// skeletonGetCustomChannelValue(skel, channel, value): 1 with *value the pose's custom channel, which follows the
// joint records and the blend shapes; 0 with *value 0 for a channel the skeleton does not have.
// Stage 1 not decompiled yet.
uint32_t skeletonGetCustomChannelValue(const skeleton* skel, uint32_t channel, float* value) {
  if (channel >= skel->numCustomChannels) {
    *value = 0.0f;
    return 0;
  }
  const uint32_t index = static_cast<uint32_t>(skel->numJoints) * kPoseRecordFloats + skel->numBlendShapes + channel;
  *value = skel->poseBuffer[index];
  return 1;
}
DETIP_NATIVE(sub_82935758, skeletonGetCustomChannelValue);

}  // namespace detip::native::skeleton
