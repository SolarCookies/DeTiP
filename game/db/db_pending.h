#pragma once

// db, native: what the native asset database code calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native.
//
// The Direct3D and XG calls (binding a texture, the buffer headers of a garden section) go through the renderer
// (`render`, docs/native_renderer.md) by interfaces of our own. A few are not guest functions but fields or tables the
// original reads inline: they are declared as accessors with the guest address or offset they stand for. The record
// sizes of the id chains are the loaders' (assets), since they lay those records out in host form (the callout
// records are db::dbCallout_s, one after the other).

#include <cstdint>

#include "game/db/db_types.h"
#include "game/hit/hit_types.h"
#include "game/scenegraph/scenegraph_types.h"
#include "ml/ml_types.h"
#include "render/render_types.h"

namespace detip::native::gpu {

struct D3DDevice;  // the Direct3D device

}  // namespace detip::native::gpu

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline.
gpu::D3DDevice* renderGetDevice();

// drawCommonResetStateNoBlock(device) (sub_82202BD8): the device's render state reset without waiting for the GPU.
void drawCommonResetStateNoBlock(gpu::D3DDevice* device);

// D3DDevice_SetTexture(device, sampler, header, samplerMask) (0x8265C530): frame `frame` of the texture bound on the
// sampler for the device's next draws. samplerMask is the bit the guest's dirty mask gets for the sampler (the top bit
// shifted right by sampler + 32, 0 from 64 on). On the guest the header is the frame's 52 byte D3D texture.
void renderDeviceSetTexture(gpu::D3DDevice* device, uint32_t sampler, TextureId texture, uint32_t frame, uint64_t samplerMask);

}  // namespace detip::native::render

namespace detip::native::d3dx {

// D3DXMatrixMultiply(out, a, b) (sub_827113F0, render_D3DXMatrixMultiply): a times b; out may be either.
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

// D3DXMatrixInverse(out, determinant, m) (sub_82711658, render_mlMtxInverse).
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);

// D3DXMatrixTranspose(out, m) (sub_82711570, render_D3DXMatrixTranspose); out may be m.
ml::mlMtx44* D3DXMatrixTranspose(ml::mlMtx44* out, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx

namespace detip::native::ml {

// mlIntersectMovingPointWithStaticSphereTime(from, dir, centre, radius, time) (sub_822454E0): whether the point moving
// from `from` by dir enters the sphere within the move; time is when.
int32_t mlIntersectMovingPointWithStaticSphereTime(const mlVec* from, const mlVec* dir, const mlVec* centre, float radius, float* time);

// mlIntersectMovingSphereWithSphere(centre1, radius1, path1, centre2, radius2, time) (sub_82245470): whether sphere 1
// moving along path1 meets sphere 2 at rest within the move.
int32_t mlIntersectMovingSphereWithSphere(const mlVec* centre1, float radius1, const mlVec* path1, const mlVec* centre2, float radius2, float* time);

}  // namespace detip::native::ml

namespace detip::native::hit {

// HitResult_s.ref (+80): what the hit was on, the primitive or volume record (a pointer natively; hit.h, native in
// hit_result.cpp).
void hitResultSetRef(HitResult_s* hit, const void* ref);

}  // namespace detip::native::hit

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack (stage 1 game/app)

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. The model init reads it inline.
appScene_s* appSceneGetActiveScene();

// appSceneKeepGardenTicking(scene) (sub_821CB680): the garden's loading step run while a long load holds the frame.
void appSceneKeepGardenTicking(appScene_s* scene);

// Me_24's seconds (0x82C34530, the tick counter's word at +8): the game clock animated textures run on. Read inline.
float appGetGameSeconds();

}  // namespace detip::native::app

namespace detip::native::video {

// videoMainUpdateUILoadingScreen() (sub_8229B828): the loading screen drawn once more while a load holds the frame.
void videoMainUpdateUILoadingScreen();

}  // namespace detip::native::video

namespace detip::native::gl {

// glMemPhysicalFree(p) (sub_82222F18): physical (GPU) memory given back.
void glMemPhysicalFree(void* p);

}  // namespace detip::native::gl

namespace detip::native::debug {

// dbFindChunk(chunk, mask, type, id) (sub_82200728, stage 1 game/debug): the next volume after chunk with a surface
// in mask, of the type (0 for any) and the id (-1 for any); null when none.
const db::dbModelVolume_s* dbFindChunk(const void* chunk, uint32_t mask, uint32_t type, uint32_t id);

}  // namespace detip::native::debug

namespace detip::native::avatar {

struct avatarInst_s;  // an avatar (stage 1 game/avatar)

// The surfaces joint `joint` of the avatar's model stands for: the avatar's model (+596), its word at
// (joint + 8) * 4. Read inline by avatarVolumeFindUnit.
uint32_t avatarInstGetModelJointSurfaceMask(const avatarInst_s* avatar, int32_t joint);

}  // namespace detip::native::avatar

