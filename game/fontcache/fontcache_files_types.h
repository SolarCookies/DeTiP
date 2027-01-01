#pragma once

// fontcache, native: the font cache's two kinds of font file as native records (docs/native_install.md 10.3), filled by
// the fontcacheabc and fontcachesbm loaders (assets/loaders/fontcacheabc.cpp, fontcachesbm.cpp) from what the
// installer wrote (content/fontcacheabc/<name>.json; content/fontcachesbm/<name>.ttf). On the console MetaFontCollection
// read an ABC file into its FontInfo and CResourceLoader inflated each glyph out of the strike bitmap file on demand;
// natively the font cache library (fontcache_library.cpp) keeps the ABC records as they are and draws glyphs from the
// traced font (fontcache_face.cpp). The names are the beta PDB's where it has them (ABCInfo, FontInfo's members).

#include <cstdint>
#include <string>
#include <vector>

namespace detip::native::fontcache {

// ABCInfo: a character's glyph and metrics (8 bytes in the file, big endian): the offset of its glyph's stream in the
// strike bitmap file (0: the font lacks the character), an index byte and the signed A, B and C widths in pixels.
struct ABCInfo {
  uint32_t dwOffset = 0;
  uint8_t cIndex = 0;
  int8_t cA = 0;
  int8_t cB = 0;
  int8_t cC = 0;
};

// fontcacheAbcFile_s: an open ABC metrics file (aid_fontcacheabc_pinata_<language>): the head's five bytes, as FontInfo
// keeps the last three, and an ABCInfo for each of the 65535 characters from 1, `characters[ch - 1]`, as
// CFontCache::GetABCInfo looked a character up in the inflated records.
struct fontcacheAbcFile_s {
  uint8_t version = 0;           // 1
  uint8_t unknown01 = 0;         // a 1 nothing reads
  uint8_t cFontHeight = 0;       // the line height in pixels (FontInfo +8)
  uint8_t ucBitPerPixel = 0;     // FontInfo +9
  uint8_t ucXuiPointHeight = 0;  // the em size the metrics are scaled by (FontInfo +10)
  std::vector<ABCInfo> characters;

  static constexpr uint32_t kCharacters = 65535;
};

// A glyph of a strike as an install from before the fontcachesbm converter's version 2 kept it: its stream's offset in
// the strike file (an ABCInfo's dwOffset finds it), and where its cell is in the installed pages: the page (an element of
// the DDS's array), the cell's top left texel and the 4 bit channel of the B4G4R4A4 texels that holds it (0 b, 1 g,
// 2 r, 3 a: the bits 0, 4, 8 and 12 of a texel).
struct fontcacheSbmGlyph_s {
  uint32_t dwOffset = 0;
  uint32_t slice = 0;
  uint32_t x = 0;
  uint32_t y = 0;
  uint32_t channel = 0;
};

// fontcacheSbmFile_s: an installed strike (aid_fontcachesbm_pinata_<language>). Installed now as the font the installer
// traced from the strike bitmap file (content/fontcachesbm/<name>.ttf, docs/native_fonts.md): `font` holds its bytes,
// which the native font cache samples (fontcache_face.h). An install from before (content/fontcachesbm/<name>.json and
// its DDS pages) gives the strike instead, `font` empty: the size of a cell, the DDS that holds the glyphs' pixels and
// every glyph's place in it, in rising dwOffset, which the font cache draws glyphs from until the install is redone. On
// the console CResourceLoader inflated each glyph's cell out of the strike file into the cache texture.
struct fontcacheSbmFile_s {
  std::vector<uint8_t> font;
  uint32_t cellWidth = 0;
  uint32_t cellHeight = 0;
  std::string texture;
  std::vector<fontcacheSbmGlyph_s> glyphs;

  // The strike glyph whose stream starts at dwOffset, null when none does.
  const fontcacheSbmGlyph_s* Find(uint32_t dwOffset) const {
    size_t low = 0, high = glyphs.size();
    while (low < high) {
      const size_t mid = (low + high) / 2;
      if (glyphs[mid].dwOffset < dwOffset) {
        low = mid + 1;
      } else {
        high = mid;
      }
    }
    return low < glyphs.size() && glyphs[low].dwOffset == dwOffset ? &glyphs[low] : nullptr;
  }
};

// The meta font lists and pre cache lists (vincedata assets the font renderer opens by name, fontRendererInit), as the
// vincedata loader (assets/loaders/vincedata.cpp) gives them from content/vincedata/<name>.json
// (docs/native_install.md 10.4, Vincedata). On the console each was a file of Beta/vincedata/ read by path. The beta
// PDB's names are not known for these; the members are named after the file's own keys.

// One face of a meta font: its ABC metrics file and the scale written after it, and its strike bitmap file, each the
// installed font cache asset of that file (aid_fontcacheabc_pinata_<language>, aid_fontcachesbm_pinata_<language>).
struct fontcacheMetaFontFace_s {
  std::string abc;
  float abcScale = 1.0f;
  std::string bitmap;
};

// A meta font of a list: its id (the "[id]" line), its European and East Asian faces and its offset.
struct fontcacheMetaFont_s {
  uint8_t id = 0;
  fontcacheMetaFontFace_s euro;
  fontcacheMetaFontFace_s ea;
  int32_t offset = 0;
};

// fontcacheMetaFontList_s: a language's meta font list (aid_vincedata_pinata_fontcache_localisedini_<language>), what
// MetaFontCollection::Init registers.
struct fontcacheMetaFontList_s {
  std::vector<fontcacheMetaFont_s> fonts;
};

// fontcachePreCacheList_s: the characters a script's text needs put in the font cache at boot
// (aid_vincedata_pinata_precache_<script>), what appFontCachePreCache preloads. The file's byte order mark is not one
// of them.
struct fontcachePreCacheList_s {
  std::u16string characters;
};

}  // namespace detip::native::fontcache
