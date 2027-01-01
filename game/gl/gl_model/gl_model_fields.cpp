// gl_model_fields, native only: see gl_model_fields.h. The comments give each field's offset in the guest's glModel_s.

#include "game/gl/gl_model/gl_model_fields.h"

namespace detip::native::gl {

namespace {

// The switch state bytes (two bits a switch) other modules name: the explode flags, the frown and
// helper state, and the redraw flags.
constexpr uint32_t kSwitchByteExplode = 7;
constexpr uint32_t kSwitchByteHelperState = 9;
constexpr uint32_t kSwitchByteRedraw = 12;

// A four byte field as the word its users write.
template <typename Field>
uint32_t* AsWord(Field* field) {
  static_assert(sizeof(Field) == sizeof(uint32_t));
  return reinterpret_cast<uint32_t*>(field);
}

}  // namespace

uint8_t* glModelGetSwitches(model::modelInst_s* model) {  // +212
  return model->switchStateArray[0];
}

uint8_t* glModelGetSwitchFlags(model::modelInst_s* model) {  // +224
  return &model->switchStateArray[0][kSwitchByteRedraw];
}

uint8_t* glModelGetExplodeFlags(model::modelInst_s* model) {  // +219
  return &model->switchStateArray[0][kSwitchByteExplode];
}

uint8_t* glModelGetHelperStateByte(model::modelInst_s* model) {  // +221
  return &model->switchStateArray[0][kSwitchByteHelperState];
}

const void* glModelGetJointHits(const model::modelInst_s* model) {  // +228
  return model->switchHitsStateArray;
}

uint32_t* glModelGetSectionFlags(model::modelInst_s* model) {  // +32
  return AsWord(&model->volume[0]);
}

uint32_t* glModelGetDrawFlags(model::modelInst_s* model) {  // +36
  return AsWord(&model->volume[1]);
}

scenegraph::scenegraphInst_s* glModelGetScenegraph(model::modelInst_s* model) {  // +324
  return &model->sgInst;
}

int32_t glModelGetTextureCount(model::modelInst_s* model) {  // +604
  return model->sgInst.textureTableSize;
}

const char* glModelGetTextureName(model::modelInst_s* model, uint32_t index) {  // the 12 byte entries at +600
  return model->sgInst.textureTable[index].name;
}

float* glModelGetBlendShapeWeights(model::modelInst_s* model) {  // +340
  return model->sgInst.blendShapeWeights;
}

uint8_t* glModelGetEnableReflectedColour(model::modelInst_s* model) {  // +576
  return &model->sgInst.enableReflectedColour;
}

uint8_t* glModelGetSolidColourEnabledAlt(model::modelInst_s* model) {  // +577
  return &model->sgInst.solidColourEnabled;
}

uint32_t* glModelGetSolidColourAlt(model::modelInst_s* model) {  // +580
  return &model->sgInst.solidColour;
}

uint32_t* glModelGetTintColour(model::modelInst_s* model) {  // +584
  return &model->sgInst.ambientOverride;
}

uint32_t* glModelGetTintOn(model::modelInst_s* model) {  // +588
  return AsWord(&model->sgInst.isAmbientOverrideEnabled);
}

uint32_t* glModelGetColour(model::modelInst_s* model) {
  return glModelGetTintColour(model);
}

uint32_t* glModelGetUseColour(model::modelInst_s* model) {
  return glModelGetTintOn(model);
}

uint32_t* glModelGetWord588(model::modelInst_s* model) {
  return glModelGetTintOn(model);
}

uint32_t* glModelGetWord592(model::modelInst_s* model) {  // +592
  return AsWord(&model->sgInst.disableDesaturation);
}

float* glModelGetLightScalar(model::modelInst_s* model) {  // +648
  return &model->sgInst.grayscaleRemappingValue;
}

uint32_t glModelGetColourDisplacementCount(const model::modelInst_s* model) {  // +624
  return static_cast<uint32_t>(model->sgInst.colourDisplacementTableSize);
}

const char* glModelGetColourDisplacementName(const model::modelInst_s* model, uint32_t index) {  // +620's entry, name first
  return model->sgInst.colourDisplacementTable[index].name;
}

}  // namespace detip::native::gl

namespace detip::native::model {

namespace {

constexpr uint32_t kSwitchByteVariant = 2;  // the player pinata's variant

}  // namespace

const uint8_t* glModelGetAid(const modelInst_s* model) {
  return model->modelAid;
}

uint8_t* modelInstGetSwitchStates(modelInst_s* model) {
  return model->switchStateArray[0];
}

uint8_t modelInstGetVariantByte(const modelInst_s* model) {  // +214
  return model->switchStateArray[0][kSwitchByteVariant];
}

uint32_t modelInstGetVolumeTypeMask(const modelInst_s* model, int32_t id) {  // +32, a word an id
  return static_cast<uint32_t>(model->volume[id]);
}

anim::animPose_s* modelInstGetDefaultPose(const modelInst_s* model, uint32_t set) {  // +16
  return model->pose[set].standard;
}

anim::animPose_s* modelInstGetPose(const modelInst_s* model, uint32_t set) {  // +20
  return model->pose[set].override;
}

void modelInstRequestPoseCopy(modelInst_s* model) {  // +732
  model->isPoseDirty = 1;
}

float* modelInstGetBlendShapeWeights(modelInst_s* model) {
  return model->sgInst.blendShapeWeights;
}

// The model drawn in one colour (+192, +196, and its scene graph's copies at +577 and +580).
void modelInstSetOwnColour(modelInst_s* model, uint32_t colour) {
  model->solidColourEnabled = 1;
  model->solidColour = colour;
  model->sgInst.solidColourEnabled = 1;
  model->sgInst.solidColour = colour;
}

// The light of a lit paving slab: the ambient colour the model is drawn in, without its desaturation.
void modelInstSetPavingLight(modelInst_s* model, uint32_t colour) {
  model->sgInst.disableDesaturation = 1;
  model->sgInst.isAmbientOverrideEnabled = 1;
  model->sgInst.ambientOverride = colour;
}

void modelInstClearPavingLight(modelInst_s* model) {
  model->sgInst.isAmbientOverrideEnabled = 0;
  model->sgInst.disableDesaturation = 0;
}

float* glModelGetFadeAmount(modelInst_s* model) {  // +680
  return &model->sgInst.lodDistanceOverride;
}

uint32_t* glModelGetFadeOn(modelInst_s* model) {  // +676
  return reinterpret_cast<uint32_t*>(&model->sgInst.useLodDistanceOverride);
}

}  // namespace detip::native::model

namespace detip::native::avatar {

void glModelSetShade(model::modelInst_s* model, float shade) {
  *gl::glModelGetLightScalar(model) = shade;
}

}  // namespace detip::native::avatar
