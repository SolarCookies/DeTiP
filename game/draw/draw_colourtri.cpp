// draw_colourtri, native: the start of the coloured triangles' drawing.

#include <cstdint>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/draw/draw.h"
#include "game/draw/draw_pending.h"

namespace detip::native::render {

// drawColourTriBegin(): depth on for the triangles; then, while the main camera is orthographic, it is made a
// perspective one again (its view, projection and output viewport marked dirty) and updated.
void drawColourTriBegin() {
  drawCommonSetDepthOnAndStencilMode2();
  cam::camMainWorkspace_s* workspace = cam::camMainGetWorkspace();
  if (workspace->isOrthoCamera == 0) {
    return;
  }
  workspace->isOrthoCamera = 0;
  workspace->outputViewportIsDirty = 1;
  workspace->viewIsDirty = 1;
  workspace->projIsDirty = 1;
  cam::camMainUpdate(renderGetDevice());
}
DETIP_NATIVE(sub_82201A80, drawColourTriBegin);

}  // namespace detip::native::render
