// base_script, native: a script's opcode classed, and the main camera's reset the linker placed beside it.

#include "game/base/base_script.h"

#include "core/native.h"
#include "core/native_ptr.h"
#include "game/cam/cam.h"
#include "game/draw/draw.h"
#include "game/script/script_types.h"
#include "game/video/video.h"

namespace detip::native::base {

// meExecuteScriptOpcode(entry): the class of the entry's opcode: 1 for none (0), 2 for opcode 13, else 3.
uint32_t meExecuteScriptOpcode(script::scriptListEntry_s* entry) {
  const int32_t opcode = static_cast<int32_t>(entry->op->opcode);
  if (opcode == 0) {
    return 1;
  }
  return opcode == 13 ? 2u : 3u;
}
DETIP_NATIVE(sub_821F0540, meExecuteScriptOpcode);

}  // namespace detip::native::base

namespace detip::native::cam {

// camMainReset(): the main camera back to its default camera, its viewport and output viewport the whole back buffer,
// its aspect wide when the screen is, not orthographic, every part marked to be worked out again; the last frame's
// camera (drawCommonPrevCam_s, g_effectCamValid) no longer valid, so the next frame draws with the live one.
void camMainReset() {
  camMainWorkspace_s* const cam = camMainGetWorkspace();
  const video::videoMainWorkspace_s* const video = video::videoMainGetWorkspace();
  cam->viewport.x = 0;
  cam->viewport.y = 0;
  const int32_t viewX = cam->viewport.x;
  cam->viewIsDirty = 1;
  cam->viewport.w = static_cast<int32_t>(video->params.width);
  cam->viewport.h = static_cast<int32_t>(video->params.height);
  const int32_t viewWidth = cam->viewport.w;
  const int32_t viewHeight = cam->viewport.h;
  const int32_t viewY = cam->viewport.y;
  cam->virtCam = &cam->defaultVirtCam;
  cam->projIsDirty = 1;
  cam->isOrthoCamera = 0;
  cam->D3DViewportIsDirty = 1;
  drawcommon::drawCommonGetPrevCam()->valid = 0;
  cam->outputViewport.x = viewX;
  cam->xuiViewports = 0;
  cam->viewportAspect = video->wideScreen == 0 ? 0u : 1u;
  cam->outputViewportIsDirty = 1;
  cam->outputViewport.w = viewWidth;
  cam->outputViewport.h = viewHeight;
  cam->outputViewport.y = viewY;
}
DETIP_NATIVE(sub_821F0570, camMainReset);

}  // namespace detip::native::cam
