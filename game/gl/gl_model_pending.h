#pragma once

// gl model, native: what the model code calls that has no native version yet. Declared only, with the guest symbol
// each stands for.

#include <cstdint>

#include "game/gl/gl_model_types.h"
#include "game/scenegraph/scenegraph_types.h"
#include "ml/ml_types.h"

namespace detip::native::scene {

struct sceneObjDrawView_s;  // a view an object is drawn for (draw params +16; name proposed)

// A draw view's pose buffer (+14808), the buffer its models' poses are read from. Read inline. (As in avatar_pending.h.)
uint32_t sceneObjDrawViewGetPoseBuffer(const sceneObjDrawView_s* view);

}  // namespace detip::native::scene

namespace detip::native::scenegraph {

// scenegraphDrawBegin(pass, device) (sub_82273120) and scenegraphDrawEnd(device) (sub_822733B8): a run of model draws
// opened and closed on a device. scenegraphDrawRender(sg, inst, pass, device, view) (sub_822734A8): one instance drawn
// into the pass with the workspace's basis; natively the renderer's DrawModel (docs/native_renderer.md 3.5).
void scenegraphDrawBegin(uint32_t pass, gpu::D3DDevice* device);
void scenegraphDrawEnd(gpu::D3DDevice* device);
void scenegraphDrawRender(const dbScenegraph_s* sg, scenegraphInst_s* inst, uint32_t pass, gpu::D3DDevice* device, const scene::sceneObjDrawView_s* view);

// scenegraphDrawCalculateFurLOD(sg, pos, eye, camera, viewport, distance, aspect, fov) (sub_822742F8): the calling
// thread's fur shells for a model seen from the camera. glModelCalculateFurLOD hands its own arguments on untouched.
void scenegraphDrawCalculateFurLOD(const dbScenegraph_s* sg, const ml::mlVec* pos, const ml::mlVec* eye, const void* camera, const void* viewport, float distance, float aspect, float fov);

}  // namespace detip::native::scenegraph

namespace detip::native::db {

// The point lights of a model, its unit 17 (dbModel_s runtime +0x28). Null for a model without them. Read inline.
// (Native in game/db/db_model.cpp, as db.h.)
const gl::glModelPointLights_s* dbModelGetPointLights(const dbModel_s* model);

}  // namespace detip::native::db

namespace detip::native::d3dx {

// D3DXMatrixInverse(out, determinant, m) (sub_82711658, render_mlMtxInverse). (As in cam_pending.h.)
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx

namespace detip::native::render {

// The frames in flight waited for (D3DDevice_BlockUntilIdle). (As in render_device.h, native there.)
void WaitIdle();

// Alpha to mask on for the device's next draws with the fixed dither offsets given (the guest sets bit 4 of the
// device's RB_COLORCONTROL shadow at +10556, its top byte to the offsets, and marks the state dirty at +16).
void renderDeviceEnableAlphaToMask(gpu::D3DDevice* device, uint32_t offsets);

}  // namespace detip::native::render
