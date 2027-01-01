#pragma once

// cursor_area, native (stage 2): the area a cursor marks out with the spade (cursorArea_s, cursorAreaVertex_s), and
// the working records of its rasterizer (stage 1 game/cursor/cursor_camera.cpp, where the retail link order puts it):
// the bounds of an area, the edges it is built into and the edges active on a row. The area is here rather than in
// cursor_types.h because a garden feature's surface holds one too (game/garden/garden_feature_types.h), and the
// readers of garden features cannot take the cursor's whole set of structures.
//
// The area keeps the retail layout with every guest address a Ptr, so in 32 bit pointer mode its size and offsets are
// the guest's (checked in cursor_types.h). The beta PDB's cursorArea_s is only the points (as mlVec) and numVertices;
// retail added each point's yaw and spade and the fields after the count, so their names are proposed from what the
// code does. The rasterizer's records hold no pointer, so they are the same in both pointer modes; the edge lists are
// dsList2_s lists sized by them.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;

inline constexpr uint32_t kCursorAreaMaxVertices = 50;

// cursorAreaVertex_s: a point of the area (20 bytes): where it is, the yaw it was put down at and the spade avatar that
// shows it.
struct cursorAreaVertex_s {
  ml::mlVec pos;                     // +0x00
  float yaw;                         // +0x0C
  Ptr<avatar::avatarInst_s> spade;   // +0x10
};

// cursorArea_s: the points (up to 50), how many, whether they show as spades, its cursor and the spade avatar whose
// beams it draws.
struct cursorArea_s {
  cursorAreaVertex_s vertices[kCursorAreaMaxVertices];  // +0x000
  uint32_t count;                                       // +0x3E8
  int32_t showsSpades;                                  // +0x3EC
  Ptr<cursorInst_s> cursor;                             // +0x3F0
  Ptr<avatar::avatarInst_s> target;                     // +0x3F4 the spade whose beams follow the points
};

// The edge lists' sizes: a rasterized area holds up to 50 edges, of which up to 20 are active on a row (the lists grow
// past these by the same steps).
inline constexpr int32_t kCursorAreaEdgeListStep = 50;
inline constexpr int32_t kCursorAreaActiveListStep = 20;

// cursorAreaBounds_s: the box an area covers on the ground (16 bytes): its least x and z, then its most x and z.
struct cursorAreaBounds_s {
  float minX;  // +0x00
  float minZ;  // +0x04
  float maxX;  // +0x08
  float maxZ;  // +0x0C
};

// cursorAreaEdge_s: a side of the area that is not level in z (16 bytes, a block of the edge list): its near z, its
// far z, its x at the near z and its slope in x per unit of z.
struct cursorAreaEdge_s {
  float nearZ;  // +0x00
  float farZ;   // +0x04
  float x;      // +0x08
  float slope;  // +0x0C
};

// cursorAreaActiveEdge_s: an edge the scanline has reached (12 bytes, a block of the active list): the z it ends at,
// its x on the current row and its slope.
struct cursorAreaActiveEdge_s {
  float end;    // +0x00
  float x;      // +0x04
  float slope;  // +0x08
};

static_assert(sizeof(cursorAreaBounds_s) == 16 && sizeof(cursorAreaEdge_s) == 16 && sizeof(cursorAreaActiveEdge_s) == 12);

}  // namespace detip::native::cursor
