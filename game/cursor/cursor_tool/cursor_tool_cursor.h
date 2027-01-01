#pragma once

// cursor_tool_cursor, native: the plain cursor tool's functions and the camera tool's functions in
// cursor_tool_cursor.cpp (stage 1 game/cursor/cursor_tool/cursor_tool_cursor.cpp).

#include <cstdint>
#include <vector>

#include "game/cursor/cursor_tool/cursor_tool_bag_types.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

// The camera tool: whether it sees an avatar, the accessories and the wildcard shot of a card, its zoom effects, its
// reticule, its pip and request callbacks, and the subjects of a shot found, rated, sorted and made into a vision card
// and the photo stats.
uint32_t cursorToolCamera_meCanSee(cursorToolCamera_s* camera, avatar::avatarInst_s* avatar, const ml::mlVec* from, ml::mlVec* to);
void cursorToolCameraCollectSubjects(cursorToolCameraCard_s* card, avatar::avatarInst_s* pinata);
void cursorToolCameraCountShot(cursorToolCameraCard_s* card, uint32_t kind);
void cursorToolCameraTickZoomEffects(cursorToolCamera_s* camera);
void cursorToolCameraStartZoomEffects(cursorToolCamera_s* camera);
void cursorToolCameraRelease(cursorToolCamera_s* camera);
void cursorToolCameraUpdateReticule(cursorToolCamera_s* camera);
void cursorToolCameraSetFlagB(uint32_t result, void* camera);
void cursorToolCameraClearFlagA(void* camera);
void cursorToolCameraFindSubjects(cursorToolCamera_s* camera);
// Native only: the packed crates that can be seen in the shot, anywhere in the photo's 16:9 (the subjects are only looked for
// in the reticule's square).
std::vector<avatar::avatarInst_s*> cursorToolCameraFindCrates(cursorToolCamera_s* camera);
void cursorToolCamera_meRateSubject(cursorToolCamera_s* camera, cursorToolCameraSubject_s* subject, const ml::mlVec* from, const ml::mlVec* direction, float range, float fov);
int32_t cursorToolCamera_meCompareSubjects(const void* a, const void* b);
void cursorToolCamera_meBuildVisionCards(cursorToolCamera_s* camera);
void cursorToolCamera_meUpdatePhotoStats(cursorToolCamera_s* camera);

// The plain cursor tool.
void _cursorToolCursorSetFunctionTable(cursorTool_s* tool);
int32_t cursorToolCursorGetIsBusy(cursorTool_s* tool);
uint32_t cursorToolCursorSetAppearance(cursorTool_s* tool, avatar::avatarInst_s* target, cursorAppearance_s* appearance);
void cursorToolCursorInit(cursorTool_s* tool, const void* classParams, const void* instParams, const void* data);
uint32_t cursorToolCursorTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t removing);

}  // namespace detip::native::cursor
