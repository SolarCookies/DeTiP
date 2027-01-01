// draw_userclipplanes, native: the user clip planes the game sets for a pass: moved into clip space onto the device and
// switched on, or all switched off. The console's callers name the device; natively it is the one the calling thread's
// model draws go to (gl_model.h), the render job's where the cursor's ring draws, the main device on the game thread.

#include <cstdint>

#include "core/native.h"
#include "game/draw/draw.h"
#include "game/draw/draw_pending.h"
#include "game/gl/gl_model.h"

namespace detip::native::render {

drawUserClipPlane_s* drawGetUserClipPlanes() {
  static drawUserClipPlane_s planes[kUserClipPlaneCount] = {};
  return planes;
}

float* UserClipPlane() {
  return &drawGetUserClipPlanes()[0].plane.x;
}

uint32_t* UserClipPlaneEnabled() {
  return &drawGetUserClipPlanes()[0].enabled;
}

namespace {

gpu::D3DDevice* ClipDevice() {
  gpu::D3DDevice* const device = gl::glModelGetTargetDevice();
  return device != nullptr ? device : renderGetDevice();
}

}  // namespace

// render_DisableUserClipPlanes(device): every user clip plane off, in the game's table and on the device, which marks
// the clip state dirty.
void DisableUserClipPlanes() {
  drawUserClipPlane_s* planes = drawGetUserClipPlanes();
  for (uint32_t plane = 0; plane < kUserClipPlaneCount; ++plane) {
    planes[plane].enabled = 0;
  }
  renderDeviceSetUserClipPlanesEnabled(ClipDevice(), 0);
}
DETIP_NATIVE(sub_82208268, DisableUserClipPlanes);

// render_SetUserClipPlanes(view, projection, device): each enabled plane of the game's table moved into clip space (by
// the inverse transpose of view times projection) onto the device, the enabled ones switched on, the clip state marked
// to send. The callers' third argument (the guest device) is the thread's model device natively.
void SetUserClipPlanes(const ml::mlMtx44* view, const ml::mlMtx44* proj, [[maybe_unused]] uint32_t arg) {
  gpu::D3DDevice* device = ClipDevice();
  ml::mlMtx44 transform;
  d3dx::D3DXMatrixMultiply(&transform, view, proj);
  d3dx::D3DXMatrixInverse(&transform, nullptr, &transform);
  d3dx::D3DXMatrixTranspose(&transform, &transform);
  const drawUserClipPlane_s* planes = drawGetUserClipPlanes();
  uint32_t enabled = 0;
  for (uint32_t index = 0; index < kUserClipPlaneCount; ++index) {
    if (planes[index].enabled == 0) {
      continue;
    }
    ml::mlVec4 plane;
    d3dx::D3DXVec4Transform(&plane, &planes[index].plane, &transform);
    enabled |= 1u << index;
    renderDeviceSetUserClipPlane(device, index, &plane);
  }
  renderDeviceSetUserClipPlanesEnabled(device, enabled);
}
DETIP_NATIVE(sub_822082C0, SetUserClipPlanes);

}  // namespace detip::native::render
