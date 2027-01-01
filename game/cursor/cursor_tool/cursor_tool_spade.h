#pragma once

// cursor_tool_spade, native: the spade tool's functions in cursor_tool_spade.cpp (stage 1
// game/cursor/cursor_tool/cursor_tool_spade.cpp). The tool functions take a cursorTool_s with the types of their
// cursorToolFunc_s slots, so the table installs them as they are; the spade avatar calls cursorToolSpadeCanCutTrees
// and cursorToolSpadeAvatarHasBeenInserted.

#include <cstdint>

#include "game/cursor/cursor_tool/cursor_tool_spade_types.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

void cursorToolSpadeSetOpenCloseState(cursorTool_s* tool, float progress, float curve);
void _cursorToolSpadeSetFunctionTable(cursorTool_s* tool);
void cursorToolSpadeInit(cursorTool_s* tool, const void* classParams, const void* instParams, const void* data);
void cursorToolSpadeKill(cursorTool_s* tool, uint32_t explode);
void cursorToolSpadePreCursorTick(cursorTool_s* tool);
void cursorToolSpadeTick(cursorTool_s* tool);
uint32_t cursorToolSpadeTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t removing);
uint32_t cursorToolSpadeSetAppearance(cursorTool_s* tool, avatar::avatarInst_s* target, cursorAppearance_s* appearance);
int32_t cursorToolSpadeGetIsBusy(cursorTool_s* tool);
void cursorToolSpadeSetEnabled(cursorTool_s* tool, uint32_t held);
uint32_t cursorToolSpadeCanCutTrees(cursorInst_s* cursor);
void meSetSearchFlags(cursorTool_s* tool);
void cursorToolSpade_meSurfaceChangedCallback(int32_t surface, void* data);
void cursorToolSpadeSetPosRot(cursorTool_s* tool, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot);
void cursorToolSpadeAvatarHasBeenInserted(cursorTool_s* tool, avatar::avatarInst_s* avatar);
void cursorToolSpadeMessage(cursorTool_s* tool, obj::objMsg_s* msg);

}  // namespace detip::native::cursor
