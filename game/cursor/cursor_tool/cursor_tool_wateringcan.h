#pragma once

// cursor_tool_wateringcan, native: the watering can tool's functions in cursor_tool_wateringcan.cpp (stage 1
// game/cursor/cursor_tool/cursor_tool_wateringcan.cpp), and the packet's target change, which stage 1 has there too
// (the packet's, the watering can's and the camera's tables use it).

#include <cstdint>

#include "game/cursor/cursor_tool/cursor_tool_wateringcan_types.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

void _cursorToolWateringCanSetFunctionTable(cursorTool_s* tool);
uint32_t _cursorToolWateringCanGetSize();
void cursorToolWateringCanInit(cursorTool_s* tool, const void* classParams, const void* instParams, const void* data);
void cursorToolWateringCanSetPosRot(cursorTool_s* tool, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot);
uint32_t cursorToolPacketTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t removing);
uint32_t cursorToolWateringCanSetAppearance(cursorTool_s* tool, avatar::avatarInst_s* target, cursorAppearance_s* appearance);
int32_t cursorToolWateringCanGetIsBusy(cursorTool_s* tool);
void cursorToolWateringCan_meWateringCanFinishedCallback(avatar::avatarInst_s* can, void* context);
void cursorToolWateringCanMessage(cursorTool_s* tool, obj::objMsg_s* msg);
void cursorToolWateringCan_meWateringCanDoseChangedCallback(avatar::avatarInst_s* can, uint32_t current, uint32_t max, uint32_t infinite, void* data);

}  // namespace detip::native::cursor
