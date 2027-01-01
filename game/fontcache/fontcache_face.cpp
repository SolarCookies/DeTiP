// fontcache, native: the font cache's faces (fontcache_face.h), drawn with stb_truetype (imgui's copy, imstb_truetype.h,
// compiled here with its functions static to this file).

#include "game/fontcache/fontcache_face.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <utility>

#include "assets/assets.h"
#include "game/asset/asset_pending.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"
#include "render/textures/dds_image.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "imstb_truetype.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace detip::native::fontcache {

struct Face::Font {
  stbtt_fontinfo info{};
};

namespace {

constexpr int32_t kRowAlignment = 4;  // texels: a glyph's rows are a multiple of this wide
constexpr float kStrikeCoverage = 15.0f;  // a strike's 4 bit coverage at full

struct Faces {
  std::mutex mutex;
  std::map<std::pair<std::string, std::string>, std::unique_ptr<Face>, std::less<>> opened;
  uint32_t next = 0;
};

Faces& AllFaces() {
  static Faces faces;
  return faces;
}

}  // namespace

Face::~Face() = default;

const Face* Face::Open(std::string_view abcAsset, std::string_view fontAsset) {
  Faces& faces = AllFaces();
  std::lock_guard lock(faces.mutex);
  const std::pair<std::string, std::string> key{std::string(abcAsset), std::string(fontAsset)};
  if (const auto found = faces.opened.find(key); found != faces.opened.end()) {
    return found->second.get();
  }
  // Remembered even when it fails, so the warning is given once.
  std::unique_ptr<Face>& slot = faces.opened[key];
  const auto* abc = static_cast<const fontcacheAbcFile_s*>(assets::AssetGetData(assets::OpenNamed(abcAsset)));
  const auto* sbm = static_cast<const fontcacheSbmFile_s*>(assets::AssetGetData(assets::OpenNamed(fontAsset)));
  if (abc == nullptr || sbm == nullptr || abc->cFontHeight == 0) {
    platform::LogWarn("fontcache: the font {} ({}) is not installed; its text is not drawn", fontAsset, abcAsset);
    return nullptr;
  }
  std::unique_ptr<Face> face(new Face());
  if (!sbm->font.empty()) {
    face->font_ = std::make_unique<Font>();
    const unsigned char* data = sbm->font.data();
    const int offset = stbtt_GetFontOffsetForIndex(data, 0);
    if (offset < 0 || stbtt_InitFont(&face->font_->info, data, offset) == 0) {
      platform::LogWarn("fontcache: {} is not a font stb_truetype reads; its text is not drawn", fontAsset);
      return nullptr;
    }
    int ascent = 0, descent = 0, gap = 0;
    stbtt_GetFontVMetrics(&face->font_->info, &ascent, &descent, &gap);
    const int line = ascent - descent + gap;
    if (line <= 0) {
      platform::LogWarn("fontcache: {} has no line height; its text is not drawn", fontAsset);
      return nullptr;
    }
    face->unitsPerPixel_ = static_cast<float>(line) / static_cast<float>(abc->cFontHeight);
    face->baseline_ = static_cast<float>(ascent) / face->unitsPerPixel_;
  } else {
    // A strike from an install before the traced fonts: its pages, its baseline the ABC head's point height down.
    std::string error;
    std::optional<render::DdsImage> pages = render::DdsImage::Read(platform::ContentRoot() / sbm->texture, &error);
    if (!pages || pages->format() != render::rhi::Format::kBGRA4) {
      platform::LogWarn("fontcache: the strike pages {} cannot be read ({}); its text is not drawn", sbm->texture, error.empty() ? "not B4G4R4A4" : error);
      return nullptr;
    }
    platform::LogWarn("fontcache: {} is a strike from an install before the traced fonts; install with --redo fontcachesbm to draw from its font", fontAsset);
    face->pages_ = std::make_unique<render::DdsImage>(std::move(*pages));
    face->baseline_ = static_cast<float>(abc->ucXuiPointHeight);
  }
  face->id_ = faces.next++;
  face->fontAsset_ = std::string(fontAsset);
  face->abc_ = abc;
  face->sbm_ = sbm;
  slot = std::move(face);
  return slot.get();
}

const ABCInfo* Face::Character(char16_t ch) const {
  if (ch == 0 || static_cast<uint32_t>(ch) > abc_->characters.size()) {
    return nullptr;
  }
  return &abc_->characters[static_cast<uint32_t>(ch) - 1];
}

bool Face::Draw(char16_t ch, float pixels, int32_t pad, GlyphBitmap* out) const {
  return font_ != nullptr ? DrawFromFont(ch, pixels, pad, out) : DrawFromStrike(ch, pixels, pad, out);
}

bool Face::DrawFromFont(char16_t ch, float pixels, int32_t pad, GlyphBitmap* out) const {
  const stbtt_fontinfo& info = font_->info;
  const int glyph = stbtt_FindGlyphIndex(&info, ch);
  const float scale = pixels / unitsPerPixel_;
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  stbtt_GetGlyphBitmapBox(&info, glyph, scale, scale, &x0, &y0, &x1, &y1);
  if (x1 <= x0 || y1 <= y0) {
    return false;
  }
  const int32_t inkWidth = x1 - x0, inkHeight = y1 - y0;
  out->width = (inkWidth + 2 * pad + kRowAlignment - 1) / kRowAlignment * kRowAlignment;
  out->height = inkHeight + 2 * pad;
  out->left = x0 - pad;
  out->top = y0 - pad;
  out->coverage.assign(static_cast<size_t>(out->width) * static_cast<size_t>(out->height), 0);
  stbtt_MakeGlyphBitmap(&info, out->coverage.data() + static_cast<size_t>(pad) * static_cast<size_t>(out->width) + static_cast<size_t>(pad), inkWidth, inkHeight, out->width, scale, scale, glyph);
  return true;
}

// The strike's cell of ch (the console's glyph for its dwOffset, the box at 0 for a character without one), its coverage
// sampled bilinearly between the texel centres at the size asked for. The cell's column 0 is the character's A width
// right of the pen, its row 0 the top of the line.
bool Face::DrawFromStrike(char16_t ch, float pixels, int32_t pad, GlyphBitmap* out) const {
  const ABCInfo* info = Character(ch);
  const fontcacheSbmGlyph_s* glyph = info != nullptr ? sbm_->Find(info->dwOffset) : nullptr;
  const int32_t cellWidth = static_cast<int32_t>(sbm_->cellWidth), cellHeight = static_cast<int32_t>(sbm_->cellHeight);
  if (glyph == nullptr || glyph->slice >= pages_->elements() || glyph->x + sbm_->cellWidth > pages_->width() || glyph->y + sbm_->cellHeight > pages_->height()) {
    return false;
  }
  const std::span<const uint8_t> page = pages_->Level(glyph->slice, 0, 0);
  const uint32_t rowBytes = pages_->RowBytes(0);
  const uint32_t shift = glyph->channel * 4;
  const auto texel = [&](int32_t x, int32_t y) -> float {
    if (x < 0 || y < 0 || x >= cellWidth || y >= cellHeight) return 0.0f;
    const uint8_t* at = page.data() + size_t(glyph->y + uint32_t(y)) * rowBytes + (size_t(glyph->x) + size_t(x)) * 2;
    return static_cast<float>((uint32_t(at[0] | at[1] << 8) >> shift) & 0xF) / kStrikeCoverage;
  };
  const float cellLeft = static_cast<float>(info->cA), cellTop = -baseline_;
  out->left = static_cast<int32_t>(std::floor(cellLeft * pixels)) - pad;
  out->top = static_cast<int32_t>(std::floor(cellTop * pixels)) - pad;
  const int32_t inkWidth = static_cast<int32_t>(std::ceil(static_cast<float>(cellWidth) * pixels)) + 1;
  const int32_t inkHeight = static_cast<int32_t>(std::ceil(static_cast<float>(cellHeight) * pixels)) + 1;
  out->width = (inkWidth + 2 * pad + kRowAlignment - 1) / kRowAlignment * kRowAlignment;
  out->height = inkHeight + 2 * pad;
  out->coverage.assign(static_cast<size_t>(out->width) * static_cast<size_t>(out->height), 0);
  bool ink = false;
  for (int32_t oy = 0; oy < out->height; ++oy) {
    const float sy = (static_cast<float>(out->top + oy) + 0.5f) / pixels - cellTop - 0.5f;
    const int32_t y0 = static_cast<int32_t>(std::floor(sy));
    const float fy = sy - static_cast<float>(y0);
    for (int32_t ox = 0; ox < out->width; ++ox) {
      const float sx = (static_cast<float>(out->left + ox) + 0.5f) / pixels - cellLeft - 0.5f;
      const int32_t x0 = static_cast<int32_t>(std::floor(sx));
      const float fx = sx - static_cast<float>(x0);
      const float top = texel(x0, y0) * (1.0f - fx) + texel(x0 + 1, y0) * fx;
      const float bottom = texel(x0, y0 + 1) * (1.0f - fx) + texel(x0 + 1, y0 + 1) * fx;
      const float value = top * (1.0f - fy) + bottom * fy;
      const uint8_t coverage = static_cast<uint8_t>(std::clamp(value * 255.0f + 0.5f, 0.0f, 255.0f));
      out->coverage[static_cast<size_t>(oy) * static_cast<size_t>(out->width) + static_cast<size_t>(ox)] = coverage;
      ink = ink || coverage != 0;
    }
  }
  return ink;
}

}  // namespace detip::native::fontcache
