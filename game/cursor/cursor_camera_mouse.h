#pragma once

// cursor camera mouse, native only: the mouse on the garden's cursor camera, as stage 1's PC port gave it
// (src/tip_engine/CursorHooks.cpp; docs/native_mouse.md). While the camera has the player's pad (its pad on top of its
// stack and the stack not held, as the XUI focus manager holds the game's pads while a modal scene has the focus: the
// star menus, the pause ring, the shops, the pip's questions) the mouse is captured and turns the camera, its wheel
// zooming; once a menu holds the pads, the PC settings screen is open, or there is no garden camera (the front end,
// loading), the mouse is let go for the menus' pointer. How far the mouse turns and zooms, and which way, are the PC
// settings' (game/settings/settings.h, settingsMouseLook). The platform captures it between frames and keeps a test run's mouse its own
// (platform/platform_input.h, SetMouseCaptureWanted).
//
// The mouse joins the camera's own steps (cursor_camera_ida.cpp): its motion turns the yaw and the pitch on top of
// the stick, its wheel moves the height (the zoom) in the advanced controls, and the camera's own limits hold.

#include "game/cursor/cursor_types.h"

namespace detip::native::cursor {

// cursorCameraTick's: the camera ticked this frame, and whether it had the player's pad.
void cursorCameraMouseNoteTick(const cursorControls_s* controls);

// The mouse's turn this frame, each given once a frame and nothing while the mouse is not captured: the yaw and the
// pitch in degrees, and the height (the zoom) in the camera's units, the wheel up bringing it down.
float cursorCameraMouseTakeYaw();
float cursorCameraMouseTakePitch();
float cursorCameraMouseTakeZoom();

// Once a frame, after the game's tick (the main loop's frame): the capture wanted for the next frame from whether the
// camera had the player's pad in this one.
void cursorCameraMouseFrame();

}  // namespace detip::native::cursor
