#pragma once

// light, native: the functions of the light system that have native versions, by the source file they mirror. Each is
// marked with its guest symbol where it is defined.
//
// The guest keeps the light workspace, the global light source override and the shadow buffers in globals. Natively
// each is one object in the native arena, made cleared on first use, as the guest's start cleared.

#include <cstdint>

#include "game/light/light_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::thread {
struct threadSpinLockNested_s;
}  // namespace detip::native::thread

namespace detip::native::light {

struct lightExtraDirectionalSource_s;  // light_pending.h
struct lightShadowDualOverride_s;      // light_pending.h

// The light workspace (the guest's 0x82C3C010), the global light source override (0x82C3BF94), the frames' shadow
// buffers (0x82C3C2A0), the dual shadow buffer (0x82C3C078) and the cube shadow buffers (0x83D30268).
lightMainWorkspace_s* lightMainGetWorkspace();
lightShadowGlobalLightSourceOverride_s* lightShadowGetGlobalLightSourceOverrideData();
lightShadowShadowBuffers_s* lightShadowGetShadowBuffers();
lightShadowShadowBufferDual_s* lightShadowGetShadowBufferDual();
lightShadowCubeShadowBuffer_s* lightShadowGetCubeShadowBuffers();
thread::threadSpinLockNested_s* lightShadowGetShadowListLock(uint32_t slot);
// The caster list being filled (0x82C495D0): the tick's parity, which sceneObjDrawShadowUpdate sets.
uint32_t lightShadowGetShadowCasterListIndex();
void lightShadowSetShadowCasterListIndex(uint32_t index);

// light_shadow/light_shadow_render.cpp
void lightShadowInit();

// light_main.cpp
// The fog's fields of the workspace (+0x44 to +0x5C), which the guest's scene scripts write inline (sceneScript2SetupExecute:
// Set_Fog_Parameters, Set_FogNearFar_Parameters); natively one accessor each, as the script handlers ask for them.
ml::mlVec4* lightMainGetFogColour();
float* lightMainGetFogOpacity();
float* lightMainGetFogNearDist();
float* lightMainGetFogFarDist();
int32_t lightMainGetNumPointLights();
int32_t lightMainGetNumMainPointLights();
int32_t lightMainGetPointLightType(int32_t ref);
void lightMainGetPointLightPosition(int32_t ref, ml::mlVec* out);
void lightMainGetPointLightDirection(int32_t ref, ml::mlVec* out);
const ml::mlMtx44* lightMainGetPointLightOrientationMatrixPtr(int32_t ref);
void lightMainGetPointLightUpVector(int32_t ref, ml::mlVec* out);
float lightMainGetPointLightKeyframedIntensity(int32_t ref, float t);
db::dbTexture_s* lightMainGetPointLightProjectedTexture(int32_t ref);
float lightMainGetPointLightRadius(int32_t ref);
float lightMainGetPointLightAttenuationDistance(int32_t ref);
void lightMainGetSpotViewMatrix(int32_t ref, ml::mlMtx44* out);
void lightMainGetSpotProjectionMatrix(int32_t ref, ml::mlMtx44* out);
void lightMainGetSpotProjectionMatrixForLightShaft(int32_t ref, ml::mlMtx44* out);
int32_t lightMainGetMainPointLightRef(int32_t index);
int32_t lightMainGetOrderedPointLightRef(int32_t index);
lightMainPointLight_s* meGetPointLight(int32_t ref);
int32_t lightMainPointLight_Serialise(serialise::serialiseStream_s* stream, lightMainPointLight_s* light);
int32_t lightMainDrawRequiredLightShafts();
void lightMainGetExtraDirectional(const lightExtraDirectionalSource_s* source, ml::mlVec* direction, ml::mlVec4* colour);
void lightParticleColour(const ml::mlVec* position, const ml::mlVec* normal, const ml::mlVec4* colourIn, ml::mlVec4* colourOut, float ambient);

// light_shadow/light_shadow.cpp
void lightShadowGetGlobalLightSourceOverride(ml::mlVec* out);
const ml::mlVec* lightShadowGetGlobalLightSourceOverridePtr();

// light_shadow/light_shadow_shadowbuffer.cpp
void lightShadowShadowBufferBuildTransformMatrices(const ml::mlVec* eye, const ml::mlVec* at, uint32_t buffer, float size, float pullBack, float depth);
void lightShadowShadowBufferSetTransformMatrices(uint32_t buffer, const ml::mlMtx44* view, const ml::mlMtx44* projection);
void lightShadowShadowBufferUnlockPhysicalBlock();
int32_t lightShadowShadowBufferAddShadow(avatar::avatarInst_s* avatar, float radius, float height, uint32_t useAvatarDrawFunc, uint32_t isHighPriority, uint32_t alwaysRenderFirst, uint32_t useSweptVisibilityTest, uint32_t skipVisibilityTest, uint32_t frameIndex);
void lightShadowShadowBufferAddLeftOut(avatar::avatarInst_s* avatar, float radius, uint32_t isHighPriority, uint32_t frameIndex);
int32_t meIsShadowVisible(const ml::mlVec* centre, const ml::mlVec* light, float radius, uint32_t* inView);
void lightShadowShadowBufferGetUVTransformMatrix(ml::mlMtx44* out, uint32_t buffer);

// light_shadow/light_shadow_cubeshadowbuffer.cpp
void lightShadowCubeShadowBufferAddModelToShadowList(avatar::avatarInst_s* avatar, uint32_t buffer, float distance);
void lightShadowCubeShadowBufferBuildTransformMatrices(const ml::mlVec* pos, uint32_t buffer);
void lightShadowCubeShadowBufferRender(void* context, uint32_t list, const lightShadowDualOverride_s* override);
// Native: the light a room's or the show's cube shadow is drawn for, the loop their pre tiling draws inline.
int32_t lightShadowCubeShadowFindSecondLight();

// light_shadow/light_shadow_shadowbuffer/light_shadow_shadowbuffer_dual.cpp
void lightShadowShadowBufferDualSetMatrices(uint32_t slot, const ml::mlMtx44* innerView, const ml::mlMtx44* innerProjection, const ml::mlMtx44* outerView, const ml::mlMtx44* outerProjection);
int32_t lightShadowShadowBufferDualGetIsSphereCompletelyWithinInnerFrustum(const ml::mlVec* centre, uint32_t slot, float radius);
int32_t lightShadowShadowBufferDualGetIsSpherePartiallyWithinInnerFrustum(const ml::mlVec* centre, uint32_t slot, float radius);
void meCalculateViewProjectionShadowMatrices(const ml::mlVec* eye, const ml::mlVec* at, ml::mlMtx44* view, ml::mlMtx44* projection, float size, float depth);
void lightShadowShadowBufferDualGetUVTransformMatrix(uint32_t outer, uint32_t slot, ml::mlMtx44* out);
void lightShadowShadowBufferDualBuildTransformMatrices(uint32_t slot);
void lightShadowShadowBufferDualRenderBothShadowBuffers(void* context, uint32_t slot, const lightShadowDualOverride_s* override);
void lightShadowShadowBufferRender(void* context, uint32_t list, const lightShadowDualOverride_s* override);

}  // namespace detip::native::light
