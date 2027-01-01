#pragma once

// cursor_cookiecutter, native (stage 2): the functions of the cookie cutter, the area shape a cursor stamps (stage 1
// game/cursor/cursor_cookiecutter.cpp, and its tick that the game compiled into cursor_controls.cpp), so other native
// modules call them directly. The native versions are in cursor_cookiecutter.cpp, which also holds the cursor's locks
// (cursorInstLocksIsLockSet, declared in cursor.h) and the couch social steps the retail link order puts there
// (cursor_couchsocial.h).

#include <cstdint>

#include "game/cursor/cursor_cookiecutter_types.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::cursor {

// cursor_cookiecutter.cpp
void meCacheAreaData(cursorCookieCutterArea_s* area);
void meGetPointFromArea(cursorCookieCutter_s* cutter, const ml::mlVec* origin, ml::mlVec* out, float* outYaw, uint32_t current, float share, float scale);
void meGetPointOnAreaPerimiter(cursorCookieCutter_s* cutter, cursorCookieCutterArea_s* area, const ml::mlVec* origin, ml::mlVec* out, float* outYaw, float share, float scale);
void meRotateAreaForGivenYaw(cursorCookieCutterArea_s* area, float yaw);
void cursorCookieCutterRemoveSceneCursor(app::appScene_s* scene);
void cursorCookieCutterInit(cursorInst_s* cursor);
void cursorCookieCutterUpdateCellColour(cursorInst_s* cursor);
void cursorCookieCutterSetShape(cursorCookieCutter_s* cutter, uint32_t shape);
void cursorCookieCutterGetPointInShape(cursorCookieCutter_s* cutter, float share, float scale, const ml::mlVec* origin, ml::mlVec* out, float* outYaw);
void cursorCookieCutterTick(cursorCookieCutter_s* cutter, uint32_t turn);
void cursorCookieCutterTickCells(cursorInst_s* cursor, float dt);
void cursorCookieCutter_meTickSparkle(cursorInst_s* cursor, const cursorCookieCutterParams_s* params, cursorCookieCutterCell_s* cell, const ml::mlVec* goal);

}  // namespace detip::native::cursor
