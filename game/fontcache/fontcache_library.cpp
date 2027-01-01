// fontcache, native: the font cache library (fontcache_library.h).

#include "game/fontcache/fontcache_library.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <memory>
#include <vector>

#include "core/native.h"
#include "game/fontcache/fontcache.h"
#include "game/fontcache/fontcache_files_types.h"

namespace detip::native::fontcache {

namespace {

constexpr uint32_t kCacheLimit = 2048;     // CreateInstance's largest cache, either way
constexpr uint32_t kFontInfoLimit = 256;   // RegisterFont's ids are bytes
constexpr uint32_t kMetaFontLimit = 255;   // Init passes over a larger id
constexpr char16_t kEaFirst = 0x3000;      // IsEaChar: the East Asian characters start here
constexpr const char* kDefaultAbc = "aid_fontcacheabc_pinata_english";
constexpr const char* kDefaultFont = "aid_fontcachesbm_pinata_english";

// The collection's two maps and its next font info id.
struct Collection {
  std::map<uint8_t, CMetaFont> metaFonts;
  std::vector<std::unique_ptr<FontInfo>> fontInfos;  // by id
};

Collection& TheCollection() {
  static Collection collection;
  return collection;
}

// MetaFontCollection::RegisterFont (sub_82AD2048, inlined here): the font info of a face, registered the first time its
// strike is named; its id. On the console a face whose ABC file could not be read left its meta font's id at 0;
// natively one whose ABC records or font are not installed does the same.
uint8_t RegisterFont(const fontcacheMetaFontFace_s& face) {
  Collection& collection = TheCollection();
  for (size_t id = 0; id < collection.fontInfos.size(); ++id) {
    if (collection.fontInfos[id]->fileName == face.bitmap) {
      return static_cast<uint8_t>(id);
    }
  }
  const Face* opened = Face::Open(face.abc, face.bitmap);
  if (opened == nullptr) {
    return 0;
  }
  if (collection.fontInfos.size() >= kFontInfoLimit) {
    return static_cast<uint8_t>(collection.fontInfos.size() - 1);
  }
  auto info = std::make_unique<FontInfo>();
  info->abc = &opened->abc();
  info->fileName = face.bitmap;
  info->height = opened->abc().cFontHeight;
  info->bitsPerPixel = opened->abc().ucBitPerPixel;
  info->pointHeight = opened->abc().ucXuiPointHeight;
  info->face = opened;
  collection.fontInfos.push_back(std::move(info));
  return static_cast<uint8_t>(collection.fontInfos.size() - 1);
}

// A glyph key as the cache's map orders it: the character, then the font id.
uint32_t KeyOf(const GlyphKey& key) {
  return static_cast<uint32_t>(key.ch) << 8 | key.fontId;
}

}  // namespace

// CFontCache: the cache's glyphs by key, and those put in since the last UpdateCache.
struct CFontCache {
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t glyphWidth = 0;
  uint32_t glyphHeight = 0;
  std::map<uint32_t, CachedChar> glyphs;
  std::vector<uint32_t> pending;
};

void MetaFontCollection__Init(const fontcacheMetaFontList_s* list) {
  if (list == nullptr) {
    return;
  }
  for (const fontcacheMetaFont_s& entry : list->fonts) {
    if (entry.id > kMetaFontLimit) {
      continue;
    }
    CMetaFont metaFont;
    metaFont.id = entry.id;
    metaFont.fontInfo = RegisterFont(entry.euro);
    metaFont.scale = entry.euro.abcScale;
    metaFont.eaFontInfo = RegisterFont(entry.ea);
    metaFont.eaScale = entry.ea.abcScale;
    metaFont.offset = static_cast<uint8_t>(entry.offset);
    TheCollection().metaFonts.emplace(entry.id, metaFont);
  }
}
DETIP_NATIVE(sub_82AD2360, MetaFontCollection__Init);

CMetaFont* MetaFontCollection__GetMetaFont(uint32_t index) {
  auto& metaFonts = TheCollection().metaFonts;
  const auto found = metaFonts.find(static_cast<uint8_t>(index));
  return found != metaFonts.end() ? &found->second : nullptr;
}
DETIP_NATIVE(sub_82AD0E00, MetaFontCollection__GetMetaFont);

FontInfo* MetaFontCollection__GetFontInfo(uint32_t index) {
  auto& infos = TheCollection().fontInfos;
  const uint32_t id = index & 0xFFu;
  return id < infos.size() ? infos[id].get() : nullptr;
}
DETIP_NATIVE(sub_82AD0D50, MetaFontCollection__GetFontInfo);

double CMetaFont__GetHeight(CMetaFont* metaFont) {
  const FontInfo* ea = MetaFontCollection__GetFontInfo(metaFont->eaFontInfo);
  const FontInfo* euro = MetaFontCollection__GetFontInfo(metaFont->fontInfo);
  if (ea == nullptr || euro == nullptr) {
    return 0.0;
  }
  const float eaHeight = static_cast<float>(ea->height) * metaFont->eaScale;
  const float euroHeight = static_cast<float>(euro->height) * metaFont->scale;
  return std::max(eaHeight, euroHeight);
}
DETIP_NATIVE(sub_82AD0FA0, CMetaFont__GetHeight);

int32_t CMetaFont__IsEaChar([[maybe_unused]] CMetaFont* metaFont, uint32_t ch) {
  return (ch & 0xFFFFu) >= kEaFirst ? 1 : 0;
}
DETIP_NATIVE(sub_82AD0668, CMetaFont__IsEaChar);

uint32_t CMetaFont__GetFontID(CMetaFont* metaFont, uint32_t ch) {
  return (ch & 0xFFFFu) >= kEaFirst ? metaFont->eaFontInfo : metaFont->fontInfo;
}
DETIP_NATIVE(sub_82AD0748, CMetaFont__GetFontID);

CFontCache* CFontCache__CreateInstance(uint32_t width, uint32_t height, [[maybe_unused]] gpu::D3DDevice* device, uint32_t glyphWidth, uint32_t glyphHeight) {
  if (width > kCacheLimit || height > kCacheLimit || glyphWidth > width || glyphHeight > height || glyphWidth == 0 || glyphHeight == 0) {
    return nullptr;
  }
  CFontCache* cache = new CFontCache();
  cache->width = width;
  cache->height = height;
  cache->glyphWidth = glyphWidth;
  cache->glyphHeight = glyphHeight;
  return cache;
}
DETIP_NATIVE(sub_82AD1B78, CFontCache__CreateInstance);

CachedChar* CFontCache__GetChar(CFontCache* cache, const GlyphKey* key) {
  const auto found = cache->glyphs.find(KeyOf(*key));
  return found != cache->glyphs.end() ? &found->second : nullptr;
}
DETIP_NATIVE(sub_82AD0888, CFontCache__GetChar);

int32_t CFontCache__PeekChar(CFontCache* cache, const GlyphKey* key) {
  const auto found = cache->glyphs.find(KeyOf(*key));
  return found != cache->glyphs.end() && found->second.state == kCachedCharDrawn ? 1 : 0;
}
DETIP_NATIVE(sub_82AD09E0, CFontCache__PeekChar);

void CFontCache__PutInCache(CFontCache* cache, GlyphKey key) {
  const uint64_t abc = CFontCache__GetABCInfo(&key);
  CachedChar glyph;
  glyph.state = kCachedCharPending;
  glyph.a = static_cast<int8_t>(static_cast<uint8_t>(abc >> 16));
  glyph.b = static_cast<int8_t>(static_cast<uint8_t>(abc >> 8));
  glyph.c = static_cast<int8_t>(static_cast<uint8_t>(abc));
  const uint32_t at = KeyOf(key);
  cache->glyphs.insert_or_assign(at, glyph);
  cache->pending.push_back(at);
}
DETIP_NATIVE(sub_82AD1C80, CFontCache__PutInCache);

void CFontCache__PreloadChars(CFontCache* cache, const char16_t* chars, CMetaFont* metaFont) {
  if (metaFont == nullptr || chars == nullptr) {
    return;
  }
  for (const char16_t* ch = chars; *ch != 0; ++ch) {
    GlyphKey key = {};
    key.ch = *ch;
    key.fontId = static_cast<uint8_t>(CMetaFont__GetFontID(metaFont, *ch));
    if (CFontCache__GetChar(cache, &key) == nullptr) {
      CFontCache__PutInCache(cache, key);
    }
  }
}
DETIP_NATIVE(sub_82AD1F38, CFontCache__PreloadChars);

void CFontCache__UpdateCache(CFontCache* cache) {
  if (cache == nullptr) {
    return;
  }
  for (const uint32_t at : cache->pending) {
    if (const auto found = cache->glyphs.find(at); found != cache->glyphs.end()) {
      found->second.state = kCachedCharDrawn;
    }
  }
  cache->pending.clear();
}
DETIP_NATIVE(sub_82AD2000, CFontCache__UpdateCache);

uint64_t CFontCache__GetABCInfo(const GlyphKey* key) {
  const FontInfo* info = MetaFontCollection__GetFontInfo(key->fontId);
  if (info == nullptr || key->ch == 0 || key->ch > info->abc->characters.size()) {
    return 0;
  }
  const ABCInfo& record = info->abc->characters[key->ch - 1u];
  return static_cast<uint64_t>(record.dwOffset) << 32 | static_cast<uint64_t>(record.cIndex) << 24 | static_cast<uint64_t>(static_cast<uint8_t>(record.cA)) << 16 | static_cast<uint64_t>(static_cast<uint8_t>(record.cB)) << 8 | static_cast<uint8_t>(record.cC);
}
DETIP_NATIVE(sub_82AD0EA8, CFontCache__GetABCInfo);

void CResourceLoader__ResourceLoaderInit([[maybe_unused]] gpu::D3DDevice* device, [[maybe_unused]] CFontCache* cache) {
  // The loader's ABC map and its cache: natively the cache draws its own glyphs (UpdateCache) and the faces keep the
  // ABC records, so there is nothing to make.
}
DETIP_NATIVE(sub_82AD27D0, CResourceLoader__ResourceLoaderInit);

CFontCache* fontCacheGetCache() {
  return fontcacheFontCache();
}

const Face* fontcacheTextFace(char16_t ch) {
  if (CMetaFont* metaFont = MetaFontCollection__GetMetaFont(0); metaFont != nullptr) {
    if (const FontInfo* info = MetaFontCollection__GetFontInfo(CMetaFont__GetFontID(metaFont, ch)); info != nullptr) {
      return info->face;
    }
  }
  return Face::Open(kDefaultAbc, kDefaultFont);
}

}  // namespace detip::native::fontcache
