#pragma once

// draw, native: what the draw helpers call that has no native version yet. The D3D device state the original writes
// field by field goes through the render namespace's device interface (docs/native_renderer.md): one call per state
// change, which the renderer turns into its own state.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::app {

struct appScene_s;

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null when none. (As in scene_main_pending.h.)
appScene_s* appSceneGetActiveScene();

}  // namespace detip::native::app

namespace detip::native::render {

// The device the game draws with (D3DDevice_83DBD520). (As in the other pending headers.)
gpu::D3DDevice* renderGetDevice();

// The device's user clip plane `index` (its vertex shader clip plane constants, clip space) written and marked to send
// (D3DDevice +10272 + index * 16, its constant group index + 9).
void renderDeviceSetUserClipPlane(gpu::D3DDevice* device, uint32_t index, const ml::mlVec4* plane);

// The device's user clip planes switched on by mask (the clip control word's low six bits, the clip plane mask word
// 0x1000 while any is on), the clip state marked dirty.
void renderDeviceSetUserClipPlanesEnabled(gpu::D3DDevice* device, uint32_t mask);

// render_DrawColoredQuad(min, max, a, b, colour, matrix) (sub_82202EE0) and drawScreenQuadPosColourUv(transform,
// posA, posB, uvB, uvA, colour, offset, ratio) (sub_82204AA0): native in draw_common.cpp (draw.h).
void DrawColoredQuad(const ml::mlVec2* min, const ml::mlVec2* max, uint32_t a, uint32_t b, uint32_t colour, const ml::mlMtx44* matrix);
void drawScreenQuadPosColourUv(const ml::mlMtx44* transform, const ml::mlVec2* posA, const ml::mlVec2* posB, const ml::mlVec2* uvB, const ml::mlVec2* uvA, uint32_t colour, float offset, float ratio);

}  // namespace detip::native::render

namespace detip::native::draw {

// draw25dDrawQuad(device, r4, r5, size, width, height) (sub_822015D8, native in draw_2d.cpp): the 2.5D quad of the
// size (r4, r5, width and height are not read).
void draw25dDrawQuad(gpu::D3DDevice* device, uint32_t r4, uint32_t r5, const ml::mlVec2* size, float width, float height);

}  // namespace detip::native::draw

namespace detip::native::d3dx {

// D3DXMatrixMultiply(out, a, b) (sub_827113F0), D3DXMatrixTranspose(out, m) (sub_82711570) and
// D3DXMatrixInverse(out, determinant, m) (render_mlMtxInverse, sub_82711658). (As in cam_pending.h and
// ml_intersect_pending.h.) D3DXVec4Transform(out, v, m) (the XDK's): v times m.
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);
ml::mlMtx44* D3DXMatrixTranspose(ml::mlMtx44* out, const ml::mlMtx44* m);
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);
ml::mlVec4* D3DXVec4Transform(ml::mlVec4* out, const ml::mlVec4* v, const ml::mlMtx44* m);

// D3DXMatrixScaling(out, x, y, z) (sub_827118F8, render_D3DXMatrixScaling), D3DXMatrixTranslation(out, x, y, z)
// (sub_82711A10, render_D3DXMatrixTranslation), D3DXMatrixLookAtLH(out, eye, at, up) (sub_82711EF8) and
// D3DXMatrixOrthoLH(out, width, height, nearZ, farZ) (sub_82712420). (As in avatar_pending.h and cam_pending.h.)
ml::mlMtx44* D3DXMatrixScaling(ml::mlMtx44* out, float x, float y, float z);
ml::mlMtx44* D3DXMatrixTranslation(ml::mlMtx44* out, float x, float y, float z);
ml::mlMtx44* D3DXMatrixLookAtLH(ml::mlMtx44* out, const ml::mlVec* eye, const ml::mlVec* at, const ml::mlVec* up);
ml::mlMtx44* D3DXMatrixOrthoLH(ml::mlMtx44* out, float width, float height, float nearZ, float farZ);

}  // namespace detip::native::d3dx
