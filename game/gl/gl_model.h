#pragma once

// gl model, native: model instances (stage 1 game/gl/gl_model.cpp), their blend shape weights
// (gl_model/gl_model_blendshape.cpp) and texture overrides (gl_model/gl_model_texoverride.cpp). Each function is marked
// with its guest symbol where it is defined; the accessors at the end are native only, for the fields the callers'
// pending headers read inline.
//
// The model type is model::modelInst_s, as 500 callers name it (stage 1's glModel_s). The thread slots of the guest's
// tables (each thread's target device, matrix stack and draw workspace) are the calling thread's own here.

#include <cstdint>

#include "game/gl/gl_model_types.h"
#include "ml/ml_isect.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::scene {

struct sceneObjDrawView_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::db {

struct dbVertexPath_s;

}  // namespace detip::native::db

namespace detip::native::gl {

// The model workspace (made cleared on first use) and the calling thread's target device.
glModelWorkspace_s* glModelGetWorkspace();
gpu::D3DDevice* glModelGetTargetDevice();

// gl_model.cpp
void glModelSetTargetDevice(gpu::D3DDevice* targetDevice);
model::modelInst_s* glModelMake(const uint8_t* aid, uint32_t a);
model::modelInst_s* glModelMakeFromDbModel(const uint8_t* aid, db::dbModel_s* model, uint32_t createMtxBuffer);
model::modelInst_s* glModelMakeCopy(model::modelInst_s* src);
model::modelInst_s* glModelMakeCopyDifferentModel(const model::modelInst_s* src, const uint8_t* aid);
void glModelProcessVisibility(model::modelInst_s* model, ml::mlFrustum_s* visibilityFrustum, const ml::mlMtx44* basisMatrix, uint32_t cam, const ml::mlVec* camPosition);
void glModelEnableShadowCasterNodesCulled(model::modelInst_s* model, const ml::mlFrustum_s* lightFrustum, const ml::mlMtx44* basisMatrix, const ml::mlFrustum_s* viewFrustum, const ml::mlVec* camPosition, const ml::mlVec* lightDir);
void glModelSetAllVisible(model::modelInst_s* model, const ml::mlMtx44* mtx, uint32_t a, const ml::mlVec* view);
void glModelKill(model::modelInst_s* model);
void meModelDestruct(model::modelInst_s* model);
void glModelDrawPYR(model::modelInst_s* model, const ml::mlVec* pos, const ml::mlRot_s* rot, float alpha, uint32_t pass, uint32_t a);
void glModelDrawPYRScaleVec(model::modelInst_s* model, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* scale, uint32_t pass, const scene::sceneObjDrawView_s* view);
void glModelDrawWithInvBasisMtx(model::modelInst_s* model, const ml::mlMtx44* basis, const ml::mlMtx44* invBasis, uint32_t pass, const scene::sceneObjDrawView_s* view);
void glModelDrawBegin(uint32_t pass);
void glModelDrawEnd();
void glModelDrawOrtho(model::modelInst_s* model, const ml::mlVec2* xy, const ml::mlRot_s* rot, float scale, uint32_t pass);
const ml::mlMtx44* glModelCalcOrthoMtxWithOffsetFromOrigin(const ml::mlVec2* offsetCorrection, const ml::mlVec* offset, const ml::mlVec* rotation, float scale);
void meMakePose(model::modelInst_s* model, int32_t createMtxBuffer);
anim::animPose_s* glModelGetPose(model::modelInst_s* model);
// The pose a captured frame draws the model in: its pose buffer's override when set, else its standard pose (native
// only: glModelDrawWithInvBasisMtx and the opaque job's fur physics prepass pick it inline).
anim::animPose_s* glModelGetPoseOfView(model::modelInst_s* model, const scene::sceneObjDrawView_s* view);
uint32_t glModelGetSwitchSurfaces(const model::modelInst_s* model, int32_t index);
int32_t glModelGetUnitCount(const model::modelInst_s* model);
const db::dbVertexPath_s* glModelGetDbVertexPath(model::modelInst_s* model);
void glModelSetSwitchState(model::modelInst_s* model, uint32_t switchId, uint32_t switchState);
// A draw's own switches (native only): between Begin and End the calling thread works on a copy of the model's camera 0
// switch bytes, which glModelSetSwitchState writes and the visibility walks read, so a draw on the render thread never
// writes the switch bytes the game thread owns and saves (the guest's shadow passes and water containers set and left
// switches in the model itself). One model at a time per thread; End drops the copy.
void glModelSwitchOverlayBegin(const model::modelInst_s* model);
void glModelSwitchOverlayEnd();
int32_t glModelGetNumberOfJoints(model::modelInst_s* model);
model::modelInst_s* meMakeModel(const uint8_t* aid, db::dbModel_s* model, db::dbModel_s* modelExtras, int32_t createMtxBuffer);
void glModel_meConstructModel(model::modelInst_s* model, int32_t createPose, int32_t makeLights);
void glModelInsertPointLightsIntoScene(model::modelInst_s* model, app::appScene_s* scene);
int32_t glModelGetDoesColourDisplacementNameExist(model::modelInst_s* model, const char* name);
void glModelSetColourDisplacementInBaseTargetFormat(model::modelInst_s* model, uint32_t origin, uint32_t target, float blend);
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend);
void glModelReleaseTextureOverides(model::modelInst_s* model);
void glModelCalculateFurLOD(model::modelInst_s* model, const ml::mlVec* pos, const ml::mlVec* eye, const void* camera, const void* viewport, float distance, float aspect, float fov);
int32_t glModel_Serialise(serialise::serialiseStream_s* stream, model::modelInst_s* model);
void glModelSetDoubleBufferedPoseDirty(model::modelInst_s* model);

// gl_model/gl_model_blendshape.cpp
const char* glModelBlendShapeGetWeightNameFromAbsoluteIndex(model::modelInst_s* model, uint32_t index);
float* glModelBlendShapeGetWeightPtrFromName(model::modelInst_s* model, const char* name);

// gl_model/gl_model_texoverride.cpp
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);

// An override's mapping index, model, texture and name (read inline by its owners), its texture cleared, and a model's
// mapping given back its own texture (as the slot machine and the camera target undo their overrides). Native only.
int32_t* glModelTexOverrideGetMappingIndex(glModelTexOverride_s* override);
model::modelInst_s* glModelTexOverrideGetModel(glModelTexOverride_s* override);
const void* glModelTexOverrideGetTexture(const glModelTexOverride_s* override);
const char* glModelTexOverrideGetName(glModelTexOverride_s* override);
void glModelTexOverrideClearTexture(glModelTexOverride_s* override);
void glModelRestoreMappingTexture(model::modelInst_s* model, int32_t index);

// glModelTexOverrideFree's work before the free, which its callers inline: the override's clock, texture and anim mode
// cleared, its mapping looked up by name once when unknown, and that mapping given back its own texture. Native only.
void glModelTexOverrideRestore(glModelTexOverride_s* override);
int32_t glModelTexOverride_Serialise(serialise::serialiseStream_s* stream, glModelTexOverride_s* toBeSerialised);

// The fields other modules read and write inline, as their pending headers declare them (native only, unmarked).
const uint8_t* glModelGetAid(const model::modelInst_s* model);
const db::dbModel_s* glModelGetDbModel(const model::modelInst_s* model);
anim::animPose_s* glModelGetPoseStandard(model::modelInst_s* model, uint32_t buffer);
anim::animPose_s* glModelGetPoseOverride(model::modelInst_s* model, uint32_t buffer);
void glModelSetPoseOverride(model::modelInst_s* model, uint32_t buffer, anim::animPose_s* pose);
uint32_t* glModelGetMaskWords(model::modelInst_s* model);
uint32_t* glModelGetSolidColourEnabled(model::modelInst_s* model);
uint32_t* glModelGetSolidColour(model::modelInst_s* model);
uint32_t* glModelGetUseOpaqueDithering(model::modelInst_s* model);
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);
const int32_t* glModelGetLightIds(const model::modelInst_s* model);
int32_t glModelGetLightCount(const model::modelInst_s* model);
uint32_t glModelGetLightsUsed(const model::modelInst_s* model);
uint32_t* glModelGetLightsInScene(model::modelInst_s* model);
uint32_t* glModelGetDoubleBufferedPoseDirty(model::modelInst_s* model);
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);
int32_t glModelHasSkinnedScenegraph(const model::modelInst_s* model);
uint32_t glModelInstSize();
Ptr<ds::dsList_s>* glModelGetDumpList();
Ptr<ds::dsList_s>* glModelDumpGetList();
uint32_t* glModelDumpGetWord04();

}  // namespace detip::native::gl
