#pragma once

// gl_model_fields, native only: the fields of a drawn model (glModel_s) other modules read and write in place on the
// guest; their pending headers declare them too, some under two names.

#include <cstdint>

#include "game/gl/gl_model_types.h"

namespace detip::native::gl {

uint8_t* glModelGetSwitches(model::modelInst_s* model);
uint8_t* glModelGetSwitchFlags(model::modelInst_s* model);
uint8_t* glModelGetExplodeFlags(model::modelInst_s* model);
uint8_t* glModelGetHelperStateByte(model::modelInst_s* model);
const void* glModelGetJointHits(const model::modelInst_s* model);
uint32_t* glModelGetSectionFlags(model::modelInst_s* model);
uint32_t* glModelGetDrawFlags(model::modelInst_s* model);
scenegraph::scenegraphInst_s* glModelGetScenegraph(model::modelInst_s* model);
float* glModelGetBlendShapeWeights(model::modelInst_s* model);

// The model's texture table (the scenegraph instance's): how many textures and a texture's name.
int32_t glModelGetTextureCount(model::modelInst_s* model);
const char* glModelGetTextureName(model::modelInst_s* model, uint32_t index);
uint8_t* glModelGetEnableReflectedColour(model::modelInst_s* model);
uint8_t* glModelGetSolidColourEnabledAlt(model::modelInst_s* model);
uint32_t* glModelGetSolidColourAlt(model::modelInst_s* model);
uint32_t* glModelGetTintColour(model::modelInst_s* model);
uint32_t* glModelGetTintOn(model::modelInst_s* model);
uint32_t* glModelGetColour(model::modelInst_s* model);
uint32_t* glModelGetUseColour(model::modelInst_s* model);
uint32_t* glModelGetWord588(model::modelInst_s* model);
uint32_t* glModelGetWord592(model::modelInst_s* model);
float* glModelGetLightScalar(model::modelInst_s* model);
uint32_t glModelGetColourDisplacementCount(const model::modelInst_s* model);
const char* glModelGetColourDisplacementName(const model::modelInst_s* model, uint32_t index);

}  // namespace detip::native::gl

namespace detip::native::model {

const uint8_t* glModelGetAid(const modelInst_s* model);
uint8_t* modelInstGetSwitchStates(modelInst_s* model);
uint8_t modelInstGetVariantByte(const modelInst_s* model);
uint32_t modelInstGetVolumeTypeMask(const modelInst_s* model, int32_t id);
anim::animPose_s* modelInstGetDefaultPose(const modelInst_s* model, uint32_t set);
anim::animPose_s* modelInstGetPose(const modelInst_s* model, uint32_t set);
void modelInstRequestPoseCopy(modelInst_s* model);
float* modelInstGetBlendShapeWeights(modelInst_s* model);
void modelInstSetOwnColour(modelInst_s* model, uint32_t colour);
void modelInstSetPavingLight(modelInst_s* model, uint32_t colour);
void modelInstClearPavingLight(modelInst_s* model);
float* glModelGetFadeAmount(modelInst_s* model);
uint32_t* glModelGetFadeOn(modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::avatar {

void glModelSetShade(model::modelInst_s* model, float shade);

}  // namespace detip::native::avatar
