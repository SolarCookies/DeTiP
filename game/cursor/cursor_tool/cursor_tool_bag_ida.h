#pragma once

// cursor tool bag (from the IDB), native (stage 2): the camera tool's init and kill (retail 0x822E7DF0 and 0x822E82C0,
// still generated code in stage 1 game/cursor/cursor_tool/cursor_tool_bag.cpp, converted straight from the IDB), and
// the camera tool's parameters record its init reads.

#include <cstddef>
#include <cstdint>
#include <string>

#include "game/cursor/cursor_tool/cursor_tool_bag_types.h"
#include "game/cursor/cursor_tool_types.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::cursor {

// cursorToolCameraParamsRecord_s: the camera tool's instance parameters (the third argument of its init,
// aid_misc_pinata_cursor_tool_camera_1), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as native
// records), the json's fields of the same names: the skin, the field of view, the farthest it sees, the shutter's and
// the zoom's cue names (128 bytes each on the console), the shots a photo stat needs and the chance's range, and the
// texts of the storage full and no device pips (asset ids).
struct cursorToolCameraParamsRecord_s : cursorToolInstParamsRecord_s {
  float fov;                               // degrees
  float farDist;                           // the most of the main camera's far distance
  std::string shutterCue;
  std::string zoomCue;
  uint32_t statNeeded;
  uint32_t statChance;
  uint8_t pipTextFull[avatar::kAidSize];
  uint8_t pipTextNoDevice[avatar::kAidSize];
};

// The callers' declarations (cursor_tool_bag_pending.h): the class parameters and the data are not read.
void cursorToolCameraInit(cursorTool_s* tool, const void* classParams, const void* instParams, const void* data);
void cursorToolCameraKill(cursorTool_s* tool, uint32_t explode);

}  // namespace detip::native::cursor

// ---------------------------------------------------------------------------------------------------------------------
// Pending: whether a scene is a sub garden's, the guest CRT's strncpy_s and the back buffer's size.
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack (stage 1 game/app)

}  // namespace detip::native::app

namespace detip::native::support {

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0). (As in cursor_inst_tick_pending.h.)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

}  // namespace detip::native::support

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in cursor_inst_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

// ---------------------------------------------------------------------------------------------------------------------
// The back buffer's size (render globals 0x83A560A8 +180 and +184, read inline). (As in
// ui_xui_system_pending.h.)
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::render {

int32_t renderGetBackBufferWidth();
int32_t renderGetBackBufferHeight();

}  // namespace detip::native::render
