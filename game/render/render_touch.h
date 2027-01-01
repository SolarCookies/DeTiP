#pragma once

// render_touch, native only: the touch controls (platform/platform_touch.h) drawn over the game on a phone or tablet.

namespace detip::native::render {

// The frame's controls onto ImGui's foreground; nothing while they are hidden.
void renderTouchDraw();

}  // namespace detip::native::render
