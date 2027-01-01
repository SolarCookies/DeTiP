#pragma once

// cursor_tool_packet, native: the seed packet tool's functions in cursor_tool_packet.cpp (stage 1
// game/cursor/cursor_tool/cursor_tool_packet.cpp). Its target change (cursorToolPacketTargetChange) is defined with the
// watering can's, where stage 1 has it (cursor_tool_wateringcan.h).

#include <cstdint>

#include "game/cursor/cursor_tool/cursor_tool_packet_types.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

void _cursorToolPacketSetFunctionTable(cursorTool_s* tool);
void cursorToolPacketInit(cursorTool_s* tool, const void* classParams, const void* instParams, const void* data);
void cursorToolPacketSetPosRot(cursorTool_s* tool, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot);
uint32_t cursorToolPacketSetAppearance(cursorTool_s* tool, avatar::avatarInst_s* target, cursorAppearance_s* appearance);
int32_t cursorToolPacketGetIsBusy(cursorTool_s* tool);
void cursorToolPacketMessage(cursorTool_s* tool, obj::objMsg_s* msg);

}  // namespace detip::native::cursor
