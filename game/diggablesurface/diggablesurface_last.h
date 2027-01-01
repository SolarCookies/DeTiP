#pragma once

// diggablesurface, native: the declarations of the surface's last functions (wave 4) that no other header has yet
// (the tessellation factor pass, the projected decal, the water constants and the remote sand and snow brush), the
// garden setup unit Init reads, and the tiled texel address the field texture code shares. Init, the destructor,
// BuildFinBuffers, UploadFields, the uploaded rectangle copy, the locks and the sand and snow send are declared in
// diggablesurface_rest.h and diggablesurface_pending.h, whose signatures the definitions match.

#include <cstdint>

#include "game/db/db_types.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::rendermanager {

struct rendermanagerGlobalState_s;

}  // namespace detip::native::rendermanager

namespace detip::native::gs {

struct gsState_s;

}  // namespace detip::native::gs

namespace detip::native::live {

struct liveMsg_s;

}  // namespace detip::native::live

namespace detip::native::diggablesurface {

// The garden setup unit (unit 10 of the background model, meGetUnit(model, 10)), db_types.h: every vertex of the grid
// (row x, column z), the perimeter meshes with the name of their texture set, and the long grass patch meshes.
using diggablesurfaceSetupVertex_s = db::dbGardenSetupVertex_s;
using diggablesurfaceSetupPerimeterMesh_s = db::dbGardenMesh_s;
using diggablesurfaceSetupPatchMesh_s = db::dbGardenMesh_s;
using diggablesurfaceSetupUnit_s = db::dbGardenSetup_s;

// The texel (x, z) of a 129 by 129 field texture of 4 byte texels in the console's tiled layout, in texels:
// XGAddress2DTiledOffset as the original inlines it, its width folded to 160 (five 32 texel tiles).
inline uint32_t TiledTexel(uint32_t x, uint32_t z) {
  constexpr uint32_t kLogBpp = 2;
  const uint32_t tileRow = (z >> 5) + ((z >> 3) & 0x1FFFFFFCu);
  const uint32_t micro = ((x & 7) + ((z << 2) & 0x18)) << kLogBpp;
  const uint32_t macro = ((x >> 5) + tileRow) << (kLogBpp + 7);
  const uint32_t offset = macro + (((micro & 0xFFFFFFF0u) + ((z << 3) & 8)) << 1) + (micro & 15) + ((z & 8) << (kLogBpp + 3));
  const uint32_t tiled = ((((offset & 0xFFFFFE00u) + ((z << 4) & 0x100)) << 1) + (offset & 0x1C0)) << 2;
  const uint32_t bank = ((((z << 1) & 0xFFFFFFF0u) + x) << 3) & 0xC0;
  return (tiled + (offset & 63) + bank) >> kLogBpp;
}

// diggablesurface_inst.cpp
void diggableSurfaceComputeTessFactors(diggablesurfaceInst_s* surface, const ml::mlMtx44* view, const ml::mlMtx44* projection, const mlVec* camera, gpu::D3DDevice* device);

// diggablesurface_render.cpp: the screen mask job's draw (diggableSurfaceDraw is declared in pinatabg_pending.h), and the
// surface's draw data let go (native only, from the destructor).
void diggableSurfaceDrawScreenMask(diggablesurfaceInst_s* surface, app::appScene_s* scene, gpu::D3DDevice* device, const rendermanager::rendermanagerGlobalState_s* state);
void diggableSurfaceRenderRelease(const diggablesurfaceInst_s* surface);
// Native only: the diggable surface of a pinata scene's garden (its first background's, when that is a pinata
// background), null for any other scene.
diggablesurfaceInst_s* diggableSurfaceOfScene(app::appScene_s* scene);

// diggablesurface_grass.cpp
void diggableSurfaceDrawProjectedDecal(diggablesurfaceInst_s* surface, const mlVec* eye, const mlVec* target, const mlVec* up, float size, uint32_t a, db::dbTexture_s* texture, uint32_t b, uint32_t c, uint32_t d);
void diggableSurfaceSetWaterAspectConstant(gpu::D3DDevice* device, const gs::gsState_s* gs);

// diggablesurface_sandandsnow.cpp
void diggablesurfaceSandAndSnowHandleRemoteBrush(const live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::diggablesurface
