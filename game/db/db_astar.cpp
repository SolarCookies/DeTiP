// db_astar, native: path finding data of a model: its node grid's bounds.

#include "game/db/db.h"

#include <algorithm>
#include <climits>
#include <cstdlib>

#include "core/native.h"
#include "game/db/db_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::db {

namespace {

// divw with the traps the compiler put after each division by the cell size (twllei on a zero divisor, then tw on
// INT_MIN / -1): either stops the program, as the guest's trap does.
int32_t DivideWord(int32_t dividend, int32_t divisor) {
  if (divisor == 0 || (dividend == INT_MIN && divisor == -1)) {
    std::abort();
  }
  return dividend / divisor;
}

// A bound snapped down (floor) or up (ceil) to a multiple of the cell size, from its value truncated to a whole number.
float SnapToCell(float value, int32_t cell, bool up) {
  int32_t whole = fpu::ConvertToInt32TowardZero(value);
  const int32_t remainder = static_cast<int32_t>(static_cast<uint32_t>(whole) - static_cast<uint32_t>(DivideWord(whole, cell)) * static_cast<uint32_t>(cell));
  if (remainder > 0) {
    whole = static_cast<int32_t>(static_cast<uint32_t>(whole) - static_cast<uint32_t>(remainder) + (up ? static_cast<uint32_t>(cell) : 0u));
  } else if (remainder < 0) {
    whole = static_cast<int32_t>(static_cast<uint32_t>(whole) - static_cast<uint32_t>(remainder) - (up ? 0u : static_cast<uint32_t>(cell)));
  }
  return static_cast<float>(whole);
}

}  // namespace

// j_nullsub_2(): a branch to an empty function, so nothing at all (proposed: the relocate callback of an asset type
// that needs none).
void j_nullsub_2() {}
DETIP_NATIVE(sub_821FA108, j_nullsub_2);

// dbAStarGetMinMax(astar, min, max): the box around every node of the grid (all zero for an empty grid), grown by half
// a cell on every side. The original unrolls the node loop by four; the bounds come out the same node by node.
void dbAStarGetMinMax(const dbAStar_s* astar, mlVec* min, mlVec* max) {
  const int32_t count = static_cast<int32_t>(static_cast<uint32_t>(astar->width) * static_cast<uint32_t>(astar->height));
  if (count == 0) {
    *min = {};
    *max = {};
  } else {
    const dbAStarNode_s* nodes = astar->nodes;
    *min = nodes[0].position;
    *max = nodes[0].position;
    for (uint32_t index = 1; index < static_cast<uint32_t>(count); ++index) {
      *min = Min(*min, nodes[index].position);
      *max = Max(*max, nodes[index].position);
    }
  }
  const float pad = static_cast<float>(astar->cell) * 0.5f;
  const mlVec edge{pad, pad, pad};
  *min -= edge;
  *max += edge;
}
DETIP_NATIVE(sub_821FA110, dbAStarGetMinMax);

// dbAStarGetMinMaxXZ(astar, minX, minZ, maxX, maxZ): the grid's box on the ground, snapped outward to whole cells: the
// minimum down and the maximum up to a multiple of the cell size.
void dbAStarGetMinMaxXZ(const dbAStar_s* astar, float* minX, float* minZ, float* maxX, float* maxZ) {
  mlVec min;
  mlVec max;
  dbAStarGetMinMax(astar, &min, &max);
  const int32_t cell = astar->cell;
  *minX = SnapToCell(min.x, cell, false);
  *maxX = SnapToCell(max.x, cell, true);
  *minZ = SnapToCell(min.z, cell, false);
  *maxZ = SnapToCell(max.z, cell, true);
}
DETIP_NATIVE(sub_821FA3E8, dbAStarGetMinMaxXZ);

}  // namespace detip::native::db
