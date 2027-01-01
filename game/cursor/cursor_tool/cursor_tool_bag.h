#pragma once

// cursor_tool_bag, native: the bag tool's and the camera tool's functions in cursor_tool_bag.cpp (stage 1
// game/cursor/cursor_tool/cursor_tool_bag.cpp), and the empty tool functions every tool's table puts where the guest
// has nullsub_1. The tool functions take a cursorTool_s with the types of their cursorToolFunc_s slots, so the tables
// install them as they are.

#include <cstdint>

#include "game/cursor/cursor_tool/cursor_tool_bag_types.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

// The empty tool functions (the guest's nullsub_1), one for each slot type that has one.
inline void cursorToolNullKill([[maybe_unused]] cursorTool_s* tool, [[maybe_unused]] uint32_t explode) {}
inline void cursorToolNullDraw([[maybe_unused]] cursorTool_s* tool, [[maybe_unused]] float alpha) {}
inline void cursorToolNullTick([[maybe_unused]] cursorTool_s* tool) {}
inline void cursorToolNullMessage([[maybe_unused]] cursorTool_s* tool, [[maybe_unused]] obj::objMsg_s* msg) {}
inline void cursorToolNullSetPosRot([[maybe_unused]] cursorTool_s* tool, [[maybe_unused]] const ml::mlVec* pos, [[maybe_unused]] const ml::mlRot_s* rot, [[maybe_unused]] const ml::mlVec* offset, [[maybe_unused]] const ml::mlRot_s* offsetRot) {}
inline void cursorToolNullOpenClose([[maybe_unused]] cursorTool_s* tool, [[maybe_unused]] float progress, [[maybe_unused]] float curve) {}
inline void cursorToolNullSetEnabled([[maybe_unused]] cursorTool_s* tool, [[maybe_unused]] uint32_t held) {}

// The bag tool.
void cursorToolBagTickTargets(cursorTarget_s* targets);
void _cursorToolBagSetFunctionTable(cursorTool_s* tool);
uint32_t _cursorToolBagGetSize();
void cursorToolBagInit(cursorTool_s* tool, const void* classParams, const void* instParams, const void* data);
void cursorToolBagSetPosRot(cursorTool_s* tool, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot);
uint32_t cursorToolBagSetAppearance(cursorTool_s* tool, avatar::avatarInst_s* target, cursorAppearance_s* appearance);
int32_t cursorToolBagGetIsBusy(cursorTool_s* tool);
void cursorToolBagSetOpenCloseState(cursorTool_s* tool, float progress, float curve);
void cursorToolBagMessage(cursorTool_s* tool, obj::objMsg_s* msg);
uint32_t cursorToolBagTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t removing);

// The camera tool (its table and small functions, its tick, message handler and state machine; stage 1 names the last
// three of its photo functions after the bag).
void _cursorToolCameraSetFunctionTable(cursorTool_s* tool);
uint32_t _cursorToolCameraGetSize();
int32_t cursorToolCameraGetIsBusy(cursorTool_s* tool);
void cursorToolCameraSetEnabled(cursorTool_s* tool, uint32_t held);
void cursorToolCameraGetShotSummary(cursorTool_s* tool, support::supportPinataPhotoCapture_s* summary);
void cursorToolCameraTick(cursorTool_s* tool);
void cursorToolCameraMessage(cursorTool_s* tool, obj::objMsg_s* msg);
void cursorToolCameraSetState(cursorToolCamera_s* camera, int32_t state);
void cursorToolBagSwapItems(render::renderBuffer_s* pending, render::renderBuffer_s* target);
void cursorToolBagCloseScene();
void cursorToolBagCancel();

}  // namespace detip::native::cursor
