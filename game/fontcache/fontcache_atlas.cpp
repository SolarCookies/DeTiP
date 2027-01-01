// fontcache, native: the glyph atlas (fontcache_atlas.h).

#include "game/fontcache/fontcache_atlas.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "game/render/render_device.h"
#include "platform/platform_log.h"
#include "render/renderer.h"

namespace detip::native::fontcache {

namespace {

constexpr uint32_t kShelfStep = 4;      // shelf heights are a multiple of this
constexpr uint32_t kShelfSlack = 8;     // a glyph goes on a shelf at most this much taller than it needs

// The texels of padding round a glyph drawn `pixels` texels a strike pixel: the outline's reach (a strike pixel) and
// the filter's texel.
int32_t PadOf(float pixels) {
  return static_cast<int32_t>(std::ceil(pixels)) + 2;
}

uint64_t KeyOf(const Face& face, char16_t ch, uint32_t line) {
  return static_cast<uint64_t>(face.id()) << 32 | static_cast<uint64_t>(line) << 16 | ch;
}

}  // namespace

uint32_t GlyphAtlas::LineOf(float pixels, uint32_t lineHeight) {
  const float line = std::round(pixels * static_cast<float>(lineHeight));
  return static_cast<uint32_t>(std::clamp(line, static_cast<float>(kSmallestLine), static_cast<float>(kLargestLine)));
}

const AtlasGlyph* GlyphAtlas::Find(const Face& face, char16_t ch, uint32_t line) {
  const uint64_t key = KeyOf(face, ch, line);
  ++clock_;
  if (auto found = entries_.find(key); found != entries_.end()) {
    Entry& entry = found->second;
    if (!entry.ink) {
      return nullptr;
    }
    if (entry.page < pages_.size() && pages_[entry.page].generation == entry.generation) {
      pages_[entry.page].lastUse = clock_;
      return &entry.glyph;
    }
    entries_.erase(found);  // its page was cleared: drawn again
  }
  render::Renderer* renderer = render::renderDeviceRenderer();
  if (renderer == nullptr) {
    return nullptr;
  }
  const float pixels = static_cast<float>(line) / static_cast<float>(face.lineHeight());
  const int32_t pad = PadOf(pixels);
  GlyphBitmap bitmap;
  Entry entry;
  if (!face.Draw(ch, pixels, pad, &bitmap)) {
    entries_.emplace(key, entry);
    return nullptr;
  }
  uint32_t page = 0, x = 0, y = 0;
  if (!Place(static_cast<uint32_t>(bitmap.width + pad), static_cast<uint32_t>(bitmap.height + pad), &page, &x, &y)) {
    return nullptr;
  }
  Page& at = pages_[page];
  if (!at.texture) {
    at.texture = renderer->CreateStreamTexture(kPageSize, kPageSize);
    if (!at.texture) {
      return nullptr;
    }
  }
  renderer->UpdateStreamTextureRegion(at.texture, x, y, static_cast<uint32_t>(bitmap.width), static_cast<uint32_t>(bitmap.height), std::move(bitmap.coverage));
  at.lastUse = clock_;
  entry.ink = true;
  entry.page = page;
  entry.generation = at.generation;
  entry.glyph = {at.texture, static_cast<uint16_t>(x), static_cast<uint16_t>(y), static_cast<uint16_t>(bitmap.width), static_cast<uint16_t>(bitmap.height), static_cast<int16_t>(bitmap.left), static_cast<int16_t>(bitmap.top), pixels};
  return &entries_.insert_or_assign(key, entry).first->second.glyph;
}

bool GlyphAtlas::PlaceIn(Page& page, uint32_t width, uint32_t height, uint32_t* x, uint32_t* y) {
  if (width > kPageSize || height > kPageSize) {
    return false;
  }
  for (Shelf& shelf : page.shelves) {
    if (shelf.height >= height && shelf.height <= height + kShelfSlack && shelf.x + width <= kPageSize) {
      *x = shelf.x;
      *y = shelf.y;
      shelf.x += width;
      return true;
    }
  }
  const uint32_t shelfHeight = (height + kShelfStep - 1) / kShelfStep * kShelfStep;
  if (page.top + shelfHeight > kPageSize) {
    return false;
  }
  page.shelves.push_back({page.top, shelfHeight, width});
  *x = 0;
  *y = page.top;
  page.top += shelfHeight;
  return true;
}

bool GlyphAtlas::Place(uint32_t width, uint32_t height, uint32_t* page, uint32_t* x, uint32_t* y) {
  for (uint32_t k = 0; k < pages_.size(); ++k) {
    if (PlaceIn(pages_[k], width, height, x, y)) {
      *page = k;
      return true;
    }
  }
  if (pages_.size() < kPages) {
    pages_.emplace_back();
    *page = static_cast<uint32_t>(pages_.size() - 1);
    return PlaceIn(pages_.back(), width, height, x, y);
  }
  // Every page is full: the one used longest ago is cleared (its texels zeroed with the next frame, its glyphs drawn
  // again when next asked for).
  const auto oldest = std::min_element(pages_.begin(), pages_.end(), [](const Page& a, const Page& b) { return a.lastUse < b.lastUse; });
  Page& cleared = *oldest;
  cleared.shelves.clear();
  cleared.top = 0;
  ++cleared.generation;
  if (render::Renderer* renderer = render::renderDeviceRenderer(); renderer != nullptr && cleared.texture) {
    renderer->UpdateStreamTexture(cleared.texture, std::vector<uint8_t>(size_t{kPageSize} * kPageSize, 0));
  }
  platform::LogInfo("fontcache: the glyph pages are full; page {} cleared", oldest - pages_.begin());
  *page = static_cast<uint32_t>(oldest - pages_.begin());
  return PlaceIn(cleared, width, height, x, y);
}

GlyphAtlas& fontcacheAtlas() {
  static GlyphAtlas atlas;
  return atlas;
}

}  // namespace detip::native::fontcache
