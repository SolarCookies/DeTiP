// customchannel, native: an animation's custom float channels, named by its custom channel symbol table.

#include "lib/anim/anim.h"

#include "lib/skeleton/skeleton.h"
#include "core/native.h"

namespace detip::native::anim {

// animGetCustomChannelValue(anim, index, value): skeletonGetCustomChannelValue of the posed skeleton.
// Stage 1 not verified yet.
uint32_t animGetCustomChannelValue(const animState* anim, uint32_t index, float* value) {
  return skeleton::skeletonGetCustomChannelValue(anim->skeleton, index, value);
}
DETIP_NATIVE(sub_82927CC0, animGetCustomChannelValue);

// animGetNumCustomChannels(anim): the custom channels.
uint16_t animGetNumCustomChannels(const animState* anim) {
  return anim->numCustomChannels;
}
DETIP_NATIVE(sub_82927CC8, animGetNumCustomChannels);

// animGetCustomChannelNames(anim, names): names[channel] is each custom channel's name, the channel being its symbol's
// value. 0 when a symbol is missing (the names before it are filled in), else 1.
uint32_t animGetCustomChannelNames(const animState* anim, const char** names) {
  const uint16_t count = anim->numCustomChannels;
  for (uint32_t i = 0; i < count; ++i) {
    uint32_t value = 0;
    const char* name = nullptr;
    if (animGetSymbolByIndexByType(anim, kSymbolsCustomChannel, i, &name, &value) == 0) {
      return 0;
    }
    names[value] = name;
  }
  return 1;
}
DETIP_NATIVE(sub_82927CD0, animGetCustomChannelNames);

}  // namespace detip::native::anim
