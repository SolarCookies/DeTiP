#pragma once

// cursor_cookiecutter, native (stage 2): the structures of the cookie cutter, the area shape a cursor stamps (stage 1
// game/cursor/cursor_cookiecutter.cpp): the cutter the cursor's construct makes (4900 bytes on the guest), its two areas
// with their perimeter cached, the cookie cutter's parameters inside the cursor's (cursorParams_s.cookieCutter), its
// cells, and the records of the shape assets it reads.
//
// Stage 1 reaches these by offset only; the names are proposed from what the code does with each field. Every guest
// address is a Ptr, so in 32 bit pointer mode the layout is the retail one (checked at the end). The parameters, the
// cells and the asset records hold no pointers and are the same in both modes.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/native_ptr.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

// ---------------------------------------------------------------------------------------------------------------------
// The cutter (cursorInst_s.cookieCutter, made by the cursor's construct)
// ---------------------------------------------------------------------------------------------------------------------

// cursorCookieCutterArea_s: an area of the cutter (2440 bytes): its points, the same points turned by the cutter's yaw,
// the length round the area up to the end of each edge (perimeter[0] is the 0 before the first edge, perimeter[i + 1]
// the length at the end of edge i) and each edge's outward yaw.
struct cursorCookieCutterArea_s {
  cursorArea_s area;                                // +0x000
  cursorArea_s turned;                              // +0x3F8
  float perimeter[kCursorAreaMaxVertices + 1];      // +0x7F0
  float edgeYaws[kCursorAreaMaxVertices];           // +0x8BC
  uint8_t unknown_984[4];                           // +0x984
};

// The cutter's shapes (cursorCookieCutter_s.shape): none, then the circle, square and triangle of the shape aids.
inline constexpr uint32_t kCursorCookieCutterShapeNone = 0;

// cursorCookieCutter_s: its cursor, the shape it shows, the blend from the shape it had to the one it has (0.5 when the
// shape is set, counted down to 0 by the cookie cutter tick; the shape cannot change until it is 0), its yaw (the main
// camera's, when the tick is asked to turn it), the area of its shape and the area of the shape before, and a shape
// word the cursor's construct sets to -1 that nothing else reads.
struct cursorCookieCutter_s {
  Ptr<cursorInst_s> cursor;                         // +0x0000
  uint32_t shape;                                   // +0x0004 an index into the shape aids
  float blend;                                      // +0x0008
  float yaw;                                        // +0x000C
  cursorCookieCutterArea_s area;                    // +0x0010
  cursorCookieCutterArea_s previousArea;            // +0x0998
  int32_t constructShape;                           // +0x1320 -1 from the construct
};

// ---------------------------------------------------------------------------------------------------------------------
// The cookie cutter's parameters (cursorParams_s.cookieCutter, cursorCookieCutterParams_s in cursor_types.h)
// ---------------------------------------------------------------------------------------------------------------------

static_assert(sizeof(cursorCookieCutterParams_s) == 452);
static_assert(offsetof(cursorCookieCutterParams_s, cellCount) == 260 && offsetof(cursorCookieCutterParams_s, flightReach) == 288);
static_assert(offsetof(cursorCookieCutterParams_s, flyingTime) == 388 && offsetof(cursorCookieCutterParams_s, landingTime) == 440);

// The cookie cutter's parameters inside the cursor's.
inline cursorCookieCutterParams_s* CookieCutterParamsOf(cursorInst_s* cursor) {
  return &cursor->params.cookieCutter;
}

inline const cursorCookieCutterParams_s* CookieCutterParamsOf(const cursorInst_s* cursor) {
  return &cursor->params.cookieCutter;
}

// ---------------------------------------------------------------------------------------------------------------------
// The cells (cursorInst_s.cutterCells, the parameters' cell count of them)
// ---------------------------------------------------------------------------------------------------------------------

// A cell's kinds: none, rising out from where it started, flying to the goal, landing on it.
inline constexpr uint32_t kCursorCookieCutterCellNone = 0;
inline constexpr uint32_t kCursorCookieCutterCellRising = 1;
inline constexpr uint32_t kCursorCookieCutterCellFlying = 2;
inline constexpr uint32_t kCursorCookieCutterCellLanding = 3;

// cursorCookieCutterCell_s: a cell (56 bytes): its kind, where its phase started and where it is, its yaw, lift and
// reach while rising, and its phase's time (the whole and what is left).
struct cursorCookieCutterCell_s {
  uint32_t kind;          // +0x00
  ml::mlVec start;        // +0x04
  ml::mlVec pos;          // +0x10
  float yaw;              // +0x1C
  float lift;             // +0x20
  uint8_t unknown_24[4];  // +0x24
  float reach;            // +0x28
  float time;             // +0x2C
  float left;             // +0x30
  uint8_t unknown_34[4];  // +0x34
};

static_assert(sizeof(cursorCookieCutterCell_s) == 56 && offsetof(cursorCookieCutterCell_s, reach) == 40 && offsetof(cursorCookieCutterCell_s, left) == 48);

// ---------------------------------------------------------------------------------------------------------------------
// The shape assets (docs/native_install.md 10.4, Misc as native records)
// ---------------------------------------------------------------------------------------------------------------------

// The cell colours of the cookie cutter's shape asset (cursorInst_s.cutterShapeData, a player's cursor appearance,
// cursorAppearanceAsset_s): the words of one token for the first half of the cells, the next token's for the second.
inline constexpr uint32_t kCursorCookieCutterHalfColours = 11;

// A record of a cutter shape asset (the json's records[i]): its kind (1 is a vertex) and a vertex's x and z.
inline constexpr int32_t kCursorCookieCutterRecordEnd = 0;
inline constexpr int32_t kCursorCookieCutterRecordVertex = 1;

struct cursorCookieCutterShapeRecord_s {
  int32_t kind;
  float x;
  float z;
};

// cursorCookieCutterShape_s: a cutter shape asset (aid_misc_pinata_cursor_shape_*), the data assetManOpen gives for it:
// its records in order. On the console each record gave its size (the next followed it) and a record of kind 0 ended
// the asset; natively the end is not a record.
struct cursorCookieCutterShape_s {
  std::vector<cursorCookieCutterShapeRecord_s> records;
};

// ---------------------------------------------------------------------------------------------------------------------
// Checks against the retail layout (32 bit pointer mode)
// ---------------------------------------------------------------------------------------------------------------------

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorCookieCutterArea_s) == 2440 && offsetof(cursorCookieCutterArea_s, turned) == 1016);
static_assert(offsetof(cursorCookieCutterArea_s, perimeter) == 2032 && offsetof(cursorCookieCutterArea_s, edgeYaws) == 2236);
static_assert(sizeof(cursorCookieCutter_s) == 4900 && offsetof(cursorCookieCutter_s, blend) == 8 && offsetof(cursorCookieCutter_s, yaw) == 12);
static_assert(offsetof(cursorCookieCutter_s, area) == 16 && offsetof(cursorCookieCutter_s, previousArea) == 2456 && offsetof(cursorCookieCutter_s, constructShape) == 4896);
#endif

}  // namespace detip::native::cursor
