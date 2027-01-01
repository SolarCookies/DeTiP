#pragma once

// scenegraph, native: what the native scene graph code calls that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native.
//
// A few are not guest functions but data the original reads inline: the render device. It is declared as an accessor,
// with the guest address the original reads.

#include <cstdint>

#include "game/scenegraph/scenegraph_types.h"
#include "ml/ml_types.h"

namespace detip::native::gpu {

struct D3DDevice;  // the Direct3D device

// D3DResource_Release(resource) (D3DResource_Release, 0x8265CDA8): a reference to a vertex buffer given back.
void D3DResource_Release(D3DVertexBuffer* resource);

}  // namespace detip::native::gpu

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline.
gpu::D3DDevice* renderGetDevice();

// drawCommonResetStateNoBlock(device) (sub_82202BD8): the device's render state reset without waiting for the GPU.
void drawCommonResetStateNoBlock(gpu::D3DDevice* device);

}  // namespace detip::native::render

namespace detip::native::d3dx {

// D3DXMatrixInverse(out, determinant, m) (sub_82711658, render_mlMtxInverse).
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx

namespace detip::native::ml {

// mlThreadId(): the calling thread's slot, 0 to 5 (KeTlsGetValue of the thread id slot, inlined). (Also in
// imap_pending.h and weather_pending.h.)
uint32_t mlThreadId();

}  // namespace detip::native::ml

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match.
int32_t glStringCompare(const char* a, const char* b);

// glStringCompareI(a, b) (sub_822271E0): 0 when the strings match in any case.
int32_t glStringCompareI(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// an errno.
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::scenegraph {

// scenegraphInstSelectNodeLOD(node, inst, distance) (sub_8227AD70): the LOD the draw node uses at the distance.
void scenegraphInstSelectNodeLOD(ndGroup_s* node, scenegraphInst_s* inst, float distance);

// The description meCreateFurPhysicsBuffers makes an instance's fur tip buffers from (48 bytes in the constructor's
// frame). The field names past the first are not known; the constructor sets them as listed.
struct scenegraphFurPhysicsBufferDesc_s {
  uint32_t passMask;    // 16: the passes whose vertex buffer nodes get tip buffers, the fur's
  uint32_t unknown_04;  // 0
  int32_t technique;    // the instance's fur physics prepass technique
  uint32_t unknown_0C;  // 1
  uint32_t unknown_10[7];
  float unknown_2C;     // 0
};
static_assert(sizeof(scenegraphFurPhysicsBufferDesc_s) == 0x30);

// meCreateFurPhysicsBuffers(root, inst, desc) (sub_82277128): the instance's fur tip vertex buffers made. (Native in
// scenegraph_inst.cpp.)
void meCreateFurPhysicsBuffers(ndGroup_s* root, scenegraphInst_s* inst, const scenegraphFurPhysicsBufferDesc_s* desc);

}  // namespace detip::native::scenegraph
