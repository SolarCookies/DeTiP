// light_shadow_shadowbuffer_dual, native: the dual shadow buffer: per slot four matrices (the inner and outer views and
// projections), how they are built around the camera each frame, and the sphere tests against the inner frustum they
// make.
// One buffer's render is light_shadow_render.cpp's.

#include <algorithm>
#include <cmath>

#include "game/cam/cam.h"
#include "game/light/light.h"
#include "game/thread/thread.h"
#include "game/light/light_pending.h"
#include "game/ml/ml_mtx.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "ml/ml_isect.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::light {

namespace {

constexpr float kNearPullBack = 2500.0f;     // 0x82161700
constexpr float kSourceDistance = -1900.0f;  // 0x82161774
constexpr float kAheadOfCamera = 225.0f;     // 0x821616EC
constexpr float kAheadSize = 450.0f;         // 0x8216177C
constexpr float kInnerDepth = 1000.0f;       // 0x82161168
constexpr float kOuterDepth = 1600.0f;       // 0x82161778

// A matrix copied into a slot unless it is the slot's own.
void CopyMatrix(ml::mlMtx44* to, const ml::mlMtx44* from) {
  if (from != to) {
    *to = *from;
  }
}

// The first four planes of the frustum of the slot's inner view times projection, tested against a sphere's centre:
// whether it lies within `limit` of every one.
int32_t SphereWithinInnerPlanes(const ml::mlVec* centre, uint32_t slot, float limit) {
  const lightShadowShadowBufferDualSlot_s& matrices = lightShadowGetShadowBufferDual()->slots[slot];
  ml::mlMtx44 viewProjection;
  ml::mlFrustum_s frustum;
  d3dx::D3DXMatrixMultiply(&viewProjection, &matrices.innerView, &matrices.innerProjection);
  support::supportFrustumConstructFrustum(&viewProjection, &frustum);
  for (int32_t i = 0; i < 4; ++i) {
    const ml::mlVec4& plane = frustum.planes[i];
    const float distance = plane.x * centre->x + plane.y * centre->y + plane.z * centre->z + plane.w;
    if (distance > limit) {
      return 0;
    }
  }
  return 1;
}

}  // namespace

// lightShadowGetShadowBufferDual(): the dual shadow buffer, made cleared on first use.
lightShadowShadowBufferDual_s* lightShadowGetShadowBufferDual() {
  static lightShadowShadowBufferDual_s* const dual = New<lightShadowShadowBufferDual_s>();
  return dual;
}

// lightShadowShadowBufferDualSetMatrices(slot, innerView, innerProjection, outerView, outerProjection) (name
// proposed): the slot's four matrices set.
void lightShadowShadowBufferDualSetMatrices(uint32_t slot, const ml::mlMtx44* innerView, const ml::mlMtx44* innerProjection, const ml::mlMtx44* outerView, const ml::mlMtx44* outerProjection) {
  lightShadowShadowBufferDualSlot_s& matrices = lightShadowGetShadowBufferDual()->slots[slot];
  CopyMatrix(&matrices.innerView, innerView);
  CopyMatrix(&matrices.innerProjection, innerProjection);
  CopyMatrix(&matrices.outerView, outerView);
  CopyMatrix(&matrices.outerProjection, outerProjection);
}
DETIP_NATIVE(sub_8222B0E0, lightShadowShadowBufferDualSetMatrices);

// lightShadowShadowBufferDualGetIsSphereCompletelyWithinInnerFrustum(centre, slot, radius): whether the sphere lies
// inside every plane of the frustum of the slot's inner view times projection by its radius. The original's unused r4
// is left out.
int32_t lightShadowShadowBufferDualGetIsSphereCompletelyWithinInnerFrustum(const ml::mlVec* centre, uint32_t slot, float radius) {
  return SphereWithinInnerPlanes(centre, slot, -radius);
}
DETIP_NATIVE(sub_8222BB20, lightShadowShadowBufferDualGetIsSphereCompletelyWithinInnerFrustum);

// lightShadowShadowBufferDualGetIsSpherePartiallyWithinInnerFrustum(centre, slot, radius): whether the sphere reaches
// inside every plane of the frustum of the slot's inner view times projection. The original's unused r4 is left out.
int32_t lightShadowShadowBufferDualGetIsSpherePartiallyWithinInnerFrustum(const ml::mlVec* centre, uint32_t slot, float radius) {
  return SphereWithinInnerPlanes(centre, slot, radius);
}
DETIP_NATIVE(sub_8222BBE0, lightShadowShadowBufferDualGetIsSpherePartiallyWithinInnerFrustum);

// meCalculateViewProjectionShadowMatrices(eye, at, view, projection, size, depth): an orthographic shadow projection of
// the size from the eye, from a near plane 2500 before the target (at 0 at the least) to depth past it, and the view
// looking from the eye at the target with x as up. The original's unused r5 to r7 and f2 are left out.
void meCalculateViewProjectionShadowMatrices(const ml::mlVec* eye, const ml::mlVec* at, ml::mlMtx44* view, ml::mlMtx44* projection, float size, float depth) {
  const ml::mlVec up = {1.0f, 0.0f, 0.0f};
  const float distance = Distance(*at, *eye);
  float nearPlane = distance - kNearPullBack;
  nearPlane = std::max(0.0f, nearPlane);
  const float farPlane = distance + depth;
  d3dx::D3DXMatrixOrthoLH(projection, size, size, nearPlane, farPlane);
  d3dx::D3DXMatrixLookAtLH(view, eye, at, &up);
}
DETIP_NATIVE(sub_8222BCA0, meCalculateViewProjectionShadowMatrices);

// lightShadowShadowBufferDualGetUVTransformMatrix(outer, slot, out): the view times projection of the slot's inner
// (outer 0) or outer (1) buffer, then scaled by a half (y flipped) and moved by a half, taking clip space to the
// buffer's texture coordinates.
void lightShadowShadowBufferDualGetUVTransformMatrix(uint32_t outer, uint32_t slot, ml::mlMtx44* out) {
  ml::mlMtx44 scale;
  ml::mlMtx44 offset;
  ml::mlMtxIdentity(&scale);
  scale.m[0][0] = 0.5f;
  scale.m[1][1] = -0.5f;
  ml::mlMtxIdentity(&offset);
  offset.m[3][0] = 0.5f;
  offset.m[3][1] = 0.5f;
  // The original indexes the slot's matrices (inner view, outer view, inner projection, outer projection) by outer and
  // outer + 2; outer is 0 or 1.
  const lightShadowShadowBufferDualSlot_s& matrices = lightShadowGetShadowBufferDual()->slots[slot];
  const ml::mlMtx44& view = outer == 0 ? matrices.innerView : matrices.outerView;
  const ml::mlMtx44& projection = outer == 0 ? matrices.innerProjection : matrices.outerProjection;
  d3dx::D3DXMatrixMultiply(out, &view, &projection);
  d3dx::D3DXMatrixMultiply(out, out, &scale);
  d3dx::D3DXMatrixMultiply(out, out, &offset);
}
DETIP_NATIVE(sub_8222AE50, lightShadowShadowBufferDualGetUVTransformMatrix);

// lightShadowShadowBufferDualBuildTransformMatrices(slot): the slot's two buffers placed under the light. The inner
// buffer is centred its radius from the camera towards the focus point (on the focus point when that is turned off or
// the camera is above it), the outer one on the origin at its own radius, or once 225 ahead of the camera at 450 when
// asked. Nothing is built while the light sits at the origin.
void lightShadowShadowBufferDualBuildTransformMatrices(uint32_t slot) {
  lightShadowGlobalLightSourceOverride_s* override = lightShadowGetGlobalLightSourceOverrideData();
  float lightX;
  float lightY;
  float lightZ;
  if (override->active == 0) {
    const ml::mlVec& direction = lightMainGetWorkspace()->dirLightDir;
    lightX = direction.x * kSourceDistance;
    lightY = direction.y * kSourceDistance;
    lightZ = direction.z * kSourceDistance;
    override->source.x = lightX;
    override->source.y = lightY;
    override->source.z = lightZ;
  } else {
    lightZ = override->source.z;
    lightY = override->source.y;
    lightX = override->source.x;
  }
  cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  const cam::camVirt_s* viewed = camera->virtCam;
  float cameraX = 0.0f;
  float cameraZ = 0.0f;
  if (viewed != nullptr) {
    cameraX = viewed->pos.x;
    cameraZ = viewed->pos.z;
  }
  const float lengthSq = lightX * lightX + lightY * lightY + lightZ * lightZ;
  if (!(lengthSq > 0.0f)) {
    return;
  }

  // The inner buffer's centre: the focus point, or the camera moved its radius towards it.
  lightShadowShadowBufferDual_s* dual = lightShadowGetShadowBufferDual();
  ml::mlVec innerCentre;
  const uint32_t ignoreCamera = dual->ignoreCamera;
  const float innerRadius = dual->innerRadius;
  float innerX = dual->focusPoint.x;
  float innerZ = dual->focusPoint.z;
  float innerY;
  float towardX = 0.0f;
  float towardZ = 0.0f;
  bool towardFocus = false;
  if (ignoreCamera == 0) {
    towardX = innerX - cameraX;
    towardZ = innerZ - cameraZ;
    innerCentre.x = towardX;
    innerCentre.y = 0.0f;
    innerCentre.z = towardZ;
    towardFocus = !(towardX == 0.0f) || !(towardZ == 0.0f);
  }
  if (towardFocus) {
    ml::mlVecMeNormalize(&innerCentre);
    towardX = innerRadius * innerCentre.x;
    towardZ = innerRadius * innerCentre.z;
    innerY = innerRadius * innerCentre.y;
    innerX = cameraX + towardX;
    innerZ = cameraZ + towardZ;
  } else {
    innerY = dual->focusPoint.y;
  }
  innerCentre = {innerX, innerY, innerZ};

  // The outer buffer's centre and size.
  ml::mlVec outerCentre;
  float outerX;
  float outerY;
  float outerZ;
  float outerSize;
  if (dual->outerAheadOfCamera != 0) {
    ml::mlVec position;
    cam::camMainGetPos(&position);
    const ml::mlVec& direction = camera->dirVec;
    const float directionX = direction.x;
    outerSize = kAheadSize;
    outerX = position.x + directionX * kAheadOfCamera;
    outerY = position.y + direction.y * kAheadOfCamera;
    const float directionZ = direction.z;
    outerZ = position.z + directionZ * kAheadOfCamera;
    outerCentre = {outerX, outerY, outerZ};
    if (ignoreCamera == 0 && towardX == 0.0f && towardZ == 0.0f) {
      // The camera above the focus point: the inner buffer moves its radius ahead of the camera instead.
      innerX = position.x + directionX * innerRadius;
      innerY = position.y + innerRadius * 0.0f;
      innerZ = position.z + directionZ * innerRadius;
      innerCentre = {innerX, innerY, innerZ};
    }
    dual->outerAheadOfCamera = 0;
  } else {
    outerZ = 0.0f;
    outerY = 0.0f;
    outerX = 0.0f;
    outerCentre = {outerX, outerY, outerZ};
    outerSize = dual->outerRadius * 2.0f;
  }

  // Each buffer looks from its centre moved by the light's offset.
  const ml::mlVec innerEye = {lightX + innerX, lightY + innerY, lightZ + innerZ};
  const ml::mlVec outerEye = {lightX + outerX, lightY + outerY, lightZ + outerZ};
  lightShadowShadowBufferDualSlot_s& matrices = dual->slots[slot];
  meCalculateViewProjectionShadowMatrices(&innerEye, &innerCentre, &matrices.innerView, &matrices.innerProjection, innerRadius * 2.0f, kInnerDepth);
  meCalculateViewProjectionShadowMatrices(&outerEye, &outerCentre, &matrices.outerView, &matrices.outerProjection, outerSize, kOuterDepth);
}
DETIP_NATIVE(sub_8222B178, lightShadowShadowBufferDualBuildTransformMatrices);

// lightShadowGetShadowListLock(slot): the lock of a tick parity's casters and matrices (0x83D30230, the console's of
// both the dual buffers and the caster lists).
thread::threadSpinLockNested_s* lightShadowGetShadowListLock(uint32_t slot) {
  static thread::threadSpinLockNested_s locks[kShadowBufferDualSlots] = {{-1, 0}, {-1, 0}};
  return &locks[slot];
}

// lightShadowShadowBufferDualRenderBothShadowBuffers(context, slot, override): the slot's inner and outer buffers
// rendered under its lock, from the override's matrices when one is given, else the slot's own, while the light is
// not at the origin.
void lightShadowShadowBufferDualRenderBothShadowBuffers(void* context, uint32_t slot, const lightShadowDualOverride_s* override) {
  thread::threadSpinLockNested_s* const lock = lightShadowGetShadowListLock(slot);
  thread::threadSpinLockNestedLock(lock);
  const ml::mlVec* const light = override != nullptr ? lightShadowDualOverrideGetLight(override) : lightShadowGetGlobalLightSourceOverridePtr();
  if (LengthSq(*light) > 0.0f) {
    if (override != nullptr) {
      lightShadowShadowBufferDualRender(context, lightShadowDualOverrideGetMatrix(override, 384), lightShadowDualOverrideGetMatrix(override, 512), 0, override);
      lightShadowShadowBufferDualRender(context, lightShadowDualOverrideGetMatrix(override, 448), lightShadowDualOverrideGetMatrix(override, 576), 1, override);
    } else {
      const lightShadowShadowBufferDualSlot_s& matrices = lightShadowGetShadowBufferDual()->slots[slot];
      lightShadowShadowBufferDualRender(context, &matrices.innerView, &matrices.innerProjection, 0, nullptr);
      lightShadowShadowBufferDualRender(context, &matrices.outerView, &matrices.outerProjection, 1, nullptr);
    }
  }
  thread::threadSpinLockNestedUnlock(lock);
}
DETIP_NATIVE(sub_8222B430, lightShadowShadowBufferDualRenderBothShadowBuffers);

}  // namespace detip::native::light
