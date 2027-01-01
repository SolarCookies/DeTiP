// draw_common, native: the shared drawing state: the depth, alpha and stencil helpers the draw code sets the device
// with, the vertex shader matrices (the main camera's, the last frame's, a mirrored view, the screen projection), the
// camera the last frame was drawn with, the per frame upkeep of that camera and of the screen fade, and the triangle the
// triangle particles draw.

#include <bit>
#include <cstdint>
#include <cstring>

#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/draw/draw_pending.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"
#include "game/render/render_device.h"
#include "game/render/render_device_draw.h"
#include "game/render/render_effects.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_control.h"
#include "game/video/video.h"
#include "game/video/video_types.h"
#include "math/math_trig.h"
#include "ml/ml_colour.h"
#include "ml/ml_colour_b1.h"
#include "ml/ml_constants.h"
#include "ml/ml_d3dx.h"
#include "ml/ml_mtx.h"
#include "ml/ml_scalar.h"
#include "render/effects/effect_work.h"
#include "core/native.h"

namespace detip::native {

namespace {

constexpr float kAlphaRef = std::bit_cast<float>(0x3CA0A0A1u);          // 0x82161A68: 5 / 255
constexpr float kMirrorScaleXZ = 1.0f;                                 // 0x8215C734
constexpr float kMirrorScaleY = -1.0f;                                 // 0x820F5ABC
constexpr float kMirrorZero = 0.0f;                                    // 0x8215C724
constexpr float kMirrorHeightScale = 2.0f;                             // 0x820E6F80
constexpr float kHalfScreen = 0.5f;                                    // 0x820CC70C
constexpr float kMinusHalfScreen = -0.5f;                              // 0x82161118
constexpr float kScreenOne = 1.0f;                                     // 0x8215C734
constexpr float kScreenZero = 0.0f;                                    // 0x8215C724
constexpr float kFadeZero = 0.0f;                                      // 0x8215C724
constexpr float kFadeHalf = 0.5f;                                      // 0x820CC70C
constexpr uint32_t kFadeReset = 0x000000FFu;                           // 0x820E8FFC: the colour a finished fade is left at

// The depth compare functions the z modes use: less or equal, and greater or equal when the depth runs the other way.
constexpr uint32_t kDepthFuncLessEqual = 3;
constexpr uint32_t kDepthFuncAlways = 7;
constexpr uint32_t kStencilModeOff = 0;
constexpr uint32_t kStencilMode2 = 2;

// The quads drawn by hand: a quad list (D3DPT_QUADLIST) of four vertices, the unit quad's corners and uv.
constexpr uint32_t kQuadList = 13;
constexpr uint32_t kQuadVertices = 4;

// drawScreenQuadPosColourUv's orthographic depth range and the icon shader's constants: c5 the 1280 by 720 canvas's
// half sizes and their inverses, c6.x the offset's scale.
constexpr float kOrthoNear = -100.0f;                                          // 0x8215C71C
constexpr float kOrthoFar = 100.0f;                                            // 0x8215C72C
constexpr float kCanvasInvHalfWidth = std::bit_cast<float>(0x3ACCCCCDu);       // 0x82161178: 1 / 640
constexpr float kCanvasHalfWidth = 640.0f;                                     // 0x82161170
constexpr float kCanvasInvHalfHeight = std::bit_cast<float>(0x3B360B61u);      // 0x82161BCC: 1 / 360
constexpr float kCanvasHalfHeight = 360.0f;                                    // 0x82161460
constexpr float kCanvasInvHeightNeg = std::bit_cast<float>(0xBAB60B61u);       // 0x82161BD0: -1 / 720
constexpr uint32_t kIconCanvasConstant = 5;
constexpr uint32_t kIconPlaceConstant = 6;

// The depth write set, then depth on and its test on when a depth buffer is set, as every z mode ends.
void FinishZMode(gpu::D3DDevice* device, bool write) {
  render::renderDeviceSetDepthWrite(device, write ? 1u : 0u);
  render::renderDeviceSetDepthEnable(device, 1);
  render::renderDeviceSetDepthTest(device, render::renderDeviceHasDepthBuffer(device) != 0 ? 1u : 0u);
}

// Whether the last frame's camera is used: kept, and no camera cut since.
bool UseLastFrameCamera() {
  return drawcommon::drawCommonGetPrevCamValid() != 0 && drawcommon::drawCommonGetCameraCut() == 0;
}

// The transposed matrix into four vertex shader constants from start.
void SendTransform(gpu::D3DDevice* device, uint32_t start, ml::mlMtx44* transform) {
  d3dx::D3DXMatrixTranspose(transform, transform);
  render::renderDeviceSetVertexShaderConstantF(device, start, &transform->m[0][0], 4);
}

// world (when given) times view times projection, transposed, into vertex shader constants 0 to 3.
void SendWorldViewProjection(gpu::D3DDevice* device, const ml::mlMtx44* world, const ml::mlMtx44* view, const ml::mlMtx44* projection) {
  ml::mlMtx44 transform;
  if (world != nullptr) {
    d3dx::D3DXMatrixMultiply(&transform, world, view);
    d3dx::D3DXMatrixMultiply(&transform, &transform, projection);
  } else {
    d3dx::D3DXMatrixMultiply(&transform, view, projection);
  }
  SendTransform(device, 0, &transform);
}

// world (when given) mirrored in the plane at height (y flipped, then up by twice the height), times view and
// projection, into vertex shader constants 0 to 3.
void SendMirrored(gpu::D3DDevice* device, const ml::mlMtx44* world, float height, const ml::mlMtx44* view, const ml::mlMtx44* projection) {
  ml::mlMtx44 transform;
  ml::mlMtx44 translation;
  ml::mlMtx44 scale;
  d3dx::D3DXMatrixScaling(&scale, kMirrorScaleXZ, kMirrorScaleY, kMirrorScaleXZ);
  d3dx::D3DXMatrixTranslation(&translation, kMirrorZero, height * kMirrorHeightScale, kMirrorZero);
  if (world != nullptr) {
    d3dx::D3DXMatrixMultiply(&transform, world, &scale);
    d3dx::D3DXMatrixMultiply(&transform, &transform, &translation);
  } else {
    d3dx::D3DXMatrixMultiply(&transform, &scale, &translation);
  }
  d3dx::D3DXMatrixMultiply(&transform, &transform, view);
  d3dx::D3DXMatrixMultiply(&transform, &transform, projection);
  SendTransform(device, 0, &transform);
}

// The screen projection (x and y from -1 to 1 onto 0 to 1, y flipped): each caller keeps a static of its own, built on
// its first call.
const ml::mlMtx44& ScreenProjection() {
  static const ml::mlMtx44 kScreen = {{{kHalfScreen, kScreenZero, kScreenZero, kScreenZero}, {kScreenZero, kMinusHalfScreen, kScreenZero, kScreenZero}, {kScreenZero, kScreenZero, kScreenZero, kScreenZero}, {kHalfScreen, kHalfScreen, kScreenOne, kScreenOne}}};
  return kScreen;
}

// view times projection times the screen projection into four vertex shader constants from start.
void SendScreenProjection(gpu::D3DDevice* device, uint32_t start, const ml::mlMtx44* view, const ml::mlMtx44* projection, const ml::mlMtx44& screen) {
  ml::mlMtx44 transform;
  d3dx::D3DXMatrixMultiply(&transform, view, projection);
  d3dx::D3DXMatrixMultiply(&transform, &transform, &screen);
  SendTransform(device, start, &transform);
}

// The active scene's clock, which the fade and the ramp count down by (null without an active scene, where the
// original reads a word at address 3104).
scene::sceneTime_s* ActiveSceneClock() {
  app::appScene_s* scene = app::appSceneGetActiveScene();
  return scene != nullptr ? app::appSceneGetTime(scene) : nullptr;
}

// A fade over or cut short: the colour cleared, timing and flags off, the colours at kFadeReset.
void ResetFade(draw::drawFade_s* fade, bool clearDrawn) {
  fade->colour.x = kFadeZero;
  fade->colour.y = kFadeZero;
  fade->colour.z = kFadeZero;
  if (clearDrawn) {
    fade->colour.w = kFadeZero;
    fade->active = 0;
    fade->duration = kFadeZero;
    fade->drawn = 0;
  } else {
    fade->active = 0;
    fade->colour.w = kFadeZero;
    fade->duration = kFadeZero;
  }
  fade->time = kFadeZero;
  fade->colourTo = kFadeReset;
  fade->colourFrom = kFadeReset;
  fade->colourMid = kFadeReset;
}

}  // namespace

namespace drawcommon {

drawCommonPrevCam_s* drawCommonGetPrevCam() {
  static drawCommonPrevCam_s prevCam = {};
  return &prevCam;
}

const ml::mlMtx44* drawCommonGetPrevCamProjection() {
  return &drawCommonGetPrevCam()->projection;
}

const ml::mlMtx44* drawCommonGetPrevCamView() {
  return &drawCommonGetPrevCam()->view;
}

uint32_t drawCommonGetPrevCamValid() {
  return drawCommonGetPrevCam()->valid;
}

// The render manager's synced word (g_rendermanagerSyncFlags +8, 0x82BEFE34), which the draw code reads as a camera
// cut.
uint32_t drawCommonGetCameraCut() {
  return static_cast<uint32_t>(rendermanager::rendermanagerGetSyncFlags()->synced);
}

// drawCommonGetPrevCamPos(out): the position of the camera the last frame drew with, the live camera's on a cut or
// before the first frame, the origin without a camera.
void drawCommonGetPrevCamPos(ml::mlVec* out) {
  if (UseLastFrameCamera()) {
    *out = drawCommonGetPrevCam()->pos;
    return;
  }
  const cam::camVirt_s* camera = cam::camMainGetWorkspace()->virtCam;
  if (camera != nullptr) {
    *out = camera->pos;
    return;
  }
  *out = {};
}
DETIP_NATIVE(sub_82203FE0, drawCommonGetPrevCamPos);

// drawCommonGetPrevCamViewVec(out): the view direction of the camera the last frame drew with, the live camera's on a
// cut or before the first frame.
void drawCommonGetPrevCamViewVec(ml::mlVec* out) {
  if (UseLastFrameCamera()) {
    *out = drawCommonGetPrevCam()->viewVec;
    return;
  }
  const ml::mlVec& direction = cam::camMainGetWorkspace()->dirVec;
  *out = direction;
}
DETIP_NATIVE(sub_82204068, drawCommonGetPrevCamViewVec);

// drawCommonSetVertexShaderTransformMtxWithDeviceAndSuppliedMatrices(device, first, world, view, projection): as
// drawCommonSetVertexShaderTransformMtx with the matrices given. The second argument is not read: the constants start
// at 0.
void drawCommonSetVertexShaderTransformMtxWithDeviceAndSuppliedMatrices(gpu::D3DDevice* device, [[maybe_unused]] uint32_t first, const ml::mlMtx44* world, const ml::mlMtx44* view, const ml::mlMtx44* projection) {
  SendWorldViewProjection(device, world, view, projection);
}
DETIP_NATIVE(sub_82202610, drawCommonSetVertexShaderTransformMtxWithDeviceAndSuppliedMatrices);

// drawCommonSetVertexShaderTransformMtxXZReflectedWithDeviceAndSuppliedMatrices(device, first, world, planeY, view,
// projection): as render_SetViewProjConstantsMirroredMainCam with the device and matrices given. The second argument
// (and a fourth word the original takes) are not read.
void drawCommonSetVertexShaderTransformMtxXZReflectedWithDeviceAndSuppliedMatrices(gpu::D3DDevice* device, [[maybe_unused]] uint32_t first, const ml::mlMtx44* world, float planeY, const ml::mlMtx44* view, const ml::mlMtx44* projection) {
  SendMirrored(device, world, planeY, view, projection);
}
DETIP_NATIVE(sub_82202798, drawCommonSetVertexShaderTransformMtxXZReflectedWithDeviceAndSuppliedMatrices);

}  // namespace drawcommon

namespace draw {

drawFade_s* drawGetFade() {
  static drawFade_s fade = {};
  return &fade;
}

}  // namespace draw

namespace render {

// The draw module's words, held here as the guest held them in its data; appMainInit gives them their first values.
uint32_t* drawGetFlagsInternalSet() {
  static uint32_t flags = 0;
  return &flags;
}

uint32_t* drawGetFlagsInternalClear() {
  static uint32_t flags = 0;
  return &flags;
}

// The fade to black's colour (0x83E9CD18, red, green, blue, alpha). The scene transition's fade writes its alpha; nothing
// in the retail image reads it, so the fade draws nothing of its own.
uint8_t* drawCommonGetFadeColour() {
  static uint8_t colour[4] = {};
  return colour;
}

float* drawGetLineWidth() {
  static float width = 0.0f;
  return &width;
}

uint32_t* drawGetLineState() {
  static uint32_t state = 0;
  return &state;
}

// drawCommonSetZMode(device, mode): the depth state for a z mode: 0 always passes without writing, 3 always passes and
// writes, 1 compares and writes, 2 compares without writing. Other modes trap, as the original's jump table has no
// entry for them.
void drawCommonSetZMode(gpu::D3DDevice* device, uint32_t mode) {
  if (mode <= kZModeAlwaysWrite) {
    device->zMode = mode;
  }
  switch (mode) {
    case kZModeAlways:
    case kZModeAlwaysWrite:
      renderDeviceSetDepthFunc(device, kDepthFuncAlways);
      FinishZMode(device, mode == kZModeAlwaysWrite);
      return;
    case kZModeTestWrite:
    case kZModeTestOnly: {
      // The compare function: less or equal, greater or equal (6) when the depth runs the other way.
      const uint32_t function = (video::videoMainGetWorkspace()->reversedDepth == 0 ? 0u : 3u) + kDepthFuncLessEqual;
      renderDeviceSetDepthFunc(device, function);
      FinishZMode(device, mode == kZModeTestWrite);
      return;
    }
    default:
      __builtin_trap();
  }
}
DETIP_NATIVE(sub_822021D0, drawCommonSetZMode);

// The depth state the device's Z mode stands for, as a record takes it (native only): 0 always passes without writing,
// 1 compares and writes, 2 compares, 3 always passes and writes; the main scene's depth is reversed, so it compares
// greater or equal.
DepthState drawCommonZModeDepth(const gpu::D3DDevice* device) {
  const uint32_t mode = device != nullptr ? device->zMode : kZModeTestWrite;
  const bool compares = mode == kZModeTestWrite || mode == kZModeTestOnly;
  const bool writes = mode == kZModeTestWrite || mode == kZModeAlwaysWrite;
  return DepthState{true, writes, compares ? Compare::kGreaterEqual : Compare::kAlways};
}

// drawCommonResetStateNoBlock(device): the device's state back to its defaults: cull none, alpha blending, the alpha
// test above 5 / 255, no shaders, streams or textures, Z mode 1. Natively the records the modules make carry their whole
// state, so what is left to reset is the Z mode the device keeps for the draws made on it and the state the game's
// draws by hand take (renderDeviceResetState).
void drawCommonResetStateNoBlock(gpu::D3DDevice* device) {
  if (device != nullptr) {
    device->zMode = kZModeTestWrite;
    renderDeviceResetState(device);
  }
}
DETIP_NATIVE(sub_82202BD8, drawCommonResetStateNoBlock);

// drawCommonDrawTriangle(colour, colour2): a triangle placed by the thread's matrix stack top through the main
// camera's view and projection (drawCommonSetVertexShaderTransformMtx), its tip (0, 1.5, 0) in colour2 and its base
// corners (1, 0, 0) and (-1, 0, 0) in colour (each red in its top byte), drawn in its vertex colours with culling off.
// The rest of its state is what the device held (alpha blending and the alpha test above 5 / 255 since the last
// reset, the device's Z mode). Natively it goes into the main device's open effects record; nothing without one.
void drawCommonDrawTriangle(uint32_t colour, uint32_t colour2) {
  effects::EffectWork* const work = renderEffectsOpen();
  if (work == nullptr) {
    return;
  }
  const cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  ml::mlMtx44 transform;
  d3dx::D3DXMatrixMultiply(&transform, ml::mlMtxStackGetThread()->top.get(), &camera->viewMtx);
  d3dx::D3DXMatrixMultiply(&transform, &transform, &camera->projMtx);
  effects::EffectDraw draw;
  draw.program = effects::EffectProgram::kColour;
  draw.topology = effects::EffectTopology::kTriangleList;
  draw.blend = kAlphaBlend;
  draw.blend.separate_alpha = true;
  draw.blend.src_alpha = Blend::kOne;
  draw.blend.dst_alpha = Blend::kOne;
  draw.depth = drawCommonZModeDepth(renderGetDevice());
  draw.constants.flags[0] = effects::kFlagAlphaTest;
  draw.constants.alpha_reference[0] = kAlphaRef;
  for (int row = 0; row < 4; ++row) {
    for (int column = 0; column < 4; ++column) {
      draw.constants.world_view_projection[row][column] = transform.m[column][row];
    }
  }
  const auto vertex = [](float x, float y, uint32_t rgba) {
    return effects::ColourVertex{{x, y, 0.0f}, {static_cast<uint8_t>(rgba >> 24), static_cast<uint8_t>(rgba >> 16), static_cast<uint8_t>(rgba >> 8), static_cast<uint8_t>(rgba)}};
  };
  draw.first_vertex = static_cast<uint32_t>(work->colour_vertices.size());
  draw.vertex_count = 3;
  work->colour_vertices.push_back(vertex(0.0f, 1.5f, colour2));
  work->colour_vertices.push_back(vertex(1.0f, 0.0f, colour));
  work->colour_vertices.push_back(vertex(-1.0f, 0.0f, colour));
  work->draws.push_back(draw);
}
DETIP_NATIVE(sub_82202080, drawCommonDrawTriangle);

// drawCommonSetAlphaTest() (name proposed): alpha testing on at 5 / 255, then alpha blending on.
void drawCommonSetAlphaTest() {
  gpu::D3DDevice* device = renderGetDevice();
  renderDeviceSetAlphaTestEnable(device, 1);
  renderDeviceSetAlphaRef(renderGetDevice(), kAlphaRef);
  renderDeviceSetAlphaBlendEnable(renderGetDevice(), 1);
}
DETIP_NATIVE(sub_822023A8, drawCommonSetAlphaTest);

// drawCommonSetVertexShaderTransformMtx(device, world): world times view times projection (view times projection
// without a world), transposed, into vertex shader constants 0 to 3 of the game's device (the argument is not read).
void drawCommonSetVertexShaderTransformMtx([[maybe_unused]] gpu::D3DDevice* device, const ml::mlMtx44* world) {
  const cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  SendWorldViewProjection(renderGetDevice(), world, &camera->viewMtx, &camera->projMtx);
}
DETIP_NATIVE(sub_82202408, drawCommonSetVertexShaderTransformMtx);

// render_SetViewProjConstantsMainCam(device): the main camera's view times projection, transposed, into vertex shader
// constants 0 to 3.
void SetViewProjConstantsMainCam(gpu::D3DDevice* device) {
  const cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  SendWorldViewProjection(device, nullptr, &camera->viewMtx, &camera->projMtx);
}
DETIP_NATIVE(sub_822025A8, SetViewProjConstantsMainCam);

// drawCommonSetVertexShaderTransformMtxLastFrameMtxs(device, world): as drawCommonSetVertexShaderTransformMtx with
// the last frame's view and projection while they are kept and there was no camera cut (the argument is not read).
void drawCommonSetVertexShaderTransformMtxLastFrameMtxs([[maybe_unused]] gpu::D3DDevice* device, const ml::mlMtx44* world) {
  const cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  const drawcommon::drawCommonPrevCam_s* prev = drawcommon::drawCommonGetPrevCam();
  ml::mlMtx44 transform;
  if (world != nullptr) {
    d3dx::D3DXMatrixMultiply(&transform, world, UseLastFrameCamera() ? &prev->view : &camera->viewMtx);
    d3dx::D3DXMatrixMultiply(&transform, &transform, UseLastFrameCamera() ? &prev->projection : &camera->projMtx);
  } else {
    const bool last = UseLastFrameCamera();
    d3dx::D3DXMatrixMultiply(&transform, last ? &prev->view : &camera->viewMtx, last ? &prev->projection : &camera->projMtx);
  }
  SendTransform(renderGetDevice(), 0, &transform);
}
DETIP_NATIVE(sub_82202490, drawCommonSetVertexShaderTransformMtxLastFrameMtxs);

// render_SetViewProjConstantsMirroredMainCam(device, world, height): world (when given), mirrored in the plane at the
// height, times the main camera's view and projection, transposed, into vertex shader constants 0 to 3 of the game's
// device (the argument is not read).
void SetViewProjConstantsMirroredMainCam([[maybe_unused]] gpu::D3DDevice* device, const ml::mlMtx44* world, float height) {
  const cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  SendMirrored(renderGetDevice(), world, height, &camera->viewMtx, &camera->projMtx);
}
DETIP_NATIVE(sub_822026A0, SetViewProjConstantsMirroredMainCam);

// render_SetScreenProjConstantsMainCam(device, start): the main camera's view and projection times the screen
// projection, transposed, into vertex shader constants start to start + 3.
void SetScreenProjConstantsMainCam(gpu::D3DDevice* device, uint32_t start) {
  static const ml::mlMtx44 screen = ScreenProjection();  // 0x83EB0870
  const cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  SendScreenProjection(device, start, &camera->viewMtx, &camera->projMtx, screen);
}
DETIP_NATIVE(sub_82202880, SetScreenProjConstantsMainCam);

// render_SetScreenProjConstantsMirroredMainCam(): as render_SetScreenProjConstantsMainCam into constants 4 to 7 of the
// game's device, with the last frame's view and projection while they are kept and there was no camera cut.
void SetScreenProjConstantsMirroredMainCam() {
  static const ml::mlMtx44 screen = ScreenProjection();  // 0x83EB0828
  gpu::D3DDevice* device = renderGetDevice();
  const cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  const drawcommon::drawCommonPrevCam_s* prev = drawcommon::drawCommonGetPrevCam();
  const bool last = UseLastFrameCamera();
  SendScreenProjection(device, 4, last ? &prev->view : &camera->viewMtx, last ? &prev->projection : &camera->projMtx, screen);
}
DETIP_NATIVE(sub_82202988, SetScreenProjConstantsMirroredMainCam);

// render_SetScreenProjConstants(device, start, view, projection): as render_SetScreenProjConstantsMainCam with the view
// and projection given.
void SetScreenProjConstants(gpu::D3DDevice* device, uint32_t start, const ml::mlMtx44* view, const ml::mlMtx44* projection) {
  static const ml::mlMtx44 screen = ScreenProjection();  // 0x83EB07E0
  SendScreenProjection(device, start, view, projection, screen);
}
DETIP_NATIVE(sub_82202AD0, SetScreenProjConstants);

// uiDrawTextIcon(transform, posA, posB, uvB, uvA, colour, offset, ratio): a text icon drawn as a screen quad with the
// icon shaders. (The native UI draws its text icons itself; nothing calls this natively.)
void uiDrawTextIcon(const ml::mlMtx44* transform, const ml::mlVec2* posA, const ml::mlVec2* posB, const ml::mlVec2* uvB, const ml::mlVec2* uvA, uint32_t colour, float offset, float ratio) {
  gpu::D3DDevice* device = renderGetDevice();
  renderDeviceSetVertexDeclaration(device, renderGetVertexDeclaration(renderDeclarationId::kScreenQuad));
  renderDeviceSetVertexShader(renderGetDevice(), renderGetVertexShader(renderShaderId::kIconVertexShader));
  renderDeviceSetPixelShader(renderGetDevice(), renderGetPixelShader(renderShaderId::kIconPixelShader));
  drawScreenQuadPosColourUv(transform, posA, posB, uvB, uvA, colour, offset, ratio);
}
DETIP_NATIVE(sub_82202D78, uiDrawTextIcon);

// render_DrawColoredQuad(min, max, a, b, colour, matrix): the unit quad (-1 to 1; min, max, a and b are not read) in
// the colour, its uv 0 to 1, through the matrix times the main camera's projection (transposed into vertex constants 0
// to 3), drawn as a quad list with what the device holds.
void DrawColoredQuad([[maybe_unused]] const ml::mlVec2* min, [[maybe_unused]] const ml::mlVec2* max, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, uint32_t colour, const ml::mlMtx44* matrix) {
  gpu::D3DDevice* const device = renderGetDevice();
  ml::mlMtx44 transform;
  d3dx::D3DXMatrixMultiply(&transform, matrix, &cam::camMainGetWorkspace()->projMtx);
  SendTransform(device, 0, &transform);
  void* const space = renderDeviceBeginVertices(device, kQuadList, kQuadVertices, sizeof(renderScreenPosColourUv_s));
  if (space == nullptr) {
    return;
  }
  const renderScreenPosColourUv_s quad[kQuadVertices] = {
      {-1.0f, 1.0f, colour, 0.0f, 1.0f},
      {1.0f, 1.0f, colour, 1.0f, 1.0f},
      {1.0f, -1.0f, colour, 1.0f, 0.0f},
      {-1.0f, -1.0f, colour, 0.0f, 0.0f},
  };
  std::memcpy(space, quad, sizeof(quad));
  renderDeviceEndVertices(device);
}
DETIP_NATIVE(sub_82202EE0, DrawColoredQuad);

// drawScreenQuadPosColourUv(transform, posA, posB, uvB, uvA, colour, offset, ratio): a screen quad from posA to posB
// (uv uvA to uvB) in the colour. Vertex constants 0 to 3 are the transform transposed, or without one the frame's
// orthographic projection (0 to the back buffer's size, depth -100 to 100); c5 the 1280 by 720 canvas's scale
// (1 / 640, 640, 1 / 360, 360) and c6 (offset * -1 / 720, ratio, 0, 0), which the icon vertex shader places the quad
// with. A quad list of four, drawn with what the device holds.
void drawScreenQuadPosColourUv(const ml::mlMtx44* transform, const ml::mlVec2* posA, const ml::mlVec2* posB, const ml::mlVec2* uvB, const ml::mlVec2* uvA, uint32_t colour, float offset, float ratio) {
  gpu::D3DDevice* const device = renderGetDevice();
  ml::mlMtx44 rows;
  if (transform != nullptr) {
    rows = *transform;
  } else {
    const video::videoParams_s* const params = video::videoMainGetParams();
    ml::mlMtxOrthoOffCenter(&rows, 0.0f, static_cast<float>(static_cast<int32_t>(params->height)), 0.0f, static_cast<float>(static_cast<int32_t>(params->width)), kOrthoNear, kOrthoFar);
  }
  SendTransform(device, 0, &rows);
  const float canvas[4] = {kCanvasInvHalfWidth, kCanvasHalfWidth, kCanvasInvHalfHeight, kCanvasHalfHeight};
  const float place[4] = {offset * kCanvasInvHeightNeg, ratio, 0.0f, 0.0f};
  renderDeviceSetVertexShaderConstantF(device, kIconCanvasConstant, canvas, 1);
  renderDeviceSetVertexShaderConstantF(device, kIconPlaceConstant, place, 1);
  void* const space = renderDeviceBeginVertices(device, kQuadList, kQuadVertices, sizeof(renderScreenPosColourUv_s));
  if (space == nullptr) {
    return;
  }
  const renderScreenPosColourUv_s quad[kQuadVertices] = {
      {posA->x, posB->y, colour, uvA->x, uvB->y},
      {posB->x, posB->y, colour, uvB->x, uvB->y},
      {posB->x, posA->y, colour, uvB->x, uvA->y},
      {posA->x, posA->y, colour, uvA->x, uvA->y},
  };
  std::memcpy(space, quad, sizeof(quad));
  renderDeviceEndVertices(device);
}
DETIP_NATIVE(sub_82204AA0, drawScreenQuadPosColourUv);

// drawCommonSetScreenQuadState() (name proposed): the stencil mode off, depth off without its test, and the screen
// quad's declaration and shaders.
void drawCommonSetScreenQuadState() {
  gpu::D3DDevice* device = renderGetDevice();
  renderDeviceSetStencilMode(device, kStencilModeOff);
  device = renderGetDevice();
  renderDeviceSetDepthEnable(device, 0);
  renderDeviceSetDepthTest(device, 0);
  renderDeviceSetVertexDeclaration(renderGetDevice(), renderGetVertexDeclaration(renderDeclarationId::kScreenQuad));
  renderDeviceSetVertexShader(renderGetDevice(), renderGetVertexShader(renderShaderId::kQuadVertexShader));
  renderDeviceSetPixelShader(renderGetDevice(), renderGetPixelShader(renderShaderId::kQuadPixelShader));
}
DETIP_NATIVE(sub_82202E20, drawCommonSetScreenQuadState);

// drawCommonSetDepthOnAndStencilMode2() (name proposed): depth on, its test on when a depth buffer is set, and the
// stencil mode 2.
void drawCommonSetDepthOnAndStencilMode2() {
  gpu::D3DDevice* device = renderGetDevice();
  const uint32_t buffer = renderDeviceHasDepthBuffer(device);
  renderDeviceSetDepthEnable(device, 1);
  renderDeviceSetDepthTest(device, buffer != 0 ? 1u : 0u);
  renderDeviceSetStencilMode(renderGetDevice(), kStencilMode2);
}
DETIP_NATIVE(sub_82203158, drawCommonSetDepthOnAndStencilMode2);

// D3DDevice_BeginVertices_Wrapper(device, primitive, count, stride, out): the vertex space begun, into *out; S_OK, or
// E_OUTOFMEMORY when there was none.
uint32_t D3DDevice_BeginVertices_Wrapper(gpu::D3DDevice* device, uint32_t primitive, uint32_t count, uint32_t stride, void** out) {
  void* vertices = renderDeviceBeginVertices(device, primitive, count, stride);
  *out = vertices;
  return vertices != nullptr ? 0u : 0x8007000Eu;
}
DETIP_NATIVE(sub_822035D8, D3DDevice_BeginVertices_Wrapper);

// drawCommonPostDrawUpdate(): after a frame is drawn, its camera kept for the next one: the projection and view, the
// live camera's position (the origin without one) and direction, and the flag that they are valid.
void drawCommonPostDrawUpdate() {
  const cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  drawcommon::drawCommonPrevCam_s* prev = drawcommon::drawCommonGetPrevCam();
  prev->projection = camera->projMtx;
  prev->view = camera->viewMtx;
  const cam::camVirt_s* live = camera->virtCam;
  float z = 0.0f;
  if (live != nullptr) {
    prev->pos.x = live->pos.x;
    prev->pos.y = live->pos.y;
    z = live->pos.z;
  } else {
    z = kFadeZero;
    prev->pos.y = z;
    prev->pos.x = z;
  }
  prev->pos.z = z;
  prev->valid = 1;
  prev->viewVec = camera->dirVec;
}
DETIP_NATIVE(sub_82203EF0, drawCommonPostDrawUpdate);

// drawFramebufferTick(): runs the screen fade down by the active scene's clock (its colour blended from the start
// colour towards the middle one in the first half and the end one in the second, along a sine, then unpacked for
// drawing) and the two value ramp after it.
void drawFramebufferTick() {
  draw::drawFade_s* fade = draw::drawGetFade();
  if (fade->active != 0) {
    bool unpack = true;
    uint32_t colour = 0;
    if (fade->time < kFadeZero) {
      colour = fade->colourTo;
      ResetFade(fade, false);
    } else if (scene::sceneTimerCountDown(ActiveSceneClock(), &fade->time) != 0) {
      ResetFade(fade, true);
      unpack = false;
    } else {
      const float position = ml::mlMap(fade->time, fade->duration, kFadeZero, kFadeZero, ml::kPi);
      const float blend = math::mathSin(position);
      const uint32_t from = fade->colourFrom;
      const float half = fade->duration * kFadeHalf;
      const uint32_t to = fade->time < half ? fade->colourMid : fade->colourTo;
      colour = ml::mlColourBlendPacked(from, to, blend);
    }
    if (unpack) {
      ml::mlColourUnpackToV4(colour, &fade->colour);
      fade->drawn = 1;
    }
  }

  if (fade->rampActive == 0) {
    return;
  }
  float time = fade->rampTime;
  if (time < kFadeZero) {
    const float valueA = fade->rampFromA;
    const float valueB = fade->rampFromB;
    fade->rampFromA = kFadeZero;
    fade->rampToA = kFadeZero;
    fade->rampActive = 0;
    fade->rampFromB = kFadeZero;
    fade->rampHold = 0;
    fade->rampToB = kFadeZero;
    fade->rampUpdated = 1;
    fade->rampDuration = kFadeZero;
    fade->rampTime = kFadeZero;
    fade->rampValueA = valueA;
    fade->rampValueB = valueB;
    return;
  }
  bool ranOut = true;
  if (!(time == kFadeZero)) {
    const int32_t ran = scene::sceneTimerCountDown(ActiveSceneClock(), &fade->rampTime);
    time = fade->rampTime;
    ranOut = ran != 0;
  }
  if (ranOut && fade->rampHold == 0) {
    fade->rampFromA = kFadeZero;
    fade->rampToA = kFadeZero;
    fade->rampValueA = kFadeZero;
    fade->rampActive = 0;
    fade->rampFromB = kFadeZero;
    fade->rampUpdated = 0;
    fade->rampToB = kFadeZero;
    fade->rampHold = 0;
    fade->rampValueB = kFadeZero;
    fade->rampDuration = kFadeZero;
    fade->rampTime = kFadeZero;
    return;
  }
  const float toA = fade->rampToA;
  const float fromA = fade->rampFromA;
  const float duration = fade->rampDuration;
  fade->rampUpdated = 1;
  fade->rampValueA = ml::mlMap(time, duration, kFadeZero, fromA, toA);
  const float toB = fade->rampToB;
  const float fromB = fade->rampFromB;
  fade->rampValueB = ml::mlMap(time, duration, kFadeZero, fromB, toB);
}
DETIP_NATIVE(sub_822040D0, drawFramebufferTick);

}  // namespace render

}  // namespace detip::native
