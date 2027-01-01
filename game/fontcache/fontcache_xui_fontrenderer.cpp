// fontcache_xui_fontrenderer, native: the font cache's XUI font renderer: its entry points (each forwards to the font
// cache function with the renderer's own pointer dropped), its term (every font file closed), and the map of fonts by id
// (Xui_FontCache_Renderer::m_fontIdMap): its static construction and destruction, find, insert, erase, the iterator
// steps the font cache's maps share, and the tree rotations. Also measuring a font and a character, and the meta font
// file of each language.
// Drawing a renderer's characters (through fontDrawChars, with the XUI source's texture) and the pre cache list read
// through the platform's files.

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/anim/anim_table_ida.h"
#include "game/fontcache/fontcache.h"
#include "game/fontcache/fontcache_files_types.h"
#include "game/fontcache/fontcache_pending.h"
#include "game/fontcache/fontcache_tree.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "ml/ml_fpu.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::fontcache {

namespace {

constexpr uint32_t kFontRendererCaps = 3;
constexpr uint32_t kErrorInvalidArg = 0x80070057u;  // E_INVALIDARG
constexpr uint32_t kErrorFail = 0x80004005u;        // E_FAIL

constexpr float kFontScale = 1.0f;                                         // 0x8215C734
constexpr float kPointsToPixels = std::bit_cast<float>(0x3FAAAAABu);       // 0x821612E8, 4 / 3
constexpr double kRoundingBias = std::bit_cast<double>(0x3FD3333333333333ull);  // 0x82161788, 0.3
constexpr float kPrivateUseWidth = 38.0f;                                  // 0x82161790

// The private use characters (0xE000 to 0xF8FE) the game draws as its own button icons.
constexpr uint32_t kPrivateUseFirst = 0xE000;
constexpr uint32_t kPrivateUseEnd = 0xF8FF;

// The font of id, found in the font map; null when the map has none. (The checked iterator's traps here compare the
// map FontMapFind set with itself and the node with the end it was just tested against, so they never fire.)
fontcacheFont_s* FindFont(const int32_t* id) {
  fontcacheFontMap_s* map = fontcacheGetFontMap();
  fontcacheFontIterator_s at = {};
  FontMapFind(&at, map, id);
  if (at.node == map->head) {
    return nullptr;
  }
  return at.node->value;
}

// A pixel size as the renderer rounds it: floor(size + 0.3), in double, then to float. (The guest's floor, sub_82ADFF28,
// is exact on a double, as std::floor is.)
float RoundPixels(float size) {
  return static_cast<float>(std::floor(static_cast<double>(size) + kRoundingBias));
}

// The meta font's height scaled by scale, rounded.
float ScaledHeight(CMetaFont* metaFont, float scale) {
  const double height = CMetaFont__GetHeight(metaFont);
  return RoundPixels(static_cast<float>(height * static_cast<double>(scale)));
}

// A glyph width (a signed byte, or a sum of them) in pixels: times the meta font's scale and the font's, rounded.
float GlyphPixels(int32_t width, float metaScale, float fontScale) {
  return RoundPixels(static_cast<float>(width) * metaScale * fontScale);
}

}  // namespace

// fontcacheGetFontMap(): the font map, made empty on first use.
fontcacheFontMap_s* fontcacheGetFontMap() {
  static fontcacheFontMap_s* const map = [] {
    // Constructed empty as its static initialiser constructs it (FontMapStaticInit), but kept for the program's life:
    // nothing natively runs the initialiser, and its destructor at exit would free into an arena already gone.
    fontcacheFontMap_s* made = New<fontcacheFontMap_s>();
    tree::ConstructMapHead(made, static_cast<fontcacheFontNode_s*>(Allocate(sizeof(fontcacheFontNode_s))));
    return made;
  }();
  return map;
}

// fontcacheNextFontId(): the id the next new font gets, from 1.
int32_t& fontcacheNextFontId() {
  static int32_t next = 1;
  return next;
}

namespace {

// The renderer's vtable (0x82118EF8): the entry points with the renderer's pointer, as XUI calls them.
constexpr Xui_FontCache_RendererVtable kRendererVtable = {
    .init = []([[maybe_unused]] void* self, [[maybe_unused]] float dpi) { return j_fontRendererInit(); },
    .term = []([[maybe_unused]] void* self) { Xui_FontCache_Renderer__Term(); },
    .getCaps = fontRendererGetCaps,
    .createFont = Xui_FontCache_Renderer__CreateFont,
    .releaseFont = []([[maybe_unused]] void* self, [[maybe_unused]] uint32_t font) {},
    .getFontMetrics = Xui_FontCache_Renderer__GetFontMetrics,
    .getCharMetrics = Xui_FontCache_Renderer__GetCharMetrics,
    .unknown7 = []([[maybe_unused]] void* self) {},
    .drawCharsToDevice = fontRendererDrawCharsToDevice,
};

}  // namespace

// fontcacheRendererNew(): the XUI font renderer, operator new(4) with its vtable; null when out of memory.
Xui_FontCache_Renderer* fontcacheRendererNew() {
  Xui_FontCache_Renderer* renderer = New<Xui_FontCache_Renderer>();
  if (renderer != nullptr) {
    renderer->vtable = &kRendererVtable;
  }
  return renderer;
}

// Xui_FontCache_Renderer::GetFontMetrics(self, font, metrics): fontRendererGetFontMetrics(font, metrics).
uint32_t Xui_FontCache_Renderer__GetFontMetrics([[maybe_unused]] void* self, uint32_t font, fontcacheMetrics_s* metrics) {
  return fontRendererGetFontMetrics(font, metrics);
}
DETIP_NATIVE(sub_82212188, Xui_FontCache_Renderer__GetFontMetrics);

// Xui_FontCache_Renderer::GetCharMetrics(self, font, ch, metrics): fontRendererGetCharMetrics(font, ch, metrics).
uint32_t Xui_FontCache_Renderer__GetCharMetrics([[maybe_unused]] void* self, uint32_t font, uint32_t ch, fontcacheMetrics_s* metrics) {
  return fontRendererGetCharMetrics(font, ch, metrics);
}
DETIP_NATIVE(sub_82212198, Xui_FontCache_Renderer__GetCharMetrics);

// Xui_FontCache_Renderer::CreateFont(self, a, b, c, d, id, pointSize): fontRendererCreateFont with the arguments moved
// down past b; the original leaves a in the second argument as well, so the callee sees it twice. The point size goes
// through in its float register.
uint32_t Xui_FontCache_Renderer__CreateFont([[maybe_unused]] void* self, uint32_t a, [[maybe_unused]] uint32_t b, uint32_t c, uint32_t d, uint32_t* id, float pointSize) {
  return fontRendererCreateFont(a, a, c, d, id, pointSize);
}
DETIP_NATIVE(sub_82212170, Xui_FontCache_Renderer__CreateFont);

// fontRendererGetCaps(self, caps): the renderer's caps (3); E_INVALIDARG without somewhere to put them.
uint32_t fontRendererGetCaps([[maybe_unused]] void* self, uint32_t* caps) {
  if (caps == nullptr) {
    return kErrorInvalidArg;
  }
  *caps = kFontRendererCaps;
  return 0;
}
DETIP_NATIVE(sub_82212148, fontRendererGetCaps);

// Xui_FontCache_Renderer::Term(): every open font file closed (the file map walked from its first node), then the file
// map cleared. (The walk's checked iterator traps compare the iterator's map with the map it was set to and the node
// with the end it was just tested against, so they never fire.)
void Xui_FontCache_Renderer__Term() {
  fontcacheFileMap_s* map = fontcacheGetFileMap();
  fontcacheFileIterator_s at = {map, map->head->left};
  while (at.node != map->head) {
    platform::HandleClose(at.node->value);
    TreeIteratorIncrement(&at);
  }
  FileMapClear(map);
}
DETIP_NATIVE(sub_822120B0, Xui_FontCache_Renderer__Term);

// fontRendererCreateFont(a, b, c, d, id, pointSize): *id set to the font of that point size (whole points, toward
// zero), a new font made for it (scales 1) under the next id when there is none. Always 0. (The walk's checked
// iterator traps never fire, as in Term.)
uint32_t fontRendererCreateFont([[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, [[maybe_unused]] uint32_t c, [[maybe_unused]] uint32_t d, uint32_t* id, float pointSize) {
  const int32_t points = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(pointSize));
  fontcacheFontMap_s* map = fontcacheGetFontMap();
  fontcacheFontIterator_s at = {map, map->head->left};
  while (at.node != map->head) {
    const fontcacheFont_s* font = at.node->value;
    if (font != nullptr && font->pointSize == points) {
      *id = static_cast<uint32_t>(at.node->key);
      return 0;
    }
    TreeIteratorIncrement(&at);
  }
  fontcacheFont_s* font = static_cast<fontcacheFont_s*>(gl::glMemAlloc(sizeof(fontcacheFont_s)));
  font->pointSize = points;
  font->metaId = 0;
  font->mainScale = kFontScale;
  font->eaScale = kFontScale;
  int32_t& next = fontcacheNextFontId();
  const fontcacheFontMap_s::Pair pair = {next, font};
  fontcacheMapInsertResult_s<fontcacheFontMap_s> inserted = {};
  FontMapInsert(&inserted, map, &pair);
  *id = static_cast<uint32_t>(next);
  ++next;
  return 0;
}
DETIP_NATIVE(sub_822104C0, fontRendererCreateFont);

// A map iterator stepped forward (std::_Tree::iterator::_Inc): to the leftmost node of its right subtree, or up to the
// first ancestor it is left of. The checked iterator traps without a map or at the end. One guest function for both
// maps.
template <typename Map>
void TreeIteratorIncrement(fontcacheMapIterator_s<Map>* it) {
  using Node = typename Map::Node;
  if (it->map == nullptr) {
    tree::IteratorTrap();
  }
  Node* node = it->node;
  if (node->isNil) {
    tree::IteratorTrap();
  }
  Node* right = node->right;
  if (!right->isNil) {
    for (Node* left = right->left; !left->isNil; left = left->left) {
      right = left;
    }
    it->node = right;
    return;
  }
  node = node->parent;
  while (!node->isNil && it->node.get() == node->right.get()) {
    it->node = node;
    node = node->parent;
  }
  it->node = node;
}
template void TreeIteratorIncrement<fontcacheFileMap_s>(fontcacheFileIterator_s* it);
template void TreeIteratorIncrement<fontcacheFontMap_s>(fontcacheFontIterator_s* it);
DETIP_NATIVE(sub_82211688, TreeIteratorIncrement);

// A map iterator stepped back (std::_Tree::iterator::_Dec): the end steps to the largest node; else to the rightmost
// node of its left subtree, or up to the first ancestor it is right of. The checked iterator traps without a map, when
// the end of an empty map steps back, or when the node it climbed from is nil (the original's test). One guest function
// for both maps.
template <typename Map>
void TreeIteratorDecrement(fontcacheMapIterator_s<Map>* it) {
  using Node = typename Map::Node;
  if (it->map == nullptr) {
    tree::IteratorTrap();
  }
  Node* node = it->node;
  if (node->isNil) {
    it->node = node->right;
    if (node->right->isNil) {
      tree::IteratorTrap();
    }
    return;
  }
  Node* left = node->left;
  if (!left->isNil) {
    for (Node* right = left->right; !right->isNil; right = right->right) {
      left = right;
    }
    it->node = left;
    return;
  }
  Node* up = node->parent;
  while (!up->isNil && it->node.get() == up->left.get()) {
    it->node = up;
    up = up->parent;
  }
  if (it->node->isNil) {
    tree::IteratorTrap();
  }
  it->node = up;
}
template void TreeIteratorDecrement<fontcacheFileMap_s>(fontcacheFileIterator_s* it);
template void TreeIteratorDecrement<fontcacheFontMap_s>(fontcacheFontIterator_s* it);
DETIP_NATIVE(sub_82211FE0, TreeIteratorDecrement);

// The font map's find(result, self, id): *result is the iterator to the font of that id, or the end. Ids compare signed.
void FontMapFind(fontcacheFontIterator_s* result, fontcacheFontMap_s* self, const int32_t* id) {
  fontcacheFontNode_s* head = self->head;
  fontcacheFontNode_s* found = head;
  const int32_t key = *id;
  for (fontcacheFontNode_s* node = head->parent; !node->isNil;) {
    if (node->key < key) {
      node = node->right;
    } else {
      found = node;
      node = node->left;
    }
  }
  if (found == head || *id < found->key) {
    found = head;
  }
  result->map = self;
  result->node = found;
}
DETIP_NATIVE(sub_822115B8, FontMapFind);

// The font map's insert(result, self, value): value (an id and its font) inserted unless its id is there; *result is
// the iterator to the id's node and whether it was inserted. Ids compare signed.
fontcacheMapInsertResult_s<fontcacheFontMap_s>* FontMapInsert(fontcacheMapInsertResult_s<fontcacheFontMap_s>* result, fontcacheFontMap_s* self, const fontcacheFontMap_s::Pair* value) {
  return tree::Insert(result, self, value);
}
DETIP_NATIVE(sub_82211458, FontMapInsert);

// dynamic_atexit_destructor_for_Xui_FontCache_Renderer::m_fontIdMap(): the font map destroyed.
void FontMapAtExit() {
  FontMapDestroy(fontcacheGetFontMap());
}
DETIP_NATIVE(sub_82B1C128, FontMapAtExit);

// The font map destroyed: every node erased, its head freed.
void FontMapDestroy(fontcacheFontMap_s* self) {
  tree::Destroy(self, FontMapEraseRange);
}
DETIP_NATIVE(sub_822113E8, FontMapDestroy);

// dynamic_initializer_for_Xui_FontCache_Renderer::m_fontIdMap(): the font map constructed empty, its destructor
// registered. Returns what atexit returns.
int FontMapStaticInit() {
  fontcacheFontMap_s* map = fontcacheGetFontMap();
  tree::ConstructMapHead(map, static_cast<fontcacheFontNode_s*>(Allocate(sizeof(fontcacheFontNode_s))));
  return std::atexit(FontMapAtExit);
}
DETIP_NATIVE(sub_82B162C8, FontMapStaticInit);

// The font map's erase(result, self, first, last): the nodes from first up to last erased (the whole tree at once, its
// clear inlined, when the range is all of it); *result is last.
fontcacheFontIterator_s* FontMapEraseRange(fontcacheFontIterator_s* result, fontcacheFontMap_s* self, fontcacheFontIterator_s first, fontcacheFontIterator_s last) {
  return tree::EraseRange(result, self, first, last, tree::ClearMap<fontcacheFontMap_s>);
}
DETIP_NATIVE(sub_822119A8, FontMapEraseRange);

// The font map's _Lrotate(self, where): where's right child put in its place, where as its left child.
void FontMapRotateLeft(fontcacheFontMap_s* self, fontcacheFontNode_s* where) {
  tree::RotateLeft(self, where);
}
DETIP_NATIVE(sub_82211AB8, FontMapRotateLeft);

// The font map's _Rrotate(self, where): where's left child put in its place, where as its right child.
void FontMapRotateRight(fontcacheFontMap_s* self, fontcacheFontNode_s* where) {
  tree::RotateRight(self, where);
}
DETIP_NATIVE(sub_82211B38, FontMapRotateRight);

// fontRendererGetFontMetrics(font, metrics): the font's two scales set from its point size (in pixels, over the
// heights of its meta font's two font infos), and its metrics from the meta font's height times the larger scale,
// rounded (worked out four times, as the original calls for it each time): left, advance, height and top, descent the
// same as height, width 0. E_INVALIDARG without metrics, E_FAIL for an unknown font, else 0.
uint32_t fontRendererGetFontMetrics(uint32_t font, fontcacheMetrics_s* metrics) {
  const int32_t id = static_cast<int32_t>(font);
  if (metrics == nullptr) {
    return kErrorInvalidArg;
  }
  fontcacheFont_s* entry = FindFont(&id);
  if (entry == nullptr) {
    return kErrorFail;
  }
  CMetaFont* metaFont = MetaFontCollection__GetMetaFont(entry->metaId & 0xFFu);
  const FontInfo* info = MetaFontCollection__GetFontInfo(metaFont->fontInfo);
  const FontInfo* eaInfo = MetaFontCollection__GetFontInfo(metaFont->eaFontInfo);
  const float infoHeight = static_cast<float>(info->pointHeight);
  const float pixels = static_cast<float>(entry->pointSize) * kPointsToPixels;
  entry->mainScale = pixels / infoHeight;
  entry->eaScale = pixels / static_cast<float>(eaInfo->pointHeight);
  const float larger = std::max(entry->mainScale, entry->eaScale);
  metrics->left = ScaledHeight(metaFont, larger);
  metrics->advance = ScaledHeight(metaFont, larger);
  metrics->height = ScaledHeight(metaFont, larger);
  const float top = ScaledHeight(metaFont, larger);
  const float descent = metrics->height;
  metrics->top = top;
  metrics->descent = descent;
  metrics->width = 0.0f;
  return 0;
}
DETIP_NATIVE(sub_822105E8, fontRendererGetFontMetrics);

// fontRendererGetCharMetrics(font, ch, metrics): a character's metrics, by the font's scale (the East Asian one for
// such a character) and its meta font's: the b width (width), the height, the a width (left), 0 (top) and the advance
// of all three widths, each rounded; the widths from the cached glyph, or from the font cache's ABC info (and the
// character put in the cache) when it has none. A private use character (0xE000 to 0xF8FE) is a 38 pixel square. The
// descent is left as it was. E_INVALIDARG without metrics, E_FAIL for an unknown font, else 0.
//
// The glyph key's last byte is whatever the original's stack held there; natively it is 0.
uint32_t fontRendererGetCharMetrics(uint32_t font, uint32_t ch, fontcacheMetrics_s* metrics) {
  const int32_t id = static_cast<int32_t>(font);
  if (metrics == nullptr) {
    return kErrorInvalidArg;
  }
  const uint32_t code = ch & 0xFFFFu;
  if (code >= kPrivateUseFirst && code < kPrivateUseEnd) {
    metrics->width = kPrivateUseWidth;
    metrics->height = kPrivateUseWidth;
    metrics->left = 0.0f;
    metrics->top = 0.0f;
    metrics->advance = kPrivateUseWidth;
    return 0;
  }
  const fontcacheFont_s* entry = FindFont(&id);
  if (entry == nullptr) {
    return kErrorFail;
  }
  CMetaFont* metaFont = MetaFontCollection__GetMetaFont(entry->metaId & 0xFFu);
  // The original reads the meta font's scale at +8, its East Asian one, for both kinds of character.
  float fontScale = entry->mainScale;
  float metaScale = metaFont->eaScale;
  if (CMetaFont__IsEaChar(metaFont, ch) != 0) {
    fontScale = entry->eaScale;
    metaScale = metaFont->eaScale;
  }
  GlyphKey key = {};
  key.ch = static_cast<uint16_t>(ch);
  key.fontId = static_cast<uint8_t>(CMetaFont__GetFontID(metaFont, ch));
  const CachedChar* glyph = CFontCache__GetChar(fontcacheFontCache(), &key);
  constexpr uint8_t kGlyphNone = 255;
  if (glyph != nullptr && glyph->state != kGlyphNone) {
    metrics->width = GlyphPixels(glyph->b, metaScale, fontScale);
    metrics->height = ScaledHeight(metaFont, fontScale);
    metrics->left = GlyphPixels(glyph->a, metaScale, fontScale);
    metrics->top = 0.0f;
    const int32_t c = glyph->c;
    const int32_t b = glyph->b;
    const int32_t a = glyph->a;
    metrics->advance = GlyphPixels(c + b + a, metaScale, fontScale);
    return 0;
  }
  const uint64_t abc = CFontCache__GetABCInfo(&key);
  const int32_t b = static_cast<int8_t>(static_cast<uint8_t>(abc >> 8));
  metrics->width = GlyphPixels(b, metaScale, fontScale);
  metrics->height = ScaledHeight(metaFont, fontScale);
  const int32_t a = static_cast<int8_t>(static_cast<uint8_t>(abc >> 16));
  metrics->left = GlyphPixels(a, metaScale, fontScale);
  const int32_t c = static_cast<int8_t>(static_cast<uint8_t>(abc));
  metrics->top = 0.0f;
  metrics->advance = GlyphPixels(c + a + b, metaScale, fontScale);
  if (glyph == nullptr) {
    CFontCache__PutInCache(fontcacheFontCache(), key);
  }
  return 0;
}
DETIP_NATIVE(sub_822107D0, fontRendererGetCharMetrics);

namespace {

// The meta font lists of the 19 languages, by the game's language (on the console the files 0x82118ACC to 0x82118DEC
// named, GAME:\Beta\vincedata\metafont_<language>.ini; natively their installed vincedata assets): English (also any
// language past the table), US English, French, German, Spanish, Latin American Spanish, Italian, Portuguese, Korean,
// traditional and simplified Chinese, Japanese, Swedish, Norwegian, Dutch, Polish, Czech, Slovak and Hungarian.
constexpr const char* kMetaFontAssets[] = {
    "aid_vincedata_pinata_fontcache_localisedini_english",     "aid_vincedata_pinata_fontcache_localisedini_englishus",   "aid_vincedata_pinata_fontcache_localisedini_french",
    "aid_vincedata_pinata_fontcache_localisedini_german",      "aid_vincedata_pinata_fontcache_localisedini_spanish",     "aid_vincedata_pinata_fontcache_localisedini_latamspanish",
    "aid_vincedata_pinata_fontcache_localisedini_italian",     "aid_vincedata_pinata_fontcache_localisedini_portuguese",  "aid_vincedata_pinata_fontcache_localisedini_korean",
    "aid_vincedata_pinata_fontcache_localisedini_tradchinese", "aid_vincedata_pinata_fontcache_localisedini_simpchinese", "aid_vincedata_pinata_fontcache_localisedini_japanese",
    "aid_vincedata_pinata_fontcache_localisedini_swedish",     "aid_vincedata_pinata_fontcache_localisedini_norwegian",   "aid_vincedata_pinata_fontcache_localisedini_dutch",
    "aid_vincedata_pinata_fontcache_localisedini_polish",      "aid_vincedata_pinata_fontcache_localisedini_czech",       "aid_vincedata_pinata_fontcache_localisedini_slovak",
    "aid_vincedata_pinata_fontcache_localisedini_hungarian",
};
constexpr uint32_t kLanguages = sizeof(kMetaFontAssets) / sizeof(kMetaFontAssets[0]);

}  // namespace

// appGetFontcacheMetadataAsset(language): the meta font list asset of the language (English's past the table). The
// console's appGetFontcacheMetadataPath gave its file's path.
const char* appGetFontcacheMetadataAsset(uint32_t language) {
  return language < kLanguages ? kMetaFontAssets[language] : kMetaFontAssets[0];
}
DETIP_NATIVE(sub_82211128, appGetFontcacheMetadataAsset);

// j_fontRendererInit(): the jump to fontRendererInit, its result passed on.
uint32_t j_fontRendererInit() {
  return fontRendererInit();
}
DETIP_NATIVE(sub_822120A8, j_fontRendererInit);

// The font map's _Insert(result, self, addLeft, where, value): a new node of value (an id and its font) made a child of
// where, the map's first or last kept, the tree rebalanced and its root made black; *result is the iterator to the new
// node.
fontcacheFontIterator_s* FontMapInsertNode(fontcacheFontIterator_s* result, fontcacheFontMap_s* self, bool addLeft, fontcacheFontNode_s* where, const fontcacheFontMap_s::Pair* value) {
  return tree::InsertNode(result, self, addLeft, where, value);
}
DETIP_NATIVE(sub_82211730, FontMapInsertNode);

// The font map's erase(result, self, where): the node at where unlinked, the tree rebalanced when a black node went,
// the node freed and the size lowered; *result is the iterator after where.
fontcacheFontIterator_s* FontMapEraseAt(fontcacheFontIterator_s* result, fontcacheFontMap_s* self, fontcacheFontIterator_s where) {
  return tree::EraseAt(result, self, where);
}
DETIP_NATIVE(sub_82211BB8, FontMapEraseAt);

namespace {

constexpr uint32_t kPreCacheChunk = 511;  // characters preloaded at a time (the console read 1022 bytes at a time)

}  // namespace

// fontRendererDrawCharsToDevice(self, device, font, chars, count, source, flags): the characters drawn, with the texture
// of the source (its +200 virtual, then the result's +8 virtual) when there is one, a reference taken on that texture.
uint32_t fontRendererDrawCharsToDevice([[maybe_unused]] void* self, gpu::D3DDevice* device, void* font, const char16_t* chars, uint32_t count, void* source, uint32_t flags) {
  render::renderTexture_s* texture = nullptr;
  if (source != nullptr) {
    texture = render::renderXuiSourceGetTexture(source);
    if (texture != nullptr) {
      render::renderTextureAddRef(texture);
    }
  }
  return fontDrawChars(device, font, chars, count, texture, flags);
}
DETIP_NATIVE(sub_822121A8, fontRendererDrawCharsToDevice);

// appFontCachePreCache(list): every character of the pre cache list put in the font cache with the first meta font,
// 511 at a time as the console read its file; the pools are made first, a 12 and a 52 byte block for each character,
// and turned on. E_FAIL without a list. (The console read the list's file by path, its byte order mark among the
// characters it preloaded; the list's record has its characters alone.)
uint32_t appFontCachePreCache(const fontcachePreCacheList_s* list) {
  if (list == nullptr) {
    return kErrorFail;
  }
  CMetaFont* const metaFont = MetaFontCollection__GetMetaFont(0);
  const uint32_t characters = static_cast<uint32_t>(list->characters.size());
  fontcachePools_s* const pools = fontcacheGetPools();
  const uint32_t firstBytes = characters * kPoolSmallBlock;
  uint8_t* const first = static_cast<uint8_t*>(gl::glMemAlloc(firstBytes));
  pools->smallStart = first;
  pools->smallNext = first;
  const uint32_t secondBytes = characters * kPoolLargeBlock;
  uint8_t* const second = static_cast<uint8_t*>(gl::glMemAlloc(secondBytes));
  uint8_t* const firstStart = pools->smallStart;
  pools->largeStart = second;
  pools->largeNext = second;
  pools->enabled = 1;
  pools->smallEnd = firstStart + firstBytes;
  pools->largeEnd = second + secondBytes;
  char16_t chunk[kPreCacheChunk + 1];
  for (uint32_t at = 0; at < characters; at += kPreCacheChunk) {
    const uint32_t count = std::min(kPreCacheChunk, characters - at);
    std::copy_n(list->characters.data() + at, count, chunk);
    chunk[count] = 0;
    CFontCache__PreloadChars(fontcacheFontCache(), chunk, metaFont);
  }
  return 0;
}
DETIP_NATIVE(sub_82211278, appFontCachePreCache);

}  // namespace detip::native::fontcache

namespace detip::native::ui {

namespace {

// XUI's font renderer (0x83D26898) and what its caps said: whether XUI keeps to the point sizes asked for (caps bit 1,
// 0x83D2671E) and whether it keeps its own glyph cache (caps bit 0 clear, 0x83D2671D). The native UI runtime lays text
// out with the font cache's metrics itself (ui/ui_text.cpp) and reads neither flag.
struct FontRendererState {
  fontcache::Xui_FontCache_Renderer* renderer = nullptr;
  bool respectPointSizes = false;
  bool ownGlyphCache = false;
};

FontRendererState& TheFontRenderer() {
  static FontRendererState state;
  return state;
}

constexpr float kRendererDpi = 96.0f;
constexpr uint32_t kCapsOwnCache = 1;
constexpr uint32_t kCapsPointSizes = 2;

}  // namespace

// XuiFontSetRenderer(renderer) (sub_826E0100): the renderer XUI draws its text with, set up (its Init at 96 dpi, then its
// caps; a renderer whose caps fail is shut again) and the one before it shut. The console's XUI fell back to its own
// renderer when given none; natively there is no other renderer, so none changes nothing. (The console also refused the
// call once XUI was shut down, and held XUI's font lock.)
void XuiFontSetRenderer(fontcache::Xui_FontCache_Renderer* renderer) {
  FontRendererState& state = TheFontRenderer();
  if (renderer == nullptr) {
    return;
  }
  if (static_cast<int32_t>(renderer->vtable->init(renderer, kRendererDpi)) < 0) {
    return;
  }
  uint32_t caps = 0;
  if (static_cast<int32_t>(renderer->vtable->getCaps(renderer, &caps)) < 0) {
    renderer->vtable->term(renderer);
    return;
  }
  if (state.renderer != nullptr) {
    state.renderer->vtable->term(state.renderer);
  }
  state.renderer = renderer;
  state.respectPointSizes = (caps & kCapsPointSizes) != 0;
  state.ownGlyphCache = (caps & kCapsOwnCache) == 0;
}
DETIP_NATIVE(sub_826E0100, XuiFontSetRenderer);

}  // namespace detip::native::ui
