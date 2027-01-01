#pragma once

// ui_xui_ingame_buttonmenu, native: the three steps of the cursor's cookie cutter that the retail link order (and stage
// 1) files in ui_xui_ingame_buttonmenu.cpp, with the signatures the cursor's pending headers give them, so the cursor
// module can include this header once it calls them: the colours of the cursor's wedges, a wedge lit, and the cutter's
// cells spawned round a point.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;
struct cursorCookieCutterAppearance_s;  // the two wedge appearances and the outline the caller keeps (92 bytes)

void cursorCookieCutterFillAppearance(cursorInst_s* cursor, cursorCookieCutterAppearance_s* appearance);
void cursorCookieCutterStepState(cursorInst_s* cursor, uint32_t a);
void cursorCookieCutterSpawnCells(cursorInst_s* cursor, const ml::mlVec* pos, float radius);

}  // namespace detip::native::cursor
