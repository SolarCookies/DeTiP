// anim_blendshape, native: the blend shape weights an animation drives, and their copy into the model's weights.
// Each shape finds its model weight through the model's blend shapes by name.
//
// A buffer is the guest's three arrays in one allocation (animBlendShapeBuffer_s, BlendShapeArrays): the weight
// pointers, the weights, the model weights. The guest copies a weight through a float register, which quiets a
// signalling NaN; the plain copy here keeps it as it is. A signalling NaN never reaches these in practice.

#include "game/anim/anim.h"
#include "game/anim/anim_pending.h"
#include "lib/anim/anim.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::anim {

// animBlendShapeAlloc(numBlendShapes): a cleared blend shape buffer whose weight pointers point at its own weights.
Ptr<float>* animBlendShapeAlloc(uint32_t numBlendShapes) {
  Ptr<float>* const buffer = static_cast<Ptr<float>*>(gl::glMemAllocCleared(BlendShapeBufferBytes(numBlendShapes)));
  if (numBlendShapes == 0) {
    return buffer;
  }
  const animBlendShapeBuffer_s arrays = BlendShapeArrays(buffer, numBlendShapes);
  for (uint32_t i = 0; i < numBlendShapes; ++i) {
    arrays.weights[i] = 0.0f;
  }
  for (uint32_t i = 0; i < numBlendShapes; ++i) {
    arrays.weightPtrs[i] = &arrays.weights[i];
    arrays.modelWeights[i] = nullptr;
  }
  return buffer;
}
DETIP_NATIVE(sub_821BFCD8, animBlendShapeAlloc);

// animBlendShapeUpdate(blendShapes, numBlendShapes): each animated weight copied to its model weight, where both exist.
// The count is compared unsigned, as in the original.
void animBlendShapeUpdate(Ptr<float>* blendShapes, int32_t numBlendShapes) {
  const animBlendShapeBuffer_s arrays = BlendShapeArrays(blendShapes, static_cast<uint32_t>(numBlendShapes));
  for (uint32_t i = 0; i < static_cast<uint32_t>(numBlendShapes); ++i) {
    float* destination = arrays.modelWeights[i];
    if (destination == nullptr) {
      continue;
    }
    const float* source = arrays.weightPtrs[i];
    if (source == nullptr) {
      continue;
    }
    *destination = *source;
  }
}
DETIP_NATIVE(sub_821BFDD8, animBlendShapeUpdate);

// animBlendShapeMapAnimToModel(blendShapes, state, model): each of the animation's blend shapes finds the model weight
// of its name. (The guest returns the last weight found, which no caller reads.)
void animBlendShapeMapAnimToModel(Ptr<float>* blendShapes, const animState_s* state, model::modelInst_s* model) {
  const uint32_t numBlendShapes = ::detip::native::anim::animGetNumBlendShapes(state);
  const animBlendShapeBuffer_s arrays = BlendShapeArrays(blendShapes, numBlendShapes);
  for (uint32_t i = 0; i < numBlendShapes; ++i) {
    const char* name = nullptr;
    animGetBlendShapeNameAtIndex(state, i, &name);
    arrays.modelWeights[i] = gl::glModelBlendShapeGetWeightPtrFromName(model, name);
  }
}
DETIP_NATIVE(sub_821BFD68, animBlendShapeMapAnimToModel);

}  // namespace detip::native::anim
