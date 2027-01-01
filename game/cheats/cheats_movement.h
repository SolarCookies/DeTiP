#pragma once

// cheats, native only: the movement cheats' calls from the game's own functions (cheats_movement.cpp,
// docs/native_cheats.md).

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;
struct cursorSurfaceMonitor_s;

}  // namespace detip::native::cursor

namespace detip::native::cheats {

// No Clip, from cursorInstGetGardenLimit: the default cursor's limit (the garden's cursor limit half width), widened to
// the map's while on and the cursor holds nothing.
float cheatsCursorGardenLimit(cursor::cursorInst_s* cursor, float limit);

// No Clip, from cursorInstClampToGarden once the position and destination are clamped: both kept inside the map's box
// and, off the plot, where the map has a floor.
void cheatsCursorKeepOnMap(cursor::cursorInst_s* cursor);

// No Clip, from cursorSurfaceMonitorGetHeightAtPos outside its grab grid: the ground height at pos, the map's floor
// rather than the plot's nearest edge while on and pos is off the plot.
float cheatsCursorGroundHeight(const cursor::cursorSurfaceMonitor_s* monitor, const ml::mlVec* pos, float height);

// Walk Through Walls, from pinataobjAffectAStar: true when a fence asking to affect the A* again (put down, a gate
// closed, a search's ignore list ending) is to stay off it.
bool cheatsFenceStaysOffAStar(const avatar::avatarInst_s* avatar, uint32_t affect);

// Walk Through Walls, from the fence's mePostSerialise: a fence loaded, its panels set without the A*.
void cheatsFenceLoaded(const avatar::avatarInst_s* fence);

// Walk Through Walls, from _avatarDeflectTest: true when the avatar whose volumes are tested is a fence a walker goes
// through.
bool cheatsFenceLetsThrough(const avatar::avatarInst_s* avatar);

}  // namespace detip::native::cheats
