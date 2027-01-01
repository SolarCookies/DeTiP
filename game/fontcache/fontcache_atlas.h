#pragma once

// fontcache, native: the glyph atlas, the native font cache's texture (docs/native_fonts.md 6). The console's font
// cache kept every glyph it drew in one 1920 x 1920 texture at the strike's one size, in 48 x 48 cells, a glyph a
// 4 bit channel; natively a glyph is drawn from the traced font at the size it is shown (a whole number of screen pixels
// a line) into pages of one 8 bit channel, packed in shelves, the first time that size of it is asked for.
//
// Pages are stream textures (render/textures/stream_textures.h): a glyph's texels go up as a rectangle with the next
// frame. When every page is full, the one used longest ago is cleared and filled again. Each glyph keeps a gutter of
// empty texels round it as wide as its padding, so the glyph program's outline taps (a strike pixel away) never read a
// neighbour.
//
// Threads: the UI's (the game thread).

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "game/fontcache/fontcache_face.h"
#include "render/render_types.h"

namespace detip::native::fontcache {

// A glyph in a page: the page, its rectangle there (texels) and where that sits from the pen on the baseline (texels,
// y down), drawn at `pixels` texels a strike pixel.
struct AtlasGlyph {
  render::TextureId page;
  uint16_t x = 0, y = 0, width = 0, height = 0;
  int16_t left = 0, top = 0;
  float pixels = 1.0f;
};

class GlyphAtlas {
 public:
  static constexpr uint32_t kPageSize = 2048;
  static constexpr uint32_t kPages = 4;
  static constexpr uint32_t kSmallestLine = 4;    // pixels a line: smaller sizes are drawn this big and shrunk
  static constexpr uint32_t kLargestLine = 384;   // and larger ones this big and stretched

  // The size a text is drawn at: `pixels` screen pixels a strike pixel of a face `lineHeight` strike pixels a line, as
  // whole pixels a line within the limits.
  static uint32_t LineOf(float pixels, uint32_t lineHeight);

  // ch's glyph of the face drawn `line` pixels a line; null when it has no ink, or there is no renderer to hold it.
  const AtlasGlyph* Find(const Face& face, char16_t ch, uint32_t line);

 private:
  struct Shelf {
    uint32_t y = 0, height = 0, x = 0;
  };
  struct Page {
    render::TextureId texture;
    std::vector<Shelf> shelves;
    uint32_t top = 0;        // the first row no shelf has
    uint32_t generation = 0; // raised when the page is cleared
    uint64_t lastUse = 0;
  };
  struct Entry {
    AtlasGlyph glyph;
    uint32_t page = 0;
    uint32_t generation = 0;
    bool ink = false;
  };

  // A place for a rectangle of width by height texels; false when no page has one even after clearing one.
  bool Place(uint32_t width, uint32_t height, uint32_t* page, uint32_t* x, uint32_t* y);
  bool PlaceIn(Page& page, uint32_t width, uint32_t height, uint32_t* x, uint32_t* y);

  std::vector<Page> pages_;
  std::unordered_map<uint64_t, Entry> entries_;
  uint64_t clock_ = 0;
};

// The font cache's atlas, made on first use.
GlyphAtlas& fontcacheAtlas();

}  // namespace detip::native::fontcache
