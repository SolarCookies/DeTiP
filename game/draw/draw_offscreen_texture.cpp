// draw_offscreen_texture, native: drawing into a texture the game made with screen space quads, as the pinata labels,
// the tag editor's bars and the vision view do: drawOffscreenBegin (uiOffscreenBegin, sub_82204E50),
// drawOffscreenDrawScreenSpaceTexture (uiOffscreenDrawTexture, sub_82205180) and drawOffscreenResolve
// (uiOffscreenResolve, sub_82205068), with the pixel shader constants the labels write inline (SetPixelShaderConstant).
//
// On the console the begin cleared a rectangle of the current render target and turned alpha blending on, each draw set
// the viewport to its own rectangle and drew a screen triangle with a texture and one of the colour pixel shaders, and
// the resolve copied the begun rectangle into the texture's top left corner and cleared the target again. Natively the
// begin starts an offscreen pass on the device (render_command_buffer.h), each draw is a UI record in the pass, placed
// in the begun rectangle's pixels, and the resolve names the render texture the pass draws into.

#include <algorithm>
#include <array>
#include <bit>
#include <memory>

#include "core/native.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/support/support_pinata_label_pending.h"
#include "render/render_frame.h"
#include "render/ui/ui_draw.h"

namespace detip::native {

namespace {

// The pixel shaders of g_psColour (0x82BF3E20) the draw picks by its last argument: texture times c0
// (drawPixelShaderDx9_ModulateTextureConstantDiffuse), and the texture's red choosing between c0 and c1, its alpha
// masking them (drawPixelShaderDx9_TwoToneColourise).
constexpr uint32_t kPixelShaderModulate = 7;
constexpr uint32_t kPixelShaderTwoTone = 13;

constexpr float kAlphaReference = std::bit_cast<float>(0x3CA0A0A1u);  // 5 / 255, the ALPHAREF the draw sets
constexpr uint32_t kAlphaGreater = 4;                                 // D3DCMP_GREATER

// The sampler state the draw sets on s0: mirrored, linear filters and mips.
constexpr render::Sampling kElementSampling{render::Address::kMirror, render::Address::kMirror, render::Filter::kLinear, render::Filter::kLinear, render::Filter::kLinear};

// The colours blended over what the pass holds by their alpha, as the console did, and the alpha gathered as coverage
// (source over), different from the console on purpose: it blended the alpha by itself too, so a soft edge drawn over an
// opaque part left the finished texture see through there, and a label with black on black showed a faint outline of
// its border and its picture.
constexpr render::BlendState kElementBlend{true, render::Blend::kSrcAlpha, render::Blend::kInvSrcAlpha, render::BlendOp::kAdd, true, render::Blend::kOne, render::Blend::kInvSrcAlpha};

// The rectangle the begin cleared (dword_82C3AD58), which the resolve copies: the offscreen pass's origin and size.
support::supportPinataLabelRect_s gBegun{};

int32_t BegunWidth() {
  return std::max(gBegun.right - gBegun.left, 0);
}

int32_t BegunHeight() {
  return std::max(gBegun.bottom - gBegun.top, 0);
}

// The draw's rectangle as the viewport it sets (a negative corner taken as 0), in the offscreen pass's pixels: left,
// top, right, bottom.
std::array<float, 4> DrawRect(const support::supportPinataLabelRect_s& rect) {
  const int32_t x = std::max(rect.left, 0);
  const int32_t y = std::max(rect.top, 0);
  const int32_t width = rect.right < 0 ? 0 : rect.right - x;
  const int32_t height = rect.bottom < 0 ? 0 : rect.bottom - y;
  const float left = static_cast<float>(x - gBegun.left);
  const float top = static_cast<float>(y - gBegun.top);
  return {left, top, left + static_cast<float>(width), top + static_cast<float>(height)};
}

// One screen space texture: a quad over the rectangle with the texture across it (uv 0 to 1, as the screen triangle
// maps it over its viewport), tinted by the pixel shader and the device's constants, blended over what the pass holds
// with the alpha test at 5 / 255. The XUI vertex shader's rows are set so a point in the pass's pixels lands in clip
// space: WorldViewProj the identity, InvViewport the pixels of the begun rectangle.
render::ui::UiDraw ElementDraw(const std::array<float, 4>& rect, const render::TextureRef& texture, uint32_t pixelShader, const gpu::D3DDevice& device) {
  using render::ui::UiVertex;
  render::ui::UiDraw draw;
  draw.program = pixelShader == kPixelShaderTwoTone ? render::ui::UiProgram::kTwoTone : render::ui::UiProgram::kImage;
  draw.blend = kElementBlend;
  draw.textures[0] = render::TextureRef{texture.texture, texture.frame, kElementSampling};
  render::ui::UiConstants& c = draw.constants;
  const float width = static_cast<float>(std::max(BegunWidth(), 1));
  const float height = static_cast<float>(std::max(BegunHeight(), 1));
  c.vs[0][0] = 1.0f;
  c.vs[1][1] = 1.0f;
  c.vs[3][3] = 1.0f;
  c.vs[4][0] = 2.0f / width;
  c.vs[4][3] = -1.0f;
  c.vs[5][1] = -2.0f / height;
  c.vs[5][3] = 1.0f;
  c.vs[7][3] = 1.0f;
  // UiTexturePS multiplies by its second register; UiTwoTonePS reads both as the console's c0 and c1.
  const ml::mlVec4& c0 = device.pixelShaderConstants[0];
  const ml::mlVec4& c1 = device.pixelShaderConstants[1];
  if (pixelShader == kPixelShaderTwoTone) {
    std::copy_n(&c0.x, 4, c.ps[0]);
    std::copy_n(&c1.x, 4, c.ps[1]);
  } else {
    std::copy_n(&c0.x, 4, c.ps[1]);
  }
  c.flags[0] = kAlphaGreater;
  c.flags[1] = 1;
  c.alpha_test[0] = kAlphaReference;
  const auto corner = [](float x, float y, float u, float v) { return UiVertex{{x, y}, {u, v}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}}; };
  const UiVertex topLeft = corner(rect[0], rect[1], 0.0f, 0.0f);
  const UiVertex topRight = corner(rect[2], rect[1], 1.0f, 0.0f);
  const UiVertex bottomRight = corner(rect[2], rect[3], 1.0f, 1.0f);
  const UiVertex bottomLeft = corner(rect[0], rect[3], 0.0f, 1.0f);
  draw.vertices = {topLeft, topRight, bottomRight, topLeft, bottomRight, bottomLeft};
  return draw;
}

}  // namespace

namespace render {

// SetPixelShaderConstant(index, value): the device's pixel shader float constant written (D3DDevice +6016 for c0, +6032
// for c1, and its dirty mask's top bit), which the next screen space draw takes.
void SetPixelShaderConstant(uint32_t index, const ml::mlVec4& value) {
  gpu::D3DDevice* const device = renderGetDevice();
  if (device != nullptr && index < gpu::kPixelShaderConstants) {
    device->pixelShaderConstants[index] = value;
  }
}

}  // namespace render

namespace ui {

// uiOffscreenBegin(rect): the rectangle kept for the resolve and the device's draws from here on an offscreen pass
// over it, cleared. The console cleared the rectangle of the current target (colour, depth and stencil), set the
// viewport over the whole target and turned alpha blending on (SRCALPHA, INVSRCALPHA) with the alpha test at 5 / 255;
// each draw carries those natively.
void uiOffscreenBegin(const support::supportPinataLabelRect_s* rect) {
  gBegun = *rect;
  render::View view;
  view.viewport = {0.0f, 0.0f, static_cast<float>(BegunWidth()), static_cast<float>(BegunHeight())};
  render::renderDeviceBeginOffscreen(render::renderGetDevice(), view);
}
DETIP_NATIVE(sub_82204E50, uiOffscreenBegin);

// uiOffscreenDrawTexture(rect, header, a, b, pixelShader): the texture drawn over the rectangle with pixel shader 7 or
// 13 (a and b are not read; the screen quad vertex shader is fixed). Other pixel shaders draw nothing natively, as no
// caller uses one.
void uiOffscreenDrawTexture(const support::supportPinataLabelRect_s* rect, render::TextureRef header, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, uint32_t pixelShader) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  if (device == nullptr || (pixelShader != kPixelShaderModulate && pixelShader != kPixelShaderTwoTone)) {
    return;
  }
  auto work = std::make_shared<render::ui::UiWork>();
  work->full_width = true;
  work->draws.push_back(ElementDraw(DrawRect(*rect), header, pixelShader, *device));
  render::renderCommandBufferAdd(device, std::move(work));
}
DETIP_NATIVE(sub_82205180, uiOffscreenDrawTexture);

// uiOffscreenResolve(header): the begun rectangle resolved into the header's texture at its top left corner: the
// offscreen pass drawn into that render texture, cleared to transparent black first as the begin cleared it.
void uiOffscreenResolve(render::TextureRef header) {
  render::renderDeviceEndOffscreen(render::renderGetDevice(), render::Offscreen{header.texture, 0, true, {0.0f, 0.0f, 0.0f, 0.0f}});
}
DETIP_NATIVE(sub_82205068, uiOffscreenResolve);

}  // namespace ui

}  // namespace detip::native
