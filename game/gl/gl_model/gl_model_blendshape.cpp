// gl_model_blendshape, native: a model's blend shape weights, found by name or by absolute index.

#include "core/native.h"
#include "game/db/db_types.h"
#include "game/gl/gl_model.h"
#include "game/gl/gl_string/gl_string.h"

namespace detip::native::gl {

namespace {

// The model's scene graph (dbModel_s +0x10, then +0x30): its blend shape units are the weight groups, each with a
// name per weight.
const scenegraph::dbScenegraph_s* Scenegraph(const model::modelInst_s* draw) {
  return draw->model->runtime->scenegraph;
}

}  // namespace

// glModelBlendShapeGetWeightNameFromAbsoluteIndex(model, index): the name of the index-th weight counting through all
// groups, or null.
const char* glModelBlendShapeGetWeightNameFromAbsoluteIndex(model::modelInst_s* model, uint32_t index) {
  const scenegraph::dbScenegraph_s* const sg = Scenegraph(model);
  const int32_t groupCount = sg->blendShapeListSize;
  int32_t absolute = 0;
  for (int32_t group = 0; group < groupCount; ++group) {
    const scenegraph::dbBlendShapeUnit_s& entry = sg->blendShapeList[group];
    for (int32_t weight = 0; weight < entry.numTargets; ++weight, ++absolute) {
      if (absolute == static_cast<int32_t>(index)) {
        return entry.targetNames[weight];
      }
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_822240B8, glModelBlendShapeGetWeightNameFromAbsoluteIndex);

// glModelBlendShapeGetWeightPtrFromName(model, name): the model's weight of that name (case counts), or null.
float* glModelBlendShapeGetWeightPtrFromName(model::modelInst_s* model, const char* name) {
  const scenegraph::dbScenegraph_s* const sg = Scenegraph(model);
  const int32_t groupCount = sg->blendShapeListSize;
  int32_t absolute = 0;
  for (int32_t group = 0; group < groupCount; ++group) {
    const scenegraph::dbBlendShapeUnit_s& entry = sg->blendShapeList[group];
    for (int32_t weight = 0; weight < entry.numTargets; ++weight, ++absolute) {
      if (glStringCompare(entry.targetNames[weight], name) == 0) {
        return &model->sgInst.blendShapeWeights[absolute];
      }
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82224140, glModelBlendShapeGetWeightPtrFromName);

}  // namespace detip::native::gl
