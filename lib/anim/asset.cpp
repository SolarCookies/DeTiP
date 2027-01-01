// asset, native: the callback that readies an animation asset once it is loaded.

#include <cstring>

#include "lib/anim/anim.h"
#include "core/native.h"

namespace detip::native::anim {

namespace {

// 0x82048168: the version string an asset must carry.
constexpr const char* kAnimVersion = "19.12.06.0036";

}  // namespace

// animInitCallback(name, asset): 1 when asset is of another version, else 0 with both streams' codec indices looked
// up from their format names.
uint32_t animInitCallback([[maybe_unused]] const char* name, animBase* asset) {
  if (std::strcmp(asset->version, kAnimVersion) != 0) {
    return 1;
  }
  asset->frameDataPtr->formatIndex = animGetDecompressorIndex(asset->frameDataPtr->format);
  asset->extraChannelDataPtr->formatIndex = animGetDecompressorIndex(asset->extraChannelDataPtr->format);
  return 0;
}
DETIP_NATIVE(sub_82927D48, animInitCallback);

}  // namespace detip::native::anim
