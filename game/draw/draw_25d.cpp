// draw_25d, native: the 2.5D sprite list drawn (draw25dSortedListDraw, sub_82200C70; docs/re/effects.md 6): the icons
// floating over the pinatas (pinatajuiceFloatIconsDraw) and the race competitors' alerts, billboards facing the camera.
//
// On the console the sorted draw set the 2D sprite state (draw25dBegin with blend mode 0: VS g_vsSprite2d, PS
// g_psTexC0, SRCALPHA over INVSRCALPHA, the alpha channel ONE and ONE, the alpha test above 5 / 255, s0 clamped and
// linear, VS c4..c7 the effect camera's projection), the depth test without writes (z mode 2), then drew each sprite of
// the view through draw25dDrawSprite: its billboard rows in VS c0..c3, its frame on s0, its colour in PS c0 and a quad
// list of its half size. Natively each sprite is a weather record (render/weather/weather_work.h, the same texture
// times c0 program) in the frame's 2.5D pass, its matrix the billboard rows times the projection rows.

#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/db/db_types.h"
#include "game/debug/debug.h"
#include "game/draw/draw.h"
#include "game/render/render_device.h"
#include "lib/crt/crt.h"
#include "ml/ml_vec_ops.h"
#include "render/models/model_buffers.h"
#include "render/renderer.h"
#include "render/weather/weather_work.h"

namespace detip::native::draw {

namespace {

namespace rw = render::weather;

constexpr float kAlphaReference = 5.0f / 255.0f;  // the ALPHAREF draw25dBegin sets
constexpr float kByteToUnit = 1.0f / 255.0f;

// draw25dDrawQuad's quad list for a sprite of half size 1: (-1, -1) at uv (0, 1) round to (-1, 1) at (0, 0). A sprite's
// half size scales it.
struct QuadVertex {
  float position[3];
  float uv[2];
};
constexpr QuadVertex kQuad[] = {{{-1.0f, -1.0f, 0.0f}, {0.0f, 1.0f}}, {{1.0f, -1.0f, 0.0f}, {1.0f, 1.0f}}, {{1.0f, 1.0f, 0.0f}, {1.0f, 0.0f}}, {{-1.0f, 1.0f, 0.0f}, {0.0f, 0.0f}}};

// The quad in the renderer's buffers, made at the first draw.
render::BufferId UnitQuad() {
  static render::BufferId quad;
  render::Renderer* const renderer = render::renderDeviceRenderer();
  if (!quad && renderer != nullptr) {
    std::vector<uint8_t> bytes(sizeof(kQuad));
    std::memcpy(bytes.data(), kQuad, sizeof(kQuad));
    quad = renderer->buffers().Create(std::move(bytes), render::models::BufferUse::kVertex, "draw25d quad");
  }
  return quad;
}

// The camera the sprites face and are projected by: the one the last frame was drawn with while it is kept and the
// camera did not cut, else the main camera's now (draw25dDrawSprite's view, draw25dBegin's projection).
struct SpriteCamera {
  const ml::mlMtx44* view;
  const ml::mlMtx44* projection;
};

SpriteCamera CameraNow() {
  const cam::camMainWorkspace_s& camera = *cam::camMainGetWorkspace();
  if (drawcommon::drawCommonGetPrevCamValid() != 0 && drawcommon::drawCommonGetCameraCut() == 0) {
    return {drawcommon::drawCommonGetPrevCamView(), drawcommon::drawCommonGetPrevCamProjection()};
  }
  return {&camera.viewMtx, &camera.projMtx};
}

// One sprite as its record: the quad scaled by its half size, through its billboard rows (VS c0..c3), then the
// projection's rows (c4..c7, the transposed projection); its frame, its colour as PS c0 (the colour's bytes from the
// top, each / 255), the destination ONE when additive, the alpha channel subtracted when asked.
rw::WeatherDraw SpriteDraw(const draw25dSprite_s& sprite, const SpriteCamera& camera, render::BufferId quad) {
  rw::WeatherDraw draw;
  draw.program = rw::WeatherProgram::kTexColour;
  draw.topology = rw::WeatherTopology::kQuadList;
  draw.vertices = quad;
  draw.vertex_count = 4;
  draw.blend = render::kAlphaBlend;
  draw.blend.dst = sprite.additive != 0 ? render::Blend::kOne : render::Blend::kInvSrcAlpha;
  draw.blend.separate_alpha = true;
  draw.blend.src_alpha = render::Blend::kOne;
  draw.blend.dst_alpha = render::Blend::kOne;
  draw.blend.op_alpha = sprite.alphaSubtract != 0 ? render::BlendOp::kRevSubtract : render::BlendOp::kAdd;
  draw.depth = render::DepthState{true, false, render::Compare::kGreaterEqual};
  rw::WeatherConstants& c = draw.constants;
  const ml::mlMtx44 billboard = draw25dBillboardRows(camera.view, &sprite.position, sprite.angle);
  const float scale[4] = {sprite.size.x, sprite.size.y, 1.0f, 1.0f};
  for (int row = 0; row < 4; ++row) {
    for (int column = 0; column < 4; ++column) {
      float sum = 0.0f;
      for (int k = 0; k < 4; ++k) {
        sum += camera.projection->m[k][row] * billboard.m[k][column];
      }
      c.world_view_projection[row][column] = sum * scale[column];
    }
  }
  const uint32_t colour = sprite.colour;
  c.colour[0] = static_cast<float>(colour >> 24) * kByteToUnit;
  c.colour[1] = static_cast<float>((colour >> 16) & 0xFFu) * kByteToUnit;
  c.colour[2] = static_cast<float>((colour >> 8) & 0xFFu) * kByteToUnit;
  c.colour[3] = static_cast<float>(colour & 0xFFu) * kByteToUnit;
  c.alpha_reference[0] = kAlphaReference;
  const db::dbTexture_s* const texture = sprite.texture;
  if (texture != nullptr) {
    const uint32_t frames = texture->numFrames != 0 ? texture->numFrames : 1;
    draw.textures[0] = render::TextureRef{texture->renderTexture, static_cast<uint16_t>(sprite.frame % frames), render::kLinearClamp};
  }
  return draw;
}

}  // namespace

uint32_t* draw25dGetSpriteCount() {
  return reinterpret_cast<uint32_t*>(&draw25dGetSprites()->count);
}

// draw25dSortedListDraw(view): with sprites in the list, each one's squared distance to the main camera worked out and
// the list sorted far first (the guest's qsort with meCompare), then the sprites of the view (or of every view, -1)
// drawn in that order into the 2.5D pass, seen through the main camera's output viewport. The list itself is emptied
// by the scene's post draw (appSceneDraw's caller).
void draw25dSortedListDraw(draw25dSortedList_s* sortList) {
  draw25dSprites_s* const list = draw25dGetSprites();
  if (list->count <= 0) {
    return;
  }
  ml::mlVec eye;
  cam::camMainGetPos(&eye);
  for (int32_t i = 0; i < list->count; ++i) {
    draw25dSprite_s& sprite = list->sprites[i];
    const ml::mlVec delta = eye - sprite.position;
    sprite.distance = LengthSq(delta);
    list->sorted[i] = &sprite;
  }
  crt::qsort(list->sorted, static_cast<uint32_t>(list->count), sizeof(list->sorted[0]), meCompare);

  const render::BufferId quad = UnitQuad();
  if (!quad) {
    return;
  }
  // The view is a number the caller hands in the list's place.
  const int32_t view = static_cast<int32_t>(reinterpret_cast<intptr_t>(sortList));
  const SpriteCamera camera = CameraNow();
  auto work = std::make_shared<rw::WeatherWork>();
  for (int32_t i = 0; i < list->count; ++i) {
    const draw25dSprite_s& sprite = *list->sorted[i];
    if (sprite.view == view || sprite.view == -1) {
      work->draws.push_back(SpriteDraw(sprite, camera, quad));
    }
  }
  if (work->draws.empty()) {
    return;
  }
  const cam::camMainWorkspace_s& main = *cam::camMainGetWorkspace();
  render::View pass;
  pass.view = *camera.view;
  pass.projection = *camera.projection;
  pass.position = eye;
  pass.viewport = {static_cast<float>(main.outputViewport.x), static_cast<float>(main.outputViewport.y), static_cast<float>(main.outputViewport.w), static_cast<float>(main.outputViewport.h)};
  render::renderDeviceAddToFrame(render::PassId::kDraw25d, pass, {std::move(work)});
}
DETIP_NATIVE(sub_82200C70, draw25dSortedListDraw);

}  // namespace detip::native::draw
