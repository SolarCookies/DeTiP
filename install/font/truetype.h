#pragma once

// A TrueType font writer (the Apple and OpenType "glyf" flavour): what the installer's fontcachesbm converter writes the
// traced strike as (docs/native_fonts.md 6). It writes the ten tables every TrueType reader wants and nothing more:
// head, hhea, maxp, OS/2, hmtx, cmap (format 4: the font's characters are all in the basic plane), loca (long offsets),
// glyf (simple glyphs only, no instructions), name and post (version 3, no glyph names). Glyph 0 is .notdef, what a
// reader draws for a character the font lacks.
//
// The output is the same bytes for the same input (the dates are fixed), so the install's hashes stay stable.

#include <cstdint>
#include <string>
#include <vector>

#include "install/font/font_trace.h"

namespace detip::install::font {

struct TrueTypeGlyph {
  uint16_t character = 0;  // the UTF-16 code unit it draws; every glyph but .notdef has one, rising, none twice
  Outline outline;
  uint16_t advance = 0;    // in font units
};

struct TrueTypeFont {
  std::string family;      // "Pinata"
  std::string description; // name 10
  uint16_t unitsPerEm = 1000;
  int16_t ascender = 0;    // above the baseline, positive
  int16_t descender = 0;   // below it, negative
  int16_t lineGap = 0;
  TrueTypeGlyph notdef;    // its character is not read
  std::vector<TrueTypeGlyph> glyphs;  // without .notdef, by character
};

// The font file; empty, with *why, when the font cannot be written (too many glyphs, characters out of order).
std::vector<uint8_t> WriteTrueType(const TrueTypeFont& font, std::string* why);

}  // namespace detip::install::font
