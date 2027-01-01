// draw_2d, native: the 2D and 2.5D drawing helpers: the pixel shader colour constant, billboard sprites, the end of a
// run of sprites and drawing 2D quads.

#include <bit>
#include <cstdint>
#include <cstring>

#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/draw/draw_pending.h"
#include "game/ml/ml_mtx.h"
#include "game/render/render_device.h"
#include "game/render/render_device_draw.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"
#include "math/math_trig.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native {

namespace {

constexpr float kOneOver255 = std::bit_cast<float>(0x3B808081u);  // 0x82161114
constexpr ml::mlVec2 kQuadMin{-1.0f, -1.0f};                      // 0x821188A0
constexpr ml::mlVec2 kQuadMax{1.0f, 1.0f};                        // 0x821188A8

// The blend states the sprites set and the end of the sprites puts back: D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA,
// D3DBLEND_ONE, D3DBLENDOP_ADD and D3DBLENDOP_REVSUBTRACT.
constexpr uint32_t kBlendSrcAlpha = 6;
constexpr uint32_t kBlendInvSrcAlpha = 7;
constexpr uint32_t kBlendOpAdd = 0;
constexpr uint32_t kBlendOpRevSubtract = 4;
constexpr uint32_t kBlendOne = 1;
constexpr uint32_t kStencilModeOff = 0;
constexpr uint32_t kStencilMode2 = 2;

// draw25dBegin's blend modes and its alpha reference (0x82161A68, 5 / 255).
constexpr uint32_t kSpriteBlendAdd = 1;
constexpr uint32_t kSpriteBlendRevSubtract = 2;
constexpr float kSpriteAlphaRef = 5.0f / 255.0f;

// The 2.5D quad's primitive (D3DPT_QUADLIST) and its vertex as g_declPos3Uv lays it out.
constexpr uint32_t kQuadList = 13;
constexpr uint32_t kQuadVertices = 4;

}  // namespace

namespace draw {

// draw25dBegin(blend, is3d, mask, revSubtract, alphaToMask, a, wide): the 2.5D sprite state on the device: no stencil,
// source alpha over the inverse (the destination one for blend 1, and reverse subtracted for blend 2), the alpha
// reference 5 / 255, a separate alpha blend of one and one (reverse subtracted with revSubtract), the alpha test on
// (or, with alphaToMask, alpha to mask in place of the test and the blend), then the shaders: flat sprites (is3d 0)
// g_vsSprite2d with g_declPos3Uv and g_psTexC0; 3D ones g_declSprite24 (g_declSprite32 when wide) with the billboard
// shaders (the oriented ones when wide), their mask versions with s1 set up when mask is set. Last the projection's
// rows into vertex constants 4 to 7: the transposed projection of the camera the last frame was drawn with while it is
// kept and the render thread is not holding the frame, else the main camera's. The original's sampler words (s0
// clamped and filtered, s1 likewise for a mask) and the alpha to mask offsets are the device's own; natively a texture
// binding carries its sampling and alpha to mask is not modelled. The original's `a` is not read.
void draw25dBegin(uint32_t blend, uint32_t is3d, uint32_t mask, uint32_t revSubtract, uint32_t alphaToMask, [[maybe_unused]] uint32_t a, uint32_t wide) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  render::renderDeviceSetStencilMode(device, kStencilModeOff);
  render::renderDeviceSetBlendOp(device, kBlendOpAdd);
  render::renderDeviceSetSrcBlend(device, kBlendSrcAlpha);
  render::renderDeviceSetDestBlend(device, kBlendInvSrcAlpha);
  render::renderDeviceSetAlphaRef(device, kSpriteAlphaRef);
  render::renderDeviceSetSeparateAlphaBlendEnable(device, 1);
  if (blend == kSpriteBlendAdd) {
    render::renderDeviceSetDestBlend(device, kBlendOne);
  } else if (blend == kSpriteBlendRevSubtract) {
    render::renderDeviceSetDestBlend(device, kBlendOne);
    render::renderDeviceSetBlendOp(device, kBlendOpRevSubtract);
  }
  render::renderDeviceSetSrcBlendAlpha(device, kBlendOne);
  render::renderDeviceSetDestBlendAlpha(device, kBlendOne);
  render::renderDeviceSetBlendOpAlpha(device, revSubtract != 0 ? kBlendOpRevSubtract : kBlendOpAdd);
  render::renderDeviceSetAlphaTestEnable(device, alphaToMask != 0 ? 0 : 1);
  render::renderDeviceSetAlphaBlendEnable(device, alphaToMask != 0 ? 0 : 1);
  using render::renderShaderId;
  if (is3d != 0) {
    render::renderDeviceSetVertexDeclaration(device, render::renderGetVertexDeclaration(wide != 0 ? render::renderDeclarationId::kSprite32 : render::renderDeclarationId::kSprite24));
    if (mask != 0) {
      render::renderDeviceSetVertexShader(device, render::renderGetVertexShader(wide != 0 ? renderShaderId::kSpriteOrientedMaskVertexShader : renderShaderId::kSpriteBillboardMaskVertexShader));
      render::renderDeviceSetPixelShader(device, render::renderGetPixelShader(renderShaderId::kSpriteMaskPixelShader));
    } else {
      render::renderDeviceSetVertexShader(device, render::renderGetVertexShader(wide != 0 ? renderShaderId::kSpriteOrientedVertexShader : renderShaderId::kSpriteBillboardVertexShader));
      render::renderDeviceSetPixelShader(device, render::renderGetPixelShader(renderShaderId::kSpritePixelShader));
    }
  } else {
    render::renderDeviceSetVertexShader(device, render::renderGetVertexShader(renderShaderId::kSprite2dVertexShader));
    render::renderDeviceSetVertexDeclaration(device, render::renderGetVertexDeclaration(render::renderDeclarationId::kPos3Uv));
    render::renderDeviceSetPixelShader(device, render::renderGetPixelShader(renderShaderId::kTexC0PixelShader));
  }
  const bool kept = drawcommon::drawCommonGetPrevCamValid() != 0 && drawcommon::drawCommonGetCameraCut() == 0;
  const ml::mlMtx44* const projection = kept ? drawcommon::drawCommonGetPrevCamProjection() : &cam::camMainGetWorkspace()->projMtx;
  float rows[4][4];
  for (int i = 0; i < 4; ++i) {
    for (int j = 0; j < 4; ++j) {
      rows[i][j] = projection->m[j][i];
    }
  }
  render::renderDeviceSetVertexShaderConstantF(device, 4, &rows[0][0], 4);
}
DETIP_NATIVE(sub_82200EC0, draw25dBegin);

// draw25dDrawQuad(device, r4, r5, size, width, height): the 2.5D quad, a quad list of four g_declPos3Uv vertices from
// (-size) to (+size) at z 0, uv (0, 1) at the bottom left to (1, 0) at the top right, drawn. The original reads neither
// r4 and r5 nor width and height.
void draw25dDrawQuad(gpu::D3DDevice* device, [[maybe_unused]] uint32_t r4, [[maybe_unused]] uint32_t r5, const ml::mlVec2* size, [[maybe_unused]] float width, [[maybe_unused]] float height) {
  const float x = size->x;
  const float y = size->y;
  void* const space = render::renderDeviceBeginVertices(device, kQuadList, kQuadVertices, sizeof(render::renderPos3Uv_s));
  if (space == nullptr) {
    return;
  }
  const render::renderPos3Uv_s quad[kQuadVertices] = {
      {-x, -y, 0.0f, 0.0f, 1.0f},
      {x, -y, 0.0f, 1.0f, 1.0f},
      {x, y, 0.0f, 1.0f, 0.0f},
      {-x, y, 0.0f, 0.0f, 0.0f},
  };
  std::memcpy(space, quad, sizeof(quad));
  render::renderDeviceEndVertices(device);
}
DETIP_NATIVE(sub_822015D8, draw25dDrawQuad);

// Native only. A billboard's matrix as the vertex shader's constant rows 0 to 3: rotated by the angle about the view
// axis, at the position moved into view space (draw25dSetBillboardMatrix's arithmetic).
ml::mlMtx44 draw25dBillboardRows(const ml::mlMtx44* view, const ml::mlVec* position, float angle) {
  const float sine = math::mathSin(angle);
  const float cosine = math::mathCos(angle);
  const ml::mlVec at = TransformPoint(*position, *view);
  return {{{cosine, -sine, 0.0f, at.x}, {sine, cosine, 0.0f, at.y}, {0.0f, 0.0f, 1.0f, at.z}, {0.0f, 0.0f, 0.0f, 1.0f}}};
}

// draw25dSetBillboardMatrix(device, view, position, angle): a billboard's matrix into vertex shader constants 0 to 3.
void draw25dSetBillboardMatrix(gpu::D3DDevice* device, const ml::mlMtx44* view, const ml::mlVec* position, float angle) {
  const ml::mlMtx44 matrix = draw25dBillboardRows(view, position, angle);
  render::renderDeviceSetVertexShaderConstantF(device, 0, &matrix.m[0][0], 4);
}
DETIP_NATIVE(sub_82201420, draw25dSetBillboardMatrix);

// drawCommonSetPsColourC0(device, colour): the colour (bytes a, r, g, b from the top) into pixel shader constant 0 as
// four floats of 0 to 1, in that order, marked to send.
void drawCommonSetPsColourC0(gpu::D3DDevice* device, uint32_t colour) {
  const float a = static_cast<float>((colour >> 24) & 0xFF);
  const float r = static_cast<float>((colour >> 16) & 0xFF);
  const float g = static_cast<float>((colour >> 8) & 0xFF);
  const float b = static_cast<float>(colour & 0xFF);
  const float constant[4] = {a * kOneOver255, r * kOneOver255, g * kOneOver255, b * kOneOver255};
  render::renderDeviceSetPixelShaderConstantF(device, 0, constant, 1);
}
DETIP_NATIVE(sub_82201540, drawCommonSetPsColourC0);

// draw25dDrawSprite(texture, pos, size, colour, frame, rotation): a billboard sprite of the texture's frame in the
// colour, turned by the rotation, facing the camera (the last frame's while it is kept and there was no cut). The
// original's first and fifth arguments are not read and are left out.
void draw25dDrawSprite(db::dbTexture_s* texture, const ml::mlVec* pos, const ml::mlVec2* size, uint32_t colour, uint32_t frame, float rotation) {
  gpu::D3DDevice* device = render::renderGetDevice();
  const ml::mlMtx44* view = &cam::camMainGetWorkspace()->viewMtx;
  if (drawcommon::drawCommonGetPrevCamValid() != 0 && drawcommon::drawCommonGetCameraCut() == 0) {
    view = drawcommon::drawCommonGetPrevCamView();
  }
  draw25dSetBillboardMatrix(device, view, pos, rotation);
  if (texture != nullptr) {
    db::dbTextureSetTextureFrame(texture, 0, static_cast<int32_t>(frame), device);
  }
  drawCommonSetPsColourC0(device, colour);
  // The quad's second and third arguments are not read; colour and 0 fill them, as in the original.
  draw25dDrawQuad(device, colour, 0, size, 1.0f, 1.0f);
}
DETIP_NATIVE(sub_822016A8, draw25dDrawSprite);

// drawCommonEndSprites(): the blend state back to normal (source alpha over destination, the separate alpha blend
// off), the stencil mode 2 and blending without the sprites' bit.
void drawCommonEndSprites() {
  gpu::D3DDevice* device = render::renderGetDevice();
  render::renderDeviceSetDestBlend(device, kBlendInvSrcAlpha);
  render::renderDeviceSetBlendOp(device, kBlendOpAdd);
  render::renderDeviceSetSrcBlendAlpha(device, kBlendOne);
  render::renderDeviceSetDestBlendAlpha(device, kBlendOne);
  render::renderDeviceSetBlendOpAlpha(device, kBlendOpAdd);
  render::renderDeviceSetStencilMode(device, kStencilMode2);
  render::renderDeviceSetSeparateAlphaBlendEnable(device, 0);
  render::renderDeviceSetSpriteBlendBit(device, 0);
}
DETIP_NATIVE(sub_822019B8, drawCommonEndSprites);

}  // namespace draw

namespace render {

// draw2dDrawMulti(texture, position, scale, colour, frame): meDraw2dCommonWithUVs at depth 0. (The original passes the
// colour and frame on its stack and one more argument it does not read.)
void draw2dDrawMulti(db::dbTexture_s* texture, const ml::mlVec2* position, const ml::mlVec2* scale, uint32_t colour, int32_t frame) {
  meDraw2dCommonWithUVs(texture, position, scale, colour, frame);
}
DETIP_NATIVE(sub_82201A40, draw2dDrawMulti);

// meDraw2dCommonWithUVs(texture, position, scale, colour, frame): the texture drawn as a 2D quad at the position, half
// its size in pixels times the scale (when there is one and it is not 1 by 1), in the colour. A frame other than -1 and
// below the texture's frame count is shown.
void meDraw2dCommonWithUVs(db::dbTexture_s* texture, const ml::mlVec2* position, const ml::mlVec2* scale, uint32_t colour, int32_t frame) {
  ml::mlMtxStack_s* stack = ml::mlMtxStackGetThread();
  stack->top = &stack->mtx[0];
  ml::mlMtxIdentity(&stack->mtx[0]);
  ml::mlMtxStackTranslate(position->x, position->y, 0.0f);
  const float width = static_cast<float>(texture->width);
  const float height = static_cast<float>(texture->height);
  float sizeX = 0.0f;
  float sizeY = 0.0f;
  if (scale != nullptr && (!(scale->x == 1.0f) || !(scale->y == 1.0f))) {
    sizeX = width * scale->x * 0.5f;
    sizeY = height * scale->y * 0.5f;
  } else {
    sizeX = width * 0.5f;
    sizeY = height * 0.5f;
  }
  ml::mlMtxStackScale(sizeX, sizeY, 1.0f);
  if (frame != -1 && frame < static_cast<int32_t>(texture->numFrames)) {
    texture->requiredFrame = static_cast<uint8_t>(frame);
  }
  db::dbTextureSetTextureAnimated(texture, 0);
  DrawColoredQuad(&kQuadMin, &kQuadMax, 0, 0, colour, ml::mlMtxStackGetThread()->top);
}
DETIP_NATIVE(sub_82201AE0, meDraw2dCommonWithUVs);

}  // namespace render

}  // namespace detip::native
