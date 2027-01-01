#pragma once

// fontcache, native: the font cache library (Microsoft's TNT SDK FontCache, c:\vstf\main\tntsdk\products\fontcache, from
// 0x82AD0000): MetaFontCollection (the language's meta fonts and the font files they name), CMetaFont, CFontCache (the
// glyphs in the cache) and CResourceLoader (which drew them in), on the native faces and glyph atlas
// (fontcache_face.h, fontcache_atlas.h; docs/native_fonts.md).
//
// On the console a glyph was put in the cache (PutInCache), its 48 x 48 cell inflated from the strike file by the
// resource loader on its thread, and marked drawn by UpdateCache; GetChar found it, and the cache's 6400 cells were
// reused least recently used first. Natively the records keep the guest's order of events (put in, then drawn at the
// next UpdateCache) and are never let go (16 bytes each); the texels are the atlas's, drawn when the UI draws the glyph
// at the size it is shown.
//
// The records' layouts are the guest's where the game reads them inline (the accessors below name the offsets). The
// collection is the library's globals (0x82C321C4 the meta fonts, 0x82C321C8 the font infos, 0x82C321CC the next font
// info id), natively one object made on first use.

#include <cstdint>
#include <string>

#include "game/fontcache/fontcache_face.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::fontcache {

struct fontcacheMetaFontList_s;
struct CFontCache;  // the glyph cache (fontcache_library.cpp)

// The key CFontCache finds a glyph by (4 bytes): the character, then the meta font's font id for it. The last byte is
// whatever the caller's stack held (see fontRendererGetCharMetrics); the cache does not read it.
struct GlyphKey {
  uint16_t ch;
  uint8_t fontId;
  uint8_t unknown_03;
};

// FontInfo: a font file the collection registered (the map's value, node +0x10): its ABC records (+0, the file's
// compressed records on the console), the strike file's name (+4, natively the strike asset's name), and the ABC head's
// cFontHeight (+8), ucBitPerPixel (+9) and ucXuiPointHeight (+10). Natively also its face.
struct FontInfo {
  const fontcacheAbcFile_s* abc = nullptr;
  std::string fileName;
  uint8_t height = 0;
  uint8_t bitsPerPixel = 0;
  uint8_t pointHeight = 0;
  const Face* face = nullptr;
};

// CMetaFont: a meta font of the collection (the map's value, node +0x10): its id, the font info ids of its European and
// East Asian characters, its offset, and the scale of each font.
struct CMetaFont {
  uint8_t id = 0;          // +0
  uint8_t fontInfo = 0;    // +1
  uint8_t eaFontInfo = 0;  // +2
  uint8_t offset = 0;      // +3
  float scale = 1.0f;      // +4
  float eaScale = 1.0f;    // +8
};

// CachedChar: a glyph in the cache (CharInfo): its state (+0, 255 until the resource loader has drawn it, then 0) and
// its A, B and C widths (+10, +11, +12).
struct CachedChar {
  uint8_t state = 0;
  int8_t a = 0;
  int8_t b = 0;
  int8_t c = 0;
};

inline constexpr uint8_t kCachedCharPending = 255;
inline constexpr uint8_t kCachedCharDrawn = 0;

// MetaFontCollection::Init(list) (sub_82AD2360): the meta fonts of a meta font list registered, each with the font
// infos of its two faces (one font info a strike, by its name; at most 256). A meta font of an id already there, or
// above 255, is passed over. On the console the list's file was read by path; natively it is given the list's record.
void MetaFontCollection__Init(const fontcacheMetaFontList_s* list);
// MetaFontCollection::GetMetaFont(index) (sub_82AD0E00): the meta font of that id, null when none.
CMetaFont* MetaFontCollection__GetMetaFont(uint32_t index);
// MetaFontCollection::GetFontInfo(index) (sub_82AD0D50): the font info of that id, null past the last.
FontInfo* MetaFontCollection__GetFontInfo(uint32_t index);

// CMetaFont::GetHeight(metaFont) (sub_82AD0FA0): the taller of its fonts' line heights each times its scale (the East
// Asian one when they are equal); 0 when either font info is missing.
double CMetaFont__GetHeight(CMetaFont* metaFont);
// CMetaFont::IsEaChar(metaFont, ch) (sub_82AD0668): nonzero from U+3000 up.
int32_t CMetaFont__IsEaChar(CMetaFont* metaFont, uint32_t ch);
// CMetaFont::GetFontID(metaFont, ch) (sub_82AD0748): the font info id that draws ch.
uint32_t CMetaFont__GetFontID(CMetaFont* metaFont, uint32_t ch);
// CFontCache::CreateInstance(width, height, device, glyphWidth, glyphHeight) (sub_82AD1B78): the glyph cache; null when
// the size is above 2048 either way or the glyph size is 0 or above it.
CFontCache* CFontCache__CreateInstance(uint32_t width, uint32_t height, gpu::D3DDevice* device, uint32_t glyphWidth, uint32_t glyphHeight);
// CFontCache::GetChar(cache, key) (sub_82AD0888): the cached glyph of key, or null.
CachedChar* CFontCache__GetChar(CFontCache* cache, const GlyphKey* key);
// CFontCache::PeekChar(cache, key) (sub_82AD09E0): nonzero when key's glyph is in the cache and drawn.
int32_t CFontCache__PeekChar(CFontCache* cache, const GlyphKey* key);
// CFontCache::PutInCache(cache, key) (sub_82AD1C80): key's glyph put in the cache, its widths from its font info, to
// be drawn by the next UpdateCache. The key travels by value.
void CFontCache__PutInCache(CFontCache* cache, GlyphKey key);
// CFontCache::PreloadChars(cache, chars, metaFont) (sub_82AD1F38): each of the terminated characters not drawn yet put
// in the cache (those put in already left to their loader).
void CFontCache__PreloadChars(CFontCache* cache, const char16_t* chars, CMetaFont* metaFont);
// CFontCache::UpdateCache(cache) (sub_82AD2000): the resource loader's work done: every glyph put in since marked drawn.
void CFontCache__UpdateCache(CFontCache* cache);
// CFontCache::GetABCInfo(key) (sub_82AD0EA8): key's ABC record in its font info as the file holds it (8 bytes, big
// endian, in one 64 bit word): dwOffset, cIndex, then the a, b and c widths in the low three bytes. 0 without a font
// info or a record.
uint64_t CFontCache__GetABCInfo(const GlyphKey* key);
// CResourceLoader::ResourceLoaderInit(device, cache) (sub_82AD27D0): the loader that draws glyphs into the cache.
void CResourceLoader__ResourceLoaderInit(gpu::D3DDevice* device, CFontCache* cache);
// g_fontCache (0x82C3A61C), read inline.
CFontCache* fontCacheGetCache();

// The face a text's character is drawn with: meta font 0's font info for it (the language's font, as the font renderer
// makes every font of meta font 0), once the collection has it; else the English font, opened directly. Null when no
// font is installed.
const Face* fontcacheTextFace(char16_t ch);

}  // namespace detip::native::fontcache
