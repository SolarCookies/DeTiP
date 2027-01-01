// cam_main, native: the main camera: the view and projection of the virtual camera being viewed, the viewport fitted to
// its aspect, and the orthographic mode.
//
// meSetViewport is not native: it sets the viewport on the Direct3D device (cam_pending.h).

#include <algorithm>
#include <bit>
#include <memory>

#include "game/cam/cam.h"
#include "game/cam/cam_main_viewport_pending.h"
#include "game/cam/cam_pending.h"
#include "game/render/render_device.h"
#include "game/video/video.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "math/math_euler.h"
#include "math/math_quat.h"
#include "math/math_trig.h"
#include "ml/ml_fpu.h"
#include "ml/ml_mtx.h"
#include "ml/ml_quat_b2.h"
#include "ml/ml_rect.h"
#include "render/frame/frame_rect_work.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::cam {

namespace {

constexpr float kAspect4x3Value = std::bit_cast<float>(0x3FAAAAABu);      // 0x821612E8, 4 / 3
constexpr float kAspect16x9Value = std::bit_cast<float>(0x3FE38E39u);     // 0x821612EC, 16 / 9
constexpr float kAspect235Value = std::bit_cast<float>(0x40166666u);      // 0x821612F0, 2.35
constexpr float kMaxFarDist = 5000.0f;                                    // 0x8215C730
constexpr float kFovViewportAspect = 55.0f;                               // 0x821613EC: a camera following the display
constexpr float kFilmScale = 2.0f;                                        // 0x820E6F80
constexpr float kRadiansToFov = std::bit_cast<float>(0x42E52EE0u);        // 0x821614D0: 360 / pi, twice the half angle
constexpr float kFovToHalfRadians = std::bit_cast<float>(0x3C0EFA35u);    // 0x82161298: pi / 360
constexpr float kNoFocalLength = -1.0f;                                   // 0x820F5ABC
constexpr float kForward = -1.0f;                                         // 0x820F5ABC: the camera looks down -z
constexpr float kOrthoNear = -1000.0f;                                    // 0x8210AA08
constexpr float kOrthoFar = 1000.0f;                                      // 0x82161168

// The lens of each camVirt_Aspect_e but the viewport's (g_camVirtAspectLenses, 0x82BF17AC): its aspect, film size and
// default focal length.
struct AspectLens {
  float aspect;
  float film;
  float focalLength;
};

constexpr AspectLens kAspectLenses[3] = {
    {std::bit_cast<float>(0x3FAAAAABu), std::bit_cast<float>(0x4178B780u), std::bit_cast<float>(0x416EE3E8u)},
    {std::bit_cast<float>(0x3FE38E39u), std::bit_cast<float>(0x41C00625u), std::bit_cast<float>(0x41B86FF5u)},
    {std::bit_cast<float>(0x40166666u), std::bit_cast<float>(0x41C00625u), std::bit_cast<float>(0x41B86FF5u)},
};

// The identity the orthographic camera's view is copied from (0x82BF78D0).
constexpr ml::mlMtx44 kIdentity = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};

// The position camMainGetPosPtr gives without a camera (0x820EB760).
constexpr ml::mlVec kNoPosition = {0.0f, 0.0f, 0.0f};

// The width over height of an aspect type (4:3, 16:9, 2.35:1; the viewport type counts as 16:9).
float AspectValue(uint32_t type) {
  if (type < kAspect16x9) {
    return kAspect4x3Value;
  }
  if (type == kAspect16x9 || type >= kAspectViewport) {
    return kAspect16x9Value;
  }
  return kAspect235Value;
}

// Native: the display's aspect, the shape of the camera's viewport on the window. On the console the back buffer was
// always 1280 by 720 and the display's aspect one of two types (camMainWorkspace_s::viewportAspect: 16:9 on a wide
// television, 4:3 on another); natively the viewport is in the frame's pixels, which follow the window
// (game/render/render_size.h), so its aspect is the viewport's own width over its height times the shape of a pixel.
// 16:9 before there is a viewport.
float DisplayAspect(const camMainWorkspace_s* ws) {
  if (ws->viewport.w <= 0 || ws->viewport.h <= 0) {
    return kAspect16x9Value;
  }
  return static_cast<float>(ws->viewport.w) / static_cast<float>(ws->viewport.h) * render::renderDevicePixelAspect();
}

// The output viewport and the viewport as the rectangles mlRectFitAspect takes (the same layout).
ml::mlRectI_s* AsRect(camViewport_s* viewport) {
  return reinterpret_cast<ml::mlRectI_s*>(viewport);
}

}  // namespace

// camMainGetWorkspace(): the main camera, made cleared on first use.
camMainWorkspace_s* camMainGetWorkspace() {
  static camMainWorkspace_s* const workspace = New<camMainWorkspace_s>();
  return workspace;
}

// camMainSetViewport(x, y, w, h): the viewport, marking it and the output viewport dirty when it changes.
void camMainSetViewport(int32_t x, int32_t y, int32_t w, int32_t h) {
  camMainWorkspace_s* ws = camMainGetWorkspace();
  camViewport_s& viewport = ws->viewport;
  if (viewport.x == x && viewport.y == y && viewport.w == w && viewport.h == h) {
    return;
  }
  viewport.x = x;
  viewport.y = y;
  viewport.w = w;
  viewport.h = h;
  ws->D3DViewportIsDirty = 1;
  ws->outputViewportIsDirty = 1;
}
DETIP_NATIVE(sub_821F0630, camMainSetViewport);

// camMainDisableMode(mode, device): mode 0 leaves the orthographic camera (and recalculates); mode 1 resets the device
// viewport.
void camMainDisableMode(uint32_t mode, gpu::D3DDevice* device) {
  camMainWorkspace_s* ws = camMainGetWorkspace();
  if (mode == 1) {
    ws->D3DViewportIsDirty = 1;
    meUpdateOutputViewport();
    meSetViewport(device);
    return;
  }
  if (mode != 0 || ws->isOrthoCamera == 0) {
    return;
  }
  ws->isOrthoCamera = 0;
  ws->outputViewportIsDirty = 1;
  ws->viewIsDirty = 1;
  ws->projIsDirty = 1;
  camMainUpdate(device);
}
DETIP_NATIVE(sub_821F0690, camMainDisableMode);

// camMainGetAspectRatio(): the viewed camera's aspect, or the display's when the camera follows it.
//
// Native: the display's aspect (DisplayAspect), so the camera's picture fills the window whatever its shape. Every lens
// of kAspectLenses gives the same vertical field of view (55 degrees), so a camera keeps its vertical view and sees
// more to the sides on a window wider than 16:9 and less on a narrower one, as PC games do. The one exception is a
// camera made wider than the window (a 2.35:1 cinematic camera in a 16:9 window): it keeps its own aspect and the output
// viewport is fitted inside the window with bars above and below, as the original fitted it inside a 16:9 television.
// On the console a camera's aspect was its type's (AspectValue), the viewport type taking the display's.
float camMainGetAspectRatio() {
  const camMainWorkspace_s* ws = camMainGetWorkspace();
  uint32_t type = ws->virtCam->aspectType;
  if (type == kAspectViewport) {
    type = ws->viewportAspect;
  }
  const float display = DisplayAspect(ws);
  const float own = AspectValue(type);
  return type == kAspect235 && own > display ? own : display;
}
DETIP_NATIVE(rex_camMainGetAspectRatio_821F0730, camMainGetAspectRatio);

// camMainGetOutputViewport(viewport): the output viewport, brought up to date.
void camMainGetOutputViewport(camViewport_s* viewport) {
  meUpdateOutputViewport();
  *viewport = camMainGetWorkspace()->outputViewport;
}
DETIP_NATIVE(sub_821F0788, camMainGetOutputViewport);

// camMainGetPos(pos): the viewed camera's position, or the origin without one.
void camMainGetPos(ml::mlVec* pos) {
  const camVirt_s* cam = camMainGetWorkspace()->virtCam;
  if (cam == nullptr) {
    *pos = {};
    return;
  }
  *pos = cam->pos;
}
DETIP_NATIVE(rex_camMainGetPos_821F07E0, camMainGetPos);

// camMainGetPosPtr(): the viewed camera's position, or a zero vector without one.
const ml::mlVec* camMainGetPosPtr() {
  const camVirt_s* cam = camMainGetWorkspace()->virtCam;
  return cam != nullptr ? &cam->pos : &kNoPosition;
}
DETIP_NATIVE(sub_821F0830, camMainGetPosPtr);

// camMainUpdate(device): the view, the output viewport and the device viewport brought up to date, then the
// projection (far clipped at 5000) and the clipping frustum when the projection changed outside orthographic mode.
void camMainUpdate(gpu::D3DDevice* device) {
  meCalculateView();
  meUpdateOutputViewport();
  meSetViewport(device);
  camMainWorkspace_s* ws = camMainGetWorkspace();
  if (ws->projIsDirty == 0 || ws->isOrthoCamera != 0) {
    return;
  }
  ws->virtCam->farDist = std::min(ws->virtCam->farDist, kMaxFarDist);
  const float farDist = ws->virtCam->farDist;
  const float nearDist = ws->virtCam->nearDist;
  const float aspect = camMainGetAspectRatio();
  ml::mlMtxPerspective(&ws->projMtx, ws->fovY, aspect, nearDist, farDist);
  d3dx::D3DXMatrixTranspose(&ws->projMtx, &ws->projMtx);
  meConstructClippingFrustum();
  scenegraph::scenegraphDrawSetProjectionMtx(&ws->projMtx);
  ws->projIsDirty = 0;
}
DETIP_NATIVE(sub_821F0858, camMainUpdate);

// meCalculateView(): the view matrix, its inverse and the view direction from the viewed camera, and the field of view
// from its focal length (or 55 degrees for a camera following the display); also the camera's screen distance.
void meCalculateView() {
  camMainWorkspace_s* ws = camMainGetWorkspace();
  if (ws->viewIsDirty == 0 || ws->isOrthoCamera != 0) {
    return;
  }
  meUpdateOutputViewport();
  const camVirt_s* cam = ws->virtCam;
  uint32_t type = cam->aspectType;
  if (type == kAspectViewport) {
    type = ws->viewportAspect;
  }
  float focalLength = cam->focalLength;
  float fov;
  if (type == kAspectViewport) {
    fov = kFovViewportAspect;
  } else {
    const AspectLens& lens = kAspectLenses[type];
    if (focalLength == kNoFocalLength) {
      focalLength = lens.focalLength;
    }
    fov = math::mathATan(lens.film / (focalLength * kFilmScale)) * kRadiansToFov;
  }
  ws->fovY = fov;
  const float height = static_cast<float>(ws->outputViewport.h);
  const float halfAngle = fov * kFovToHalfRadians;
  const float sine = math::mathSin(halfAngle);
  const float cosine = math::mathCos(halfAngle);
  ws->virtCam->screenDist = ((cosine / sine) * height) * 0.5f;
  camVirt_s* viewed = ws->virtCam;
  if ((viewed->flags & kCamVirtEuler) != 0) {
    math::mathEulerToQuat(0, viewed->rot.p, viewed->rot.y, viewed->rot.r, &viewed->quat);
  }
  ml::mlQuat conjugate;
  ml::mlMtx44 rotation;
  ml::mlMtx44 translation;
  math::mathQuatConjugate(&viewed->quat, &conjugate);
  d3dx::D3DXMatrixRotationQuaternion(&rotation, &conjugate);
  d3dx::D3DXMatrixTranslation(&translation, -viewed->pos.x, -viewed->pos.y, -viewed->pos.z);
  d3dx::D3DXMatrixMultiply(&ws->viewMtx, &translation, &rotation);
  scenegraph::scenegraphDrawSetViewMtx(&ws->viewMtx);
  ws->dirVec = {0.0f, 0.0f, kForward};
  ml::mlQuatMultVec(&ws->virtCam->quat, &ws->dirVec, &ws->dirVec);
  ml::mlVecMeNormalize(&ws->dirVec);
  d3dx::D3DXMatrixInverse(&ws->visCamToWorldMtx, nullptr, &ws->viewMtx);
  ws->viewIsDirty = 0;
}
DETIP_NATIVE(sub_821F0B18, meCalculateView);

// meOrthoCameraEnable(device): the orthographic camera: a projection over the viewport (depth -1000..1000), an identity
// view, and the camera recalculated.
void meOrthoCameraEnable(gpu::D3DDevice* device) {
  camMainWorkspace_s* ws = camMainGetWorkspace();
  if (ws->isOrthoCamera != 0) {
    return;
  }
  const int32_t height = ws->viewport.h;
  const int32_t width = ws->viewport.w;
  ws->isOrthoCamera = 1;
  // mlMtxOrthoOffCenter(out, 0, height, 0, width, near, far): the height and width in this order, as the original.
  ml::mlMtxOrthoOffCenter(&ws->projMtx, 0.0f, static_cast<float>(height), 0.0f, static_cast<float>(width), kOrthoNear, kOrthoFar);
  scenegraph::scenegraphDrawSetProjectionMtx(&ws->projMtx);
  ws->viewMtx = kIdentity;
  scenegraph::scenegraphDrawSetViewMtx(&ws->viewMtx);
  ws->virtCam->screenRatio = 1.0f;
  ws->outputViewportIsDirty = 0;
  ws->viewIsDirty = 0;
  ws->projIsDirty = 0;
  camMainUpdate(device);
}
DETIP_NATIVE(sub_821F0DC0, meOrthoCameraEnable);

// meConstructClippingFrustum(): the clipping frustum of the viewed camera, when its near plane is before its far one.
void meConstructClippingFrustum() {
  meUpdateOutputViewport();
  camMainWorkspace_s* ws = camMainGetWorkspace();
  const float nearDist = ws->virtCam->nearDist;
  const float farDist = ws->virtCam->farDist;
  if (!(nearDist < farDist)) {
    return;
  }
  const float aspect = camMainGetAspectRatio();
  support::supportFrustumConstructClippingFrustum(ws->fovY, aspect, nearDist, farDist, &ws->visCamToWorldMtx, &ws->clipFrustum);
}
DETIP_NATIVE(sub_821F0ED8, meConstructClippingFrustum);

// meUpdateOutputViewport(): when dirty, the output viewport fitted to the camera's aspect inside the viewport, and the
// camera's screen ratio (its aspect over the display's).
void meUpdateOutputViewport() {
  camMainWorkspace_s* ws = camMainGetWorkspace();
  if (ws->outputViewportIsDirty == 0) {
    return;
  }
  const float aspect = camMainGetAspectRatio();
  const float display = DisplayAspect(ws);  // natively the viewport's own shape (the original: AspectValue(viewportAspect))
  ml::mlRectFitAspect(AsRect(&ws->outputViewport), AsRect(&ws->viewport), aspect, display);
  ws->virtCam->screenRatio = aspect / display;
  ws->outputViewportIsDirty = 0;
}
DETIP_NATIVE(rex_meUpdateOutputViewport_821F0F30, meUpdateOutputViewport);

// meSetViewport(device): the device's viewport set to the output viewport when it changed, its depth range reversed (1 to
// 0) when the renderer draws with reversed depth.
void meSetViewport(gpu::D3DDevice* device) {
  camMainWorkspace_s* const ws = camMainGetWorkspace();
  if (ws->D3DViewportIsDirty == 0) {
    return;
  }
  render::renderViewport_s viewport;
  viewport.x = static_cast<uint32_t>(ws->outputViewport.x);
  viewport.width = static_cast<uint32_t>(ws->outputViewport.w);
  viewport.y = static_cast<uint32_t>(ws->outputViewport.y);
  viewport.height = static_cast<uint32_t>(ws->outputViewport.h);
  const bool reversed = video::videoMainGetWorkspace()->reversedDepth != 0;
  viewport.maxZ = reversed ? 0.0f : 1.0f;
  viewport.minZ = reversed ? 1.0f : 0.0f;
  render::renderDeviceSetViewport(device, &viewport);
  ws->D3DViewportIsDirty = 0;
}
DETIP_NATIVE(sub_821F0D18, meSetViewport);

// camMainPostDrawLetterbox(): when the camera's aspect is not the display's, the device's viewport set to the whole
// viewport and the bars around the output viewport cleared to black over the finished frame (after the UI): left and
// right when the output viewport starts right of the target's left edge, top and bottom when it starts below its top.
// The rectangles are the console's, in the target's pixels cut to the viewport; the bottom bar's top edge subtracts the
// viewport's x where its y belongs, as the original does. Natively the display's aspect is the viewport's own shape
// (DisplayAspect) and the bars a rectangle fill in the UI pass; the depth the console cleared with them is not read
// again.
void camMainPostDrawLetterbox() {
  const float aspect = camMainGetAspectRatio();
  camMainWorkspace_s* const ws = camMainGetWorkspace();
  const float display = DisplayAspect(ws);
  meUpdateOutputViewport();
  if (aspect == display) {
    return;
  }
  const camViewport_s& whole = ws->viewport;
  const camViewport_s& out = ws->outputViewport;
  render::renderViewport_s viewport;
  viewport.x = static_cast<uint32_t>(whole.x);
  viewport.y = static_cast<uint32_t>(whole.y);
  viewport.width = static_cast<uint32_t>(whole.w);
  viewport.height = static_cast<uint32_t>(whole.h);
  const bool reversed = video::videoMainGetWorkspace()->reversedDepth != 0;
  viewport.minZ = reversed ? 1.0f : 0.0f;
  viewport.maxZ = reversed ? 0.0f : 1.0f;
  render::renderDeviceSetViewport(render::renderGetDevice(), &viewport);

  using Rect = render::frame::RectFillWork::Rect;
  // A rectangle from the corners given (left, top, right, bottom in target pixels), cut to the viewport.
  const auto cut = [&whole](int32_t left, int32_t top, int32_t right, int32_t bottom) {
    left = std::max(left, whole.x);
    top = std::max(top, whole.y);
    right = std::min(right, whole.x + whole.w);
    bottom = std::min(bottom, whole.y + whole.h);
    return Rect{left, top, std::max(right - left, 0), std::max(bottom - top, 0)};
  };
  auto bars = std::make_shared<render::frame::RectFillWork>();
  if (out.x != 0) {
    bars->rects.push_back(cut(0, 0, out.x - whole.x, whole.h));
    bars->rects.push_back(cut(out.x + out.w - whole.x, 0, whole.w, whole.h));
  }
  if (out.y != 0) {
    bars->rects.push_back(cut(0, 0, whole.w, out.y - whole.y));
    bars->rects.push_back(cut(0, out.y + out.h - whole.x, whole.w, whole.h));
  }
  if (!bars->rects.empty()) {
    render::renderDeviceAddToFrame(render::PassId::kUi, {}, {std::move(bars)});
  }
}
DETIP_NATIVE(sub_821F0910, camMainPostDrawLetterbox);

}  // namespace detip::native::cam
