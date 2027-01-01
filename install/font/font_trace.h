#pragma once

// The glyph tracer (docs/native_fonts.md 6): a glyph of the font cache's strike, a grid of coverage samples, turned into
// TrueType outlines (closed contours of on curve and off curve points, quadratic curves between them). The installer's
// fontcachesbm converter traces every glyph of a strike this way and writes the outlines as a TrueType font
// (truetype.h).
//
// The steps, for one glyph:
//
// 1. The coverage (0 to 1, a sample at each pixel centre) is upsampled kUpsample times on each axis with a Catmull-Rom
//    cubic, a border of empty pixels around it, so the edge is found between the pixels as well as at them.
// 2. Marching squares finds the line where the upsampled coverage crosses one half (the edge the console drew), as
//    closed loops with points on the sample grid's edges (a saddle decided by the cell's mean).
// 3. Loops enclosing less than kSpeckArea are dropped; the others are simplified (Douglas-Peucker, kTolerance).
// 4. Each kept vertex becomes an off curve point of a quadratic B-spline (TrueType's implied on curve points at the
//    midpoints), except where the turn is sharp or the spline would cut the vertex by more than kCornerCut: those stay
//    on curve, as corners.
// 5. Each loop's nesting depth (how many other loops hold it) sets its direction: outer contours clockwise, holes
//    counter clockwise, as TrueType draws them with the nonzero rule.
//
// The points are in font units: a pixel of the strike is `unitsPerPixel` units, x from the glyph's origin (the pen),
// y up from the baseline.

#include <cstdint>
#include <vector>

namespace detip::install::font {

struct OutlinePoint {
  int16_t x = 0;
  int16_t y = 0;
  bool onCurve = false;
};

using Contour = std::vector<OutlinePoint>;

struct Outline {
  std::vector<Contour> contours;
};

// Where a glyph's grid sits in the font: the font x of the grid's left edge and the font y of its top edge, in pixels,
// and the units of a pixel. Grid pixel (column c, row r) covers x from left + c to left + c + 1 and y from top - r - 1
// to top - r, times unitsPerPixel.
struct GridPlacement {
  float left = 0.0f;
  float top = 0.0f;
  int32_t unitsPerPixel = 32;
};

// The outline of a glyph whose coverage is `coverage`, `width` by `height` samples row after row (row 0 the top), each
// 0 to `maximum`. Empty when nothing reaches one half.
Outline TraceGlyph(const uint8_t* coverage, uint32_t width, uint32_t height, uint32_t maximum, const GridPlacement& placement);

}  // namespace detip::install::font
