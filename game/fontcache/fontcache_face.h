#pragma once

// fontcache, native: a face, one of the font cache's fonts as the install keeps it (docs/native_fonts.md): its ABC
// metrics file (fontcacheabc, the widths XUI lays text out with, as the console read them) and the TrueType font the
// installer traced from its strike bitmap file (fontcachesbm), which stb_truetype draws glyphs from at any size.
//
// A face of an install made before the fontcachesbm converter's version 2 draws from the strike's cells instead (the
// installed DDS pages, each glyph's 48 x 48 cell of 4 bit coverage scaled to the size asked for), until the install
// is redone.
//
// The strike's geometry is the font's: a strike pixel is the font's line (ascender minus descender plus line gap) over
// the ABC head's cFontHeight, and the top of the line is the ascender above the baseline. So a glyph drawn at `pixels`
// screen pixels a strike pixel lands where the strike's cell would have, at any size, and a font a modder puts in its
// place is fitted to the game's line the same way.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "game/fontcache/fontcache_files_types.h"

namespace detip::native::render {
class DdsImage;
}

namespace detip::native::fontcache {

// A glyph drawn for the screen: its coverage, a byte a texel (0 none, 255 all) row after row, and where it sits: its
// top left texel from the pen on the baseline, in texels (y down).
struct GlyphBitmap {
  int32_t width = 0;
  int32_t height = 0;
  int32_t left = 0;
  int32_t top = 0;
  std::vector<uint8_t> coverage;
};

class Face {
 public:
  ~Face();
  Face(const Face&) = delete;
  Face& operator=(const Face&) = delete;

  // The face of an ABC metrics asset and a strike asset, both installed (aid_fontcacheabc_pinata_english,
  // aid_fontcachesbm_pinata_english); opened once by the pair and kept for the program's life. Null, warned once, when
  // either is not installed or the font is not one stb_truetype reads.
  static const Face* Open(std::string_view abcAsset, std::string_view fontAsset);

  // A small number of its own, from 0 in the order faces were opened.
  uint32_t id() const { return id_; }
  const std::string& fontAsset() const { return fontAsset_; }
  const fontcacheAbcFile_s& abc() const { return *abc_; }
  // The ABC record of ch (characters[ch - 1]); null for 0 and past the last.
  const ABCInfo* Character(char16_t ch) const;
  // The line's height in strike pixels (the ABC head's cFontHeight) and the baseline's depth below its top.
  uint32_t lineHeight() const { return abc_->cFontHeight; }
  float baseline() const { return baseline_; }

  // ch's glyph drawn at `pixels` texels a strike pixel, with `pad` empty texels round it and its width rounded up to a
  // multiple of four. A character the font lacks is drawn as its .notdef (the strike's box). False when there is no ink
  // (a space).
  bool Draw(char16_t ch, float pixels, int32_t pad, GlyphBitmap* out) const;

 private:
  struct Font;
  Face() = default;

  bool DrawFromFont(char16_t ch, float pixels, int32_t pad, GlyphBitmap* out) const;
  bool DrawFromStrike(char16_t ch, float pixels, int32_t pad, GlyphBitmap* out) const;

  uint32_t id_ = 0;
  std::string fontAsset_;
  const fontcacheAbcFile_s* abc_ = nullptr;
  const fontcacheSbmFile_s* sbm_ = nullptr;
  std::unique_ptr<Font> font_;             // the traced font; null for a strike
  std::unique_ptr<render::DdsImage> pages_; // the strike's pages; null for a font
  float unitsPerPixel_ = 1.0f;  // font units a strike pixel
  float baseline_ = 0.0f;
};

}  // namespace detip::native::fontcache
