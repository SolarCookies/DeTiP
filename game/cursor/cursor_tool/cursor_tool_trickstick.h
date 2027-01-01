#pragma once

// cursor_tool_trickstick, native: the trick stick tool's functions in cursor_tool_trickstick.cpp (stage 1
// game/cursor/cursor_tool/cursor_tool_trickstick.cpp). The fertiliser's table shares its message handler.

#include <cstdint>

#include "game/cursor/cursor_tool/cursor_tool_trickstick_types.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

void _cursorToolTrickStickSetFunctionTable(cursorTool_s* tool);
uint32_t _cursorToolTrickStickGetSize();
void cursorToolTrickStickInit(cursorTool_s* tool, const void* classParams, const void* instParams, const void* data);
void cursorToolTrickStickSetPosRot(cursorTool_s* tool, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot);
void cursorToolTrickStickMessage(cursorTool_s* tool, obj::objMsg_s* msg);
uint32_t cursorToolTrickStickTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t removing);
int32_t cursorToolTrickStickGetIsBusy(cursorTool_s* tool);

}  // namespace detip::native::cursor
