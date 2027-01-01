#pragma once

// cursor cookie cutter (from the IDB), native (stage 2): the cursor's sprite pass, its cookie cutter cells drawn as 2.5D
// sprites (retail 0x822C4AE8, never decompiled in stage 1 game/cursor/cursor_cookiecutter.cpp, converted straight from
// the IDB), and the 2.5D draw calls it makes, which are not native yet.

#include <cstdint>

#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::db {

struct dbTexture_s;  // a texture asset (game/db)

}  // namespace detip::native::db

namespace detip::native::cursor {

void cursor_meDrawSprites(cursorInst_s* cursor);

}  // namespace detip::native::cursor

// ---------------------------------------------------------------------------------------------------------------------
// Pending: the 2.5D draw calls (stage 1 game/draw), not native yet. Each takes the render device first on the guest;
// the draw module reads its own device, so it is left out here.
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::draw {

// draw25dBegin(blend, is3d, mask, revSubtract, alphaToMask, a, wide) (sub_82200EC0, native in draw_2d.cpp): the 2.5D
// sprite state set (blend 0 alpha, 1 add, 2 reverse subtract).
void draw25dBegin(uint32_t blend, uint32_t is3d, uint32_t mask, uint32_t revSubtract, uint32_t alphaToMask, uint32_t a, uint32_t wide);

// draw25dDrawSprite(texture, pos, size, colour, frame, rotation) (sub_822016A8): a billboard sprite of the texture's
// frame in the colour, facing the camera. Stage 1's two unused words (the device and r7) are left out.
void draw25dDrawSprite(db::dbTexture_s* texture, const ml::mlVec* pos, const ml::mlVec2* size, uint32_t colour, uint32_t frame, float rotation);

// drawCommonEndSprites() (sub_822019B8): the blend state set back after sprites.
void drawCommonEndSprites();

}  // namespace detip::native::draw
