#pragma once

// cursor_tool_fertiliser, native: the fertiliser tool's functions in cursor_tool_fertiliser.cpp (stage 1
// game/cursor/cursor_tool/cursor_tool_fertiliser.cpp). The tool functions take a cursorTool_s with the types of their
// cursorToolFunc_s slots, so the tables install them as they are; the watering can's table shares the kill and the
// open and close state.

#include <cstdint>

#include "game/cursor/cursor_tool/cursor_tool_fertiliser_types.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

void _cursorToolFertiliserSetFunctionTable(cursorTool_s* tool);
uint32_t _cursorToolFertiliserGetSize();
void cursorToolFertiliserInit(cursorTool_s* tool, const void* classParams, const void* instParams, const void* data);
void cursorToolFertiliserKill(cursorTool_s* tool, uint32_t explode);
void cursorToolFertiliserSetPosRot(cursorTool_s* tool, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot);
uint32_t cursorToolFertiliserTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t removing);
uint32_t cursorToolFertiliserSetAppearance(cursorTool_s* tool, avatar::avatarInst_s* target, cursorAppearance_s* appearance);
int32_t cursorToolFertiliserGetIsBusy(cursorTool_s* tool);
void cursorToolFertiliser_meFertiliserOneShotCallback(avatar::avatarInst_s* fertiliser, void* data);
void cursorToolFertiliserSetOpenCloseState(cursorTool_s* tool, float progress, float curve);

}  // namespace detip::native::cursor
