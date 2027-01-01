// blendshape, native: an animation's blend shape channels, named by its blend shape symbol table.

#include "lib/anim/anim.h"
#include "core/native.h"

namespace detip::native::anim {

// animGetNumBlendShapes(anim): the blend shape channels.
uint16_t animGetNumBlendShapes(const animState* anim) {
  return anim->numBlendShapes;
}
DETIP_NATIVE(sub_82926450, animGetNumBlendShapes);

// animGetBlendShapeNameAtIndex(anim, index, name): 1 with *name the name of blend shape index, else 0.
uint32_t animGetBlendShapeNameAtIndex(const animState* anim, uint32_t index, const char** name) {
  uint32_t value = 0;
  const uint32_t found = animGetSymbolByIndexByType(anim, kSymbolsBlendShape, index, name, &value);
  return found != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82926458, animGetBlendShapeNameAtIndex);

// animIsBlendShapePresent(anim, name): 1 when the animation has the blend shape and its value is not -1.
uint32_t animIsBlendShapePresent(const animState* anim, const char* name) {
  uint32_t value = 0;
  const uint32_t found = animGetSymbolByType(anim, kSymbolsBlendShape, name, &value);
  const uint32_t index = found != 0 ? value : 0xFFFFFFFFu;
  return index + 1 != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82926498, animIsBlendShapePresent);

}  // namespace detip::native::anim
