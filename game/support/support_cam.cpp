// support_cam, native: the main camera's screen for the gameplay code: a world position mapped to a pixel of the
// output viewport, the view ray through a pixel, a box tested against the view frustum, and the clip planes. Native
// only: the frame's pixels turned into the UI canvas's units for UI placed over the world.

#include <array>
#include <cstdint>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/render/render_device.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "lib/intersect/intersect.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"
#include "render/ui/ui_placement.h"

namespace detip::native::support {

namespace {

constexpr float kBehindCamera = -1.0e-5f;  // 0x821613D4: a view space z above this is behind the camera
constexpr float kNearPlane = 1.0f;        // 0x8215C734
constexpr float kFarPlane = 5000.0f;      // 0x8215C730

// Native only: the frame's size in pixels, and the canvas's placement on it for UI placed over the world (anchored in
// the middle, render/ui/ui_placement.h).
std::array<float, 2> FrameSize() {
  return {static_cast<float>(render::renderDevicePixelWidth()), static_cast<float>(render::renderDevicePixelHeight())};
}

render::ui::CanvasPlacement OverWorldPlacement() {
  return render::ui::CanvasPlacement::For(render::renderDeviceDisplayAspect(), render::ui::UiAnchor{});
}

}  // namespace

// supportCamMapPosToPixel(pos, out, onScreen, mapped): the pixel of the output viewport pos is seen at (out, x and y);
// onScreen (when given) says whether it lies inside the screen. With mapped the clip space position is mapped and
// clamped to the viewport, otherwise only scaled to it. Returns 0 (onScreen cleared) for a point behind the camera.
uint32_t supportCamMapPosToPixel(const ml::mlVec* pos, float* out, uint32_t* onScreen, uint32_t mapped) {
  cam::camMainUpdate(render::renderGetDevice());
  cam::camMainWorkspace_s* ws = cam::camMainGetWorkspace();
  ml::mlVec4 world{};
  ml::mlVec4 view{};
  ml::mlVec4 clip{};
  world = {pos->x, pos->y, pos->z, 1.0f};
  ml::mlVec4Transform(&ws->viewMtx, &world, &view);
  if (view.z > kBehindCamera) {
    if (onScreen != nullptr) {
      *onScreen = 0;
    }
    return 0;
  }
  cam::camViewport_s viewport{};
  cam::camMainGetOutputViewport(&viewport);
  ml::mlVec4Transform(&ws->projMtx, &view, &clip);
  float x = 0.0f;
  float y = 0.0f;
  const float w = clip.w;
  if (!(w == 0.0f)) {
    const float inverse = 1.0f / w;
    x = inverse * clip.x;
    y = inverse * clip.y;
  }
  if (onScreen != nullptr) {
    const bool inside = !(x < -1.0f) && x < 1.0f && !(y < -1.0f) && y < 1.0f;
    *onScreen = inside ? 1u : 0u;
  }
  const int32_t width = viewport.w;
  if (mapped != 0) {
    out[0] = ml::mlMap(x, -1.0f, 1.0f, 0.0f, static_cast<float>(width));
    out[1] = ml::mlMap(y, -1.0f, 1.0f, static_cast<float>(viewport.h), 0.0f);
  } else {
    const float height = static_cast<float>(viewport.h);
    out[0] = ((x - -1.0f) * 0.5f) * static_cast<float>(width);
    out[1] = height - (y + 1.0f) * 0.5f * height;
  }
  const float left = static_cast<float>(viewport.x);
  const float top = static_cast<float>(viewport.y);
  out[0] += left;
  out[1] += top;
  return 1;
}
DETIP_NATIVE(sub_8228AD38, supportCamMapPosToPixel);

// meGetVecThroughPixel(pixel, depth, out): out set to the world position `depth` in front of the camera seen at the
// pixel of the output viewport.
void meGetVecThroughPixel(const float* pixel, float depth, ml::mlVec* out) {
  cam::camViewport_s viewport{};
  cam::camMainGetOutputViewport(&viewport);
  const cam::camMainWorkspace_s* ws = cam::camMainGetWorkspace();
  const float height = static_cast<float>(viewport.h);
  const float width = static_cast<float>(viewport.w);
  const cam::camVirt_s* virtCam = ws->virtCam;
  const float screenRatio = virtCam->screenRatio;
  const float perPixel = depth / virtCam->screenDist;
  // Native: screenDist is in the frame's rows, so the way across is turned into rows as well. The two differ when a fixed
  // Resolution is shown at another Aspect Ratio (render/render_size.h).
  const float fromCentreX = (pixel[0] - width * 0.5f) / screenRatio * render::renderDevicePixelAspect();
  const float fromCentreY = pixel[1] - height * 0.5f;
  // The camera space point taken to the world by the camera's matrix.
  *out = TransformPoint({fromCentreX * perPixel, -fromCentreY * perPixel, -depth}, ws->visCamToWorldMtx);
}
DETIP_NATIVE(sub_8228B258, meGetVecThroughPixel);

// supportCamPixelToCanvas(pixel, canvas): native only; the canvas point (x, y) a middle anchored element is drawn at
// over the frame pixel.
void supportCamPixelToCanvas(const float* pixel, float* canvas) {
  const std::array<float, 2> point = OverWorldPlacement().FromTarget({pixel[0], pixel[1]}, FrameSize());
  canvas[0] = point[0];
  canvas[1] = point[1];
}

// supportCamCanvasToPixel(canvas, pixel): native only; the frame pixel a middle anchored element's canvas point is
// drawn at.
void supportCamCanvasToPixel(const float* canvas, float* pixel) {
  const std::array<float, 2> point = OverWorldPlacement().ToTarget({canvas[0], canvas[1]}, FrameSize());
  pixel[0] = point[0];
  pixel[1] = point[1];
}

// supportCamMapPosToCanvas(pos, out, onScreen, mapped): native only; supportCamMapPosToPixel with the pixel turned into
// the canvas point drawn there (onScreen still says whether it is inside the frame).
uint32_t supportCamMapPosToCanvas(const ml::mlVec* pos, float* out, uint32_t* onScreen, uint32_t mapped) {
  const uint32_t result = supportCamMapPosToPixel(pos, out, onScreen, mapped);
  supportCamPixelToCanvas(out, out);
  return result;
}

// supportCamPixelsPerConsolePixel(): native only; the console's screen was 720 pixels high, and the 3D view keeps its
// vertical view on every window, so a distance on that screen is the frame's height over 720 of the frame's pixels.
float supportCamPixelsPerConsolePixel() {
  return static_cast<float>(render::renderDevicePixelHeight()) / render::ui::kCanvasHeight;
}

// meIsBoxInMainCameraFrustum(min, max): whether the box may be seen by the main camera (an inexact frustum test, with
// the viewed camera's last culling plane).
uint32_t meIsBoxInMainCameraFrustum(const ml::mlVec* min, const ml::mlVec* max) {
  cam::camMainWorkspace_s* ws = cam::camMainGetWorkspace();
  return intersect::intrStaticFrustumAABBInexact(&ws->clipFrustum, min, max, &ws->virtCam->planeIdx) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8228B3A0, meIsBoxInMainCameraFrustum);

// supportCamCalculateNearFarFromView(view, nearPlane, farPlane): the camera's clip planes: near 1, far 5000. Retail
// quirk: the original first works out a far plane from the view (the deepest of 19 corners of the active scene's
// bounds seen through it, plus 100, or 1500 when the scene has no bounds), keeps it in *farPlane when it is deeper,
// makes *farPlane at least nearPlane + 1, and then stores 5000 over it whatever it found. Only the last store can be
// seen, so the rest is left out, as stage 1 leaves it.
void supportCamCalculateNearFarFromView(cam::camMainWorkspace_s* view, float* nearPlane, float* farPlane) {
  static_cast<void>(view);
  *nearPlane = kNearPlane;
  *farPlane = kFarPlane;
}
DETIP_NATIVE(sub_8228B3E8, supportCamCalculateNearFarFromView);

}  // namespace detip::native::support
