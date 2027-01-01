#pragma once

// cursor surface monitor, native (stage 2): the functions of cursor_surfacemonitor.cpp (stage 1
// game/cursor/cursor_surfacemonitor.cpp), and the two field accessors the spade tool reaches the monitor through.

#include <cstdint>

#include "game/cursor/cursor_surfacemonitor_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::cursor {

void cursorSurfaceMonitorInit(Ptr<cursorSurfaceMonitor_s>* holder, cursorInst_s* cursor, app::appScene_s* scene);
void cursorSurfaceMonitorNotifyPosChange(cursorSurfaceMonitor_s* monitor, const ml::mlVec* pos, uint32_t a);
int32_t cursorSurfaceMonitorSurfaceTargeted(cursorSurfaceMonitor_s* monitor, uint32_t surface);
uint32_t cursorSurfaceMonitor_meGetCanWeFixUpSurfaceAtIndex(cursorSurfaceMonitor_s* monitor, int32_t kind, int32_t x, int32_t z);
float cursorSurfaceMonitorGetHeightAtPos(cursorSurfaceMonitor_s* monitor, const ml::mlVec* pos, float* height);
void cursorSurfaceMonitor_meDoFullGrabAtPos(cursorSurfaceMonitor_s* monitor, const ml::mlVec* pos);

// Native only: the kind covered most changed callback and its data (+252, +256) set, and the kind the reach covers
// most (+208) read, as the original writes and reads them inline.
void cursorSurfaceMonitorSetChangedCallback(cursorSurfaceMonitor_s* monitor, cursorSurfaceMonitorChangedFunc callback, void* data);
int32_t cursorSurfaceMonitorGetKindMost(const cursorSurfaceMonitor_s* monitor);

}  // namespace detip::native::cursor
