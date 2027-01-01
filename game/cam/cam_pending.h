#pragma once

// cam, native: what the native camera code calls that has no native version yet. Declared only, with the guest symbol
// each stands for; they get their definitions when their modules go native.
//
// A few are not guest functions but fields the original reads inline from structures that have no native layout yet
// (the scene, the time scale, the render device). They are declared as accessors, with the guest address or offset the
// original reads, and are replaced by plain field reads once those structures are native.

#include <cstdint>

#include "game/anim/anim_pending.h"      // asset::assetManOpen_821D1CD0, asset::assetManCloseData
#include "game/asset/asset.h"
#include "game/scenegraph/scenegraph.h"  // scenegraph::scenegraphDrawSetViewMtx, scenegraphDrawSetProjectionMtx
#include "ml/ml_isect.h"
#include "ml/ml_types.h"

namespace detip::native::gpu {

struct D3DDevice;  // the Direct3D device the camera sets its viewport on

}  // namespace detip::native::gpu

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack (stage 1 game/app)

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene (the scene workspace 0x83D26F70, +0xC60 unit, its
// +4), null without one. camShakeTick reads it inline.
appScene_s* appSceneGetActiveScene();

// The viewed unit's scene (the scene workspace 0x83D26F70, +0xC64 unit, its +4), null without one. Read inline.
appScene_s* appSceneGetViewedScene();

// The scene's +0xC3C: above 0 while it is paused, when shakes do not advance. Read inline.
float appSceneGetPauseSecs(const appScene_s* scene);

// The scene's +0xC24: the seconds of its tick. Read inline.
float appSceneGetTickSecs(const appScene_s* scene);

// The game's time scale (0x83D30254). Read inline.
float appGetTimeScale();

}  // namespace detip::native::app

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline.
gpu::D3DDevice* renderGetDevice();

}  // namespace detip::native::render

namespace detip::native::d3dx {

// D3DXMatrixRotationQuaternion(out, q) (sub_82711DD0).
ml::mlMtx44* D3DXMatrixRotationQuaternion(ml::mlMtx44* out, const ml::mlQuat* q);

// D3DXMatrixTranslation(out, x, y, z) (sub_82711A10, render_D3DXMatrixTranslation).
ml::mlMtx44* D3DXMatrixTranslation(ml::mlMtx44* out, float x, float y, float z);

// D3DXMatrixMultiply(out, a, b) (sub_827113F0, render_D3DXMatrixMultiply): a times b; out may be either.
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

// D3DXMatrixInverse(out, determinant, m) (sub_82711658, render_mlMtxInverse).
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);

// D3DXMatrixTranspose(out, m) (sub_82711570, render_D3DXMatrixTranspose); out may be m.
ml::mlMtx44* D3DXMatrixTranspose(ml::mlMtx44* out, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx

namespace detip::native::ml {

// mlMtxPerspective(out, fovY, aspect, nearZ, farZ) (rex_mlMtxPerspective_82247408): fovY in degrees.
void mlMtxPerspective(mlMtx44* out, float fovY, float aspect, float nearZ, float farZ);

}  // namespace detip::native::ml

namespace detip::native::gl {

// glStringCompareI(a, b) (sub_822271E0): 0 when the strings match in any case.
int32_t glStringCompareI(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::cam {

struct camMainWorkspace_s;

}  // namespace detip::native::cam

namespace detip::native::support {

// supportCamCalculateNearFarFromView(ws, nearDist, farDist) (sub_8228B3E8): the near and far planes fitted to the view.
void supportCamCalculateNearFarFromView(cam::camMainWorkspace_s* ws, float* nearDist, float* farDist);

// supportFrustumConstructClippingFrustum(fovY, aspect, nearDist, farDist, camToWorld, out)
// (rex_supportFrustumConstructClippingFrustum_8228BE08).
void supportFrustumConstructClippingFrustum(float fovY, float aspect, float nearDist, float farDist, const ml::mlMtx44* camToWorld, ml::mlFrustum_s* out);

}  // namespace detip::native::support

namespace detip::native::cam {

// meSetViewport(device) (sub_821F0D18): the device viewport set to the output viewport when it changed. Decompiled in
// cam_main but not native: it sets the viewport on the Direct3D device.
void meSetViewport(gpu::D3DDevice* device);

// camMainReset() (sub_821F0570): the main camera back to its default camera. Not decompiled yet.
void camMainReset();

}  // namespace detip::native::cam
