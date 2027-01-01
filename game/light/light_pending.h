#pragma once

// light, native: what the native light code calls that has no native version yet. Declared only, with the guest symbol
// each stands for; they get their definitions when their modules go native.
//
// The scene's light clock is not a guest function but a field the original reads inline from a scene, which has no
// native layout yet; it is declared as an accessor with the offset the original reads.

#include <cstdint>

#include "ml/ml_isect.h"
#include "ml/ml_types.h"

namespace detip::native::anim {

struct animPose_s;  // game/anim/anim_types.h: a header, then one matrix per joint

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;  // a drawn model (game/gl, stage 1's glModel_s)

}  // namespace detip::native::model

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the model's pose, or null. (As game/gl has it.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack (stage 1 game/app)

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. lightParticleColour reads it
// inline.
appScene_s* appSceneGetActiveScene();

// The scene's +0xC2C: the seconds its lights' keyframed intensity runs on. Read inline; without a scene the original
// reads guest address 0xC2C.
float appSceneGetLightSecs(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::d3dx {

// D3DXMatrixMultiply(out, a, b) (sub_827113F0, render_D3DXMatrixMultiply): a times b; out may be either.
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

// D3DXMatrixLookAtLH(out, eye, at, up) (sub_82711EF8).
ml::mlMtx44* D3DXMatrixLookAtLH(ml::mlMtx44* out, const ml::mlVec* eye, const ml::mlVec* at, const ml::mlVec* up);

// D3DXMatrixOrthoLH(out, width, height, nearZ, farZ) (sub_82712420).
ml::mlMtx44* D3DXMatrixOrthoLH(ml::mlMtx44* out, float width, float height, float nearZ, float farZ);

// D3DXMatrixPerspectiveFovLH(out, fovY, aspect, nearZ, farZ) (sub_82712088).
ml::mlMtx44* D3DXMatrixPerspectiveFovLH(ml::mlMtx44* out, float fovY, float aspect, float nearZ, float farZ);

}  // namespace detip::native::d3dx

namespace detip::native::support {

// supportFrustumConstructFrustum(mtx, out) (sub_8228BA98): the frustum of a view times projection matrix.
void supportFrustumConstructFrustum(const ml::mlMtx44* mtx, ml::mlFrustum_s* out);

}  // namespace detip::native::support

namespace detip::native::light {

struct lightExtraDirectionalSource_s;  // what lightMainGetExtraDirectional reads its light from (not identified yet)
struct lightShadowDualOverride_s;      // what lightShadowShadowBufferDualRenderBothShadowBuffers is handed in place of the slot's matrices

// The extra directional light of a source: its direction (+1112) and its colour (+14824, four floats). Read inline.
const ml::mlVec* lightExtraDirectionalSourceGetDirection(const lightExtraDirectionalSource_s* source);
const ml::mlVec4* lightExtraDirectionalSourceGetColour(const lightExtraDirectionalSource_s* source);

// An override's light (+1088) and its four matrices: inner view (+384), outer view (+448), inner projection (+512) and
// outer projection (+576). Read inline.
const ml::mlVec* lightShadowDualOverrideGetLight(const lightShadowDualOverride_s* override);
const ml::mlMtx44* lightShadowDualOverrideGetMatrix(const lightShadowDualOverride_s* override, uint32_t offset);

// lightShadowShadowBufferDualRender(context, view, projection, outer, override) (sub_8222B550, not decompiled in stage
// 1): one of the dual shadow buffers rendered.
void lightShadowShadowBufferDualRender(void* context, const ml::mlMtx44* view, const ml::mlMtx44* projection, uint32_t outer, const lightShadowDualOverride_s* override);

// The byte mlSphereInFrustum leaves the culling plane in for shadow casters (0x83E9CD11). Written inline.
uint8_t* lightShadowGetCasterCullPlane();

}  // namespace detip::native::light

namespace detip::native::libcmt {

// rand() (sub_82AE0A28): the guest CRT's random number.
int32_t rand();

}  // namespace detip::native::libcmt

namespace detip::native::gpu {

struct D3DResource;

}  // namespace detip::native::gpu

namespace detip::native::render {

// D3D_UnlockResource(resource, start, end) (0x8265CB48) over the resource's pages, and XPhysicalProtect of the shadow
// buffers' block back to read write and write combined: the GPU's access to the block given back. Nothing natively until
// the renderer owns the block.
void renderResourceUnlock(gpu::D3DResource* resource);
void renderPhysicalBlockUnprotect(void* block, uint32_t size);

}  // namespace detip::native::render

