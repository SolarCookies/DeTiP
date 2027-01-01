// debug_tvtext, native: debug text on the TV: a print cursor and formatted printing. The 2.5D sprite list functions the
// linker placed after it (draw25dAddSprite, meCompare) belong to the draw module and are in its namespace.

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/cam/cam.h"
#include "game/debug/debug.h"
#include "game/debug/debug_pending.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/render/render_device.h"

namespace detip::native::debug {

namespace {

constexpr uint32_t kTextSize = 256;

}  // namespace

debugTvTextState_s* debugTvTextGetState() {
  static debugTvTextState_s* const state = static_cast<debugTvTextState_s*>(AllocateCleared(sizeof(debugTvTextState_s)));
  return state;
}

// debugTvTextBegin(): the first begin of a frame's nesting sets the device up for the text: the orthographic debug
// camera, the stencil and Z off, alpha blending, the position and colour declaration with the plain colour shaders and
// the camera's transform; every begin counts one more. The original also drew into the post colour surface, which is
// the UI pass's target natively. (The retail game's printing draws nothing, so nothing is drawn with this state.)
void debugTvTextBegin() {
  debugTvTextState_s* const text = debugTvTextGetState();
  if (text->beginCount == 0) {
    gpu::D3DDevice* const device = render::renderGetDevice();
    cam::meOrthoCameraEnable(device);
    render::renderDeviceSetStencilMode(device, 0);
    render::renderDeviceSetDepthEnable(device, 0);
    render::renderDeviceSetDepthTest(device, 0);
    render::renderDeviceSetAlphaBlendEnable(device, 1);
    render::renderDeviceSetVertexDeclaration(device, render::renderGetVertexDeclaration(render::renderDeclarationId::kPos3Colour));
    render::renderDeviceSetVertexShader(device, render::renderGetVertexShader(render::renderShaderId::kPosColourVertexShader));
    render::renderDeviceSetPixelShader(device, render::renderGetPixelShader(render::renderShaderId::kColourPixelShader));
    render::drawCommonSetVertexShaderTransformMtx(nullptr, nullptr);
  }
  ++text->beginCount;
}
DETIP_NATIVE(sub_822008C8, debugTvTextBegin);

// debugTvTextEnd(): the camera back from the orthographic debug view and the frame finished (proposed name: it undoes
// debugTvTextBegin).
void debugTvTextEnd() {
  cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  if (camera->isOrthoCamera != 0) {
    camera->isOrthoCamera = 0;
    camera->outputViewportIsDirty = 1;
    camera->viewIsDirty = 1;
    camera->projIsDirty = 1;
    cam::camMainUpdate(render::renderGetDevice());
  }
  video::videoMainAfterRender(0, 1);
}
DETIP_NATIVE(sub_822009C8, debugTvTextEnd);

// mePrintf(strPtr, centre): moves the print cursor over the text as if printed: along each line, to the start of the
// next at each newline. The retail code draws nothing and ignores centre.
void mePrintf(const char* strPtr, [[maybe_unused]] int32_t centre) {
  debugTvTextState_s* cursor = debugTvTextGetState();
  const uint32_t left = cursor->x;
  uint32_t y = cursor->y;
  uint32_t x = left;
  int8_t c = static_cast<int8_t>(*strPtr);
  while (c != 0) {
    const char* end = strPtr;
    if (c != '\n') {
      while (c != 0) {
        ++end;
        c = static_cast<int8_t>(*end);
        if (c == '\n') {
          break;
        }
      }
      if (strPtr < end) {
        const uint32_t length = static_cast<uint32_t>(end - strPtr);
        strPtr += length;
        x += length;
      }
    }
    if (*strPtr == '\n') {
      ++strPtr;
      ++y;
      x = left;
    }
    c = static_cast<int8_t>(*strPtr);
  }
  cursor->y = y;
  cursor->x = x;
}
DETIP_NATIVE(sub_82200A30, mePrintf);

// debugTvTextPrintf(format, ...): the text formatted (at most 255 characters, _vsnprintf_s with _TRUNCATE) and printed
// at the cursor.
void debugTvTextPrintf(const char* format, ...) {
  char* text = debugTvTextGetState()->text;
  va_list arguments;
  va_start(arguments, format);
  std::vsnprintf(text, kTextSize, format, arguments);
  va_end(arguments);
  mePrintf(text, 0);
}
DETIP_NATIVE(sub_82200AC8, debugTvTextPrintf);

}  // namespace detip::native::debug

namespace detip::native::draw {

draw25dSprites_s* draw25dGetSprites() {
  static draw25dSprites_s* const sprites = static_cast<draw25dSprites_s*>(AllocateCleared(sizeof(draw25dSprites_s)));
  return sprites;
}

// draw25dAddSprite(texture, position, size, angle, colour): a sprite added to the 2.5D sprite list, when it has room
// (256), for every view, frame 0, blended over with the alpha channel subtracted.
void draw25dAddSprite(db::dbTexture_s* texture, const ml::mlVec* position, const ml::mlVec2* size, float angle, uint32_t colour) {
  draw25dSprites_s* list = draw25dGetSprites();
  if (list->count >= draw25dSprites_s::kMaxSprites) {
    return;
  }
  draw25dSprite_s& sprite = list->sprites[list->count];
  sprite.texture = texture;
  sprite.position = *position;
  sprite.size = *size;
  sprite.angle = angle;
  sprite.colour = colour;
  sprite.frame = 0;
  sprite.view = -1;
  sprite.additive = 0;
  sprite.alphaSubtract = 1;
  ++list->count;
}
DETIP_NATIVE(sub_82200B40, draw25dAddSprite);

// meCompare(a, b): the 2.5D sort list's order of two sprites by their squared distance to the camera (+36), far first:
// 1 when a's is less, else -1 (a NaN gives -1).
int32_t meCompare(const void* a, const void* b) {
  const draw25dSprite_s* left = *static_cast<const Ptr<draw25dSprite_s>*>(a);
  const draw25dSprite_s* right = *static_cast<const Ptr<draw25dSprite_s>*>(b);
  return left->distance < right->distance ? 1 : -1;
}
DETIP_NATIVE(sub_82200E98, meCompare);

}  // namespace detip::native::draw
