#pragma once

// draw, native (stage 2): the game's draw helpers (stage 1 game/draw) on the render namespace's device interface
// (draw_device_pending.h). Each function is declared in the namespace its native callers already use for it: render
// for the device state helpers and the 2D quads, draw for the 2.5D sprites, the gamma and the frame upkeep state,
// drawcommon for the last frame's camera and the supplied matrix transforms, post for the post process settings, so
// their declarations and these definitions meet. The render_ prefixed stage 1 functions drop the prefix in render.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/draw/draw_types.h"
#include "game/ml/ml_types.h"
#include "ml/ml_isect.h"
#include "ml/ml_types.h"
#include "render/render_types.h"

namespace detip::native::db {

struct dbTexture_s;

}  // namespace detip::native::db

namespace detip::native::gpu {

struct D3DDevice;
struct D3DTexture;

}  // namespace detip::native::gpu

namespace detip::native::weather {

struct weatherPostHeatHaze_s;

}  // namespace detip::native::weather

namespace detip::native::render {

// The user clip planes the game sets (g_userClipPlanes, 0x82C3AE00): six planes of a plane (x, y, z, d) and an enable
// word, 20 bytes each on the guest.
inline constexpr uint32_t kUserClipPlaneCount = 6;

struct drawUserClipPlane_s {
  ml::mlVec4 plane;
  uint32_t enabled;
};

drawUserClipPlane_s* drawGetUserClipPlanes();  // native only: the table at 0x82C3AE00

// The first plane and its enable word, as the cursor ring writes them (entity_avatar_pinata_cursor_pending.h).
float* UserClipPlane();
uint32_t* UserClipPlaneEnabled();

// draw_userclipplanes.cpp: render_SetUserClipPlanes and render_DisableUserClipPlanes, under the names their callers
// use.
void SetUserClipPlanes(const ml::mlMtx44* view, const ml::mlMtx44* proj, uint32_t arg);
void DisableUserClipPlanes();

// draw_colourtri.cpp
void drawColourTriBegin();

// draw_common.cpp: the device state helpers and the vertex shader matrices.
inline constexpr uint32_t kZModeAlways = 0;      // always passes, no write
inline constexpr uint32_t kZModeTestWrite = 1;   // compares and writes
inline constexpr uint32_t kZModeTestOnly = 2;    // compares, no write
inline constexpr uint32_t kZModeAlwaysWrite = 3; // always passes and writes
void drawCommonSetZMode(gpu::D3DDevice* device, uint32_t mode);
DepthState drawCommonZModeDepth(const gpu::D3DDevice* device);  // native only
void drawCommonResetStateNoBlock(gpu::D3DDevice* device);
uint8_t* drawCommonGetFadeColour();  // the fade to black's colour (0x83E9CD18), its alpha at +3
void drawCommonDrawTriangle(uint32_t colour, uint32_t colour2);
void drawCommonSetAlphaTest();
void drawCommonSetVertexShaderTransformMtx(gpu::D3DDevice* device, const ml::mlMtx44* world);
void drawCommonSetVertexShaderTransformMtxLastFrameMtxs(gpu::D3DDevice* device, const ml::mlMtx44* world);
void SetViewProjConstantsMainCam(gpu::D3DDevice* device);
void SetViewProjConstantsMirroredMainCam(gpu::D3DDevice* device, const ml::mlMtx44* world, float height);
void SetScreenProjConstantsMainCam(gpu::D3DDevice* device, uint32_t start);
void SetScreenProjConstantsMirroredMainCam();
void SetScreenProjConstants(gpu::D3DDevice* device, uint32_t start, const ml::mlMtx44* view, const ml::mlMtx44* projection);
void uiDrawTextIcon(const ml::mlMtx44* transform, const ml::mlVec2* posA, const ml::mlVec2* posB, const ml::mlVec2* uvB, const ml::mlVec2* uvA, uint32_t colour, float offset, float ratio);
void drawCommonSetScreenQuadState();
void drawCommonSetDepthOnAndStencilMode2();
uint32_t D3DDevice_BeginVertices_Wrapper(gpu::D3DDevice* device, uint32_t primitive, uint32_t count, uint32_t stride, void** out);
void drawCommonPostDrawUpdate();
void drawFramebufferTick();

// draw_common.cpp: the draw module's words the game reads and writes inline. The draw flags (0x83D28DBC: bit 0 while
// a cutscene plays, the halt bit while no controller is in, bit 8 while a scene transition is not idle), the word after
// them (0x83D28DC0, which only appMainInit writes), and the line drawing state (Me_56: the width at 0x82C37170 and the
// word after it).
uint32_t* drawGetFlagsInternalSet();
uint32_t* drawGetFlagsInternalClear();
float* drawGetLineWidth();
uint32_t* drawGetLineState();

// draw_2d.cpp: the 2D quads.
void draw2dDrawMulti(db::dbTexture_s* texture, const ml::mlVec2* position, const ml::mlVec2* scale, uint32_t colour, int32_t frame);
void meDraw2dCommonWithUVs(db::dbTexture_s* texture, const ml::mlVec2* position, const ml::mlVec2* scale, uint32_t colour, int32_t frame);

// draw_screen.cpp: the screen space rectangle drawn with the shaders and textures the device holds.
void drawScreenRect(const ml::mlVec2* a, const ml::mlVec2* b, uint32_t nearSide, gpu::D3DDevice* device, float uScale, float vScale);

}  // namespace detip::native::render

namespace detip::native::drawcommon {

// draw_common.cpp: the camera the last frame was drawn with, and the vertex shader transforms of matrices a caller
// supplies (weather_draw_pending.h's form: the second argument the first constant, which the original never reads).
drawCommonPrevCam_s* drawCommonGetPrevCam();  // native only: the block at 0x82C3A580
void drawCommonGetPrevCamPos(ml::mlVec* out);
void drawCommonGetPrevCamViewVec(ml::mlVec* out);
const ml::mlMtx44* drawCommonGetPrevCamProjection();
const ml::mlMtx44* drawCommonGetPrevCamView();
uint32_t drawCommonGetPrevCamValid();
uint32_t drawCommonGetCameraCut();
void drawCommonSetVertexShaderTransformMtxWithDeviceAndSuppliedMatrices(gpu::D3DDevice* device, uint32_t first, const ml::mlMtx44* world, const ml::mlMtx44* view, const ml::mlMtx44* projection);
void drawCommonSetVertexShaderTransformMtxXZReflectedWithDeviceAndSuppliedMatrices(gpu::D3DDevice* device, uint32_t first, const ml::mlMtx44* world, float planeY, const ml::mlMtx44* view, const ml::mlMtx44* projection);

}  // namespace detip::native::drawcommon

namespace detip::native::draw {

// draw_common.cpp: the screen fade.
drawFade_s* drawGetFade();

// draw_2d.cpp: the 2.5D sprites.
void draw25dSetBillboardMatrix(gpu::D3DDevice* device, const ml::mlMtx44* view, const ml::mlVec* position, float angle);
ml::mlMtx44 draw25dBillboardRows(const ml::mlMtx44* view, const ml::mlVec* position, float angle);  // native only
void drawCommonSetPsColourC0(gpu::D3DDevice* device, uint32_t colour);
void draw25dDrawSprite(db::dbTexture_s* texture, const ml::mlVec* pos, const ml::mlVec2* size, uint32_t colour, uint32_t frame, float rotation);
void drawCommonEndSprites();

// draw_25d.cpp: the 2.5D sprite list's count (g_draw25dSpriteCount) and its sorted draw. The sorted draw's argument is
// the view whose sprites it draws, a number (its only caller passes 0, null here).
struct draw25dSortedList_s;
uint32_t* draw25dGetSpriteCount();
void draw25dSortedListDraw(draw25dSortedList_s* sortList);

// draw_offscreen.cpp: the display's gamma.
drawGammaWorkspace_s* drawGetGammaWorkspace();  // native only: the block at 0x82C3A6B0
const drawGamma_s* drawGetGamma();
uint32_t* drawGammaTvType();
float* drawGammaBrightness();
float* drawGammaContrast();
const float* drawGammaTvBrightness();
int32_t meAdjust(int32_t index, float gamma, float contrast, float brightness);
void meUpdate();
void drawGammaReset();

// draw_postprocess/draw_postprocess_depthoffield.cpp: the post parameters and the darkness tint.
drawDesaturation_s* drawGetDesaturation();
postParams_s* drawGetPostParams();  // native only: the renderer's copy (g_postParamsCopy_82C3AD68)
void sceneSetPostParams(const postParams_s* params, postParamsCopy_s* copy);

// draw_volumetriclightshafts.cpp: the light shafts' frustum points.
inline constexpr uint32_t kShaftPointCount = 128;
ml::mlVec4* drawGetShaftPoints();  // native only: the 128 points at 0x83EA0740
void meGetThreePlaneIntersection(const ml::mlVec4* a, const ml::mlVec4* b, const ml::mlVec4* c, ml::mlVec* point);
void meCreateFrustumPlanes(const ml::mlFrustum_s* frustum, uint32_t maxPoints, ml::mlVec4* points, uint32_t* count);
// drawVolumetricLightShaftsDraw(view, projection, colour) (sub_82208510): a spot light's shafts drawn with its colour
// texture. The guest passes the sun's shadow texture, the noise texture's frame, the attenuation and the intensity in
// registers it does not read.
void drawVolumetricLightShaftsDraw(const ml::mlMtx44* view, const ml::mlMtx44* projection, const render::TextureRef* colour);

}  // namespace detip::native::draw

namespace detip::native::ds {

struct dsBinaryTree_s;

// draw_volumetriclightshafts.cpp (stage 1 keeps it there): a 32 bit keyed tree constructed.
void dsBinaryTreeConstruct(dsBinaryTree_s* tree, uint32_t maxNodes);

}  // namespace detip::native::ds

namespace detip::native::post {

// draw_offscreen.cpp
void postGetDownsampleSize(uint32_t level, uint32_t* width, uint32_t* height);
Ptr<gpu::D3DTexture>* postGetLuminanceReadbackTextures();

// draw_postprocess/draw_postprocess_depthoffield.cpp
postSettings_s* postGetSettings();
weather::weatherPostHeatHaze_s* postGetHeatHazeParams();
void postSetDarknessTint(float r, float g, float b, float desaturation, float gain, uint32_t instant);
void postGetDarknessTint(ml::mlVec4* colour, ml::mlVec4* amount);

}  // namespace detip::native::post
