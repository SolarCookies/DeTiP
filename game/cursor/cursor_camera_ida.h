#pragma once

// cursor camera (from the IDB), native (stage 2): the main cursor camera's tick and the three steps it runs, the yaw,
// pitch and zoom read from the controls (retail 0x822C1B18 to 0x822C2048, never decompiled in stage 1
// game/cursor/cursor_camera.cpp, converted straight from the IDB).

#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

void meCursorCamCalculateYaw(cursorCamera_s* camera, cursorControls_s* controls);
void meCursorCamCalculatePitch(cursorCamera_s* camera, cursorControls_s* controls);
void meCursorCamCalculateZoom(cursorCamera_s* camera, cursorControls_s* controls);

// The rotation is written (its pitch and yaw from the view direction, its roll cleared); the const is the callers'
// pending declaration's (cursor_inst_tick_pending.h), kept so the two name one function.
void cursorCameraTick(cursorCamera_s* camera, cursorControls_s* controls, const ml::mlVec* pos, const ml::mlRot_s* rot);

}  // namespace detip::native::cursor
