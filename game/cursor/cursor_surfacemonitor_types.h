#pragma once

// cursor surface monitor, native (stage 2): what the cursor knows of the diggable surface under it
// (cursorSurfaceMonitor_s, 260 bytes on the guest, made by cursorSurfaceMonitorInit; stage 1
// game/cursor/cursor_surfacemonitor.cpp): a grid of the vertices round the cursor with their heights and surface kinds,
// and how much of each surface kind the cursor's reach covers.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::cursor {

// The surface kinds the monitor counts: the surface tags 664 to 677, a kind being its tag's index in its tag class.
inline constexpr int kCursorSurfaceKinds = 14;
inline constexpr int32_t kCursorSurfaceTagFirst = 664;

// cursorSurfaceKind_s: one kind's share of the reach (12 bytes): the amount of it the reach covers (an eighth or so
// for a cell at the reach's edge), and the highest and lowest heights of its cells (from -31 and 41).
struct cursorSurfaceKind_s {
  float amount;   // +0x00
  float highest;  // +0x04
  float lowest;   // +0x08
};

// cursorSurfaceKinds_s: the kinds block (188 bytes from monitor +32, cleared by each grab but for the kind covered
// most): each kind's share, the reach (the vertex step, or the marker's inner ring's size), the total amount, the kind
// covered most, and two marks. Retail quirk kept: the marks hold the index of the last kind that passed them, not a
// height (lowMark starts at -31 and takes each kind whose highest is above it, highMark starts at 41 and takes each
// kind whose lowest is below it).
struct cursorSurfaceKinds_s {
  cursorSurfaceKind_s kinds[kCursorSurfaceKinds];  // +0x00
  float reach;                                     // +0xA8 (monitor +200)
  float total;                                     // +0xAC (monitor +204)
  int32_t most;                                    // +0xB0 (monitor +208)
  int32_t lowMark;                                 // +0xB4 (monitor +212)
  int32_t highMark;                                // +0xB8 (monitor +216)
};

// cursorSurfaceCell_s: a cell of the grab grid (24 bytes): its surface kind, its position (the height as y; the
// ground's lift added), whether it is outside the grabbed vertices, and whether a neighbour fixed its kind up.
struct cursorSurfaceCell_s {
  uint32_t kind;     // +0x00 a surface tag
  ml::mlVec pos;     // +0x04
  uint32_t outside;  // +0x10
  uint32_t fixedUp;  // +0x14
};

// The callback told when the kind the reach covers most changes: the new kind's surface tag and the callback's data.
// (As cursor_tool/cursor_tool_spade_pending.h declares it.)
using cursorSurfaceMonitorChangedFunc = void (*)(int32_t surface, void* data);

// cursorSurfaceMonitor_s: its cursor and surface, the grab grid (width by width cells), the grabbed vertex range
// (lowest x and z, highest x and z, clamped to the surface), the kinds block, the vertex step of the grid, the
// position grabbed at and its vertex, a changed flag the grab clears, and the kind covered most changed callback.
struct cursorSurfaceMonitor_s {
  Ptr<cursorInst_s> cursor;                              // +0x00
  Ptr<diggablesurface::diggablesurfaceInst_s> surface;   // +0x04
  Ptr<cursorSurfaceCell_s> grid;                         // +0x08 row (x) major
  int32_t width;                                         // +0x0C cells a side
  int32_t lowX;                                          // +0x10
  int32_t lowZ;                                          // +0x14
  int32_t highX;                                         // +0x18
  int32_t highZ;                                         // +0x1C
  cursorSurfaceKinds_s kinds;                            // +0x20
  int32_t step;                                          // +0xDC vertices from one cell to the next
  uint8_t unknown_E0[4];                                 // +0xE0
  ml::mlVec pos;                                         // +0xE4
  int32_t vertexX;                                       // +0xF0 the vertex grabbed at
  int32_t vertexZ;                                       // +0xF4
  uint32_t changed;                                      // +0xF8
  Fn<cursorSurfaceMonitorChangedFunc> changedCallback;   // +0xFC
  Ptr<void> changedData;                                 // +0x100
};

static_assert(sizeof(cursorSurfaceKind_s) == 12 && sizeof(cursorSurfaceKinds_s) == 188 && offsetof(cursorSurfaceKinds_s, most) == 176);
static_assert(sizeof(cursorSurfaceCell_s) == 24 && offsetof(cursorSurfaceCell_s, outside) == 16);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorSurfaceMonitor_s) == 260 && offsetof(cursorSurfaceMonitor_s, kinds) == 32 && offsetof(cursorSurfaceMonitor_s, step) == 220);
static_assert(offsetof(cursorSurfaceMonitor_s, pos) == 228 && offsetof(cursorSurfaceMonitor_s, vertexX) == 240 && offsetof(cursorSurfaceMonitor_s, changed) == 248);
static_assert(offsetof(cursorSurfaceMonitor_s, changedCallback) == 252 && offsetof(cursorSurfaceMonitor_s, changedData) == 256);
#endif

}  // namespace detip::native::cursor
