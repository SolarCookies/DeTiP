#pragma once

// Matrix arithmetic the renderer's passes share, in the game's row vector order (D3DX: a point is a row multiplied on
// the left), worked in doubles where the precision matters (a clip space point taken back to the world).

#include "render/render_types.h"

namespace detip::native::render {

// a * b.
void MultiplyRows(const float a[4][4], const float b[4][4], double out[4][4]);

// The inverse of a 4x4 matrix by Gauss Jordan elimination with partial pivoting; false when it has none.
bool InvertRows(const double in[4][4], float out[4][4]);

// The view's camera space times its projection, inverted: the game's clip space back to the world. False when it has no
// inverse.
bool InverseViewProjection(const View& view, float out[4][4]);

}  // namespace detip::native::render
