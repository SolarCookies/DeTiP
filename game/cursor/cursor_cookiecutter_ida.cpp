// cursor_cookiecutter_ida, native: the cursor's sprite pass (its draw pass 2): every cookie cutter cell that is
// rising, flying or landing drawn as a square 2.5D sprite of the outline texture at the cell's position, in the cell's
// colour. Retail 0x822C4AE8, never decompiled in stage 1 game/cursor/cursor_cookiecutter.cpp, so converted straight
// from the IDB.

#include "game/cursor/cursor_cookiecutter_ida.h"

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/cursor/cursor_cookiecutter_types.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::cursor {

namespace {

// A cell's side (+0x24, which the cookie cutter's tick sets) and colour (+0x34), the two words cursorCookieCutterCell_s
// leaves unnamed.
float CellSide(const cursorCookieCutterCell_s& cell) {
  float side;
  static_assert(sizeof(side) == sizeof(cell.unknown_24));
  std::memcpy(&side, cell.unknown_24, sizeof(side));
  return side;
}

uint32_t CellColour(const cursorCookieCutterCell_s& cell) {
  uint32_t colour;
  static_assert(sizeof(colour) == sizeof(cell.unknown_34));
  std::memcpy(&colour, cell.unknown_34, sizeof(colour));
  return colour;
}

}  // namespace

// cursor_meDrawSprites(cursor): nothing without cells; else the 2.5D state begun (alpha blending, flat), each cell of
// kind 1 to 3 drawn (the parameters' cell count of them) and the sprite state ended.
void cursor_meDrawSprites(cursorInst_s* cursor) {
  if (cursor->cutterCells == nullptr) {
    return;
  }
  draw::draw25dBegin(0, 0, 0, 0, 0, 0, 0);
  for (int32_t i = 0; i < CookieCutterParamsOf(cursor)->cellCount; ++i) {
    const cursorCookieCutterCell_s& cell = static_cast<const cursorCookieCutterCell_s*>(cursor->cutterCells.get())[i];
    const int32_t kind = static_cast<int32_t>(cell.kind);
    if (kind > 0 && kind <= static_cast<int32_t>(kCursorCookieCutterCellLanding)) {
      const float side = CellSide(cell);
      const ml::mlVec2 size = {side, side};
      draw::draw25dDrawSprite(static_cast<db::dbTexture_s*>(cursor->cutterOutlineData.get()), &cell.pos, &size, CellColour(cell), 0, 0.0f);
    }
  }
  draw::drawCommonEndSprites();
}
DETIP_NATIVE(sub_822C4AE8, cursor_meDrawSprites);

}  // namespace detip::native::cursor
